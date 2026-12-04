# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""tools/disc-check.py on images this test lays out itself, sector by sector as ECMA-119 and ECMA-130 say, so that
neither the CI's image makers nor the checker grade their own work: a PS2 image whose SYSTEM.CNF boots the program,
a PS3 image with its PARAM.SFO and EBOOT.BIN and a PS1 CUE and BIN of raw sectors pass; a boot file that differs
from the program, a missing SYSTEM.CNF, a PARAM.SFO of another category, a raw sector whose data changed after its EDC
was made, one with another address, and a CUE with two tracks are each refused with the value found."""

import hashlib
import importlib.util
import io
import os
import struct
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
SPEC = importlib.util.spec_from_file_location("disc_check", os.path.join(HERE, "disc-check.py"))
tool = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(tool)


def both16(n):
    return struct.pack("<H", n) + struct.pack(">H", n)


def both32(n):
    return struct.pack("<I", n) + struct.pack(">I", n)


def record(name, lba, size, directory):
    """one directory record (ECMA-119 9.1)"""
    body = (bytes([0]) + both32(lba) + both32(size) + bytes(7) + bytes([2 if directory else 0, 0, 0]) +
            both16(1) + bytes([len(name)]) + name)
    if len(body) % 2 == 0:
        body += b"\x00"
    return bytes([len(body) + 1]) + body


def layout(files):
    """a 2048-byte image of FILES ({"DIR/NAME.EXT": bytes}), each directory in one sector after the root's"""
    dirs = {"": {}}
    for path in files:
        parts = path.split("/")
        for i in range(1, len(parts)):
            parent, here = "/".join(parts[: i - 1]), "/".join(parts[:i])
            dirs.setdefault(here, {})
            dirs[parent][parts[i - 1]] = ("dir", here)
        dirs["/".join(parts[:-1])][parts[-1]] = ("file", path)
    order = sorted(dirs, key=lambda d: (d.count("/") if d else -1, d))
    lba = {d: 18 + i for i, d in enumerate(order)}
    nxt = 18 + len(order)
    for path, data in files.items():
        lba[path] = nxt
        nxt += max(1, (len(data) + 2047) // 2048)
    image = bytearray(2048 * nxt)
    pvd = bytearray(2048)
    pvd[0:7] = b"\x01CD001\x01"
    pvd[40:72] = b"AMBERLITH".ljust(32)
    pvd[80:88] = both32(nxt)
    pvd[128:132] = both16(2048)
    pvd[156:190] = record(b"\x00", lba[""], 2048, True)
    image[16 * 2048 : 17 * 2048] = pvd
    image[17 * 2048 : 17 * 2048 + 7] = b"\xffCD001\x01"
    for d in order:
        parent = "/".join(d.split("/")[:-1]) if d else ""
        out = record(b"\x00", lba[d], 2048, True) + record(b"\x01", lba[parent], 2048, True)
        for name, (kind, target) in sorted(dirs[d].items()):
            size = 2048 if kind == "dir" else len(files[target])
            out += record(name.encode() + (b"" if kind == "dir" else b";1"), lba[target], size, kind == "dir")
        image[lba[d] * 2048 : lba[d] * 2048 + len(out)] = out
    for path, data in files.items():
        image[lba[path] * 2048 : lba[path] * 2048 + len(data)] = data
    return bytes(image)


def edc_bitwise(data):
    """the EDC one bit at a time, apart from the checker's table"""
    e = 0
    for b in data:
        e ^= b
        for _ in range(8):
            e = (e >> 1) ^ (0xD8018001 if e & 1 else 0)
    return e


def raw(image):
    """IMAGE in raw mode 2 form 1 sectors: sync, address, subheader, data, EDC and an ECC left zero"""
    out = bytearray()
    for lba in range(len(image) // 2048):
        at = lba + 150
        msf = bytes(((n // 10) << 4 | n % 10) for n in (at // 4500, at // 75 % 60, at % 75))
        sub = b"\x00\x00\x08\x00" * 2
        data = image[lba * 2048 : (lba + 1) * 2048]
        out += tool.SYNC + msf + b"\x02" + sub + data + struct.pack("<I", edc_bitwise(sub + data)) + bytes(276)
    return bytes(out)


def sfo(values):
    """an SFO of VALUES, strings as UTF-8 and ints as int32"""
    keys, data, index = b"", b"", b""
    for key, value in values.items():
        raw_value = struct.pack("<I", value) if isinstance(value, int) else value.encode() + b"\x00"
        fmt = 0x0404 if isinstance(value, int) else 0x0204
        index += struct.pack("<HHIII", len(keys), fmt, len(raw_value), len(raw_value), len(data))
        keys += key.encode() + b"\x00"
        data += raw_value
    keys_at = 20 + len(index)
    keys += bytes(-len(keys) % 4)
    return b"\x00PSF" + struct.pack("<IIII", 0x101, keys_at, keys_at + len(keys), len(values)) + index + keys + data


PROGRAM = bytes(range(256)) * 13


class DiscCheck(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.program = self.write("program", PROGRAM)

    def tearDown(self):
        self.tmp.cleanup()

    def write(self, name, data):
        path = os.path.join(self.tmp.name, name)
        with open(path, "wb") as f:
            f.write(data)
        return path

    def run_tool(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            code = tool.main(list(args))
        return code, out.getvalue(), err.getvalue()

    def test_a_ps2_image_boots_the_program(self):
        iso = self.write("ps2.iso", layout({"SYSTEM.CNF": b"BOOT2 = cdrom0:\\AMBERLIT.ELF;1\nVER = 1.00\n",
                                           "AMBERLIT.ELF": PROGRAM}))
        code, out, err = self.run_tool("ps2", iso, self.program)
        self.assertEqual(code, 0, err)
        self.assertIn("SYSTEM.CNF: BOOT2 AMBERLIT.ELF", out)
        self.assertIn(f"AMBERLIT.ELF: {len(PROGRAM)} bytes, sha256 {hashlib.sha256(PROGRAM).hexdigest()}", out)

    def test_a_ps2_image_that_boots_something_else(self):
        other = PROGRAM[:-1] + b"\x00"
        iso = self.write("ps2.iso", layout({"SYSTEM.CNF": b"BOOT2 = cdrom0:\\AMBERLIT.ELF;1\n",
                                           "AMBERLIT.ELF": other}))
        code, out, err = self.run_tool("ps2", iso, self.program)
        self.assertEqual(code, 1)
        self.assertIn(f"AMBERLIT.ELF is {len(other)} bytes, sha256 {hashlib.sha256(other).hexdigest()}; ", err)
        missing = self.write("none.iso", layout({"AMBERLIT.ELF": PROGRAM}))
        code, out, err = self.run_tool("ps2", missing, self.program)
        self.assertEqual(code, 1)
        self.assertIn("no SYSTEM.CNF in /, which holds AMBERLIT.ELF", err)

    def test_a_ps3_image(self):
        files = {"PS3_GAME/PARAM.SFO": sfo({"CATEGORY": "DG", "TITLE": "Amberlith", "TITLE_ID": "AMBR00001",
                                            "BOOTABLE": 1}),
                 "PS3_GAME/USRDIR/EBOOT.BIN": PROGRAM}
        code, out, err = self.run_tool("ps3", self.write("ps3.iso", layout(files)), self.program)
        self.assertEqual(code, 0, err)
        self.assertIn("PARAM.SFO: AMBR00001 'Amberlith', CATEGORY DG", out)
        files["PS3_GAME/PARAM.SFO"] = sfo({"CATEGORY": "HG", "TITLE_ID": "AMBR00001"})
        code, out, err = self.run_tool("ps3", self.write("hg.iso", layout(files)), self.program)
        self.assertEqual(code, 1)
        self.assertIn("PARAM.SFO's CATEGORY is 'HG', not a disc game's 'DG'", err)

    def test_a_ps1_cue_and_bin(self):
        image = raw(layout({"SYSTEM.CNF": b"BOOT = cdrom:\\AMBERLIT.EXE;1\r\nTCB = 4\r\n",
                            "AMBERLIT.EXE": PROGRAM}))
        self.write("amberlith.bin", image)
        cue = self.write("amberlith.cue",
                         b'FILE "amberlith.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n')
        code, out, err = self.run_tool("ps1", cue, self.program)
        self.assertEqual(code, 0, err)
        self.assertIn("SYSTEM.CNF: BOOT AMBERLIT.EXE", out)
        # a byte of the program's last sector changed after its EDC was made
        last = len(image) // 2352 - 1
        broken = bytearray(image)
        broken[last * 2352 + 30] ^= 1
        self.write("amberlith.bin", bytes(broken))
        code, out, err = self.run_tool("ps1", cue, self.program)
        self.assertEqual(code, 1)
        self.assertRegex(err, rf"sector {last}'s EDC is [0-9a-f]{{8}}, its data gives [0-9a-f]{{8}}")
        # sector 16 with sector 17's address
        moved = bytearray(image)
        moved[16 * 2352 + 14] = moved[17 * 2352 + 14]
        self.write("amberlith.bin", bytes(moved))
        code, out, err = self.run_tool("ps1", cue, self.program)
        self.assertEqual(code, 1)
        self.assertIn("sector 16's header is 00021702, not 00021602 (its address and mode 2)", err)

    def test_a_cue_with_two_tracks(self):
        self.write("amberlith.bin", bytes(2352 * 20))
        cue = self.write("two.cue", b'FILE "amberlith.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n'
                                    b"  TRACK 02 AUDIO\n    INDEX 01 00:10:00\n")
        code, out, err = self.run_tool("ps1", cue, self.program)
        self.assertEqual(code, 1)
        self.assertIn("is not one BINARY file with TRACK 01 MODE2/2352", err)

    def test_the_edc_table(self):
        data = bytes((i * 37 + 11) & 0xFF for i in range(2056))
        self.assertEqual(tool.edc(data), edc_bitwise(data))


if __name__ == "__main__":
    unittest.main()
