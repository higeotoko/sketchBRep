#!/usr/bin/env python3
"""How many of the builds that broke in our history portable_cpp.py would have stopped (docs/lanes/winlint1.md).

    python3 tools/lint/check_history.py            # about a minute (4 at a time); needs the whole history

For each commit that repaired a build: the tree before it is laid out in a temporary folder and read; the finding must be
there, of the rule named, in the file named, and fewer of them after the commit.
"""
import io
import subprocess
import sys
import tarfile
import tempfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.dont_write_bytecode = True
import portable_cpp  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
CASES = [  # commit, rule, file, a word of the message ("note": only a note is expected)
    ("9a727381", "json-reach", "tests/CMakeLists.txt", "sbr_gui_tests"),
    ("6ea2af2a", "missing-include", "src/core/src/Modeler.cpp", "TopTools_IndexedMapOfShape"),
    ("72aa32e9", "json-brace", "tests/test_transactions.cpp", "step"),
    ("3f3719f5", "win-macro", "tests/test_gui.cpp", "near"),
    ("1a11d810", "win-macro", "tests/test_gui.cpp", "far"),
    ("dec86993", "win-macro", "src/app/Tools.cpp", "far"),
    ("d3be34e9", "json-temporary", None, "loop"),
    ("7a49eb77", "json-temporary", None, "loop"),
    ("7d34a7b1", "json-temporary", None, "loop"),
    ("ab04cc4e", "missing-include", "src/core/src/CurveJunctions.cpp", "TopoDS_Vertex"),
    ("abc7d950", "missing-include", "src/core/src/Collada.cpp", "TopTools_ListOfShape"),
    ("2079a16b", "win-macro", "src/app/Tools.h", "near"),
    ("96cc225e", "occt8-api", "src/core/include/sbr/KernelError.h", "DynamicType"),
    ("2ec79edd", "missing-include", "src/core/src/RoofParts.cpp", "TopTools_ListOfShape"),
    ("d530ceb3", "win-macro", "src/app/RoofPartsDialog.cpp", "near"),
    ("90c0c7d7", "raw-in-macro", "tests/test_robust1.cpp", "EXPECT_TRUE"),
    ("dd97e188", "raw-in-macro", "tests/test_mcpwalk1.cpp", "note"),
    ("906b3e26", "missing-include", "src/core/src/PlanDetails.cpp", "nlohmann"),
    ("7cac34ad", "result-ternary", "src/core/src/Schedules.cpp", "wallType"),
    ("0c6e13d0", "cpp20-lib", "src/app/PermitWorkflowPanel.cpp", "erase_if"),
    ("f4eeb94c", "macro-in-expression", "tests/test_codereview3.cpp", "EXPECT_EQ"),
]


def look(commit, rule, file, word):
    data = subprocess.run(["git", "-C", str(ROOT), "archive", commit, "src", "tests", "tools", "CMakeLists.txt"],
                          capture_output=True, check=True).stdout
    with tempfile.TemporaryDirectory() as folder:
        with tarfile.open(fileobj=io.BytesIO(data)) as tar:
            tar.extractall(folder, members=[m for m in tar if m.isdir() or m.name.endswith((".cpp", ".h", "CMakeLists.txt"))])
        found, notes = portable_cpp.check(Path(folder), {file} if file else None)
    hits = [x for x in (notes if word == "note" else found) if x[2] == rule and x[0] == (file or x[0]) and (word == "note" or word in x[3])]
    return len(hits)


def main():
    good = 0
    with ProcessPoolExecutor(4) as pool:
        before = [pool.submit(look, c + "~1", r, f, w) for c, r, f, w in CASES]
        after = [pool.submit(look, *case) for case in CASES]
        for case, b, a in zip(CASES, before, after):
            n, m = b.result(), a.result()
            good += n > m
            print(f"{'found ' if n > m else 'MISSED'} {case[0]} {case[1]:16} {case[2] or '(any file)':40} {case[3]}: {n} before, {m} after", flush=True)
    print(f"{good} of {len(CASES)}")
    return good != len(CASES)


if __name__ == "__main__":
    sys.exit(main())
