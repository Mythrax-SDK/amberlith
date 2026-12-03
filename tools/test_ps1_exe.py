# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""tools/ps1-exe.py: a PS-X EXE from an ELF of two loaded segments with a gap between them, its header's fields where
psx-spx puts them and the rest zero, its size a whole number of sectors; a segment with nothing in the file left out;
an ELF of another machine, one that loads into the BIOS's memory, past the RAM or with its entry outside, refused."""

import importlib.util
import io
import os
import struct
import tempfile
import unittest
from contextlib import redirect_stderr

HERE = os.path.dirname(os.path.abspath(__file__))
SPEC = importlib.util.spec_from_file_location("ps1_exe", os.path.join(HERE, "ps1-exe.py"))
tool = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(tool)

TEXT = bytes(range(256)) * 9
DATA = b"the data segment"


def elf(entry=0x80010000, segments=((0x80010000, TEXT), (0x80010A00, DATA)), machine=8, zeroed=0x80011000):
    """a 32-bit little-endian ELF with those loaded segments, and one more of zeroed data with no byte in the file"""
    headers = [(1, address, data) for address, data in segments] + [(1, zeroed, b"")]
    phoff, count = 52, len(headers)
    offset = phoff + 32 * count
    table, payload = b"", b""
    for kind, address, data in headers:
        table += struct.pack("<8I", kind, offset + len(payload), address, address, len(data), len(data) + 64, 7, 4)
        payload += data
    head = b"\x7fELF" + bytes([1, 1, 1]) + bytes(9)
    head += struct.pack("<HHIIIIIHHHHHH", 2, machine, 1, entry, phoff, 0, 0, 52, 32, count, 0, 0, 0)
    return head + table + payload


class Ps1Exe(unittest.TestCase):
    def test_the_header_and_the_loaded_bytes(self):
        exe = tool.exe_of(elf(entry=0x80010004))
        self.assertEqual(exe[:8], b"PS-X EXE")
        self.assertEqual(exe[8:16], bytes(8))
        pc, gp, address, size = struct.unpack_from("<4I", exe, 0x10)
        self.assertEqual((pc, gp, address), (0x80010004, 0, 0x80010000))
        # the text and the data up to 0x80010A10, in one sector of 2048 bytes and a second one
        self.assertEqual(size, 4096)
        self.assertEqual(len(exe), 2048 + size)
        # every field after the size, the A(43h) reserved words and the marker, zero
        self.assertEqual(exe[0x20:2048], bytes(2048 - 0x20))
        body = exe[2048:]
        self.assertEqual(body[: len(TEXT)], TEXT)
        self.assertEqual(body[len(TEXT) : 0xA00], bytes(0xA00 - len(TEXT)))
        self.assertEqual(body[0xA00 : 0xA00 + len(DATA)], DATA)
        self.assertEqual(body[0xA00 + len(DATA) :], bytes(size - 0xA00 - len(DATA)))

    def refused(self, data):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "in.elf")
            with open(path, "wb") as f:
                f.write(data)
            err = io.StringIO()
            with redirect_stderr(err):
                code = tool.main([path, os.path.join(folder, "out.exe")])
            self.assertFalse(os.path.exists(os.path.join(folder, "out.exe")))
            return code, err.getvalue()

    def test_another_machine_is_refused(self):
        code, err = self.refused(elf(machine=40))
        self.assertEqual(code, 2)
        self.assertIn("it is for machine 40, not MIPS (8)", err)

    def test_the_bioss_memory_is_refused(self):
        code, err = self.refused(elf(entry=0x8000F000, segments=((0x8000F000, TEXT),)))
        self.assertEqual(code, 2)
        self.assertIn("it loads from 0x8000f000, inside the BIOS's memory below 0x80010000", err)

    def test_past_the_ram_is_refused(self):
        code, err = self.refused(elf(segments=((0x80010000, TEXT), (0x801FFFF8, DATA))))
        self.assertEqual(code, 2)
        self.assertIn("it loads up to 0x80200008, past the end of the 2 MiB of RAM at 0x80200000", err)

    def test_an_entry_outside_is_refused(self):
        code, err = self.refused(elf(entry=0x80020000))
        self.assertEqual(code, 2)
        self.assertIn("its entry 0x80020000 is outside what it loads, 0x80010000 to 0x80010a10", err)

    def test_not_an_elf_is_refused(self):
        code, err = self.refused(b"PS-X EXE" + bytes(100))
        self.assertEqual(code, 2)
        self.assertIn("it starts 50532d58, not an ELF's 7f454c46", err)


if __name__ == "__main__":
    unittest.main()
