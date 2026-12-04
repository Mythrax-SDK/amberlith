# Consoles' own test suites

## Index

* [What the runner does](#what-the-runner-does)
* [Known differences](#known-differences)
* [The suites](#the-suites)
* [Running one](#running-one)
* [What it writes](#what-it-writes)

## What the runner does

Some consoles have test suites of their own: programs written for the console, run on it, whose output on the console
was saved beside them as `.expected`. `tools/autotests.py` runs such a suite under an emulator and judges each program
by that output, as the suite's own runner does, so an emulator's run of the suite reads like any of Amberlith's
reports and goes to RecompReady. The suite is fetched at the commit the tool pins (or read from a checkout at it), and
nothing of it is copied into Amberlith: only the results are written.

A program passes when its output is the console's: text, with CRLF read as LF, as the suites' own runners compare. It
fails when the two differ, its line naming the first line where they part. It is a crash when the emulator did not
start, ended on a signal or with an error before the output matched, or was stopped at the time limit: a program that
could not be judged is never a skip. A ps3autotests program runs from a copy of its folder as its `/app_home`, as the
PS3 gives a program its own folder there: the files it opens beside it (`lv2/sys_process` reads its `PARAM.SFO`) and
the `output.txt` it writes are there. Everything the emulator printed for a program is kept in its folder under
`--work`, as `emulator.log`.

## Known differences

A few programs print what no machine is asked to give: words the console's stack or firmware held, bytes its system
never documented, a race its timing decided. The runner lists them (`KNOWN` in the tool) by program, line and the part
of the line they are in, from where they are documented, and still compares every other byte: a program whose every
difference is one of them is a `fail` with `known` (the reason) and `known_from` (where it is documented), and one with
any other difference is a plain `fail` naming the first of those. Neither is ever a pass. The summary's `known` counts
the first kind, which `failed` holds too.

| Program | Where | Why |
|---|---|---|
| ps3autotests `cpu/ppu_float_arithmetic`, `cpu/ppu_float_conversion` | the low word of each line its single-precision blocks print | a 4-byte float printed as a u64, its low word what the console's stack held |
| ps3autotests `lv2/sys_process` | the file descriptors' count on lines 20 and 21; line 27 | the console still counts a descriptor after `fclose`; 64 undocumented bytes for `_sys_process_get_paramsfo` |
| ps3autotests `rsx/methods_sce_driver` | the flip status's top hex digit on lines 78, 94, 111 and 127 | the console's vblank raced the test and cleared the queued bit |

They are xspe's, which registers these programs as failures it expects, each with its reason
(`tests/sys/ps3/auto/tests.cmake`, scarletnx/xspe at 7250ce7b).

## The suites

| Suite | Pinned at | Licence | Programs | Output |
|---|---|---|---|---|
| [ps2autotests](https://github.com/unknownbrackets/ps2autotests) | `97469ff` | ISC | 78 in the repository, 55 for the EE (`.elf`) and 23 for the IOP (`.irx`) | standard output, from its `-- TEST BEGIN` line to its `-- TEST END` line, as `gentest.py` cuts the loader's lines around them |
| [ps3autotests](https://github.com/RPCS3/ps3autotests) | `b5cff06` | GPL-2.0 | 18 in the repository: the 16 its `run-tests.py` runs, and the two RSX programs it does not list (`rsx/methods_pfifo_puller`, `rsx/methods_sce_driver`), as xspe runs them | the console's TTY or the `output.txt` a program writes, as `run-tests.py` says for each |
| [pspautotests](https://github.com/hrydgard/pspautotests) | `e614d1e` | none given | 735, in the repository | standard output |

Only ps2autotests' licence lets its code come into Amberlith (GPL-3.0); the other two are run where they are, until
their authors settle it.

## Running one

    tools/autotests.py ps3autotests --emulator "kit --no-gpu --deterministic --tty {tty} --fs-root {root} {program}" \
        --report ps3autotests.jsonl --recomp ps3autotests.json --build-commit <the emulator's commit>

`--emulator` is the emulator's command line, its words formatted with `{program}` (the program's path), `{tty}` (a file
for the guest's console output), `{root}` (an empty folder for the guest's files) and `{work}` (the program's folder
under `--work`). `--only` takes the programs whose names start with its words (`cpu/`, `lv2/sys_process`);
`--timeout` (default 60 seconds) bounds each; `--programs` takes them from another folder laid out as the suite's
`tests/`, as one built from its sources would be; `--output-prefix` reads the guest's console from an emulator that
prints it among its own lines, the lines that start with it (xspe's PS2 kit: `--output-prefix "tty: "`).

## What it writes

`--report` writes one case a program, its suite the suite's name and its name the program's path in the suite, judged
exactly against the console's output (`"expected_from":"console"`), then the summary with its `known` count
([The report](Report.md)).
`--recomp` writes the run as RecompReady's `recomp-run/1`, its build the emulator's (`--project`, default `xspe`,
`--build-kind`, `--build-commit`, `--pr`, `--tag`) and its machine (`--machine-key`, `--machine-kind`,
`--machine-cpu`).
