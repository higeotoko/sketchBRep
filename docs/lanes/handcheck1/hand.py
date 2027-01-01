"""申請図の数字の手計算。法令の本文（e-Gov：法・施行令）と家の寸法（spec.py）だけで書いた。アプリのコード・答えは見ていない。
「記憶」と書いた所は告示の本文が手に入らず、確かめていない。"""
import json, math
from spec import H, M, T, CH, wall_line, walls, span
def area(p): return abs(sum(a[0]*b[1]-b[0]*a[1] for a, b in zip(p, p[1:]+p[:1])))/2
def mm(p): return [(x*M, y*M) for x, y in p]
def up(v, n=2): k = 10**n; return math.ceil(v*k-1e-7)/k
def down(v, n=2): k = 10**n; return math.floor(v*k+1e-7)/k
def half(v, n=2): k = 10**n; return math.floor(v*k+.5+1e-9)/k
def segdist(p, a, b, line=True):
    ax, ay = a; bx, by = b; L = math.hypot(bx-ax, by-ay); return abs((bx-ax)*(p[1]-ay)-(by-ay)*(p[0]-ax))/L
class Roof:
    def __init__(s, r):
        s.__dict__.update(r); s.k = r["p"]/10; s.tv = T*math.sqrt(1+s.k**2); s.x0, s.y0, s.x1, s.y1 = [v*M for v in r["r"]]
        s.wall = r.get("wall"); e, v = r["e"], r["v"]; ex = ey = e
        if s.kind == "gable": ex, ey = (e, v) if r["axis"] == "y" else (v, e)
        if s.kind == "shed": ex, ey = (e, v) if r["fall"][0] else (v, e)
        s.X0, s.X1, s.Y0, s.Y1 = s.x0-ex, s.x1+ex, s.y0-ey, s.y1+ey
        if s.wall == "west": s.X0 = s.x0
    def under(s, x, y):   # 屋根の下面
        if s.kind == "gable":
            d = (s.x1-s.x0)/2-abs(x-(s.x0+s.x1)/2) if s.axis == "y" else (s.y1-s.y0)/2-abs(y-(s.y0+s.y1)/2)
        elif s.kind == "hip": d = min(x-s.x0, s.x1-x, y-s.y0, s.y1-y)
        else: d = (s.x1-x) if s.fall[0] > 0 else (x-s.x0) if s.fall[0] < 0 else (s.y1-y) if s.fall[1] > 0 else (y-s.y0)
        return s.h+s.k*d
    def pts(s):   # 上面の折れ点（平面の集まりなので、斜線の比較はここで足りる）
        p = [(x, y) for x in (s.X0, s.X1) for y in (s.Y0, s.Y1)]
        if s.kind == "gable": p += [((s.x0+s.x1)/2, y) for y in (s.Y0, s.Y1)] if s.axis == "y" else [(x, (s.y0+s.y1)/2) for x in (s.X0, s.X1)]
        if s.kind == "hip":
            a = min(s.x1-s.x0, s.y1-s.y0)/2; p += [(x, y) for x in (s.x0+a, s.x1-a) for y in (s.y0+a, s.y1-a)]
        return [(x, y, s.under(x, y)+s.tv) for x, y in p]
    def slope_area(s): return (s.X1-s.X0)*(s.Y1-s.Y0)/1e6*math.sqrt(1+s.k**2)
def sides(pl):
    out = []
    for a, b in zip(pl, pl[1:]+pl[:1]):
        L = math.hypot(b[0]-a[0], b[1]-a[1]); out.append((a, b, L, ((b[1]-a[1])/L, -(b[0]-a[0])/L)))  # 外向き（左回り）
    return out
def edge(h, i): s = h["site"]; return s[i], s[(i+1) % len(s)]
def in_site_inset(h, p): pass
def open_xy(o, h):
    lo, hi = span(o, h); c = wall_line(o, h)*M
    return ((lo, c), (hi, c)) if o["side"] in ("south", "north") else ((c, lo), (c, hi))
