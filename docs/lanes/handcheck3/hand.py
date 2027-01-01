"""数量の手計算。spec.py の寸法と、公共建築数量積算基準（令和5年改定。以下「基準」）だけで書いた。アプリのコード・答えは見ていない。
出す値は「設計数量」：材は軸組の正味の長さ、面は設計寸法の面積。開口は基準のとおり 0.5 ㎡ 以下を引かない値と、全部引く値の両方を出す。"""
import json, math
from spec import H, M, CH, CORE, BOARD, OUT, BASE
K = M / 1000
def area(p): return abs(sum(a[0]*b[1]-b[0]*a[1] for a, b in zip(p, p[1:]+p[:1])))/2
def per(p): return sum(abs(a[0]-b[0])+abs(a[1]-b[1]) for a, b in zip(p, p[1:]+p[:1]))
def grown(p, d):            # 直角の外形を外へ d（m）ふくらませた面積・周長（出隅 − 入隅 = 4）
    A, P = area(p)*K*K, per(p)*K
    return A+P*d+4*d*d, P+8*d
def under(r, x, y):         # 屋根の下面の高さ（m、外形の線の上が h）
    x0, y0, x1, y1 = [v*K for v in r["r"]]; k = r["p"]/10
    if r["kind"] == "gable": d = (y1-y0)/2-abs(y-(y0+y1)/2) if r["axis"] == "x" else (x1-x0)/2-abs(x-(x0+x1)/2)
    elif r["kind"] == "hip": d = min(x-x0, x1-x, y-y0, y1-y)
    else: d = (x1-x) if r["fall"][0] > 0 else (y-y0)
    return r["h"]/1000+k*d
def roof(r):
    x0, y0, x1, y1 = [v*K for v in r["r"]]; e, v, k = r["e"]/1000, r["v"]/1000, r["p"]/10; s = math.hypot(1, k)
    w, d = x1-x0, y1-y0
    if r["kind"] == "gable": plan = (w+2*v)*(d+2*e); eave = 2*(w+2*v); verge = 2*(d+2*e)*s; ridge = w+2*v     # 棟は x 方向
    elif r["kind"] == "hip": plan = (w+2*e)*(d+2*e); eave = 2*(w+d)+8*e; verge = 0; ridge = 0
    elif r.get("wall"): plan = (w+e)*(d+2*v); eave = d+2*v; verge = 2*(w+e)*s; ridge = 0                      # 西は壁付き
    else: plan = (w+2*v)*(d+2*e); eave = w+2*v; verge = 2*(d+2*e)*s; ridge = 0                                 # 高い側は軒に数えない
    return dict(plan=plan, slope=plan*s, eave=eave, verge=verge, ridge=ridge)
def op_area(o): return o["w"]*o["h"]/1e6
def line(h, o):
    r = next(r[2] for r in h["rooms"] if r[0] == o["st"] and r[1] == o["room"])
    return {"south": r[1], "north": r[3], "west": r[0], "east": r[2]}[o["side"]]
