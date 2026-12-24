#!/usr/bin/env python3
"""Whether two builds make the same model of the same edits (docs/lanes/perf6.md).

  python3 tools/bench/compare_moves.py <sbr_cli before> <sbr_cli after> <house.sbr> [...]

Every wall is moved 10 mm across itself, one at a time, and one opening of each wall 10 mm along it; after each the model is
saved (save_copy) and the edit undone; at the end, everything undone, it is saved once more. The files of the two builds are
compared byte by byte, but for the ids given at random to new objects (written as new-1, new-2, ... in their order).
The two builds and the houses run side by side; what is not the same is told, exit code 1.
"""
import concurrent.futures
import hashlib
import json
import os
import re
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from measure_house import House, kind_of, objects  # noqa: E402

ID = re.compile(rb"[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}")


def content(path, known):
    """The file's bytes with the ids not in `known` numbered in their order."""
    with open(path, "rb") as f:
        data = f.read()
    new = {}
    return ID.sub(lambda m: m[0] if m[0] in known else new.setdefault(m[0], b"new-%d" % (len(new) + 1)), data)


def edits(cli, file):
    out = []
    with open(file, "rb") as f:
        known = set(ID.findall(f.read()))
    with tempfile.TemporaryDirectory() as place:
        house = House(cli, file, os.path.join(place, "probe.txt"))
        saved = os.path.join(place, "saved.sbr")

        def note(name, answer):
            house.call("save_copy", path=saved)
            data = content(saved, known)
            os.remove(saved)
            text = ID.sub(b"id", json.dumps(answer, sort_keys=True).encode())
            out.append((name, hashlib.sha256(data).hexdigest(), text))

        def edit(name, command, **given):
            try:
                answer = house.call(command, **given)
            except RuntimeError as why:
                out.append((name, "refused", ID.sub(b"id", str(why).encode())))
                return
            note(name, answer)
            house.call("undo")

        walls = [o for o in objects(house) if kind_of(o) == "wall"]
        openings = {h["host"]: h["openings"] for h in house.call("list_openings", ids=[o["id"] for o in walls])["hosts"]}
        for wall in walls:
            low, high = wall["bounds"]["min"], wall["bounds"]["max"]
            along_x = high[0] - low[0] >= high[1] - low[1]
            edit("move " + wall["name"], "move", ids=[wall["id"]], vector=[0, 10, 0] if along_x else [10, 0, 0])
            for opening in openings.get(wall["id"], [])[:1]:
                edit("opening of " + wall["name"], "move_opening", host=wall["id"], opening=opening["id"],
                     by=[10, 0, 0] if along_x else [0, 10, 0])
        note("all undone", {})
        house.close()
    return out


def main():
    before, after, files = sys.argv[1], sys.argv[2], sys.argv[3:]
    wrong = 0
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 2) as pool:
        jobs = [(file, pool.submit(edits, before, file), pool.submit(edits, after, file)) for file in files]
        for file, a, b in jobs:
            a, b = a.result(), b.result()
            differ = [x[0] for x, y in zip(a, b) if x != y] + (["the number of edits"] if len(a) != len(b) else [])
            refused = sum(1 for x in a if x[1] == "refused")
            print(f"{os.path.basename(file)}: {len(a)} edits ({refused} refused), {len(differ)} not the same {differ[:8]}", flush=True)
            wrong += len(differ)
    sys.exit(1 if wrong else 0)


if __name__ == "__main__":
    main()
