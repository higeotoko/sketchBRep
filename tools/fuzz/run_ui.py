#!/usr/bin/env python3
"""The screen used at random, in parts side by side, each on a display of its own (docs/lanes/uifuzz1.md). Linux, Xvfb.

  python3 tools/fuzz/run_ui.py run <sbr_ui_fuzz> <output folder> <jobs> <steps> <file.sbr|empty>:<first seed>:<count> ...
  python3 tools/fuzz/run_ui.py shrink <sbr_ui_fuzz> <file.sbr|empty> <steps.jsonl> "<words of the FIND line, or CRASH / HANG>" [undo]

Each run keeps its steps (<output folder>/<name>-<seed>/steps.jsonl) and what it said (log.txt). shrink leaves out steps while
the find still shows, three tries side by side, and prints the steps left.
"""
import collections, concurrent.futures, itertools, json, os, queue, re, subprocess, sys, tempfile, time

FIRST = int(os.environ.get("SBR_FUZZ_DISPLAY", "40"))


def displays(n):
    servers, free = [], queue.Queue()
    for d in range(FIRST, FIRST + n):
        servers.append(subprocess.Popen(["Xvfb", f":{d}", "-screen", "0", "1600x1000x24", "-nolisten", "tcp"], stderr=subprocess.DEVNULL))
        for _ in range(100):
            if os.path.exists(f"/tmp/.X11-unix/X{d}"):
                break
            time.sleep(0.1)
        free.put(d)
    return servers, free


def ran(free, args, limit):
    d = free.get()
    try:
        env = {**os.environ, "DISPLAY": f":{d}", "LP_NUM_THREADS": "1", "QT_QPA_PLATFORM": "xcb"}
        try:
            done = subprocess.run(args, env=env, capture_output=True, timeout=limit)
            return done.returncode, done.stderr.decode("utf-8", "replace")
        except subprocess.TimeoutExpired as e:
            return -1, (e.stderr or b"").decode("utf-8", "replace") + "\nTIMEOUT\n"
    finally:
        free.put(d)


def same(text):
    return re.sub(r"-?\d+(\.\d+)?", "#", re.sub(r"[0-9a-f]{8}-[0-9a-f-]{20,}", "#", text))


def finds_of(code, text):
    out = [l for l in text.splitlines() if l.startswith("FIND ")]
    if "CRASH signal" in text:
        frames = [re.sub(r"^#\d+\s+(0x\w+ in )?", "", l).split(" (")[0] for l in text.split("CRASH signal", 1)[1].splitlines() if l.startswith("#")]
        frames = [f for f in frames if not re.match(r"(__|std::|raise|abort|wait|do_system|stackOf|onCrash|<signal|\?\?)", f)]
        out.append("FIND CRASH | | " + " < ".join(frames[:4]))
    elif code not in (0, 98):
        out.append(f"FIND ENDED | | code {code}: " + " ".join(text.splitlines()[-2:])[:300])
    return out


def run(program, folder, jobs, steps, specs):
    servers, free = displays(jobs)
    cases = []
    for spec in specs:
        seed, first, count = spec.rsplit(":", 2)
        cases += [(seed if seed == "empty" else os.path.abspath(seed), n) for n in range(int(first), int(first) + int(count))]
    grouped, total = collections.defaultdict(list), 0

    def one(case):
        seed, n = case
        place = os.path.join(folder, f"{os.path.splitext(os.path.basename(seed))[0]}-{n}")
        os.makedirs(place, exist_ok=True)
        code, text = ran(free, [program, "run", seed, str(n), str(steps), place], 60 + 12 * int(steps))
        with open(os.path.join(place, "log.txt"), "w", encoding="utf-8") as f:
            f.write(text)
        return place, code, text

    try:
        with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
            for place, code, text in pool.map(one, cases):
                total += sum(1 for _ in open(os.path.join(place, "steps.jsonl"), encoding="utf-8")) if os.path.exists(os.path.join(place, "steps.jsonl")) else 0
                for l in finds_of(code, text):
                    kind, _, what = l[5:].split(" | ", 2) if l.count(" | ") >= 2 else (l[5:], "", "")
                    grouped[(kind, same(what)[:110])].append((os.path.basename(place), l))
    finally:
        for s in servers:
            s.kill()
    print(f"{len(cases)} runs, {total} steps, {len(grouped)} kinds of find")
    for (kind, _), where in sorted(grouped.items(), key=lambda g: (g[0][0], -len(g[1]))):
        print(f"[{len(where)}] {where[0][0]}  {where[0][1][5:430]}")


def shrink(program, seed, path, words, rest):
    seed = seed if seed == "empty" else os.path.abspath(seed)
    steps = [json.loads(l) for l in open(path, encoding="utf-8") if l.strip()]
    servers, free = displays(3)
    counter = itertools.count()
    root = tempfile.mkdtemp()

    def shows(some):
        place = os.path.join(root, str(next(counter)))
        os.makedirs(place)
        with open(place + "/in.jsonl", "w", encoding="utf-8") as f:
            f.writelines(json.dumps(s, ensure_ascii=False) + "\n" for s in some)
        code, text = ran(free, [program, "replay", seed, place + "/in.jsonl", place + "/w", *rest], 200)
        if words in ("CRASH", "HANG"):
            return any(l.startswith("FIND " + words) for l in finds_of(code, text))
        return any(all(w in l for w in words.split("&&")) for l in finds_of(code, text))

    try:
        if not shows(steps):
            sys.exit("the steps do not show it")
        size = max(1, len(steps) // 2)
        with concurrent.futures.ThreadPoolExecutor(3) as pool:
            while True:
                cut, at = False, 0
                while at < len(steps):
                    starts = [a for a in (at, at + size, at + 2 * size) if a < len(steps)]
                    good = [a for a, ok in zip(starts, pool.map(lambda a: shows(steps[:a] + steps[a + size:]), starts)) if ok]
                    if good:
                        steps, cut, at = steps[:good[0]] + steps[good[0] + size:], True, good[0]
                    else:
                        at += 3 * size
                if size == 1 and not cut:
                    break
                size = max(1, size // 2)
    finally:
        for s in servers:
            s.kill()
    print("\n".join(json.dumps(s, ensure_ascii=False) for s in steps))


if sys.argv[1] == "run":
    run(os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3]), int(sys.argv[4]), sys.argv[5], sys.argv[6:])
else:
    shrink(os.path.abspath(sys.argv[2]), *sys.argv[3:6], sys.argv[6:])
