#!/usr/bin/env python3
"""Commands one after another, in parts side by side (docs/lanes/fuzz1.md).

  python3 tools/fuzz/run_seq.py <sbr_fuzz> <empty output folder> <jobs> <seconds per step> <steps> <drawings every> \
      <seed.sbr|empty>:<first>:<count> ...

A run that ends the program (a crash, a hang) is written down and the runs after it go on. The steps of every run that found
something stay in <output folder>/<part>/run_<n>.jsonl for shrink.py.
"""
import collections, concurrent.futures, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
program, folder, jobs, seconds, steps, drawings = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), int(sys.argv[3]), *sys.argv[4:7]
corpus = os.path.join(HERE, "corpus.jsonl")


def same(text):  # ids, numbers and names aside
    text = re.sub(r"[0-9a-f]{8}-[0-9a-f-]{20,}", "#", text)
    return re.sub(r"-?\d+(\.\d+)?(e[+-]?\d+)?", "#", text)


def part(index, spec):
    seed, first, count = spec.rsplit(":", 2)
    seed = seed if seed == "empty" else os.path.abspath(seed)
    at, end = int(first), int(first) + int(count)
    place = os.path.join(folder, str(index))
    os.makedirs(place, exist_ok=True)
    finds, ran, accepted = [], 0, 0
    while at < end:
        done = subprocess.run([program, "seq", seed, str(at), str(end - at), seconds, steps, corpus, drawings], cwd=place, capture_output=True)
        text = done.stderr.decode("utf-8", "replace")
        with open(os.path.join(place, "log.txt"), "a", encoding="utf-8") as log:
            log.write(text)
        case = at
        for line in text.splitlines():
            if m := re.match(r"case (\d+)$", line):
                case = int(m[1])
            elif m := re.match(r"ran (\d+) accepted (\d+)$", line):
                ran, accepted = ran + int(m[1]), accepted + int(m[2])
            elif line.startswith("FIND "):
                kind, command, _, what = line[5:].split(" | ", 3)
                finds.append((f"{kind} | {command} | {same(what.split(' <= ')[0])[:150]}", index, case, line))
        if done.returncode == 0:
            break
        try:
            with open(os.path.join(place, f"run_{case}.jsonl"), encoding="utf-8") as f:
                last = f.read().splitlines()[-1]
        except (OSError, IndexError):
            last = "(before the first step)"
        ran += int(steps)
        kind = "HANG" if "HANG" in text else "CRASH"
        why = re.findall(r"what\(\):.*|Assertion.*", text)[:1]
        finds.append((f"{kind} | {last[13:60]} | {why}", index, case, last[:600]))
        at = case + 1
    return ran, accepted, finds


with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
    results = list(pool.map(lambda a: part(*a), enumerate(sys.argv[7:])))
grouped = collections.defaultdict(list)
for spec, (ran, accepted, finds) in zip(sys.argv[7:], results):
    print(f"{ran:7d} commands, {accepted:6d} accepted  {spec}")
    for signature, *where in finds:
        grouped[signature].append(where)
print(f"{sum(r[0] for r in results)} commands, {sum(r[1] for r in results)} accepted, {len(grouped)} kinds of find")
for signature, cases in sorted(grouped.items(), key=lambda g: (g[0].split(" ")[0], -len(g[1]))):
    index, case, line = cases[0]
    print(f"[{len(cases)}] {signature}\n      {index}/run_{case}.jsonl  {line[:420]}")
