#!/usr/bin/env python3
"""Which functions the times came from in which the window took nothing in (docs/lanes/guispeed2.md). Linux, with perf.

  SBR_GUI_WAITS_LOG=waits.txt perf record -k CLOCK_MONOTONIC -F 499 --call-graph fp -o perf.data build/tools/perf/sbr_gui_waits house.sbr --only save
  perf script -i perf.data -F tid,pid,time,ip,sym | python3 tools/perf/blame.py waits.txt [--top 25]

For each step: the samples of the screen's thread within those times, by every function on the way (a caller counts what it calls).
What only waits (a lock, another thread) takes no processor and has no samples: told as 「測れた割合」 below 100 %.
"""
import argparse
import bisect
import collections
import re
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("waits")
    parser.add_argument("--top", type=int, default=25)
    parser.add_argument("--names", default=r"sbr::|QPainter::|QPdf|BRep|Document", help="functions told")
    args = parser.parse_args()
    waits = []
    with open(args.waits) as f:
        for line in f:
            begin, end, name = line.split(maxsplit=2)
            waits.append((float(begin), float(end), name.strip()))
    waits.sort()
    begins = [w[0] for w in waits]
    told, samples = collections.defaultdict(collections.Counter), collections.Counter()
    inside, seen = None, set()
    for line in sys.stdin:
        head = re.match(r"\s*(\d+)/(\d+)\s+([\d.]+):", line)
        if head:
            inside, seen = None, set()
            if head[1] == head[2]:  # the program's first thread: the screen's
                at = bisect.bisect_right(begins, float(head[3])) - 1
                if at >= 0 and float(head[3]) <= waits[at][1]:
                    inside = waits[at][2]
                    samples[inside] += 1
            continue
        frame = re.match(r"\s+[0-9a-f]+ (.*)", line)
        if inside and frame:
            name = re.sub(r"\(.*", "", frame[1])
            if name not in seen and re.search(args.names, name):
                seen.add(name)
                told[inside][name] += 1
    for name in dict.fromkeys(w[2] for w in waits):
        long = [w for w in waits if w[2] == name]
        print(f"\n== {name}: {len(long)} times, {sum(w[1] - w[0] for w in long):.2f} s (the longest {max(w[1] - w[0] for w in long):.2f} s), {samples[name]} samples")
        for function, count in told[name].most_common(args.top):
            print(f"  {100.0 * count / samples[name]:5.1f} %  {function[:150]}")


if __name__ == "__main__":
    main()
