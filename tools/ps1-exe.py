#!/usr/bin/env python3
# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""The PS1's program as its BIOS loads it (docs/PS1.md): a PS-X EXE made from the ELF ps1.mk links, as psx-spx's
"CDROM File Formats" lays it out: a header of 2048 bytes ("PS-X EXE", then at 0x10 the initial PC, at 0x18 the address
the rest is loaded to and at 0x1C its size, a whole number of 2048-byte sectors, every other field zero, as PSn00bSDK's
elf2x writes it), then the ELF's loaded segments from the lowest address up, the gaps and the last sector's tail zero.
The zeroed data is not in it: the program clears it itself (ps1/start.S).

    python3 tools/ps1-exe.py ELF EXE

Refuses an ELF that is not 32-bit little-endian MIPS, has nothing to load, loads below 0x80010000 (the BIOS's memory),
or does not end below the 2 MiB of RAM, each with its numbers; exits 2 then, and 0 when EXE is written."""

import argparse
import struct
import sys

SECTOR = 2048
# Where the BIOS's own memory ends and a program may start, and where the 2 MiB of RAM end, in KSEG0
LOWEST = 0x80010000
RAM_END = 0x80200000
PT_LOAD = 1
EM_MIPS = 8


class Refused(Exception):
    pass


def segments(elf):
    """the ELF's entry point and its loaded segments with bytes in the file, as (address, bytes)"""
    if elf[:4] != b"\x7fELF":
        raise Refused(f"it starts {elf[:4].hex()}, not an ELF's 7f454c46")
    if elf[4] != 1 or elf[5] != 1:
        raise Refused(f"it is class {elf[4]} and data {elf[5]}: the PS1 takes 32-bit little-endian, 1 and 1")
    machine, _, entry, phoff = struct.unpack_from("<HIII", elf, 18)
    if machine != EM_MIPS:
        raise Refused(f"it is for machine {machine}, not MIPS ({EM_MIPS})")
    phentsize, phnum = struct.unpack_from("<HH", elf, 42)
    loaded = []
    for index in range(phnum):
        kind, offset, address, _, size, _, _, _ = struct.unpack_from("<8I", elf, phoff + index * phentsize)
        if kind == PT_LOAD and size > 0:
            loaded.append((address, elf[offset : offset + size]))
    if not loaded:
        raise Refused(f"none of its {phnum} program headers loads any byte")
    return entry, sorted(loaded)


def exe_of(elf):
    """the PS-X EXE's bytes for an ELF's bytes"""
    entry, loaded = segments(elf)
    start = loaded[0][0]
    end = max(address + len(data) for address, data in loaded)
    if start < LOWEST:
        raise Refused(f"it loads from 0x{start:08x}, inside the BIOS's memory below 0x{LOWEST:08x}")
    if end > RAM_END:
        raise Refused(f"it loads up to 0x{end:08x}, past the end of the 2 MiB of RAM at 0x{RAM_END:08x}")
    if not start <= entry < end:
        raise Refused(f"its entry 0x{entry:08x} is outside what it loads, 0x{start:08x} to 0x{end:08x}")
    size = -(-(end - start) // SECTOR) * SECTOR
    body = bytearray(size)
    for address, data in loaded:
        body[address - start : address - start + len(data)] = data
    header = bytearray(SECTOR)
    header[:8] = b"PS-X EXE"
    struct.pack_into("<I", header, 0x10, entry)
    struct.pack_into("<II", header, 0x18, start, size)
    return bytes(header + body)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("elf", help="the ELF ps1.mk links")
    parser.add_argument("exe", help="where the PS-X EXE goes")
    args = parser.parse_args(argv)
    try:
        with open(args.elf, "rb") as f:
            exe = exe_of(f.read())
    except (OSError, Refused, struct.error) as error:
        print(f"ps1-exe: {args.elf}: {error}", file=sys.stderr)
        return 2
    with open(args.exe, "wb") as f:
        f.write(exe)
    return 0


if __name__ == "__main__":
    sys.exit(main())