def run(h):
    R = {}; fl1, fl2, pl = [v/1000 for v in h["lv"]]
    # --- 屋根
    R["屋根"] = [roof(r) for r in h["roofs"]]
    R["屋根 面積（勾配）"] = sum(r["slope"] for r in R["屋根"])
    # --- 外壁（外周の線 × 高さ）。軸の外面（仕上代 43 mm ≦ 50 mm なので躯体の面で測る。基準 第5編第2章 2(1)）と、仕上の外面・層の芯
    def wall_area(off):
        A = 0
        for st, pl_, z0 in ((1, h["f1"], fl1), (2, h["f2"], fl2)):
            for a, b in zip(pl_, pl_[1:]+pl_[:1]):
                n = 400; L = (abs(a[0]-b[0])+abs(a[1]-b[1]))*K
                # 高さは屋根の下面（屋根が載る所）か上の階の床まで。辺の長さは隅で off ずつ延びる（平均で数える）
                tops = []
                for i in range(n):
                    t = (i+.5)/n; x, y = (a[0]+(b[0]-a[0])*t)*K, (a[1]+(b[1]-a[1])*t)*K
                    rf = [r for r in h["roofs"] if r["r"][0]*K-1e-6 <= x <= r["r"][2]*K+1e-6 and r["r"][1]*K-1e-6 <= y <= r["r"][3]*K+1e-6]
                    mid = [r for r in rf if r["h"]/1000 <= fl2+.01] if st == 1 else [r for r in rf if r["h"]/1000 > fl2+.01]
                    on2 = st == 1 and _inside(h["f2"], x, y)
                    tops.append(fl2 if st == 1 and (on2 or not mid) else under(mid[0], x, y))
                A += L*(sum(tops)/n-z0)
            A += 8*off*((fl2 if st == 1 else pl)-z0)   # 出隅・入隅の差
        return A
    outer = [o for o in h["op"] if "side" in o]; big = [o for o in outer if op_area(o) > .5]
    R["外壁 開口（全部）"] = sum(map(op_area, outer)); R["外壁 開口（0.5㎡超）"] = sum(map(op_area, big))
    for name, off in (("壁芯", 0), ("軸の外面", CORE/2000), ("サイディングの芯", (CORE/2+OUT-8)/1000), ("仕上の外面", (CORE/2+OUT)/1000)):
        R["外壁 総面積 "+name] = wall_area(off)
    # --- 室：床・天井・壁（内法＝仕上の面。軸の面だと 1 辺 25 mm 大きい）
    R["室"] = {}
    for st, name, (x0, y0, x1, y1) in h["rooms"]:
        w, d = (x1-x0)*K, (y1-y0)*K; t = (CORE+2*BOARD)/1000; c = CORE/1000
        ops = [o for o in h["op"] if o["st"] == st and (o["room"] == name or o.get("to") == name)]
        A, B = sum(map(op_area, ops)), sum(op_area(o) for o in ops if op_area(o) > .5)
        R["室"][name] = {"壁芯": w*d, "内法": (w-t)*(d-t), "軸の面": (w-c)*(d-c), "内周": 2*(w+d-2*t),
                        "壁 総": 2*(w+d-2*t)*CH/1000, "壁 開口全部引く": 2*(w+d-2*t)*CH/1000-A, "壁 基準": 2*(w+d-2*t)*CH/1000-B,
                        "巾木": 2*(w+d-2*t)-sum(o["w"]/1000 for o in ops if o["sill"] == 0 and o["w"] > 500)}
    # --- 建具：同じ（外・内、種類、幅、高さ）ごとの数
    marks = {}
    for o in h["op"]:
        k = f"{'外' if 'side' in o else '内'} {o['kind']} {o['w']}x{o['h']}"; marks[k] = marks.get(k, 0)+1
    R["建具"] = marks
    # --- 基礎
    b = BASE[h["base"]]; sw = b["stem_width"]/1000
    f = h["f1"]; inner = [(a, c) for a, c in inner_lines(h)]; R["内部の立上り（芯々 m）"] = sum((abs(a[0]-c[0])+abs(a[1]-c[1]))*K for a, c in inner)
    Lo = per(f)*K; Li = sum((abs(a[0]-c[0])+abs(a[1]-c[1]))*K-sw for a, c in inner)      # 内部は外周・相手の立上りの面まで（端ごとに幅の半分）
    R["立上り 正味の長さ"] = [Lo, Li]
    sh = b["stem_height"]/1000; R["コンクリート 立上り"] = (Lo+Li)*sw*sh
    out_A, out_P = grown(f, sw/2)
    # 型枠：立上りの両面（外周は外面の周長＋内面の周長。内部は両面、突き当たりの小口は 1 か所 1 ㎡ 以下なので引かない。基準 第4編第2章 1(2)2)）
    in_P = grown(f, -sw/2)[1]
    R["型枠 立上り"] = (out_P+in_P+2*Li)*sh
    if h["base"] == "mat":
        t, ew, ed = b["slab_thickness"]/1000, b["edge_width"]/1000, b["edge_depth"]/1000
        R["コンクリート 耐圧盤"] = out_A*t
        R["コンクリート 外周の根入れ（外面から 300）"] = (out_A-grown(f, sw/2-ew)[0])*ed
        R["コンクリート 外周の根入れ（芯振分け 300 を外面で切る）"] = (out_A-grown(f, -ew/2)[0])*ed
        R["型枠 外周（耐圧盤＋根入れの外面）"] = out_P*(t+ed)
        R["砕石の面積（0.1 m 出幅）"] = grown(f, sw/2+.1)[0]; R["砕石の面積（躯体の外面まで）"] = out_A
    else:
        fw, ft = b["footing_width"]/1000, b["footing_thickness"]/1000
        Lfi = sum((abs(a[0]-c[0])+abs(a[1]-c[1]))*K-fw for a, c in inner)
        R["コンクリート 底盤"] = (Lo+Lfi)*fw*ft
        R["型枠 底盤"] = (grown(f, fw/2)[1]+grown(f, -fw/2)[1]+2*Lfi)*ft
        R["砕石の面積（0.1 m 出幅）"] = (Lo+sum((abs(a[0]-c[0])+abs(a[1]-c[1]))*K-fw-.2 for a, c in inner))*(fw+.2); R["砕石の面積（躯体の外面まで）"] = (Lo+Lfi)*fw
    # --- 鉄筋（設計数量の下限：かぶり・定着・重ねを入れない、形のとおりの長さと本数）
    for part, n in (("立上り 上端・下端（2 本、芯の長さ）", 2*(Lo+Li)),): R["鉄筋 "+part] = n
    R["鉄筋 縦 D10@300（本）"] = sum(math.ceil(round(s/.3, 6)) for s in [(abs(a[0]-c[0])+abs(a[1]-c[1]))*K for a, c in list(zip(f, f[1:]+f[:1]))+inner])
    # --- 骨組（ピッチ・割りは台本の入力と木造の初期値：垂木 @455、根太 @303、大引・床束 @910。向きは問わない和）
    R["垂木 本数（切妻・片流れ）"] = [ (2 if r["kind"] == "gable" else 1)*(round(q["eave" if r["kind"] != "gable" else "ridge"]/.455)+1) if r["kind"] != "hip" else None for r, q in zip(h["roofs"], R["屋根"])]
    R["垂木 1 本の長さ（軒先〜棟・高い側）"] = [None if r["kind"] == "hip" else q["verge"]/(4 if r["kind"] == "gable" else 2) for r, q in zip(h["roofs"], R["屋根"])]
    R["野地板 枚（3×6、5 % 増し。基準 第4編第5章 1 11)）"] = math.ceil(round(R["屋根 面積（勾配）"]*1.05/(.91*1.82), 6))
    R["まぐさ 本"] = {st: sum(o["st"] == st for o in h["op"]) for st in (1, 2)}; R["窓台 本"] = {st: sum(o["st"] == st and o["sill"] > 0 for o in h["op"]) for st in (1, 2)}
    R["まぐさ m（内法＋0.3。基準 2(1)6)）"] = sum(o["w"]/1000+.3 for o in h["op"]); R["窓台 m（同）"] = sum(o["w"]/1000+.3 for o in h["op"] if o["sill"] > 0)
    R["土台 外周 m"] = Lo; R["土台 外周＋内壁 m（芯々）"] = Lo+R["内部の立上り（芯々 m）"]
    R["火打梁 本（小屋、区域の出隅）"] = [4 for r in h["roofs"]]
    R["軒樋 m"] = sum(q["eave"] for q in R["屋根"])
    # --- 軒天（外壁の仕上の面から鼻先まで。水平投影）
    w_ = [grown([(r["r"][0], r["r"][1]), (r["r"][2], r["r"][1]), (r["r"][2], r["r"][3]), (r["r"][0], r["r"][3])], (CORE/2+OUT)/1000)[0] for r in h["roofs"]]
    R["軒天 水平投影（壁付き除く概算）"] = [q["plan"]-a for q, a in zip(R["屋根"], w_)]
    # --- 床・屋根の下地
    for st, k in ((1, "f1"), (2, "f2")):
        A = area(h[k])*K*K
        if st == 2 and h["void"]: v = h["void"]; A -= (v[2]-v[0])*(v[3]-v[1])*K*K
        R[f"{st}階 床面積"] = A
    return R
