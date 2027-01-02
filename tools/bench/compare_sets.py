#!/usr/bin/env python3
"""Whether two builds draw the same drawing sets and give the same checks (docs/lanes/perf6.md).

  python3 tools/bench/compare_sets.py <sbr_cli before> <sbr_cli after> <house.sbr> [...] [--purposes all,submit,...] [--jobs 2]

Per house and build: the set of each purpose as DXF files (every line and word of every sheet; the date fixed),
check_drawing_set, permit_checks stage by stage, and then once more after a wall was moved 10 mm (with what was kept of the
first set) and after that was undone. Compared byte by byte; what is not the same, or was refused, is told by name, exit code 1. The ids given
at random to new objects are numbered in their order.
"""
import argparse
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


REFUSED = "(refused)"  # the names of what was refused, beside the answers


def answers(cli, file, purposes):
    out, refused = {}, []
    with open(file, "rb") as f:
        known = set(ID.findall(f.read()))
    with tempfile.TemporaryDirectory() as place:
        house = House(cli, file, os.path.join(place, "probe.txt"))

        def keep(name, data):
            new = {}
            for way in (json.dumps(place)[1:-1], place):  # a Windows path in an answer has its backslashes doubled
                data = data.replace(way.encode(), b"PLACE")
            data = ID.sub(lambda m: m[0] if m[0] in known else new.setdefault(m[0], b"new-%d" % (len(new) + 1)), data)
            out[name] = hashlib.sha256(data).hexdigest()

        def answer(name, command, **given):
            try:
                keep(name, json.dumps(house.call(command, **given), sort_keys=True).encode())
            except RuntimeError as why:
                refused.append(name)
                keep(name, str(why).encode())

        def drawn(when, some):
            for purpose in some:
                folder = os.path.join(place, "set")
                os.mkdir(folder)
                answer(f"{when}{purpose}: the answer", "export_drawing_set", folder=folder, purpose=purpose, date="2026-12-24")
                for name in sorted(os.listdir(folder)):
                    with open(os.path.join(folder, name), "rb") as f:
                        keep(f"{when}{purpose}: {name}", f.read())
                    os.remove(os.path.join(folder, name))
                os.rmdir(folder)
            answer(when + "check_drawing_set", "check_drawing_set")

        drawn("", purposes)
        for stage in range(1, 13):
            answer(f"permit_checks {stage}", "permit_checks", stage=stage)
        walls = [o for o in objects(house) if kind_of(o) == "wall"]
        low, high = walls[0]["bounds"]["min"], walls[0]["bounds"]["max"]
        house.call("move", ids=[walls[0]["id"]], vector=[0, 10, 0] if high[0] - low[0] >= high[1] - low[1] else [10, 0, 0])
        drawn("a wall moved, ", purposes[:1])
        house.call("undo")
        drawn("undone, ", purposes[:1])
        house.close()
    out[REFUSED] = tuple(refused)
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("before")
    parser.add_argument("after")
    parser.add_argument("files", nargs="+")
    parser.add_argument("--purposes", default="all,submit,keep,construction")
    parser.add_argument("--jobs", type=int, default=2)
    args = parser.parse_args()
    purposes = args.purposes.split(",")
    wrong = 0
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        jobs = [(file, pool.submit(answers, args.before, file, purposes), pool.submit(answers, args.after, file, purposes)) for file in args.files]
        for file, a, b in jobs:
            a, b = a.result(), b.result()
            no = sorted(set(a.pop(REFUSED)) | set(b.pop(REFUSED)))  # refused by both in the same words is not "the same drawings"
            differ = sorted(name for name in a.keys() | b.keys() if a.get(name) != b.get(name))
            print(f"{os.path.basename(file)}: {len(a)} sheets and answers, {len(differ)} not the same {differ[:12]}, {len(no)} refused {no[:12]}", flush=True)
            wrong += len(differ) + len(no)
    sys.exit(1 if wrong else 0)


if __name__ == "__main__":
    main()
