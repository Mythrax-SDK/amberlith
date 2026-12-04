# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Every frontend's program names its commit: AMBERLITH_HASH in its own code, which each CI job looks for in the
program it built ("Check the ... names its commit" in .github/workflows/build.yml).

AMBERLITH_BUILD does not do it alone: on a tagged commit `git describe` gives the tag and nothing after it, so a
program that says only its build names no commit in the tag's build, which is the one a release is made from."""

import glob
import os
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def frontends():
    """the console's entry and every frontend's, as paths from the root"""
    found = ["source/main.c", "android/src/main/cpp/frontend.c"]
    found += sorted(os.path.relpath(p, ROOT) for p in glob.glob(os.path.join(ROOT, "*", "frontend.c")))
    return found


class FrontendsNameTheirCommit(unittest.TestCase):
    def test_every_frontend_uses_its_hash(self):
        files = frontends()
        self.assertGreaterEqual(len(files), 11, files)
        missing = [f for f in files if "AMBERLITH_HASH" not in open(os.path.join(ROOT, f), encoding="utf-8").read()]
        self.assertEqual(missing, [], "these frontends say no AMBERLITH_HASH, so a tagged build names no commit")


if __name__ == "__main__":
    unittest.main()