def _inside(p, x, y):
    xs = [a[0]*K for a in p]; ys = [a[1]*K for a in p]; return min(xs)-1e-6 <= x <= max(xs)+1e-6 and min(ys)-1e-6 <= y <= max(ys)+1e-6
def inner_lines(h):    # 1 階の内部の壁（室と室の境）
    rs = [r[2] for r in h["rooms"] if r[0] == 1]; out = []
    for i, a in enumerate(rs):
        for b in rs[i+1:]:
            for x in {a[0], a[2]} & {b[0], b[2]}:
                lo, hi = max(a[1], b[1]), min(a[3], b[3])
                if hi > lo and (a[2] == b[0] or b[2] == a[0]): out.append(((x, lo), (x, hi)))
            for y in {a[1], a[3]} & {b[1], b[3]}:
                lo, hi = max(a[0], b[0]), min(a[2], b[2])
                if hi > lo and (a[3] == b[1] or b[3] == a[1]): out.append(((lo, y), (hi, y)))
    return out
if __name__ == "__main__":
    out = {k: run(h) for k, h in H.items()}
    json.dump(out, open("hand.json", "w", encoding="utf-8"), ensure_ascii=False, indent=1, default=lambda v: round(v, 4))
    for k, r in out.items():
        print("==", k)
        for a, b in r.items(): print("  ", a, json.dumps(b, ensure_ascii=False, default=float) if not isinstance(b, float) else round(b, 4))
