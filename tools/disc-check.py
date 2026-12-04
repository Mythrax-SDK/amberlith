#!/usr/bin/env python3
# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks a disc image the CI made of one of Amberlith's programs (docs/Releases.md): that it reads as the console's
drive and boot code read a disc, and that the file it boots is the program, byte for byte.

    tools/disc-check.py ps1 CUE PROGRAM    a CUE sheet naming one BIN of raw 2352-byte sectors: SYSTEM.CNF's BOOT
    tools/disc-check.py ps2 ISO PROGRAM    an image of 2048-byte sectors: SYSTEM.CNF's BOOT2
    tools/disc-check.py ps3 ISO PROGRAM    an image of 2048-byte sectors: PS3_GAME/PARAM.SFO, an SFO whose CATEGORY
                                           is DG, and PS3_GAME/USRDIR/EBOOT.BIN

What it reads: the primary volume descriptor at sector 16 (type 1, "CD001", version 1, sectors of 2048 bytes), then
each directory on the way from the root to the file, by its ISO 9660 name (";1" and case aside); a PS1 image's sectors
each with the sync pattern, the address of its place on the disc (the 2 seconds before sector 0 counted) and mode 2
in its header, form 1 in its subheader, and its EDC. It prints what it found and exits 0; a problem prints the value
found and the one asked for, and exits 1; a missing file or argument exits 2."""

import hashlib
import os
import re
import struct
import sys

SECTOR = 2048
RAW = 2352
SYNC = b"\x00" + b"\xff" * 10 + b"\x00"
# The 2 seconds of the first track's pregap, 75 sectors a second, before sector 0's address
PREGAP = 150
# The EDC's polynomial, x^32 + x^31 + x^16 + x^15 + x^4 + x^3 + x + 1 read from its low end (ECMA-130, annex B)
EDC_POLY = 0xD8018001


class Bad(Exception):
    pass


def _edc_table():
    table = []
    for i in range(256):
        e = i
        for _ in range(8):
            e = (e >> 1) ^ (EDC_POLY if e & 1 else 0)
        table.append(e)
    return table


EDC_TABLE = _edc_table()


def edc(data):
    e = 0
    for b in data:
        e = (e >> 8) ^ EDC_TABLE[(e ^ b) & 0xFF]
    return e


def bcd(n):
    return (n // 10) << 4 | n % 10


class Image:
    """sectors of an image: 2048-byte ones as they are, raw 2352-byte ones checked and their 2048 bytes of data"""

    def __init__(self, path, raw):
        self.path, self.raw = path, raw
        self.size = os.path.getsize(path)
        self.file = open(path, "rb")
        step = RAW if raw else SECTOR
        if self.size % step:
            raise Bad(f"{path} is {self.size} bytes, not a whole number of {step}-byte sectors")
        self.count = self.size // step

    def close(self):
        self.file.close()

    def sector(self, lba):
        if lba >= self.count:
            raise Bad(f"sector {lba} is past the image's {self.count}")
        if not self.raw:
            self.file.seek(lba * SECTOR)
            return self.file.read(SECTOR)
        self.file.seek(lba * RAW)
        s = self.file.read(RAW)
        if s[:12] != SYNC:
            raise Bad(f"sector {lba} starts {s[:12].hex()}, not the sync pattern {SYNC.hex()}")
        at = lba + PREGAP
        want = bytes((bcd(at // 4500), bcd(at // 75 % 60), bcd(at % 75), 2))
        if s[12:16] != want:
            raise Bad(f"sector {lba}'s header is {s[12:16].hex()}, not {want.hex()} (its address and mode 2)")
        if s[16:20] != s[20:24]:
            raise Bad(f"sector {lba}'s subheader copies differ: {s[16:20].hex()} and {s[20:24].hex()}")
        if s[18] & 0x20:
            raise Bad(f"sector {lba}'s submode is {s[18]:02x}: form 2, not the form 1 a file's data takes")
        found, want_edc = struct.unpack_from("<I", s, 2072)[0], edc(s[16:2072])
        if found != want_edc:
            raise Bad(f"sector {lba}'s EDC is {found:08x}, its data gives {want_edc:08x}")
        return s[24:2072]

    def read(self, lba, size):
        out = bytearray()
        for i in range((size + SECTOR - 1) // SECTOR):
            out += self.sector(lba + i)
        return bytes(out[:size])


def volume(image):
    """the root directory's extent and size from the primary volume descriptor"""
    pvd = image.sector(16)
    if pvd[0] != 1 or pvd[1:6] != b"CD001" or pvd[6] != 1:
        raise Bad(f"sector 16 starts {pvd[:7].hex()}, not a primary volume descriptor (01 'CD001' 01)")
    block = struct.unpack_from("<H", pvd, 128)[0]
    if block != SECTOR:
        raise Bad(f"the volume's sectors are {block} bytes, not {SECTOR}")
    root = pvd[156:190]
    return struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0], pvd[40:72].decode().strip()