DAY = {"residential": (6, 1.4, 7000), "industrial": (8, 1.0, 5000), "commercial": (10, 1.0, 4000)}
ETA = {"N": (.261, .341), "NE": (.325, .431), "E": (.579, .512), "SE": (.833, .498), "S": (.936, .434), "SW": (.763, .491), "W": (.523, .504), "NW": (.317, .427)}
def azimuth(n, north): return (math.degrees(math.atan2(n[0], n[1]))-north) % 360
def compass(n, north): return ["N", "NE", "E", "SE", "S", "SW", "W", "NW"][int(((azimuth(n, north)+22.5) % 360)//45)]
def run(h):
    R = {}; rf = [Roof(r) for r in h["roofs"]]; f1, f2 = mm(h["f1"]), mm(h["f2"]); fl1, fl2, top = h["lv"]
    # --- 面積（令2条1項1〜4号：壁の中心線、水平投影）
    S, A1, A2 = area(h["site"])/1e6, area(f1)/1e6, area(f2)/1e6
    bld = A1+(0 if h is not H["B"] else 8*M*M/1e6)   # B は 2 階の跳ね出しも建築面積
    R["敷地面積"] = S; R["1階床"] = A1; R["2階床"] = A2; R["延べ"] = A1+A2; R["建築面積"] = bld
    w = max(r["w"] for r in h["roads"]); far = min(h["far"], w*(40 if h["day"] == "residential" else 60))
    R["容積率の限度"] = far; R["容積率"] = (A1+A2)/S*100; R["建蔽率の限度"] = h["bcr"]+(10 if h["corner"] else 0); R["建蔽率"] = bld/S*100
    # --- 地盤面（令2条2項）
    gl = 0.0
    if h["g"]:
        p = h["g"]["pts"]; q = list(zip(p, p[1:]+p[:1])); L = sum(math.hypot(b[0]-a[0], b[1]-a[1]) for a, b in q)
        gl = sum(math.hypot(b[0]-a[0], b[1]-a[1])*(a[2]+b[2])/2 for a, b in q)/L; R["平均地盤（ベンチから）"] = gl; gl += h["g"]["datum_z"]
    R["地盤面Z"] = gl
    P = [p for r in rf for p in r.pts()]
    R["最高の高さ"] = max(p[2] for p in P)-gl; R["軒の高さ（桁天端）"] = top-gl
    R["軒の高さ（片流れの高い側）"] = max([r.under((r.x0+r.x1)/2, (r.y0+r.y1)/2)+r.k*((r.x1-r.x0) if r.fall[0] else (r.y1-r.y0))/2 for r in rf if r.kind == "shed" and r.h == top] or [top])-gl
    # --- 道路斜線（法56条1項1号・2項、令130条の12：後退は建築物（軒先まで）、132条、135条の2）
    res = h["day"] == "residential"; slope = 1.25 if res else 1.5
    pos = lambda e, q: segdist(q, *e)
    dist_app = 20 if far <= 200 else 25
    wide = max(h["roads"], key=lambda r: r["w"])
    for i, rd in enumerate(h["roads"]):
        e = edge(h, rd["edge"]); back = min(pos(e, p) for p in P)
        rz = rd["z"]; rz += max(0, (gl-rz-1000)/2) if gl-rz >= 1000 else 0
        rows = []
        for x, y, z in P:
            ww = rd["w"]
            if rd is not wide:
                dw = pos(edge(h, wide["edge"]), (x, y))
                if dw <= min(2*wide["w"]*1000, 35000) or pos(e, (x, y))+rd["w"]*500 > 10000: ww = wide["w"]
            d = pos(e, (x, y))+ww*1000+back
            if d <= dist_app*1000: rows.append(z-(rz+slope*d))
        R[f"道路{i+1} 後退"] = back; R[f"道路{i+1} 路面の採用Z"] = rz; R[f"道路{i+1} 斜線の余裕"] = -max(rows) if rows else None
    roads = {r["edge"] for r in h["roads"]}
    nb = [i for i in range(len(h["site"])) if i not in roads]
    nrise, ns = (20000, 1.25) if res else (31000, 2.5)
    R["隣地斜線の余裕"] = min(gl+nrise+ns*pos(edge(h, i), p[:2])-p[2] for i in nb for p in P)
    # --- 北側斜線（法56条1項3号：真北方向の水平距離）。道路に当たる時は道路の反対側まで
    if h["zone"] in ("low_1", "mid_high_1"):
        rise = 5000 if h["zone"] == "low_1" else 10000; n = (math.sin(math.radians(h["north"])), math.cos(math.radians(h["north"]))); m = []
        for x, y, z in P:
            best = None
            for i, (a, b, L, _) in enumerate(sides(h["site"])):
                dx, dy = b[0]-a[0], b[1]-a[1]; den = n[0]*dy-n[1]*dx
                if abs(den) < 1e-9: continue
                t = ((a[0]-x)*dy-(a[1]-y)*dx)/den; u = ((a[0]-x)*n[1]-(a[1]-y)*n[0])/den
                if t >= 0 and -1e-9 <= u <= 1+1e-9 and (best is None or t < best): best = t
            m.append(gl+rise+1.25*best-z)
        R["北側斜線の余裕"] = min(m)
    if h["zone"] == "low_1": R["絶対高さの余裕"] = 10000-R["最高の高さ"]
    # --- 採光・換気・排煙（法28条、令19・20条、令116条の2）
    k, c, far1 = DAY[h["day"]]; R["採光係数"] = {}; R["居室"] = {}
    for n, o in enumerate(h["op"]):
        a, b = open_xy(o, h); mid = ((a[0]+b[0])/2, (a[1]+b[1])/2); fz = (fl1 if o["st"] == 1 else fl2); zc = fz+o["sill"]+o["h"]/2
        out = {"south": (0, -1), "north": (0, 1), "west": (-1, 0), "east": (1, 0)}[o["side"]]
        ei = next(i for i, s in enumerate(sides(h["site"])) if s[3][0]*out[0]+s[3][1]*out[1] > .9)
        ed = edge(h, ei); road = next((r for r in h["roads"] if r["edge"] == ei), None); best = None
        al = (b[0]-a[0], b[1]-a[1]); LL = math.hypot(*al)
        for j in range(0, 41):
            q0 = (a[0]+al[0]*j/40, a[1]+al[1]*j/40)
            # 直上の部分：この幅の外側（壁の線から外）にある各部分。屋根の上面と、跳ね出しの床・壁
            for r in rf:
                for t in range(0, 1500, 5):
                    x, y = q0[0]+out[0]*t, q0[1]+out[1]*t
                    if r.X0-1e-6 <= x <= r.X1+1e-6 and r.Y0-1e-6 <= y <= r.Y1+1e-6 and r.under(x, y) > zc:
                        D = pos(ed, (x, y))+(road["w"]*1000 if road else 0); hh = r.under(x, y)+r.tv-zc
                        if best is None or D/hh < best[0]: best = (D/hh, D, hh)
            if o["st"] == 1:   # 上の階の壁（B の跳ね出し、A の下屋の無い所は同じ面）
                xs = [p[0] for p in f2]; ys = [p[1] for p in f2]
                t = {"south": q0[1]-min(ys), "north": max(ys)-q0[1], "west": q0[0]-min(xs), "east": max(xs)-q0[0]}[o["side"]]
                inside = min(xs)-1 <= q0[0] <= max(xs)+1 and min(ys)-1 <= q0[1] <= max(ys)+1
                if t >= 0 and inside:
                    x, y = q0[0]+out[0]*t, q0[1]+out[1]*t; hh = max(r.under(x, y) for r in rf if r.x0-1 <= x <= r.x1+1 and r.y0-1 <= y <= r.y1+1)-zc
                    D = pos(ed, (x, y))+(road["w"]*1000 if road else 0)
                    if D/hh < best[0]: best = (D/hh, D, hh)
        f = best[0]*k-c
        if (road or best[1] >= far1) and f < 1: f = 1.0
        f = max(0, min(3, f)); o["f"] = f; R["採光係数"][f"{o['st']}-{o['room']}-{o['side']}-{o['at']}"] = (round(best[1]), round(best[2]), round(f, 3))
    for st, nm, r, lw in h["rooms"]:
        if not lw: continue
        ar = (r[2]-r[0])*(r[3]-r[1])*M*M/1e6; os = [o for o in h["op"] if o["st"] == st and o["room"] == nm]
        day = sum(o["w"]*o["h"]/1e6*o["f"] for o in os); ven = sum(o["w"]*o["h"]/1e6/2 for o in os)
        smk = sum(o["w"]/2*max(0, min(CH, o["sill"]+o["h"])-max(CH-800, o["sill"]))/1e6 for o in os)   # 記憶：天井から 80 cm
        R["居室"][f"{st}-{nm}"] = dict(床=ar, 採光必要=ar/7, 採光有効=day, 換気必要=ar/20, 換気有効=ven, 排煙必要=ar/50, 排煙有効=smk, Vr=.5*ar*CH/1000)
    # --- 階段（令23条）
    s = h["stair"]; p = s["path"]; rise = fl2-fl1; R["階段 蹴上"] = rise/s["n"]
    if len(p) == 2: R["階段 踏面"] = math.hypot(p[1][0]-p[0][0], p[1][1]-p[0][1])/(s["n"]-1)
    else: R["階段 踏面"] = ((p[1][1]-s["w"]/2-p[0][1])+(p[2][1]-s["w"]/2-p[3][1]))/(s["n"]-1-6); R["階段 回りの踏面"] = (2*300*math.sin(math.radians(15)), 300*math.pi/6)
    # --- 延焼のおそれのある部分（法2条6号：1 階 3 m・2 階 5 m、隣地境界線・道路中心線から。角度の告示は使わない）
    R["延焼"] = {}
    for o in h["op"]:
        a, b = open_xy(o, h); lim = 3000 if o["st"] == 1 else 5000; d = []
        for i in range(len(h["site"])):
            e = edge(h, i); rd = next((r["w"]*500 for r in h["roads"] if r["edge"] == i), 0); d.append(min(pos(e, a), pos(e, b))+rd)
        R["延焼"][f"{o['st']}-{o['room']}-{o['side']}-{o['at']}"] = (round(min(d)), min(d) <= lim)
    # --- 見付面積（令46条4項の告示、記憶：その階の床から 1.35 m 以下を除く。上の階を含む）
    def mituke(axis, z0):   # axis 0：X 方向の風＝YZ 面
        st = 2; lo = min(min(r.X0, r.Y0) for r in rf); hi = max(max(r.X1, r.Y1) for r in rf); tot = 0; u = lo+st/2
        while u < hi:
            iv = []
            for r in rf:
                a0, a1, b0, b1 = (r.Y0, r.Y1, r.X0, r.X1) if axis == 0 else (r.X0, r.X1, r.Y0, r.Y1)
                if a0 <= u <= a1:
                    zs = [r.under(*((b0+(b1-b0)*t/40, u) if axis == 0 else (u, b0+(b1-b0)*t/40))) for t in range(41)]
                    iv.append((min(zs), max(zs)+r.tv))
                w0, w1, v0, v1 = (r.y0, r.y1, r.x0, r.x1) if axis == 0 else (r.x0, r.x1, r.y0, r.y1)
                if w0 <= u <= w1: iv.append((0, max(r.under(*((v0+(v1-v0)*t/40, u) if axis == 0 else (u, v0+(v1-v0)*t/40))) for t in range(41))))
            iv = sorted((max(a, z0), b) for a, b in iv if b > z0); e = z0
            for a, b in iv:
                if b > e: tot += (b-max(a, e))*st; e = b
            u += st
        return tot/1e6
    R["見付"] = {f"{s}F {d}": mituke(i, z+1350) for s, z in ((1, fl1), (2, fl2)) for i, d in ((0, "X"), (1, "Y"))}
    # --- Σwi と Lw（技術的助言の式、Ai は昭55告示1793号（記憶））。壁は階の高さの半分ずつ上下の階へ
    q = dict(roof=340+50, ceil=150, floor=150+100, live=600, wo=150+100+100, wi=150+100+100) if 0 else LOAD
    per = lambda f: sum(x[2] for x in sides(f))/1000
    inn = {"A": ((6*M*2+5*M-0)/1000*0, 0)}
    upper = [r for r in rf if r.h == top]; low = [r for r in rf if r.h != top]
    sl = lambda rs: sum(r.slope_area() for r in rs)
    tri = sum((r.y1-r.y0 if r.kind == "shed" and r.fall[1] else (r.x1-r.x0))*0 for r in rf)
    hin = {1: inner(h, 1), 2: inner(h, 2)}
    H1, H2 = (fl2-fl1)/1000, (top-fl2)/1000
    w2 = sl(upper)*q["roof"]+A2*q["ceil"]+(per(f2)*q["wo"]+hin[2]*q["wi"])*H2/2
    w1 = w2+A2*(q["floor"]+q["live"])+max(0, A1-A2)*0+A1*q["ceil"]+sl(low)*q["roof"]+(per(f2)*q["wo"]+hin[2]*q["wi"])*H2/2+(per(f1)*q["wo"]+hin[1]*q["wi"])*H1/2
    W2, W1 = w2/1000, w1/1000; hh = R["最高の高さ"]/1000; Tn = .03*hh; al = W2/W1; ai = 1+(1/math.sqrt(al)-al)*2*Tn/(1+3*Tn)
    R["Σw 参考"] = (W1, W2)
    R["Lw(kN→)"] = dict(Ai2=ai, L1=.2*W1/(.0196*A1), L2=ai*.2*W2/(.0196*A2))
    # --- 存在壁量・四分割（側端 1/4）
    rate = h["rate"][1]; wl = walls(h); R["存在壁量"] = {}; R["四分割"] = {}
    for st, pl in ((1, f1), (2, f2)):
        for d in "XY":
            ww = [w for w in wl if w[0] == st and w[1] == d]; R["存在壁量"][f"{st}F {d}"] = len(ww)*91*rate
            ax = 1 if d == "X" else 0; lo = min(p[ax] for p in pl); hi = max(p[ax] for p in pl); qd = (hi-lo)/4; res2 = []
            for a, b in ((lo, lo+qd), (hi-qd, hi)):
                ex = sum(91*rate for w in ww if a-1e-6 <= w[2]*M <= b+1e-6); res2.append((clip(pl, ax, a, b)/1e6, ex))
            R["四分割"][f"{st}F {d}"] = res2
    R["壁"] = wl
    # --- 外皮（建研 第三章第二・三節。6 地域）
    Uf = lambda parts, rs, extra: sum(a/(rs+extra+t) for a, t in parts)
    lam = .038; gb = gb9 = ply = 0.0   # 断熱材の層だけ（板は数えない＝U は大きめ）
    Uw = Uf(((.83, .105/lam), (.17, .105/.12)), .22, gb); Uc = Uf(((.87, .155/lam), (.13, .155/.12)), .18, gb9)
    Ufl = Uf(((.85, .065/.028), (.15, .065/.12)), .30, ply); Ur = Uf(((.86, .185/lam), (.14, .185/.12)), .13, gb9); Ufo = Uf(((.85, .065/.028), (.15, .065/.12)), .19, ply)
    R["U"] = dict(壁=Uw, 天井=Uc, 床=Ufl, 屋根=Ur, 床_外気=Ufo)
    Uo, eo = 2.33, .46; Ud = 2.33; q_ = mh = mc = env = 0.0; det = []
    roofins = h is H["B"]
    fp = {1: f1, 2: f2}; c2 = fl2+CH if not roofins else top
    faces = []
    for a, b, L, n in sides(f2): faces.append([n, L*(c2-fl2)/1e6, 2, a, b])
    for a, b, L, n in sides(f1): faces.append([n, L*((fl2-fl1))/1e6, 1, a, b])
    # 下屋の部分：壁は天井まで（天井断熱）、主屋の壁は下屋の天井から上が外皮
    if h in (H["A"], H["C"]):
        faces = [[n, L*(c2-fl2)/1e6, 2, a, b] for a, b, L, n in sides(f2)]
        for a, b, L, n in sides(f1):
            # 主屋の下（x ≦ 6 間）は 2 階の床まで、下屋の下は天井まで。一つの辺がまたがる時は分ける（初めの計算はここを分けずに誤っていた）
            x0, x1 = sorted((a[0], b[0])); w0 = max(0, min(x1, 6*M)-x0) if x1 > x0 else (L if x0 <= 6*M else 0)
            faces.append([n, (w0*(fl2-fl1)+(L-w0)*CH)/1e6, 1, a, b])
        lo, hi = [r for r in h["roofs"] if r.get("wall")][0]["r"][1::2]; faces.append([(1, 0), (hi-lo)*M*(fl2-fl1-CH)/1e6, 0, None, None]); R['主屋の壁を除く'] = 1
        R["主屋の壁（下屋の天井より上）"] = faces[-1][1]
    if h in (H['A'], H['C']): faces.pop(); R.pop('主屋の壁を除く')   # アプリに無い面（下屋の小屋裏に向く主屋の壁）は別に言う
    for n, A, st, a, b in faces:
        cn = compass(n, h["north"]); th, tc = ETA[cn]; oa = 0
        if st:
            for o in h["op"]:
                out = {"south": (0, -1), "north": (0, 1), "west": (-1, 0), "east": (1, 0)}[o["side"]]; m0 = open_xy(o, h)[0]
                if o["st"] == st and out == (round(n[0]), round(n[1])) and segdist(m0, a, b) < 1 and min(a[0], b[0])-1 <= m0[0] <= max(a[0], b[0])+1 and min(a[1], b[1])-1 <= m0[1] <= max(a[1], b[1])+1:
                    s_ = half(o["w"]*o["h"]/1e6); oa += s_
                    if o["kind"] == "door": q_ += s_*Ud; mh += s_*.034*Ud*th; mc += s_*.034*Ud*tc
                    else: fh, fc_ = shade(h, o, cn); q_ += s_*Uo; mh += s_*eo*fh*th; mc += s_*eo*fc_*tc
        wa = half(A-oa); q_ += wa*Uw; mh += wa*.034*Uw*th; mc += wa*.034*Uw*tc; env += wa+oa; det.append((cn, st, round(A, 2), round(oa, 2)))
    ca = A1 if not roofins else None
    if roofins: cs = A2*math.sqrt(1+.45**2); U_ = Ur
    else: cs = A1; U_ = Uc
    cs = half(cs); q_ += cs*U_; mh += cs*.034*U_*(1 if roofins else 0); mc += cs*.034*U_; env += cs   # 小屋裏の下の天井：冷房 1.0・暖房 0（安全側）
    q_ += half(A1)*Ufl*.7; env += half(A1)
    if h is H["B"]: q_ += half(8*M*M/1e6)*Ufo; env += half(8*M*M/1e6)
    R["外皮面積"] = env; R["UA"] = (q_/env, up(q_/env)); R["ηAC"] = (mc/env*100, up(mc/env*100, 1)); R["ηAH"] = (mh/env*100, down(mh/env*100, 1)); R["外皮の面"] = det
    return R
LOAD = dict(roof=340+50, ceil=150, floor=250, live=600, wo=400, wi=350)
def shade(h, o, cn):
    """付録B.4 の取得日射熱補正係数（暖房・冷房、1〜7 地域）。y1 は軒先の下端から開口の上端まで、z は外壁の面（壁芯から 95.5）から軒先まで。1 階の窓（2 階の軒・けらばに遠い）は上限になるので、上限のまま置く。"""
    if o["st"] != 2: return .72, .93
    r = max(h["roofs"], key=lambda r: r["h"]); side = o["side"]; head = h["lv"][1]+o["sill"]+o["h"]
    d = {"south": (0, -1), "north": (0, 1), "west": (-1, 0), "east": (1, 0)}[side]
    eave = r["kind"] == "hip" or (r["kind"] == "gable" and (d[1] if r["axis"] == "x" else d[0]) != 0) or (r["kind"] == "shed" and tuple(r["fall"]) == d)
    if not eave: return .72, .93   # けらば・片流れの高い側：下端が高く、上限になる
    y1 = r["h"]-r["p"]/10*r["e"]-head; y2 = o["h"]; z = r["e"]-95.5
    fh = .01*(5+20*(3*y1+y2)/z) if cn in ("S", "SE", "SW") else .01*(10+15*(2*y1+y2)/z)
    fc_ = .01*(24+9*(3*y1+y2)/z) if cn == "S" else .01*(16+24*(2*y1+y2)/z)
    return min(fh, .72), min(fc_, .93)
def inner(h, st):
    """内壁の長さ（m）：2 室が共にする線。"""
    rs = [r[2] for r in h["rooms"] if r[0] == st]; t = 0
    for i, a in enumerate(rs):
        for b in rs[i+1:]:
            if a[2] == b[0] or b[2] == a[0]: t += max(0, min(a[3], b[3])-max(a[1], b[1]))
            if a[3] == b[1] or b[3] == a[1]: t += max(0, min(a[2], b[2])-max(a[0], b[0]))
    return t*M/1000
def clip(pl, ax, a, b):
    """平面のうち ax 座標が a〜b の帯の面積（直交多角形、帯の法）。"""
    def cut(p, v, keep):
        out = []
        for s, e in zip(p, p[1:]+p[:1]):
            i, j = keep(s[ax], v), keep(e[ax], v)
            if i: out.append(s)
            if i != j: t = (v-s[ax])/(e[ax]-s[ax]); out.append(tuple(s[k]+(e[k]-s[k])*t for k in (0, 1)))
        return out
    return area(cut(cut(pl, a, lambda c, v: c >= v-1e-9), b, lambda c, v: c <= v+1e-9))
if __name__ == "__main__":
    import sys
    R = {k: run(h) for k, h in H.items()}
    json.dump(R, open("hand.json", "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    for k, r in R.items():
        print("==", k)
        for n, v in r.items(): print("  ", n, {a: ({x: round(y, 3) for x, y in b.items()} if isinstance(b, dict) else b if not isinstance(b, float) else round(b, 3)) for a, b in v.items()} if isinstance(v, dict) else round(v, 4) if isinstance(v, float) else v)
