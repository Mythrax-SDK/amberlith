#!/usr/bin/env python3
# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Runs a console's own test suite under an emulator and judges each program by what the console printed for it
(docs/Autotests.md): ps2autotests, ps3autotests and pspautotests, each at the commit this tool pins. Nothing of a suite
is copied into Amberlith: the suite is cloned at its pin (or read from --suite-dir, which must be at it), and only its
results are written.

    tools/autotests.py SUITE --emulator TEMPLATE [--suite-dir DIR] [--programs DIR] [--only PREFIX ...]
                       [--output-prefix TEXT] [--timeout SECONDS] [--work DIR] [--report FILE]
                       [--recomp FILE --build-commit SHA ...]

SUITE is ps2autotests, ps3autotests or pspautotests. TEMPLATE is the emulator's command line, run with no shell, its
words formatted with {program} (the program's absolute path), {tty} (a file the emulator writes the guest's console
output to), {root} (an empty folder for the guest's files) and {work} (the program's own folder under --work). Each
program's output is taken where its suite's own runner takes it: the emulator's standard output, the {tty} file, or
the file the program writes (ps3autotests' output.txt, found under {root} or beside the program); with
--output-prefix, an emulator that prints the guest's console among its own lines (xspe's "tty: ") gives the lines
that start with it, without it. It is compared with
the program's .expected as that runner does: text, with CRLF read as LF; ps2autotests' output ends at its
"-- TEST END" line. A program's line is a pass when the two are the same, a fail with the first line that differs
when they are not, and a crash with the reason when the emulator did not start, ended with an error or a signal
before the program finished, or was stopped at --timeout (default 60): never a skip.

--report writes Amberlith's report lines (docs/Report.md), one case a program, its suite the SUITE, its name the
program's path in the suite, judged exactly against the console's own output ("expected_from":"console"), then the
summary. --recomp writes the run as recomp-run/1 for RecompReady, with --project (default xspe), --build-kind
(main, pr, nightly or release; default main), --build-commit, --pr, --tag, --machine-key, --machine-kind (default pc)
and --machine-cpu describing the emulator's build and the machine.

