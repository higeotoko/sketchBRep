"""試験の入力 tests/data/handcheck3.json を作る：家の寸法（spec.py）と手計算の値（hand.py・hand_layers.py）。アプリの答えは入れない。"""
import json, os
from spec import H, M, BASE, RATE, walls
from hand import run
from hand_layers import rows
def floor1(h):  # 大引は X 方向に 910 ごと（室の土台の間）、床束は大引の下 910 ごと。両端は土台が受ける
    r = [(b[2]-b[0], b[3]-b[1]) for st, _, b in h["rooms"] if st == 1]
    return dict(girders=sum(d-1 for _, d in r), posts=sum((w-1)*(d-1) for w, d in r))
L = rows(); out = {}
for k, h in H.items():
    r = run(h)
    rd = lambda v, n=4: round(v, n)
    hand = dict(layers=L[k], roof=rd(r["屋根 面積（勾配）"]), fittings={a.split(" ", 1)[1]: n for a, n in r["建具"].items()},
                rooms={n: dict(centre=rd(v["壁芯"]), inner=rd(v["内法"]), around=rd(v["内周"])) for n, v in r["室"].items()},
                lintels=sum(r["まぐさ 本"].values()), sills=sum(r["窓台 本"].values()), walls=len(walls(h)), gutter=rd(r["軒樋 m"]),
                stem=rd(r["コンクリート 立上り"]), slab=rd(r.get("コンクリート 耐圧盤", r.get("コンクリート 底盤"))),
                area1=rd(r["1階 床面積"]), area2=rd(r["2階 床面積"]), **floor1(h))
    if h["roofs"][0]["kind"] != "hip": hand["rafters"] = r["垂木 本数（切妻・片流れ）"]; hand["rafter_length"] = [rd(v*1000, 1) for v in r["垂木 1 本の長さ（軒先〜棟・高い側）"]]
    out[k] = dict(spec={a: h[a] for a in ("lv", "floor", "f1", "f2", "rooms", "op", "roofs", "stair")} | dict(split=h.get("split", []), walls=walls(h), rate=RATE[k], base=BASE[h["base"]]), hand=hand)
p = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../tests/data/handcheck3.json")
json.dump(out, open(p, "w", encoding="utf-8", newline="\n"), ensure_ascii=False, separators=(",", ":"))
