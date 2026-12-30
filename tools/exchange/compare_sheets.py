#!/usr/bin/env python3
"""図面の PDF・DXF・JWW を読み戻して、線の数・位置・色・太さが同じかを照らす（docs/lanes/exchange2.md）。

  python tools/exchange/compare_sheets.py <PDF・DXF・JWW が同じ名前で並ぶフォルダ> ...

PDF は pdfplumber（確かめにだけ使う）、DXF と JWW は read_cad.py（標準の Python だけ）で読む。書き出しのコードは使わない。
"""
import collections, itertools, math, pathlib, sys, unicodedata

import pdfplumber

from read_cad import ACI, dxf, jww, lines

MM = 25.4 / 72


def plain(s):
    """Shift_JIS に無いダッシュ・波線は、同じ形の字で書く。違いに数えない。"""
    return unicodedata.normalize("NFKC", s).translate(str.maketrans("〜−—", "~-―"))


def grey(c):
    c = tuple(c) if isinstance(c, (list, tuple)) else (c,)
    if len(c) == 1: c = c * 3
    return tuple(round(255 * v) for v in c)


def pdf_lines(path):
    """紙の mm（まん中が 0）の線分：(x0, y0, x1, y1) -> [(色, 太さ mm)]。"""
    out = collections.defaultdict(list)
    with pdfplumber.open(path) as p:
        page = p.pages[0]
        w, h = round(float(page.width) * MM), round(float(page.height) * MM)  # PDF の紙は整数ポイント（A3 は 420.16 mm）。まん中は本来の紙で
        for kind in (page.lines, page.curves, page.rects):
            for o in kind:
                if not o.get("stroke"): continue
                pts = o["pts"]
                if o["object_type"] == "rect" or math.dist(pts[0], pts[-1]) > 0 and any(s[0] == "h" for s in o.get("path") or []): pts = list(pts) + [pts[0]]
                for a, b in zip(pts, pts[1:]):
                    out[key(a[0] * MM - w / 2, h / 2 - a[1] * MM, b[0] * MM - w / 2, h / 2 - b[1] * MM)].append((grey(o["stroking_color"]), o["linewidth"] * MM))
        said = collections.Counter(c for o in page.chars for c in plain(o['text']) if not c.isspace())
    return out, w, h, said


def key(*v):
    a, b = (round(v[0], 1), round(v[1], 1)), (round(v[2], 1), round(v[3], 1))
    return (min(a, b), max(a, b))


def nearest(table, k):
    """0.1 mm の丸めの隣も（無ければ 2 つ隣も）含めて、同じ所の PDF の線を全部。"""
    (ax, ay), (bx, by) = k
    for near in ((-0.1, 0, 0.1), (-0.2, -0.1, 0, 0.1, 0.2)):  # 丸めの境目では、0.1 mm の差が 2 目盛りに見える
        out = []
        for q in itertools.product(near, repeat=4):
            a, b = (round(ax + q[0], 1), round(ay + q[1], 1)), (round(bx + q[2], 1), round(by + q[3], 1))
            out += table.get((min(a, b), max(a, b)), [])
        if out: return out
    return []


def shade(c): return "黒" if max(c) < 64 else "灰" if max(c) - min(c) < 32 else "色"


FLAGS = {a for a in sys.argv[1:] if a.startswith("-")}
total = collections.Counter()
for folder in [a for a in sys.argv[1:] if not a.startswith("-")]:
    for f in sorted(pathlib.Path(folder).glob("*.pdf")):
        if not f.with_suffix(".dxf").exists(): continue  # 一式の PDF（set.pdf）
        total["枚"] += 1
        table, w, h, said = pdf_lines(f)
        d, j = dxf(f.with_suffix(".dxf")), jww(f.with_suffix(".jww"))
        scale = float(d["head"]["$EXTMAX"][10]) / w
        dl, *_ = lines(d, round(scale), w, h, True)
        jl = [(e[2], j["colors"][e[1][2]] + (e[1][2] >= 100,)) for e in j["ents"] if e[0] == "LINE"]
        for name, words in (("DXF", [e[1][1] for e in d["ents"] if e[0] == "TEXT"]), ("JWW", [e[2][8] for e in j["ents"] if e[0] == "TEXT"])):
            mine = collections.Counter(c for x in words for c in plain(x) if not c.isspace())
            total[name + " 字"] += sum(mine.values())
            off = sum(((mine - said) + (said - mine)).values())
            total[name + " 字の数が PDF と違う"] += off
            if off and "-v" in FLAGS: print(f.stem, name, "多い", dict(mine - said), "少ない", dict(said - mine))
        for name, found in (("DXF", [(p, c and ACI[c], None) for p, c in dl]), ("JWW", [(p, c[0] if c[2] else None, c[1]) for p, c in jl])):
            for p, color, width in found:
                if math.hypot(p[0] - p[2], p[1] - p[3]) < 1: continue
                total[name + " 線"] += 1
                there = nearest(table, key(*p))
                if not there: total[name + " PDF に見つからない"] += 1; continue
                if color is None: total[name + " 色はペンの決まり（比べない）"] += 1
                elif shade(color) not in {shade(c) for c, _ in there}: total[name + " 黒・灰・色の別が違う"] += 1
                if width is not None and min(abs(width - v) for _, v in there) > 0.02: total[name + " 太さが 0.02 mm より違う"] += 1
for k, v in total.items(): print(k, v)
