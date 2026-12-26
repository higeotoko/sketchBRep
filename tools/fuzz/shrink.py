#!/usr/bin/env python3
"""The shortest steps that still show a find (docs/lanes/fuzz1.md).

  python3 tools/fuzz/shrink.py <sbr_fuzz> <seed.sbr|empty> <run_n.jsonl> "<words of the FIND line, or CRASH / HANG>" [none|remake|finish|drawings] [seconds]

Steps are left out (halves, quarters, ... one by one), then keys and list entries of the arguments. Prints the steps left.
"""
import json, os, re, subprocess, sys, tempfile

program, seed, steps_path, words = os.path.abspath(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4]
end = sys.argv[5] if len(sys.argv) > 5 else "none"
seconds = sys.argv[6] if len(sys.argv) > 6 else "60"
seed = seed if seed == "empty" else os.path.abspath(seed)
steps = [json.loads(line) for line in open(steps_path, encoding="utf-8") if line.strip()]
place = tempfile.mkdtemp()
tried = 0


def shows(some):
    global tried
    tried += 1
    with open(os.path.join(place, "steps.jsonl"), "w", encoding="utf-8") as f:
        f.writelines(json.dumps(s, ensure_ascii=False) + "\n" for s in some)
    done = subprocess.run([program, "replay", seed, "steps.jsonl", seconds, end], cwd=place, capture_output=True)
    text = done.stderr.decode("utf-8", "replace")
    if words == "CRASH":
        return done.returncode != 0 and "HANG" not in text
    if words == "HANG":
        return "HANG" in text
    return any(line.startswith("FIND ") and all(w in line for w in words.split("&&")) for line in text.splitlines())


def fewer(items, good):
    size = max(1, len(items) // 2)
    while items:
        at, cut = 0, False
        while at < len(items):
            rest = items[:at] + items[at + size:]
            if good(rest):
                items, cut = rest, True
            else:
                at += size
        if size == 1 and not cut:
            break
        size = max(1, size // 2) if not cut or size > 1 else 1
    return items


def simpler(value, good):  # keys and entries left out, deepest last
    if isinstance(value, dict):
        for key in list(value):
            rest = {k: v for k, v in value.items() if k != key}
            if good(rest):
                value = rest
        for key in list(value):
            value = {**value, key: simpler(value[key], lambda v, key=key, value=value: good({**value, key: v}))}
    elif isinstance(value, list) and value and len(value) <= 60:
        value = fewer(value, good)
        for i in range(len(value)):
            value = value[:i] + [simpler(value[i], lambda v, i=i, value=value: good(value[:i] + [v] + value[i + 1:]))] + value[i + 1:]
    elif isinstance(value, str) and len(value) > 40 and not value.startswith("@") and good("x"):
        value = "x"
    return value


if not shows(steps):
    sys.exit("the steps do not show it")
steps = fewer(steps, shows)
for i in range(len(steps)):
    steps[i] = {**steps[i], "args": simpler(steps[i]["args"], lambda a, i=i: shows(steps[:i] + [{**steps[i], "args": a}] + steps[i + 1:]))}
shows(steps)
print(f"{len(steps)} steps ({tried} tries)", file=sys.stderr)
print("\n".join(json.dumps(s, ensure_ascii=False) for s in steps))
