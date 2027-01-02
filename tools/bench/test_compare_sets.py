#!/usr/bin/env python3
"""compare_sets.py on houses that are not there: what both builds refuse is not "the same" (docs/lanes/codereview5.md).

  python3 tools/bench/test_compare_sets.py
"""
import contextlib
import io
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import compare_sets  # noqa: E402

WALL = {"id": "w", "attributes": {"kind": "wall"}, "bounds": {"min": [0, 0, 0], "max": [1000, 100, 2700]}}


class CompareSets(unittest.TestCase):
    def compared(self, refuses, drawn=lambda cli: "same"):
        class House:
            def __init__(self, cli, file, probe):
                self.cli = cli

            def call(self, command, **given):
                if command in refuses:
                    raise RuntimeError(command + ": refused")
                if command == "list_objects":
                    return {"objects": [WALL]}
                return {"answer": drawn(self.cli)}

            def close(self):
                pass

        kept, argv = compare_sets.House, sys.argv
        out = io.StringIO()
        with tempfile.TemporaryDirectory() as folder:
            file = os.path.join(folder, "house.sbr")
            with open(file, "wb") as f:
                f.write(b"a house")
            compare_sets.House, sys.argv = House, ["compare_sets.py", "before", "after", file, "--purposes", "submit"]
            try:
                with contextlib.redirect_stdout(out), self.assertRaises(SystemExit) as left:
                    compare_sets.main()
            finally:
                compare_sets.House, sys.argv = kept, argv
        return left.exception.code, out.getvalue()

    def test_the_same_answers_pass(self):
        code, said = self.compared(())
        self.assertEqual(code, 0, said)

    def test_another_answer_does_not(self):
        code, said = self.compared((), lambda cli: cli)
        self.assertEqual(code, 1, said)

    def test_refused_by_both_does_not(self):
        code, said = self.compared(("check_drawing_set",))
        self.assertEqual(code, 1, said)
        self.assertIn("check_drawing_set", said)


if __name__ == "__main__":
    unittest.main()
