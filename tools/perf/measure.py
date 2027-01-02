#!/usr/bin/env python3
"""How long a whole house's windows keep a person waiting, and the memory (docs/lanes/guispeed2.md).

  ninja -C build sbr_gui_speed sbr_gui_waits sbr_cli
  python3 tools/perf/measure.py <build> examples/example_h.sbr examples/example_k.sbr [--runs 3] [--only regex] [--json out.json]
  python3 tools/perf/measure.py --compare before.json after.json

Each group is a program of its own, one after another (side by side they would take each other's processor), each run a new one;
the middle of the runs is told. Linux: a screen of its own is started (Xvfb). `stuck`: the longest the program took nothing in;
`over`: all such times above 0.3 s together; `done`: till it was over; `peak`: the most memory of that program (not its workers).
"""
import argparse
import json
import os
import re
import statistics
import subprocess
import sys
import tempfile
import time

WAITS = ["open", "save", "wallq", "permit", "sample", "set:submit", "set:construction"]
# The everyday ones, measured by guispeed1's program (its names).
SPEED = ["drag a window", "drag a wall", "a wall's length", "storey", "select", "hide a tag", "list of openings", "member check", "diagnostics", "autosave"]


def run(build, file, group, screen):
    with tempfile.TemporaryDirectory() as place:
        out = os.path.join(place, "out.json")
        env = dict(os.environ, QT_QPA_PLATFORM="xcb", SBR_HLR_WORKER=os.path.join(build, "tools/cli/sbr_cli"), HOME=place, TMPDIR=place)
        if screen:
            env["DISPLAY"] = screen
        if group in WAITS:
            command = [os.path.join(build, "tools/perf/sbr_gui_waits"), file, "--only", group, "--json", out]
        else:
            command = [os.path.join(build, "tools/bench/sbr_gui_speed"), file, "--only", "^" + group, "--rounds", "3", "--json", out]
        with open(os.path.join(place, "log"), "w+b") as log:
            process = subprocess.Popen(command, env=env, stdout=log, stderr=log)
            _, status, used = os.wait4(process.pid, 0)
            process.returncode = os.waitstatus_to_exitcode(status)
            log.seek(0)
            said = log.read().decode(errors="replace")
        if process.returncode or not os.path.exists(out):
            raise RuntimeError(f"{' '.join(command)}: {process.returncode}\n{said[-2000:]}")
        for line in said.splitlines():
            if line.startswith("("):
                print("  ", group, line, flush=True)
        with open(out) as f:
            read = json.load(f)
    if group in WAITS:
        kind = group[4:] + " " if group.startswith("set:") else ""  # the two sets have steps of the same names
        return {kind + r["name"]: r for r in read if r["name"] != "open the file" or group == "open"}
    return {r["name"]: {"name": r["name"], "stuck": r["stuck"], "own": r["own"], "done": r["done"], "peak": used.ru_maxrss / 1024}
            for r in read["rows"] if r["name"] != "open the file"}


def measure(args):
    screen = None
    if sys.platform.startswith("linux"):
        number = next(n for n in range(200, 300) if not os.path.exists(f"/tmp/.X11-unix/X{n}"))
        screen = f":{number}"
        server = subprocess.Popen(["Xvfb", screen, "-screen", "0", "1600x1000x24", "-nolisten", "tcp"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        while not os.path.exists(f"/tmp/.X11-unix/X{number}"):
            time.sleep(0.1)
    result = {}
    try:
        for file in args.files:
            house = result.setdefault(os.path.basename(file), {})
            for group in WAITS + SPEED:
                if args.only and not re.search(args.only, group):
                    continue
                runs = [run(args.build, file, group, screen) for _ in range(args.runs)]
                for name in runs[0]:
                    got = [r[name] for r in runs if name in r]
                    house[name] = {key: statistics.median(g[key] for g in got) for key in got[0] if key != "name"}
                    print(f"{os.path.basename(file):16s} {name:46s} " + "  ".join(f"{k} {v:8.0f}" for k, v in house[name].items()), flush=True)
                if args.json:
                    with open(args.json, "w", encoding="utf-8") as f:
                        json.dump(result, f, ensure_ascii=False, indent=1)
    finally:
        if screen:
            server.terminate()


def compare(before, after):
    with open(before) as f, open(after) as g:
        a, b = json.load(f), json.load(g)
    for house in a:
        print(f"\n| {house} | 止まる（ms）前 → 後 | 終わるまで（ms）前 → 後 | メモリの山（MB）前 → 後 |\n|---|---|---|---|")
        for name, x in a[house].items():
            y = b.get(house, {}).get(name)
            if y:
                print(f"| {name} | " + " | ".join(f"{x[k]:.0f} → {y[k]:.0f}" for k in ("stuck", "done", "peak")) + " |")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("build", nargs="?")
    parser.add_argument("files", nargs="*")
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--only")
    parser.add_argument("--json")
    parser.add_argument("--compare", nargs=2)
    args = parser.parse_args()
    if args.compare:
        return compare(*args.compare)
    if not args.build or not args.files:
        parser.error("the build folder and a house")
    args.build = os.path.abspath(args.build)
    measure(args)


if __name__ == "__main__":
    main()
