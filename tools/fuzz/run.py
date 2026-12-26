#!/usr/bin/env python3
"""Runs sbr_fuzz in parts at the same time, goes on after a crash, and gathers the finds (docs/lanes/robust1.md).

  run.py <sbr_fuzz> <out folder> <seconds for all> <jobs> <seconds per case> <part> ...
  part: file:<kind>:<seed>:<first>:<count>  or  mcp:<seed.sbr>:<first>:<count>
"""
import collections, concurrent.futures, os, re, subprocess, sys, time

exe, out, budget, jobs, per_case = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), float(sys.argv[3]), int(sys.argv[4]), sys.argv[5]
end = time.time() + budget
env = dict(os.environ)
env.setdefault("ASAN_OPTIONS", "detect_leaks=0:hard_rss_limit_mb=3000:allocator_may_return_null=1:handle_abort=1")
env.setdefault("UBSAN_OPTIONS", "print_stacktrace=0")


def frame(text):
    """The first frames of our own code: what tells one crash from another."""
    own = re.findall(r"#\d+ 0x\w+ in (.+?) (\S*sketchBRep/(?!tools/fuzz)\S+)", text)
    if own:
        return " < ".join(f"{f[:60]} {os.path.basename(p)}" for f, p in own[:2])
    any_ = re.findall(r"#\d+ 0x\w+ in (\S+)", text)
    return "outside: " + " < ".join(a[:70] for a in any_[:4])


def part(index, spec):
    fields = spec.split(":")
    for i in range(len(fields) - 2, -1, -1):  # a Windows path's drive: "C", "\\house.sbr" -> "C:\\house.sbr"
        if len(fields[i]) == 1 and fields[i].isalpha() and fields[i + 1][:1] in ("\\", "/"):
            fields[i:i + 2] = [fields[i] + ":" + fields[i + 1]]
    head, first, count = fields[:-2], int(fields[-2]), int(fields[-1])
    head = [os.path.abspath(f) if os.path.exists(f) else f for f in head]
    folder = os.path.join(out, f"part{index}")
    os.makedirs(folder, exist_ok=True)
    finds, at, done = [], first, 0
    while at < first + count and time.time() < end:
        log = os.path.join(folder, f"log{at}.txt")
        with open(log, "wb") as f:
            try:
                p = subprocess.run([exe, *head, str(at), str(first + count - at), per_case], cwd=folder, env=env, stdout=f, stderr=f,
                                   timeout=max(1, end - time.time()))
                code = p.returncode
            except subprocess.TimeoutExpired:
                code = None
        text = open(log, encoding="utf-8", errors="replace").read()
        cases = [int(c) for c in re.findall(r"^case (\d+)$", text, re.M)]
        last = cases[-1] if cases else at
        done += len(cases)
        finds += [("LOST " + re.sub(r"[0-9a-f]{8}-[0-9a-f-]+|\d+(\.\d+)?", "#", m[1])[:170], int(m[0]), spec) for m in re.findall(r"^LOST (\d+): (.*)$", text, re.M)]
        finds += [("UB " + re.sub(r"0x\w+|-?[\d.]+(e[+-]?\d+)?(?= is outside)", "#", m)[:200], last, spec) for m in set(re.findall(r"^(\S+ runtime error: .*)$", text, re.M)) if "opennurbs" not in m]
        if code is None:
            break
        if code == 0:
            break
        tail = text[text.rfind(f"case {last}\n"):]
        kind = "HANG " if "HANG" in tail else "MEMORY " if "rss limit" in tail else "THROWN " if "terminate called" in tail else "CRASH "
        why = "".join(re.findall(r"what\(\):.*|ERROR: AddressSanitizer: \S+", tail)[:1])[:110]
        finds.append((kind + why + " | " + frame(tail), last, spec))
        at = last + 1
    return done, finds


with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
    results = list(pool.map(lambda a: part(*a), enumerate(sys.argv[6:])))
grouped = collections.defaultdict(list)
for spec, (done, finds) in zip(sys.argv[6:], results):
    print(f"{done:6d} cases  {spec}")
    for signature, case, where in finds:
        grouped[signature].append((case, where.rsplit(':', 2)[0]))
print(f"{len(grouped)} kinds of find")
for signature, cases in sorted(grouped.items(), key=lambda g: -len(g[1])):
    print(f"[{len(cases)}] {signature}\n      e.g. case {cases[0][0]} of {cases[0][1]}")