def entries(image, lba, size):
    """each record of a directory: (name without ";1", upper case; its extent; its size; whether a directory)"""
    data = image.read(lba, size)
    at = 0
    while at < len(data):
        length = data[at]
        if length == 0:
            at = (at // SECTOR + 1) * SECTOR
            continue
        record = data[at : at + length]
        name = record[33 : 33 + record[32]]
        if name not in (b"\x00", b"\x01"):
            text = name.decode("ascii", "replace").upper().split(";")[0]
            yield text, struct.unpack_from("<I", record, 2)[0], struct.unpack_from("<I", record, 10)[0], \
                bool(record[25] & 2)
        at += length


def lookup(image, root, path):
    """the extent and size of PATH ("PS3_GAME/USRDIR/EBOOT.BIN") from the root"""
    lba, size = root
    parts = path.upper().split("/")
    for i, part in enumerate(parts):
        found = [(e_lba, e_size, d) for name, e_lba, e_size, d in entries(image, lba, size) if name == part]
        if not found:
            names = sorted(name for name, *_ in entries(image, lba, size))
            raise Bad(f"no {part} in /{'/'.join(parts[:i])}, which holds {', '.join(names) or 'nothing'}")
        lba, size, is_dir = found[0]
        if is_dir != (i < len(parts) - 1):
            raise Bad(f"/{'/'.join(parts[: i + 1])} is {'a directory' if is_dir else 'a file'}")
    return lba, size


def boot_name(cnf, key, device):
    """the file SYSTEM.CNF's KEY boots on DEVICE ("BOOT = cdrom:\\PSX.EXE;1")"""
    text = cnf.decode("ascii", "replace")
    m = re.search(rf"^\s*{key}\s*=\s*{device}:\\?([^;\s]+)(;1)?\s*$", text, re.MULTILINE | re.IGNORECASE)
    if not m:
        raise Bad(f"SYSTEM.CNF has no {key} = {device}:\\NAME;1 line: {text.strip()!r}")
    return m.group(1).replace("\\", "/")


def sfo(data):
    """an SFO's keys and values (the PS3's PARAM.SFO)"""
    if data[:4] != b"\x00PSF":
        raise Bad(f"PARAM.SFO starts {data[:4].hex()}, not an SFO's 00 'PSF'")
    keys_at, values_at, count = struct.unpack_from("<III", data, 8)
    out = {}
    for i in range(count):
        key_at, fmt, length, _, value_at = struct.unpack_from("<HHIII", data, 20 + 16 * i)
        key = data[keys_at + key_at : data.index(b"\x00", keys_at + key_at)].decode()
        raw = data[values_at + value_at : values_at + value_at + length]
        out[key] = struct.unpack("<I", raw)[0] if fmt == 0x0404 else raw.rstrip(b"\x00").decode("utf-8", "replace")
    return out


def cue_bin(cue):
    """the BIN a CUE sheet names, checked to hold one data track in mode 2, 2352 bytes a sector, from its start"""
    with open(cue, encoding="ascii", errors="replace") as f:
        text = f.read()
    files = re.findall(r'^\s*FILE\s+"([^"]+)"\s+BINARY\s*$', text, re.MULTILINE)
    tracks = re.findall(r"^\s*TRACK\s+(\d+)\s+(\S+)\s*$", text, re.MULTILINE)
    indexes = re.findall(r"^\s*INDEX\s+(\d+)\s+(\d\d:\d\d:\d\d)\s*$", text, re.MULTILINE)
    if len(files) != 1 or tracks != [("01", "MODE2/2352")] or indexes != [("01", "00:00:00")]:
        raise Bad(f"{cue} is not one BINARY file with TRACK 01 MODE2/2352 and INDEX 01 00:00:00: {text.strip()!r}")
    return os.path.join(os.path.dirname(os.path.abspath(cue)), files[0])


def check(kind, path, program):
    with open(program, "rb") as f:
        want = f.read()
    image = Image(cue_bin(path) if kind == "ps1" else path, raw=kind == "ps1")
    try:
        lba, size, name = volume(image)
        root = (lba, size)
        said = [f"{os.path.basename(image.path)}: {image.count} sectors, volume {name!r}"]
        if kind == "ps3":
            values = sfo(image.read(*lookup(image, root, "PS3_GAME/PARAM.SFO")))
            if values.get("CATEGORY") != "DG":
                raise Bad(f"PARAM.SFO's CATEGORY is {values.get('CATEGORY')!r}, not a disc game's 'DG'")
            said.append(f"PARAM.SFO: {values.get('TITLE_ID')} {values.get('TITLE')!r}, CATEGORY DG")
            boot = "PS3_GAME/USRDIR/EBOOT.BIN"
        else:
            key, device = ("BOOT", "cdrom") if kind == "ps1" else ("BOOT2", "cdrom0")
            boot = boot_name(image.read(*lookup(image, root, "SYSTEM.CNF")), key, device)
            said.append(f"SYSTEM.CNF: {key} {boot}")
        got = image.read(*lookup(image, root, boot))
    finally:
        image.close()
    if got != want:
        raise Bad(f"{boot} is {len(got)} bytes, sha256 {hashlib.sha256(got).hexdigest()}; {program} is "
                  f"{len(want)} bytes, sha256 {hashlib.sha256(want).hexdigest()}")
    said.append(f"{boot}: {len(got)} bytes, sha256 {hashlib.sha256(got).hexdigest()}, the same as {program}")
    return said


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if len(argv) != 3 or argv[0] not in ("ps1", "ps2", "ps3"):
        print(__doc__.split("\n\n")[1], file=sys.stderr)
        return 2
    kind, path, program = argv
    for given in (path, program):
        if not os.path.isfile(given):
            print(f"disc-check: no file {given}", file=sys.stderr)
            return 2
    try:
        for line in check(kind, path, program):
            print(f"disc-check: {line}")
    except (Bad, OSError) as error:
        print(f"disc-check: {path}: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
