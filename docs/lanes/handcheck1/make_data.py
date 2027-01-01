"""spec.py と手計算（hand.json・n.json）から、試験のデータ tests/data/handcheck1.json を作る。使い方: make_data.py 出力先"""
import json, sys
from spec import H, walls
hand = json.load(open("hand.json", encoding="utf-8")); n = json.load(open("n.json", encoding="utf-8")); out = {}
for k, h in H.items():
    r = {a: b for a, b in hand[k].items() if a not in ("壁", "U")}
    ops = []
    for o in h["op"]:
        key = f"{o['st']}-{o['room']}-{o['side']}-{o['at']}"; ops.append({**o, "D": hand[k]["採光係数"][key][0], "H": hand[k]["採光係数"][key][1], "factor": hand[k]["採光係数"][key][2], "line": hand[k]["延焼"][key][0], "within": hand[k]["延焼"][key][1]})
    out[k] = {"spec": {**h, "op": ops}, "walls": walls(h), "n": n[k], "hand": {a: b for a, b in r.items() if a not in ("採光係数", "延焼")}}
text = json.dumps(out, ensure_ascii=False, indent=1)
import re
text = re.sub(r"\[\s+([^\[\]{}]*?)\s+\]", lambda m: "["+re.sub(r"\s*\n\s*", " ", m.group(1))+"]", text)
open(sys.argv[1], "w", encoding="utf-8", newline="\n").write(text+"\n")
