# Consoles' own test suites

## Index

* [What the runner does](#what-the-runner-does)
* [Known differences](#known-differences)
* [The suites](#the-suites)
* [Running one](#running-one)
* [What it writes](#what-it-writes)
* [The port](#the-port)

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

## The port

ps2autotests' licence (ISC) lets its programs come into Amberlith, so the PS2's build carries them: `ps2/autotests/`,
each program a case of the suite `ps2autotests` (the cpu family for its cpu area), named as the suite names it
(`cpu/ee_fpu/compare`), run as the suite's own `main` runs it (a thread of its own at priority 0x40 with a 32 KiB
stack, the caller waiting on a semaphore) with its `printf` caught, and judged exactly against the console's output
for the suite's build of it, its `.expected`, which the ELF carries as the suite has it
(`ps2/autotests/expected/`, the suite's notice in `ps2/autotests/LICENSE.md`). The judge (`source/autotestsref.c`,
held by the reference suite on every frontend) reads CRLF as LF and leaves out the decimal the C library writes after
each float's bits (`3f800000/+1.00`): the bits are the machine's answer, the decimal the console's library's reading
of them, which wrote an infinity as `NaN` and 2^64 as `18446744073709558264.00`, and newlib writes in its own way.

Each program is the suite's in this program's C, every asm as the suite wrote it. Where GCC 15 and the n32 ABI need it,
and only there:

- the o32 names of its temporaries are numbered (`$t6` is `$14`), since n32 has no `$t6`, and a VU register takes
  the `$` GAS 2.4x wants and no leading zero (`$vi1` for the suite's `vi01`, `$vf1`), which the suite's GAS took
  without; an immediate the suite passed where a register goes keeps none;
- a block that sets `.set noreorder` is wrapped in `.set push` and `.set pop`, since the compiler's code after it
  counts on the assembler's reordering;
- an asm that stores through a pointer clobbers memory, and a register it writes is clobbered;
- a `u128`, which GCC 3.2 kept in one 128-bit register and GCC 15 does not, is a 16-byte slot, loaded with `lq` before
  the suite's instruction and stored back with `sq` after it (`ps2/autotests/cpu/ee.h`); a slot keeps its upper 64
  bits from one case to the next, as the console's output shows its registers kept them;
- the console's C library wrote `NaN` for any value whose exponent is all ones (`fcr.c`'s results);
- a value that is where the suite's build laid its code out is derived in this build from the architecture's rule, and
  the judge holds its line to that instead of the console's (`AtDerive`): `cpu/ee/branchdelay`'s `jalr: non-ra`,
  the jalr's return address, is the jalr's own address plus 8 (the console printed `001003f8`). A failing case's
  detail names the derived line;
- a register's upper half that an instruction keeps is set up as the console's output shows it before that
  instruction, and each line checks it survived: `madd` writes `rd`'s low 64 bits alone and keeps bits 64 to 127,
  which `cpu/ee/muldiv`'s first `madd` cases print as `00000001 00000001` (the upper words of `C_ONEONEONEONE`, which
  `divu1`'s `rt` left in the register the suite's build gave `madd`'s `rd`), so its `rd` starts with them;
- an instruction GAS 2.4x refuses is written as its word: `jalr $8, $8` (rd the same as rs) as the suite's
  `branchdelay.elf` holds it; `mfpc` above counter 1, `mtpc` 30 and 31, `mfps` 31 and `mtps` 15 as
  `ee_cop0/performance.elf` holds them; `div1` and `divu1` with two operands as MMI's opcode with `div`'s and `divu`'s
  funct through `$t8` and `$t9`, as the suite writes its `div`.

