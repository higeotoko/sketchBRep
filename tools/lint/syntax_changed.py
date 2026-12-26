#!/usr/bin/env python3
"""Reads the changed files with GCC (-fsyntax-only: no objects, no link), on Linux with the CI's packages installed.

    python3 tools/lint/syntax_changed.py                     # changed since the work branch (CLAUDE.md)
    python3 tools/lint/syntax_changed.py origin/lane/base479 # since that branch
    python3 tools/lint/syntax_changed.py --files src/app/Tools.cpp tests/test_api.cpp

A changed header is read through up to --users files that include it (the smallest ones). The compile commands come from a
CMake folder of its own (build-lint, configured the first time, ~10 s; nothing is built there). It sees what portable_cpp.py
cannot (types, names); it does not see Windows. docs/lanes/winlint1.md
"""
import argparse
import json
import os
import shlex
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import portable_cpp  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]


def commands(folder: Path) -> dict:
    """file (from the repository's top) -> (folder, arguments without output and optimisation)."""
    configure = ["cmake", "-S", str(ROOT), "-B", str(folder), "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON", "-DSBR_WITH_OPENNURBS=OFF"]
    done = subprocess.run(configure, capture_output=True, text=True)
    if done.returncode:
        sys.exit("cmake could not configure (the packages of .github/workflows/ci.yml, job linux):\n" + done.stderr[-2000:])
    mocs = folder / "empty-moc"  # "x.moc" is made by the build; reading a file does not need what is in it
    mocs.mkdir(exist_ok=True)
    found = {}
    for entry in json.loads((folder / "compile_commands.json").read_text()):
        path = Path(entry["file"])
        if not path.is_relative_to(ROOT) or path.is_relative_to(folder) or path.suffix != ".cpp":
            continue
        words, kept, skip = shlex.split(entry["command"]), [], False
        for w in words:
            if skip:
                skip = False
            elif w in ("-o", "-MF", "-MT", "-MQ"):
                skip = True
            elif w not in ("-c", "-MD", entry["file"]) and not w.startswith("-O"):
                kept.append(w)
        found.setdefault(path.relative_to(ROOT).as_posix(), (entry["directory"], kept + ["-fsyntax-only", "-I", str(mocs), entry["file"]]))
    return found


def main() -> int:
    parser = argparse.ArgumentParser(description="GCC reads the changed files, without building")
    parser.add_argument("base", nargs="?", default=portable_cpp.WORK_BRANCH)
    parser.add_argument("--files", nargs="+", help="these files, whatever has changed")
    parser.add_argument("--users", type=int, default=6, help="how many files to read a changed header through (default 6)")
    parser.add_argument("--build", default="build-lint", help="the CMake folder (default build-lint)")
    options = parser.parse_args()
    asked = {Path(f).resolve().relative_to(ROOT).as_posix() for f in options.files} if options.files \
        else portable_cpp.changed_files(ROOT, options.base)
    asked = {f for f in asked if f.endswith((".cpp", ".h"))}
    if not asked:
        print("syntax_changed: no C++ file has changed")
        return 0
    known = commands((ROOT / options.build).resolve())
    repo = portable_cpp.Repo(ROOT)
    chosen, unread = {f for f in asked if f in known}, []
    for f in sorted(asked - chosen):
        users = sorted((u for u in repo.included_by.get(f, ()) if u in known), key=lambda u: (u not in chosen, len(repo.sources[u].text)))
        chosen.update(users[:options.users])
        if not users:
            unread.append(f)
    for f in chosen:
        for x in repo.outside[f] + [x for _, x in repo.sources[f].quoted]:
            if x.endswith(".moc"):
                (ROOT / options.build / "empty-moc" / x).touch()

    def read(f):
        folder, words = known[f]
        started = time.time()
        done = subprocess.run(words, cwd=folder, capture_output=True, text=True, errors="replace")
        return f, done.returncode, time.time() - started, done.stderr

    bad, started = 0, time.time()
    with ThreadPoolExecutor(os.cpu_count() or 2) as pool:
        for f, code, seconds, text in pool.map(read, sorted(chosen, key=lambda f: -len(repo.sources[f].text))):
            bad += code != 0
            if code or (text and f in asked):  # (the warnings of files read only for a header are not this change's)
                print(f"--- {f} ({seconds:.0f} s)\n" + "\n".join(text.splitlines()[:60 if code else 12]), flush=True)
    for f in unread:
        print(f"--- {f}: in no target of this configuration (new file missing from a CMakeLists.txt?)")
    print(f"syntax_changed: {len(chosen)} files read in {time.time() - started:.0f} s, {bad} refused" +
          (f", {len(unread)} not read" if unread else ""))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
