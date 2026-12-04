# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""tools/autotests.py on suites of its own making, in git repositories pinned as the real ones are, under a fake
emulator that prints what each program file asks: a program whose output is the console's passes, CRLF read as LF;
one that differs fails with its first different line; one past its time, one whose emulator does not start, one with
no output file and a PS2 program with no end line are crashes, never skips; ps2autotests' output is read up to its
"-- TEST END" line; the report lines, the summary and the recomp-run/1 file say the same; a checkout at another commit
and --recomp without a commit are refused."""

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

# The fake emulator: its program is JSON saying what to print to standard output, the tty file and output.txt,
# how long to sleep and what to exit with
EMULATOR = r'''
import json, os, sys, time
program, tty, root = sys.argv[1:4]
p = json.load(open(program))
time.sleep(p.get("sleep", 0))
if "tty" in p:
    open(tty, "w", newline="").write(p["tty"])
if "file" in p:
    os.makedirs(os.path.join(root, "app"), exist_ok=True)
    open(os.path.join(root, "app", "output.txt"), "w", newline="").write(p["file"])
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

    def tearDown(self):
        for name, s in self.saved.items():
            tool.SUITES[name].update(s)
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

    def ps3(self, programs):
        files = {}
        for folder, (program, expected) in programs.items():
            base = f"tests/{folder}/{os.path.basename(folder)}"
            files[base + ".ppu.elf"] = json.dumps(program)
            files[base + ".expected"] = expected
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
        self.assertEqual(lines[-1], {"type": "summary", "passed": 2, "failed": 1, "skipped": 0, "crashed": 0})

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
        self.assertIn("the program wrote no output.txt under", cases["cpu/ppu_branch"]["detail"])
        self.assertEqual(cases["lv2/sys_process"]["result"], "crash")
        self.assertIn("the emulator exited 3; line 1 is 'ok', the console printed 'other'",
                      cases["lv2/sys_process"]["detail"])
        self.assertEqual(lines[-1]["skipped"], 0)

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
                {"stdout": "-- TEST BEGIN\r\nadd 1\r\n-- TEST END\r\nthe loader's own line\n"}),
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