Each suite holds its programs beside their .expected (ps2autotests' an .elf for the EE or an .irx for the IOP);
--programs takes them from another folder laid out as the suite's tests/, as one built from its sources would be.
Exits 0 when every program passed, 1 when any did not, 2 when the suite or an option is refused."""

import argparse
import datetime
import json
import os
import platform
import shutil
import signal
import subprocess
import sys
import time

# Each suite: where it comes from, the commit its console results were checked at, how a program's output is taken
# and which programs its own runner runs
SUITES = {
    "ps2autotests": {
        "repo": "https://github.com/unknownbrackets/ps2autotests.git",
        "commit": "97469ffbed8631277b94e28d01dabd702aa97ef3",
        "license": "ISC",
    },
    "ps3autotests": {
        "repo": "https://github.com/RPCS3/ps3autotests.git",
        "commit": "b5cff063354cbfaa8027621f39561e4a2a1543dc",
        "license": "GPL-2.0 (only the runner here)",
    },
    "pspautotests": {
        "repo": "https://github.com/hrydgard/pspautotests.git",
        "commit": "e614d1e058b931a2a728923e71456ddf37449516",
        "license": "none (only the runner here)",
    },
}

# ps3autotests' run-tests.py: the programs it runs, each with where its output goes (the ones it leaves out, it says
# why: too long, or a wrong .expected)
PS3_PROGRAMS = (
    ("tests/cpu/basic", "tty"),
    ("tests/cpu/ppu_branch", "file"),
    ("tests/cpu/ppu_float_arithmetic", "file"),
    ("tests/cpu/ppu_float_compare", "file"),
    ("tests/cpu/ppu_float_conversion", "file"),
    ("tests/cpu/ppu_float_load", "file"),
    ("tests/cpu/ppu_float_store", "file"),
    ("tests/cpu/ppu_integer_arithmetic", "file"),
    ("tests/cpu/ppu_integer_compare", "file"),
    ("tests/cpu/ppu_integer_logical", "file"),
    ("tests/cpu/ppu_integer_rotate", "file"),
    ("tests/cpu/ppu_integer_shift", "file"),
    ("tests/cpu/ppu_vector_integer_arithmetic", "file"),
    ("tests/lv2/sys_event_flag", "tty"),
    ("tests/lv2/sys_process", "tty"),
    ("tests/lv2/sys_semaphore", "tty"),
)

PS2_END = "-- TEST END"


class Refused(Exception):
    pass


def git(args, cwd=None):
    return subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True, text=True).stdout.strip()


def suite_dir(name, given, cache):
    """the suite's checkout at its pin: GIVEN, which must be at it, or a clone of it under CACHE"""
    pin = SUITES[name]["commit"]
    where = given or os.path.join(cache, name)
    if not given and not os.path.isdir(os.path.join(where, ".git")):
        os.makedirs(cache, exist_ok=True)
        subprocess.run(["git", "clone", "-q", SUITES[name]["repo"], where], check=True,
                       env={**os.environ, "GIT_TERMINAL_PROMPT": "0"})
    if not given:
        git(["checkout", "-q", pin], cwd=where)
    head = git(["rev-parse", "HEAD"], cwd=where)
    if not head.startswith(pin) and not pin.startswith(head):
        raise Refused(f"{where} is at {head[:12]}, not {name}'s pin {pin[:12]}")
    return where


def programs(name, root, built):
    """(the program's name in the suite, its file, its .expected, where its output goes) for each program its runner
    runs"""
    out = []
    if name == "ps3autotests":
        for folder, where in PS3_PROGRAMS:
            base = os.path.join(root, folder, os.path.basename(folder))
            exe = base + ".ppu.self" if os.path.isfile(base + ".ppu.self") else base + ".ppu.elf"
            out.append((folder[len("tests/"):], exe, base + ".expected", where))
    elif name == "pspautotests":
        tests = os.path.join(root, "tests")
        for dirpath, _, files in sorted(os.walk(tests)):
            for f in sorted(files):
                if f.endswith(".expected"):
                    stem = os.path.join(dirpath, f[: -len(".expected")])
                    rel = os.path.relpath(stem, tests)
                    out.append((rel, stem + ".prx", stem + ".expected", "stdout"))
    else:
        tests = os.path.join(root, "tests")
        for dirpath, _, files in sorted(os.walk(tests)):
            for f in sorted(files):
                if f.endswith(".expected"):
                    stem = os.path.join(dirpath, f[: -len(".expected")])
                    rel = os.path.relpath(stem, tests)
                    base = os.path.join(built, rel) if built else stem
                    exe = base + ".irx" if os.path.isfile(base + ".irx") else base + ".elf"
                    out.append((rel, exe, stem + ".expected", "stdout"))
    return out


def text(data):
    """output as its suite's runner reads it: text, CRLF as LF"""
    return data.replace(b"\r\n", b"\n").decode("utf-8", "replace")


def first_difference(got, want):
    """the first line where GOT and WANT part, as one sentence"""
    a, b = got.split("\n"), want.split("\n")
    for i in range(max(len(a), len(b))):
        x = a[i] if i < len(a) else None
        y = b[i] if i < len(b) else None
        if x != y:
            if x is None:
                return f"the output ends at line {i + 1}, where the console printed {y[:120]!r}"
            if y is None:
                return f"line {i + 1} is {x[:120]!r}, past the end of what the console printed"
            return f"line {i + 1} is {x[:120]!r}, the console printed {y[:120]!r}"
    return "the outputs are the same"


def guest_lines(data, prefix):
    """the lines of DATA that start with PREFIX, without it: the guest's console among an emulator's own lines"""
    keep = [line[len(prefix) :] for line in text(data).split("\n") if line.startswith(prefix)]
    return ("\n".join(keep) + "\n").encode() if keep else b""


def run_one(name, program, expected, where, template, work, seconds, prefix=None):
    """-> (result, detail) for one program"""
    if not os.path.isfile(program):
        return "crash", f"no program at {program}"
    os.makedirs(work, exist_ok=True)
    tty, root = os.path.join(work, "tty.log"), os.path.join(work, "root")
    os.makedirs(root, exist_ok=True)
    words = [w.format(program=os.path.abspath(program), tty=tty, root=root, work=work) for w in template]
    try:
        proc = subprocess.Popen(words, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=work,
                                start_new_session=True)
    except OSError as error:
        return "crash", f"the emulator did not start: {error}"
    try:
        stdout, _ = proc.communicate(timeout=seconds)
    except subprocess.TimeoutExpired:
        os.killpg(proc.pid, signal.SIGKILL)
        proc.communicate()
        return "crash", f"stopped at the time limit of {seconds} s"
    if proc.returncode < 0:
        return "crash", f"the emulator ended on signal {-proc.returncode}"
    if where == "tty":
        if not os.path.isfile(tty):
            return "crash", f"the emulator wrote no console output to {tty} (exit {proc.returncode})"
        with open(tty, "rb") as f:
            got = f.read()
    elif where == "file":
        found = [os.path.join(d, "output.txt") for d, _, fs in os.walk(root) if "output.txt" in fs]
        beside = os.path.join(os.path.dirname(program), "output.txt")
        if not found and os.path.isfile(beside):
            found = [beside]
        if not found:
            return "crash", f"the program wrote no output.txt under {root} or beside it (exit {proc.returncode})"
        with open(found[0], "rb") as f:
            got = f.read()
        if found[0] == beside:
            os.remove(beside)
    else:
        got = stdout
    if prefix:
        got = guest_lines(got, prefix)
    with open(expected, "rb") as f:
        want = text(f.read())
    got_text = text(got)
    if name == "ps2autotests":
        if PS2_END not in got_text:
            return "crash", f"the program's output has no {PS2_END!r} line (exit {proc.returncode})"
        # what the program printed up to the end of its last line, as gentest.py reads it
        end = got_text.find("\n", got_text.index(PS2_END))
        got_text = got_text[: end + 1] if end >= 0 else got_text + "\n"
        want = want if want.endswith("\n") else want + "\n"
    if got_text == want:
        return "pass", ""
    if proc.returncode != 0:
        return "crash", f"the emulator exited {proc.returncode}; {first_difference(got_text, want)}"
    return "fail", first_difference(got_text, want)


def report_lines(name, results):
    lines = []
    for rel, result, detail in results:
        lines.append(json.dumps({"type": "case", "suite": name, "name": rel, "tier": "exact",
                                 "expected_from": "console", "result": result, "detail": detail},
                                separators=(",", ":")))
    count = {r: sum(1 for _, x, _ in results if x == r) for r in ("pass", "fail", "crash")}
    lines.append(json.dumps({"type": "summary", "passed": count["pass"], "failed": count["fail"], "skipped": 0,
                             "crashed": count["crash"]}, separators=(",", ":")))
    return lines


def recomp_run(name, results, args, started, seconds):
    build = {"kind": args.build_kind, "commit": args.build_commit}
    if args.build_kind == "pr":
        build["pr"] = args.pr
    if args.build_kind in ("nightly", "release"):
        build["tag"] = args.tag
    machine = {"kind": args.machine_kind, "os": {"Linux": "linux", "FreeBSD": "freebsd", "Darwin": "macos",
                                                  "Windows": "windows"}.get(platform.system(), "other"),
               "cpu": args.machine_cpu or platform.processor() or platform.machine()}
    if args.machine_key:
        machine["key"] = args.machine_key
    return {
        "format": "recomp-run/1",
        "id": f"{name}-{args.build_commit[:12]}-{started.strftime('%Y%m%d%H%M%S')}",
        "project": args.project,
        "kind": "suite",
        "build": build,
        "machine": machine,
        "ran_at": started.strftime("%Y-%m-%dT%H:%M:%SZ"),
        "seconds": round(seconds, 1),
        "outcome": "finished",
        "suite": {"name": name, "version": SUITES[name]["commit"][:12],
                  "cases": [{"suite": name, "name": rel, "result": result} for rel, result, _ in results]},
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("suite", choices=sorted(SUITES))
    parser.add_argument("--emulator", required=True, help="the emulator's command line, one string, split on spaces")
    parser.add_argument("--suite-dir", help="the suite's checkout, at its pin (default: a clone under --work)")
    parser.add_argument("--programs", help="the programs from this folder, laid out as the suite's tests/")
    parser.add_argument("--only", nargs="*", default=[], help="only the programs whose name starts so")
    parser.add_argument("--output-prefix", help="the guest's lines are the emulator's that start with this")
    parser.add_argument("--timeout", type=float, default=60.0)
    parser.add_argument("--work", default="autotests-work", help="each program's folder, and the clones")
    parser.add_argument("--report", help="where the report lines go (standard output without it)")
    parser.add_argument("--recomp", help="where the recomp-run/1 file goes")
    parser.add_argument("--project", default="xspe")
    parser.add_argument("--build-kind", default="main", choices=("main", "pr", "nightly", "release"))
    parser.add_argument("--build-commit")
    parser.add_argument("--pr", type=int)
    parser.add_argument("--tag")
    parser.add_argument("--machine-key")
    parser.add_argument("--machine-kind", default="pc", choices=("pc", "handheld", "console"))
    parser.add_argument("--machine-cpu")
    args = parser.parse_args(argv)
    try:
        if args.timeout <= 0:
            raise Refused(f"--timeout {args.timeout} is no time: it takes seconds above 0")
        if args.recomp and not args.build_commit:
            raise Refused("--recomp needs --build-commit, the emulator's commit the run judges")
        if args.build_kind == "pr" and args.pr is None:
            raise Refused("--build-kind pr needs --pr, the pull request's number")
        if args.build_kind in ("nightly", "release") and not args.tag:
            raise Refused(f"--build-kind {args.build_kind} needs --tag")
        root = suite_dir(args.suite, args.suite_dir, os.path.join(args.work, "suites"))
        progs = programs(args.suite, root, args.programs)
    except (Refused, subprocess.CalledProcessError, OSError) as error:
        print(f"autotests: {error}", file=sys.stderr)
        return 2
    progs = [p for p in progs if not args.only or any(p[0].startswith(o) for o in args.only)]
    if not progs:
        print(f"autotests: no program of {args.suite} starts with {' or '.join(args.only)}", file=sys.stderr)
        return 2
    template = args.emulator.split()
    started, t0 = datetime.datetime.now(datetime.timezone.utc), time.monotonic()
    results = []
    for rel, exe, expected, where in progs:
        work = os.path.join(args.work, "runs", args.suite, rel)
        if os.path.isdir(work):
            shutil.rmtree(work)
        result, detail = run_one(args.suite, exe, expected, where, template, work, args.timeout,
                                 args.output_prefix)
        results.append((rel, result, detail))
        print(f"autotests: {rel}: {result}{': ' + detail if detail else ''}", file=sys.stderr)
    lines = report_lines(args.suite, results)
    if args.report:
        with open(args.report, "w") as f:
            f.write("".join(line + "\n" for line in lines))
    else:
        sys.stdout.write("".join(line + "\n" for line in lines))
    if args.recomp:
        with open(args.recomp, "w") as f:
            json.dump(recomp_run(args.suite, results, args, started, time.monotonic() - t0), f, indent=1)
    return 0 if all(r == "pass" for _, r, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())
