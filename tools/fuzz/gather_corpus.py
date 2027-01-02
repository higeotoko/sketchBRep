#!/usr/bin/env python3
"""tools/fuzz/corpus.jsonl out of the calls that worked in the tests and the example houses (docs/lanes/fuzz1.md).

  python3 tools/fuzz/gather_corpus.py <folder of *.jsonl: {command, args with symbols} per line> > tools/fuzz/corpus.jsonl

For each command a few calls that differ in what they give, the short ones first; then extra.jsonl, written by hand for the
commands the tests call without the command API.
"""
import collections, glob, json, os, re, sys

MOST, LONGEST = 7, 1100
sys.stdout.reconfigure(encoding="utf-8", newline="\n")  # (a Windows console's cp932 has not every character)


def shape(v, depth=0):
    if isinstance(v, dict):
        return "{" + ",".join(k + shape(v[k], depth + 1) for k in sorted(v) if not k.startswith("@")) + "}"
    if isinstance(v, list):
        return "[" + (shape(v[0], depth + 1) if v and depth < 3 else "") + "]"
    return re.sub(r":\d+$", "", v) if isinstance(v, str) and v.startswith("@") else ""


by_command = collections.defaultdict(dict)
for path in sorted(glob.glob(sys.argv[1] + "/*.jsonl")):
    for line in open(path, encoding="utf-8", errors="replace"):
        try:
            call = json.loads(line)
        except ValueError:
            continue
        text = json.dumps(call, ensure_ascii=False, sort_keys=True)
        if len(text) > LONGEST or "\ufffd" in text or not isinstance(call["args"], dict):
            continue
        if "/" in str(call["args"].get("path", "")):
            call["args"]["path"] = call["args"]["path"].rsplit("/", 1)[1]
            text = json.dumps(call, ensure_ascii=False, sort_keys=True)
        text = re.sub(r"\"expected_revision\": \d+", "\"expected_revision\": \"@revision\"", text)
        known = by_command[call["command"]]
        key = shape(call["args"])
        if key not in known or len(text) < len(known[key]):
            known[key] = text
for command in sorted(by_command):
    calls = sorted(by_command[command].values(), key=lambda t: (len(t), t))
    step = max(1, len(calls) / MOST)
    for text in dict.fromkeys(calls[int(i * step)] for i in range(min(MOST, len(calls)))):
        print(text)
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "extra.jsonl"), encoding="utf-8") as extra:
    sys.stdout.write(extra.read())
