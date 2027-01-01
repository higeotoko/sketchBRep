#!/usr/bin/env python3
"""Right files broken in one place each, many at once, and a table of what came of them (docs/lanes/importfuzz1.md).

  run_each.py <sbr_fuzz> <empty folder> [--count 1000] [--jobs 4] [--seconds 10] [--mb 1024] [--only dxf,jww] [--sbr house.sbr] [--catalogue repo]

Counted: crashed (ended by a signal, a sanitizer or an exception nobody took), past the seconds, past the MB, lost (the work
that was open changed on a refusal, or what was read cannot be saved and read back), and read without a word though the number
of things differs from the right file's ("SILENT count") or only their size and place does ("SILENT size").
Under the sanitizers everything takes several times as long: crashes are counted there (--seconds 60 --mb 6000), time and memory
with an ordinary build (--seconds 10 --mb 1024).
A find is run again by its number: sbr_fuzz each <kind> <seed> <n> 1 <seconds> <MB> out.jsonl
"""
import argparse, collections, concurrent.futures, json, os, re, subprocess

a = argparse.ArgumentParser()
a.add_argument("exe"), a.add_argument("out")
a.add_argument("--count", type=int, default=1000), a.add_argument("--jobs", type=int, default=4)
a.add_argument("--seconds", type=int, default=10), a.add_argument("--mb", type=int, default=1024)
a.add_argument("--only", default=""), a.add_argument("--sbr", default="")
a.add_argument("--repo", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
o = a.parse_args()
exe, out = os.path.abspath(o.exe), os.path.abspath(o.out)
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
env.setdefault("ASAN_OPTIONS", "detect_leaks=0:allocator_may_return_null=1:handle_abort=1:alloc_dealloc_mismatch=0")
env.setdefault("UBSAN_OPTIONS", "print_stacktrace=0")
# Files are read in the worker, as in the app (sbr_cli beside it); SBR_READ_WORKER= (empty): read in the program itself.
env.setdefault("SBR_READ_WORKER", os.path.join(os.path.dirname(exe), "..", "cli", "sbr_cli"))
seeds = os.path.join(out, "seeds")
subprocess.run([exe, "seeds", seeds], check=True, env=env)
seed = lambda n: os.path.join(seeds, n)
first = lambda folder: os.path.join(o.repo, folder, sorted(f for f in os.listdir(os.path.join(o.repo, folder)) if f.endswith(".json"))[0])
kinds = {"sbr": [("sbr", seed("a.sbr"), o.count)], "dxf": [("dxf", seed("a.dxf"), o.count)], "jww": [("jww", seed("a.jww"), o.count)],
         "stp": [("stp", seed("a.stp"), o.count)], "brp": [("brp", seed("a.brp"), o.count)], "igs": [("igs", seed("a.igs"), o.count)],
         "3dm": [("3dm", seed("a.3dm"), o.count)], "dae": [("dae", seed("a.dae"), o.count)],
         "image": [("image", seed(n), (o.count + 3) // 4) for n in ("a.png", "a.jpg", "a.bmp", "a.gif")],
         "json": [("wall", seed("a.wall"), (o.count + 2) // 3), ("fixture", first("assets/fixtures"), (o.count + 2) // 3), ("sash", first("assets/sash"), (o.count + 2) // 3)],
         "mcp": [("mcp", os.path.join(o.repo, "tools", "fuzz", "requests.jsonl"), o.count)]}
if o.sbr:
    kinds["house"] = [("sbr", os.path.abspath(o.sbr), max(1, o.count // 5))]
if o.only:
    kinds = {k: v for k, v in kinds.items() if k in o.only.split(",")}
parts = []
for name, runs in kinds.items():
    for i, (kind, file, count) in enumerate(runs):
        if not os.path.exists(file):
            print(f"{name}: no {file}")
            continue
        step = max(1, min(50, count))
        for at in range(0, count, step):
            parts.append((name, kind, file, at, min(step, count - at), os.path.join(out, f"{name}{i}_{at}")))


def run(p):
    name, kind, file, at, count, folder = p
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "log.txt"), "wb") as log:
        code = subprocess.run([exe, "each", kind, file, str(at), str(count), str(o.seconds), str(o.mb), "out.jsonl"], cwd=folder, env=env, stdout=log, stderr=log).returncode
    lines = [json.loads(l) for l in open(os.path.join(folder, "out.jsonl"), encoding="utf-8")] if os.path.exists(os.path.join(folder, "out.jsonl")) else []
    if code or len(lines) != count:
        print(f"{name} from {at}: {len(lines)} of {count} done, ended {code}: " + open(os.path.join(folder, "log.txt"), errors="replace").read()[-400:])
    return name, file, lines


def where(r):
    """Two frames of the stack: what tells one crash from another."""
    log = r.get("log", "")
    frames = re.findall(r"#\d+ 0x\w+ in (.+?) (?:/|\()", log)
    frames = [f for f in frames if not re.match(r"__|std::|void std::|raise|abort|gsignal|operator|_start|main|sbr::fuzz", f) and "interceptor" not in f]
    head = re.search(r"AddressSanitizer: (\S+)", log)
    return (head[1] if head else r.get("why", f"signal {r.get('signal')}")[:80]) + " " + " < ".join(f[:70] for f in frames[:2])


with concurrent.futures.ThreadPoolExecutor(o.jobs) as pool:
    done = list(pool.map(run, parts))
table, finds = {}, collections.defaultdict(list)
for name, file, lines in done:
    t = table.setdefault(name, collections.Counter())
    for r in lines:
        t["cases"] += 1
        t[r["end"]] += 1
        t[r.get("as", "")] += 1
        t["worst s"] = max(t["worst s"], r["seconds"])
        t["worst MB"] = max(t["worst MB"], r["mb"])
        what = None
        if r["end"] in ("CRASH", "TIME", "MEMORY"):
            what = r["end"] + " " + (where(r) if r["end"] == "CRASH" else "")
        elif "lost" in r:
            t["LOST"] += 1
            what = "LOST " + re.sub(r"[\d.]+", "#", r["lost"])[:120]
        elif r.get("as", "").startswith("SILENT"):
            what = r["as"]
        if what:
            finds[(name, what)].append((r["n"], os.path.basename(file), r["how"]))
        for u in r.get("ub", []):
            t["UB"] += 1
            finds[(name, "UB " + re.sub(r"-?[\d.]+(e[+-]?\d+)?(?= is outside)|0x\w+", "#", u)[:200])].append((r["n"], os.path.basename(file), r["how"]))
columns = ["cases", "refused", "opened", "said", "same", "CRASH", "TIME", "MEMORY", "LOST", "UB", "SILENT count", "SILENT size", "worst s", "worst MB"]
print("| kind | " + " | ".join(columns) + " |\n|" + "---|" * (len(columns) + 1))
for name, t in table.items():
    print(f"| {name} | " + " | ".join(str(round(t[c], 1)) for c in columns) + " |")
with open(os.path.join(out, "finds.txt"), "w", encoding="utf-8") as f:
    for (name, what), cases in sorted(finds.items(), key=lambda g: (g[0][0], -len(g[1]))):
        f.write(f"[{len(cases)}] {name}: {what}\n")
        for n, file, how in cases[:12]:
            f.write(f"      {n} of {file}: {how}\n")
json.dump({n: dict(t) for n, t in table.items()}, open(os.path.join(out, "table.json"), "w"), indent=1)
print("the finds: " + os.path.join(out, "finds.txt"))
