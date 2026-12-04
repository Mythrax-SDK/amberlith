# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""tools/autotests.py on suites of its own making, in git repositories pinned as the real ones are, under a fake
emulator that prints what each program file asks: a program whose output is the console's passes, CRLF read as LF;
one that differs fails with its first different line; one past its time, one whose emulator does not start, one with
no output file and a PS2 program with no end line are crashes, never skips; ps2autotests' output is read up to its
"-- TEST END" line; a ps3autotests program runs from a copy of its folder as /app_home and reads the files beside
it; a known difference makes a fail that says so, and any other difference beside it a plain fail; the report lines,
the summary and the recomp-run/1 file say the same; a checkout at another commit and --recomp without a commit are
refused."""

import importlib.util
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
SPEC = importlib.util.spec_from_file_location("autotests", os.path.join(HERE, "autotests.py"))
tool = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(tool)

# The fake emulator: its program is JSON saying what to print to standard output, the tty file and output.txt (in
# the program's own folder, as a PS3 program writes /app_home/output.txt), which file beside it to print to the tty,
# how long to sleep and what to exit with
EMULATOR = r'''
import json, os, sys, time
program, tty, root = sys.argv[1:4]
p = json.load(open(program))
time.sleep(p.get("sleep", 0))
if "tty" in p:
    open(tty, "w", newline="").write(p["tty"])
if "read" in p:
    open(tty, "w", newline="").write(open(os.path.join(os.path.dirname(program), p["read"])).read())
if "file" in p:
    open(os.path.join(os.path.dirname(program), "output.txt"), "w", newline="").write(p["file"])
sys.stdout.write(p.get("stdout", ""))
sys.exit(p.get("exit", 0))
'''


def read_lines(path):
    with open(path) as f:
        return [json.loads(x) for x in f]


def git(cwd, *args):
    subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True,
                   env={**os.environ, "GIT_AUTHOR_NAME": "t", "GIT_AUTHOR_EMAIL": "t@t", "GIT_COMMITTER_NAME": "t",
                        "GIT_COMMITTER_EMAIL": "t@t"})


class Autotests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = self.tmp.name
        self.emulator = os.path.join(self.root, "emu.py")
        with open(self.emulator, "w") as f:
            f.write(EMULATOR)
        self.saved = {name: dict(s) for name, s in tool.SUITES.items()}
        self.saved_known = tool.KNOWN
        tool.KNOWN = {}

    def tearDown(self):
        for name, s in self.saved.items():
            tool.SUITES[name].update(s)
        tool.KNOWN = self.saved_known
        self.tmp.cleanup()

    def suite(self, name, files):
        """a git repository holding FILES ({path: text}), pinned as SUITE NAME's commit"""
        where = os.path.join(self.root, name)
        for path, text in files.items():
            full = os.path.join(where, path)
            os.makedirs(os.path.dirname(full), exist_ok=True)
            with open(full, "w", newline="") as f:
                f.write(text)
        git(where, "init", "-q")
        git(where, "add", "-A")
        git(where, "commit", "-q", "-m", "suite")
        tool.SUITES[name]["commit"] = subprocess.run(["git", "rev-parse", "HEAD"], cwd=where, check=True,
                                                     capture_output=True, text=True).stdout.strip()
        return where

    def run_tool(self, *args):
        out, err = io.StringIO(), io.StringIO()
        report = os.path.join(self.root, "report.jsonl")
        with redirect_stdout(out), redirect_stderr(err):
            code = tool.main([*args, "--work", os.path.join(self.root, "work"), "--report", report,
                              "--emulator", f"{sys.executable} {self.emulator} {{program}} {{tty}} {{root}}"])
        lines = read_lines(report) if os.path.isfile(report) else []
        return code, lines, err.getvalue()

    def ps3(self, programs, beside=None):
        files = {}
        for folder, (program, expected) in programs.items():
            base = f"tests/{folder}/{os.path.basename(folder)}"
            files[base + ".ppu.elf"] = json.dumps(program)
            files[base + ".expected"] = expected
        for path, text in (beside or {}).items():
            files[f"tests/{path}"] = text
        return self.suite("ps3autotests", files)

    def test_ps3_programs_judged_by_the_consoles_output(self):
        where = self.ps3({
            "cpu/basic": ({"tty": "hello\r\nworld\r\n"}, "hello\nworld\n"),
            "cpu/ppu_branch": ({"file": "b 1\nb 2\n"}, "b 1\nb 2\n"),
            "cpu/ppu_float_load": ({"file": "f 1\nf 3\n"}, "f 1\nf 2\n"),
        })
        code, lines, err = self.run_tool("ps3autotests", "--suite-dir", where, "--only", "cpu/basic",
                                         "cpu/ppu_branch", "cpu/ppu_float_load")
        self.assertEqual(code, 1, err)
        cases = {c["name"]: c for c in lines if c["type"] == "case"}
        self.assertEqual(cases["cpu/basic"]["result"], "pass")
        self.assertEqual(cases["cpu/ppu_branch"]["result"], "pass")
        self.assertEqual(cases["cpu/ppu_float_load"]["result"], "fail")
        self.assertEqual(cases["cpu/ppu_float_load"]["detail"], "line 2 is 'f 3', the console printed 'f 2'")
        self.assertTrue(all(c["expected_from"] == "console" and c["tier"] == "exact" for c in cases.values()))
        self.assertEqual(lines[-1], {"type": "summary", "passed": 2, "failed": 1, "skipped": 0, "crashed": 0,
                                     "known": 0})

    def test_crashes_are_never_skips(self):
        where = self.ps3({
            "cpu/basic": ({"tty": "late\n", "sleep": 5}, "late\n"),
            "cpu/ppu_branch": ({"stdout": "no file\n"}, "b\n"),
            "lv2/sys_process": ({"tty": "ok\n", "exit": 3}, "other\n"),
        })
        code, lines, err = self.run_tool("ps3autotests", "--suite-dir", where, "--timeout", "1",
                                         "--only", "cpu/basic", "cpu/ppu_branch", "lv2/sys_process")
        self.assertEqual(code, 1)
        cases = {c["name"]: c for c in lines if c["type"] == "case"}
        self.assertEqual((cases["cpu/basic"]["result"], cases["cpu/basic"]["detail"]),
                         ("crash", "stopped at the time limit of 1.0 s"))
        self.assertEqual(cases["cpu/ppu_branch"]["result"], "crash")
        self.assertRegex(cases["cpu/ppu_branch"]["detail"], r"^the program wrote no .*/app_home/output.txt \(exit 0\)$")
        with open(os.path.join(self.root, "work", "runs", "ps3autotests", "cpu", "ppu_branch", "emulator.log")) as f:
            self.assertEqual(f.read(), "no file\n")
        self.assertEqual(cases["lv2/sys_process"]["result"], "crash")
        self.assertIn("the emulator exited 3; line 1 is 'ok', the console printed 'other'",
                      cases["lv2/sys_process"]["detail"])
        self.assertEqual(lines[-1]["skipped"], 0)

    def test_the_programs_folder_is_its_app_home(self):
        where = self.ps3({"lv2/sys_process": ({"read": "PARAM.SFO"}, "the program's own file\n")},
                         beside={"lv2/sys_process/PARAM.SFO": "the program's own file\n"})
        code, lines, err = self.run_tool("ps3autotests", "--suite-dir", where, "--only", "lv2/sys_process")
        self.assertEqual((code, lines[0]["result"]), (0, "pass"), err)
        self.assertFalse(os.path.exists(os.path.join(where, "tests", "lv2", "sys_process", "output.txt")))

    def test_known_differences(self):
        want = "".join(f"fadds ([{i:02d}]) -> 3F80000070727800 [00004000 : 00000000]\n" for i in range(4))
        # lines 2 to 4 are the known ones: their low words differ, line 1's is the console's
        only_known = "".join(line if i == 0 else line.replace("70727800", "00000000")
                             for i, line in enumerate(want.splitlines(keepends=True)))
        another = only_known.replace("([03]) -> 3F800000", "([03]) -> 3F800001")
        outside = want.replace("([00]) -> 3F80000070727800", "([00]) -> 3F80000000000000")
        where = self.ps3({
            "cpu/ppu_float_arithmetic": ({"file": only_known}, want),
            "cpu/ppu_float_conversion": ({"file": another}, want),
            "cpu/ppu_float_compare": ({"file": outside}, want),
            "lv2/sys_process": ({"tty": "same\nwhatever bytes\n"}, "same\n01 00 04\n"),
        })
        reason = "the low word is the stack's"
        tool.KNOWN = {"ps3autotests": {name: {"where": ((2, 4, tool.FLOAT_LOW_WORD),), "why": reason}
                                       for name in ("cpu/ppu_float_arithmetic", "cpu/ppu_float_conversion",
                                                    "cpu/ppu_float_compare")}}
        tool.KNOWN["ps3autotests"]["lv2/sys_process"] = {"where": ((2, 2, None),), "why": "a whole line"}
        code, lines, err = self.run_tool("ps3autotests", "--suite-dir", where, "--only", "cpu/ppu_float_arithmetic",
                                         "cpu/ppu_float_conversion", "cpu/ppu_float_compare", "lv2/sys_process")
        cases = {c["name"]: c for c in lines if c["type"] == "case"}
        known = cases["cpu/ppu_float_arithmetic"]
        self.assertEqual((known["result"], known["known"], known["known_from"]), ("fail", reason, tool.KNOWN_FROM))
        self.assertEqual(known["detail"], "3 lines differ, each only as documented: line 2 is "
                                          "'fadds ([01]) -> 3F80000000000000 [00004000 : 00000000]', the console "
                                          "printed 'fadds ([01]) -> 3F80000070727800 [00004000 : 00000000]'")
        other = cases["cpu/ppu_float_conversion"]
        self.assertEqual(other["result"], "fail")
        self.assertNotIn("known", other)
        self.assertTrue(other["detail"].startswith("line 4 is 'fadds ([03]) -> 3F80000100000000"), other["detail"])
        self.assertTrue(other["detail"].endswith("(a difference the documented ones do not explain)"))
        self.assertNotIn("known", cases["cpu/ppu_float_compare"])
        self.assertTrue(cases["cpu/ppu_float_compare"]["detail"].startswith("line 1 is"))
        self.assertEqual((cases["lv2/sys_process"]["result"], cases["lv2/sys_process"]["known"]),
                         ("fail", "a whole line"))
        self.assertEqual(lines[-1], {"type": "summary", "passed": 0, "failed": 4, "skipped": 0, "crashed": 0,
                                     "known": 2})

    def test_an_emulator_that_does_not_start(self):
        where = self.ps3({"cpu/basic": ({"tty": "x\n"}, "x\n")})
        out, err = io.StringIO(), io.StringIO()
        report = os.path.join(self.root, "r.jsonl")
        with redirect_stdout(out), redirect_stderr(err):
            code = tool.main(["ps3autotests", "--suite-dir", where, "--only", "cpu/basic", "--report", report,
                              "--work", os.path.join(self.root, "w"), "--emulator", "/nonexistent/kit {program}"])
        case = read_lines(report)[0]
        self.assertEqual((code, case["result"]), (1, "crash"))
        self.assertIn("the emulator did not start", case["detail"])

    def test_ps2_output_up_to_its_end_line(self):
        where = self.suite("ps2autotests", {
            "tests/cpu/ee/alu.expected": "-- TEST BEGIN\nadd 1\n-- TEST END\n",
            "tests/cpu/ee/alu.elf": json.dumps(
                {"stdout": "loading host:alu.elf\n-- TEST BEGIN\r\nadd 1\r\n-- TEST END\r\nthe loader's own line\n"}),
            "tests/cpu/ee/branch.expected": "-- TEST BEGIN\n-- TEST END\n",
            "tests/cpu/ee/branch.elf": json.dumps({"stdout": "-- TEST BEGIN\n"}),
        })
        code, lines, err = self.run_tool("ps2autotests", "--suite-dir", where)
        cases = {c["name"]: c for c in lines if c["type"] == "case"}
        self.assertEqual(cases["cpu/ee/alu"]["result"], "pass", cases["cpu/ee/alu"]["detail"])

    def test_the_guests_lines_among_the_emulators(self):
        where = self.suite("ps2autotests", {
            "tests/cpu/ee/alu.expected": "-- TEST BEGIN\nadd 1\n-- TEST END\n",
            "tests/cpu/ee/alu.elf": json.dumps(
                {"stdout": "elf: entry 001006C8\ntty: -- TEST BEGIN\ntty: add 1\nrun: a line of its own\n"
                           "tty: -- TEST END\nrun: the program ended\n"}),
            "tests/cpu/ee/branch.expected": "-- TEST BEGIN\n-- TEST END\n",
            "tests/cpu/ee/branch.elf": json.dumps({"stdout": "-- TEST BEGIN\n-- TEST END\n"}),
        })
        code, lines, err = self.run_tool("ps2autotests", "--suite-dir", where, "--output-prefix", "tty: ")
        cases = {c["name"]: c for c in lines if c["type"] == "case"}
        self.assertEqual(cases["cpu/ee/alu"]["result"], "pass", cases["cpu/ee/alu"]["detail"])
        self.assertEqual((cases["cpu/ee/branch"]["result"], cases["cpu/ee/branch"]["detail"]),
                         ("crash", "the program's output has no '-- TEST END' line (exit 0)"))

    def test_the_recomp_run(self):
        where = self.ps3({"cpu/basic": ({"tty": "x\n"}, "x\n")})
        recomp = os.path.join(self.root, "run.json")
        code, lines, err = self.run_tool("ps3autotests", "--suite-dir", where, "--only", "cpu/basic",
                                         "--recomp", recomp, "--build-commit", "0123456789abcdef",
                                         "--machine-key", "lane")
        with open(recomp) as f:
            run = json.load(f)
        self.assertEqual(code, 0, err)
        self.assertEqual((run["format"], run["kind"], run["project"], run["outcome"]),
                         ("recomp-run/1", "suite", "xspe", "finished"))
        self.assertEqual(run["build"], {"kind": "main", "commit": "0123456789abcdef"})
        self.assertEqual(run["machine"]["key"], "lane")
        self.assertEqual(run["suite"]["name"], "ps3autotests")
        self.assertEqual(run["suite"]["cases"], [{"suite": "ps3autotests", "name": "cpu/basic", "result": "pass"}])

    def test_refusals(self):
        where = self.ps3({"cpu/basic": ({"tty": "x\n"}, "x\n")})
        tool.SUITES["ps3autotests"]["commit"] = "f" * 40
        code, lines, err = self.run_tool("ps3autotests", "--suite-dir", where)
        self.assertEqual(code, 2)
        self.assertIn(f"not ps3autotests's pin {'f' * 12}", err)
        code, lines, err = self.run_tool("ps2autotests", "--suite-dir", where, "--recomp", "x.json")
        self.assertEqual(code, 2)
        self.assertIn("--recomp needs --build-commit", err)


if __name__ == "__main__":
    unittest.main()
