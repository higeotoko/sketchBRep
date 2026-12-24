#!/usr/bin/env python3
"""How long a house's everyday work takes, step by step (docs/lanes/perf6.md).

  python3 tools/bench/measure_house.py <sbr_cli> <house.sbr> [...] [--runs 3] [--steps open,wall,...]
                                       [--houses 1] [--stages 12] [--json out.json]

The house is opened from its file (never written to), and every step but the reading ones is undone after it is timed.
  open      sbr_cli started and the file read
  wall      one wall moved 10 mm across itself: the wall with the most openings
  walls     every wall moved so, one at a time: the mean of them, and the slowest one (its scopes: of all of them)
  opening   one opening moved 10 mm along its wall
  frame     generate_frame {replace: the frame, on_modified: preserve}, a preview (the same work, nothing kept)
  check     check_drawing_set
  set       export_drawing_set, purpose all
  permit    permit_checks, the stages 1 to 12
  freeze    freeze_permit_set (after check or set when they are asked for too: with what they kept)
  save      save_copy
--houses N: N copies of the walls, roofs, floors and frame beside each other (a big model). --stages N: the N longest
scopes of SBR_PROBE under each step. Seconds are the median of the runs; each run is a process of its own.
"""
import argparse
import collections
import json
import os
import re
import statistics
import subprocess
import sys
import tempfile
import time

STEPS = ["open", "wall", "walls", "slowest", "opening", "frame", "check", "set", "permit", "freeze", "save"]


class House:
    def __init__(self, cli, file, probe):
        self.probe = probe
        self.at = 0
        env = dict(os.environ, SBR_PROBE=probe, SBR_PROBE_MIN_MS="1")
        start = time.perf_counter()
        self.process = subprocess.Popen([cli, "--open", file], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
                                        encoding="utf-8", env=env)
        self.call("get_levels")
        self.opened = time.perf_counter() - start

    def call(self, command, **args):
        start = time.perf_counter()
        self.process.stdin.write(json.dumps({"command": command, "args": args}, ensure_ascii=False) + "\n")
        self.process.stdin.flush()
        answer = json.loads(self.process.stdout.readline())
        self.seconds = time.perf_counter() - start
        if not answer.get("ok"):
            raise RuntimeError(f"{command}: {json.dumps(answer, ensure_ascii=False)[:400]}")
        return answer.get("result", {})

    def scopes(self):
        """The scopes logged since the last call of this: name -> ms, summed."""
        out = collections.Counter()
        if not os.path.exists(self.probe):
            return out
        with open(self.probe, encoding="utf-8") as f:
            f.seek(self.at)
            for line in f:
                found = re.match(r"\s*[\d.]+ (\s*)(.*) ([\d.]+) ms$", line)
                if found:
                    out[found[2]] += float(found[3])
            self.at = f.tell()
        return out

    def close(self):
        self.process.stdin.close()
        self.process.wait()


def objects(house):
    listed = house.call("list_objects")
    return listed.get("objects", listed) if isinstance(listed, dict) else listed


def kind_of(o):
    return (o.get("attributes") or {}).get("kind", "")


def more_houses(house, count):
    """Copies beside it, each a house's width and 10 m away."""
    listed = objects(house)
    walls = [o["bounds"] for o in listed if kind_of(o) == "wall"]
    ids = [o["id"] for o in listed if not o.get("parent") and (kind_of(o) in ("wall", "roof", "stair", "balcony") or is_frame(o))]
    wide = max(b["max"][0] for b in walls) - min(b["min"][0] for b in walls) + 10000.0
    house.call("copy_array", ids=ids, vector=[wide, 0, 0], count=count - 1)


def is_frame(o):
    return o["kind"] == "Group" and "架構" in o["name"] and not o.get("parent")


