"""手計算の照合に使う架空の家 4 つの寸法（mm、室は 910 の間数）。実在の家・土地の値ではない。"""
M = 910
W = lambda st, room, side, at, w, h, sill, kind="window": dict(st=st, room=room, side=side, at=at, w=w, h=h, sill=sill, kind=kind)
H = {
 "A": dict(  # L 字、東に片流れの下屋
  name="L字・下屋", north=0, zone="low_1", day="residential", far=100, bcr=50, corner=False, lv=[550, 3450, 6250],
  site=[(-1500, -3500), (11500, -3500), (11000, 9300), (-1500, 9300)], roads=[dict(edge=0, w=4.0, z=-100)], g=None,
  f1=[(0, 0), (10, 0), (10, 5), (6, 5), (6, 8), (0, 8)], f2=[(0, 0), (6, 0), (6, 8), (0, 8)],
  rooms=[(1, "LDK", (0, 0, 6, 5), True), (1, "和室", (6, 0, 10, 5), True), (1, "ホール", (0, 5, 6, 8), False),
         (2, "寝室", (0, 0, 6, 5), True), (2, "ホール2", (0, 5, 6, 8), False)],
  op=[W(1, "LDK", "south", 1820, 1690, 2000, 0), W(1, "LDK", "south", 4095, 1690, 2000, 0), W(1, "LDK", "west", 2275, 780, 900, 1100),
      W(1, "和室", "south", 7280, 1690, 1100, 900), W(1, "和室", "east", 2275, 1690, 1100, 900),
      W(1, "ホール", "north", 4550, 900, 2200, 0, "door"), W(1, "ホール", "west", 6825, 600, 700, 1300),
      W(2, "寝室", "south", 1820, 1690, 1100, 900), W(2, "寝室", "south", 4095, 1690, 1100, 900), W(2, "寝室", "west", 2275, 780, 900, 1100),
      W(2, "ホール2", "north", 2730, 780, 900, 1100)],
  roofs=[dict(r=(0, 0, 6, 8), kind="gable", axis="y", h=6250, p=4, e=600, v=300), dict(r=(6, 0, 10, 5), kind="shed", fall=(1, 0), h=3450, p=3, e=600, v=300, wall="west")],
  stair=dict(path=[(4550, 6780), (1560, 6780)], w=780, n=14), rate=("brace_45x90", 2.0)),
 "B": dict(  # 2 階が南へ 910 跳ね出す、寄棟
  name="2階跳ね出し", north=0, zone="mid_high_1", day="residential", far=200, bcr=60, corner=False, lv=[500, 3400, 6200],
  site=[(-1200, -4000), (9000, -4000), (9000, 8800), (-1200, 8800)], roads=[dict(edge=1, w=6.0, z=-200)], g=None,
  f1=[(0, 1), (8, 1), (8, 8), (0, 8)], f2=[(0, 0), (8, 0), (8, 8), (0, 8)],
  rooms=[(1, "LDK", (0, 1, 5, 8), True), (1, "ホール", (5, 1, 8, 8), False), (2, "寝室", (0, 0, 5, 4), True), (2, "洋室", (0, 4, 5, 8), True), (2, "ホール2", (5, 0, 8, 8), False)],
  op=[W(1, "LDK", "south", 1365, 1690, 2000, 0), W(1, "LDK", "south", 3185, 1690, 2000, 0), W(1, "LDK", "west", 4550, 1690, 1100, 900),
      W(1, "ホール", "east", 6370, 900, 2200, 0, "door"), W(2, "寝室", "south", 2275, 1690, 2000, 0), W(2, "寝室", "west", 1820, 780, 900, 1100),
      W(2, "洋室", "west", 5460, 1690, 1100, 900), W(2, "洋室", "north", 2275, 780, 900, 1100), W(2, "ホール2", "east", 6370, 780, 900, 1100)],
  roofs=[dict(r=(0, 0, 8, 8), kind="hip", h=6200, p=4.5, e=500, v=500)],
  stair=dict(path=[(5200, 3480), (5200, 4800), (6000, 4800), (6000, 3710)], w=800, n=14), rate=("plywood_n50_150", 2.5)),
 "C": dict(  # 2 階は片流れ（南へ下る）、東の平家は切妻
  name="片流れ＋切妻", north=0, zone="neighborhood_commercial", day="commercial", far=200, bcr=80, corner=False, lv=[500, 3400, 6100],
  site=[(-1000, -2500), (11500, -2500), (11500, 7400), (-1000, 7400)], roads=[dict(edge=0, w=5.0, z=-150)], g=None,
  f1=[(0, 0), (6, 0), (6, 1), (11, 1), (11, 7), (0, 7)], f2=[(0, 0), (6, 0), (6, 7), (0, 7)],
  rooms=[(1, "LDK", (0, 0, 6, 4), True), (1, "ホール", (0, 4, 6, 7), False), (1, "和室", (6, 1, 11, 7), True), (2, "寝室", (0, 0, 6, 4), True), (2, "ホール2", (0, 4, 6, 7), False)],
  op=[W(1, "LDK", "south", 2275, 1690, 2000, 0), W(1, "LDK", "west", 1820, 1690, 1100, 900), W(1, "ホール", "north", 4550, 900, 2200, 0, "door"),
      W(1, "和室", "south", 7735, 1690, 1100, 900), W(1, "和室", "north", 7735, 780, 900, 1100), W(1, "和室", "east", 3640, 780, 900, 1100),
      W(2, "寝室", "south", 2275, 1690, 1100, 900), W(2, "寝室", "west", 1820, 780, 900, 1100), W(2, "ホール2", "north", 2730, 780, 900, 1100)],
  roofs=[dict(r=(0, 0, 6, 7), kind="shed", fall=(0, -1), h=6100, p=1.5, e=600, v=300), dict(r=(6, 1, 11, 7), kind="gable", axis="x", h=3400, p=4, e=450, v=300, wall="west")],
  stair=dict(path=[(4550, 5860), (1560, 5860)], w=780, n=14), rate=("brace_45x90", 2.0)),
 "D": dict(  # 北東へ上る敷地、南 6 m と東 4 m の 2 つの道路、真北は 30°
  name="傾斜・道路2本", north=30, zone="residential_1", day="residential", far=200, bcr=60, corner=True, lv=[600, 3500, 6300],
  site=[(-2000, -3000), (9000, -3000), (9000, 8000), (-2000, 8000)], roads=[dict(edge=0, w=6.0, z=-1600), dict(edge=1, w=4.0, z=-700)],
  g=dict(datum_z=-600, pts=[(0, 0, 0), (7, 0, 300), (7, 6, 1200), (0, 6, 900)]),
  f1=[(0, 0), (7, 0), (7, 6), (0, 6)], f2=[(0, 0), (7, 0), (7, 6), (0, 6)],
  rooms=[(1, "LDK", (0, 0, 7, 4), True), (1, "ホール", (0, 4, 7, 6), False), (2, "寝室", (0, 0, 4, 4), True), (2, "洋室", (4, 0, 7, 4), True), (2, "ホール2", (0, 4, 7, 6), False)],
  op=[W(1, "LDK", "south", 1820, 1690, 2000, 0), W(1, "LDK", "south", 4550, 1690, 2000, 0), W(1, "LDK", "east", 1820, 1690, 1100, 900),
      W(1, "ホール", "west", 4550, 900, 2200, 0, "door"), W(2, "寝室", "south", 1820, 1690, 1100, 900), W(2, "寝室", "west", 1820, 780, 900, 1100),
      W(2, "洋室", "south", 5005, 1690, 1100, 900), W(2, "洋室", "east", 1820, 780, 900, 1100), W(2, "ホール2", "north", 3185, 780, 900, 1100)],
  roofs=[dict(r=(0, 0, 7, 6), kind="gable", axis="x", h=6300, p=5, e=600, v=400)],
  stair=dict(path=[(5460, 4550), (2470, 4550)], w=780, n=14), rate=("plywood_n50_150", 2.5)),
}
T = 79        # 屋根の厚さ（勾配に直角。化粧スレートの構成 6＋1＋12＋60）
CH = 2400     # 天井高
# 耐力壁：外周の出隅から 1 間（910）ずつ。(階, 方向, 通り（間）, 始点, 終点)
def _walls(h):
    out = []
    for st, pl in ((1, h["f1"]), (2, h["f2"])):
        for (x0, y0), (x1, y1) in zip(pl, pl[1:] + pl[:1]):
            d = "X" if y0 == y1 else "Y"
            a, b = sorted((x0, x1) if d == "X" else (y0, y1))
            c = y0 if d == "X" else x0
            for s, e in ((a, a + 1), (b - 1, b)):
                out.append((st, d, c, s, e))
    return list(dict.fromkeys(out))
def span(o, h):
    lo, hi = o["at"] - o["w"] / 2, o["at"] + o["w"] / 2
    return lo, hi
def wall_line(o, h):
    r = next(r[2] for r in h["rooms"] if r[0] == o["st"] and r[1] == o["room"])
    return {"south": r[1], "north": r[3], "west": r[0], "east": r[2]}[o["side"]]
def walls(h):
    """開口に掛かる所は除く。"""
    res = []
    for st, d, c, s, e in _walls(h):
        hit = any(o["st"] == st and (o["side"] in ("south", "north")) == (d == "X") and wall_line(o, h) == c
                  and span(o, h)[0] - 60 < e * M and span(o, h)[1] + 60 > s * M for o in h["op"])
        if not hit: res.append((st, d, c, s, e))
    return res
if __name__ == "__main__":
    for k, h in H.items(): print(k, [(w) for w in walls(h)])