def once(args, file, steps):
    seconds, scopes = {}, {}
    with tempfile.TemporaryDirectory() as place:
        house = House(args.cli, file, os.path.join(place, "probe.txt"))

        def step(name, command, undo=False, **given):
            if name not in steps:
                return None
            house.scopes()
            result = house.call(command, **given)
            seconds[name], scopes[name] = house.seconds, house.scopes()
            if undo:
                house.call("undo")
            return result

        if "open" in steps:
            seconds["open"], scopes["open"] = house.opened, house.scopes()
        if args.houses > 1:
            more_houses(house, args.houses)
        listed = objects(house)
        walls = [o for o in listed if kind_of(o) == "wall"]
        openings = {o["id"]: [] for o in walls}
        for host in house.call("list_openings", ids=list(openings))["hosts"]:
            openings[host["host"]] = host["openings"]
        walls.sort(key=lambda o: (-len(openings[o["id"]]), o["name"]))
        if walls and openings[walls[0]["id"]]:
            wall = walls[0]
            low, high = wall["bounds"]["min"], wall["bounds"]["max"]
            along_x = high[0] - low[0] >= high[1] - low[1]
            step("wall", "move", True, ids=[wall["id"]], vector=[0, 10, 0] if along_x else [10, 0, 0])
            for sign in (10, -10):
                for number in range(len(openings[wall["id"]])):
                    if "opening" in steps and "opening" not in seconds:
                        try:
                            step("opening", "move_opening", True, host=wall["id"], opening=openings[wall["id"]][number]["id"],
                                 by=[sign, 0, 0] if along_x else [0, sign, 0])
                        except RuntimeError:
                            continue  # another opening is in the way
        if "walls" in steps:
            house.scopes()
            each = []
            for wall in walls:
                low, high = wall["bounds"]["min"], wall["bounds"]["max"]
                vector = [0, 10, 0] if high[0] - low[0] >= high[1] - low[1] else [10, 0, 0]
                try:
                    house.call("move", ids=[wall["id"]], vector=vector)
                except RuntimeError:
                    continue
                each.append(house.seconds)
                house.call("undo")
            seconds["walls"], seconds["slowest"] = sum(each) / len(each), max(each)
            scopes["walls"], scopes["slowest"] = house.scopes(), collections.Counter()
        frame = args.frame or next((o["id"] for o in listed if is_frame(o)), None)
        if frame:
            step("frame", "generate_frame", replace=frame, on_modified="preserve", preview=True)
        step("check", "check_drawing_set")
        os.mkdir(os.path.join(place, "set"))
        step("set", "export_drawing_set", purpose="all", folder=os.path.join(place, "set"), date="2026-12-24")
        step("permit", "permit_checks", stages=list(range(1, 13)))
        if "freeze" in steps:
            try:
                step("freeze", "freeze_permit_set", True, date="2026-12-24", number="1")
            except RuntimeError as why:
                print(why, file=sys.stderr)
        step("save", "save_copy", path=os.path.join(place, "copy.sbr"))
        house.close()
    return seconds, scopes


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("cli")
    parser.add_argument("files", nargs="+")
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--steps", default=",".join(STEPS))
    parser.add_argument("--houses", type=int, default=1)
    parser.add_argument("--stages", type=int, default=0)
    parser.add_argument("--frame")
    parser.add_argument("--json")
    args = parser.parse_args()
    steps = args.steps.split(",")
    out = {}
    for file in args.files:
        runs = [once(args, file, steps) for _ in range(args.runs)]
        print(f"== {os.path.basename(file)}" + (f" x{args.houses}" if args.houses > 1 else ""), flush=True)
        for name in STEPS:
            times = [seconds[name] for seconds, _ in runs if name in seconds]
            if not times:
                continue
            out.setdefault(os.path.basename(file), {})[name] = times
            print(f"{name:8s} {statistics.median(times):8.3f} s   ({' '.join(f'{t:.3f}' for t in times)})", flush=True)
            for scope, ms in runs[-1][1][name].most_common(args.stages):
                print(f"           {ms:9.1f} ms  {scope}")
    if args.json:
        with open(args.json, "w", encoding="utf-8") as f:
            json.dump(out, f, ensure_ascii=False, indent=1)


if __name__ == "__main__":
    main()
