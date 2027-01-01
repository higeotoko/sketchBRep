"""手計算の照合に使う架空の家 3 つの寸法（mm、平面は 910 の間数）。実在の家の値ではない。"""
M = 910
CH = 2400
W = lambda st, room, side, at, w, h, sill, kind="window": dict(st=st, room=room, side=side, at=at, w=w, h=h, sill=sill, kind=kind)
I = lambda st, room, to, w=780, h=2000: dict(st=st, room=room, to=to, w=w, h=h, sill=0, kind="door")
H = {
 "P": dict(  # L 字、東に片流れの下屋。1 階は根太床、2 階は根太レス。べた基礎
  name="L字・下屋", lv=[550, 3450, 6250], floor=("joist", "joistless"), base="mat",
  f1=[(0, 0), (12, 0), (12, 5), (8, 5), (8, 8), (0, 8)], f2=[(0, 0), (8, 0), (8, 8), (0, 8)], void=None, split=[(8, 0)],
  rooms=[(1, "LDK", (0, 0, 8, 5)), (1, "和室", (8, 0, 12, 5)), (1, "ホール", (0, 5, 8, 8)), (2, "寝室", (0, 0, 8, 5)), (2, "ホール2", (0, 5, 8, 8))],
  op=[W(1, "LDK", "south", 1820, 1690, 2000, 0), W(1, "LDK", "south", 5460, 1690, 2000, 0), W(1, "LDK", "west", 2275, 780, 900, 1100),
      W(1, "和室", "south", 9100, 1690, 1100, 900), W(1, "和室", "east", 2275, 1690, 1100, 900),
      W(1, "ホール", "north", 6370, 900, 2200, 0, "door"), W(1, "ホール", "west", 5915, 600, 700, 1300),   # 0.42 ㎡（0.5 ㎡ 以下）
      W(2, "寝室", "south", 1820, 1690, 1100, 900), W(2, "寝室", "south", 5460, 1690, 1100, 900), W(2, "寝室", "west", 2275, 780, 900, 1100),
      W(2, "ホール2", "north", 2275, 600, 700, 1300),
      I(1, "LDK", "ホール"), I(1, "和室", "LDK"), I(2, "寝室", "ホール2")],
  roofs=[dict(r=(0, 0, 8, 8), kind="gable", axis="x", h=6250, p=4, e=600, v=455), dict(r=(8, 0, 12, 5), kind="shed", fall=(1, 0), h=3450, p=3, e=600, v=455, wall=True)],
  stair=[(4550, 6780), (1560, 6780)]),
 "Q": dict(  # 2 階が南へ 910 跳ね出す。1 階は根太レス、2 階は根太床。寄棟、布基礎
  name="2階跳ね出し", lv=[550, 3450, 6250], floor=("joistless", "joist"), base="strip",
  f1=[(0, 1), (8, 1), (8, 8), (0, 8)], f2=[(0, 0), (8, 0), (8, 8), (0, 8)], void=None,
  rooms=[(1, "LDK", (0, 1, 5, 8)), (1, "ホール", (5, 1, 8, 8)), (2, "寝室", (0, 0, 5, 4)), (2, "洋室", (0, 4, 5, 8)), (2, "ホール2", (5, 0, 8, 8))],
  op=[W(1, "LDK", "south", 1365, 1690, 2000, 0), W(1, "LDK", "south", 3185, 1690, 2000, 0), W(1, "LDK", "west", 4550, 1690, 1100, 900),
      W(1, "ホール", "east", 6370, 900, 2200, 0, "door"), W(2, "寝室", "south", 2275, 1690, 2000, 0), W(2, "寝室", "west", 1820, 780, 900, 1100),
      W(2, "洋室", "west", 5460, 1690, 1100, 900), W(2, "洋室", "north", 2275, 780, 900, 1100), W(2, "ホール2", "east", 6370, 600, 700, 1300),
      I(1, "LDK", "ホール"), I(2, "寝室", "ホール2"), I(2, "洋室", "ホール2")],
  roofs=[dict(r=(0, 0, 8, 8), kind="hip", h=6250, p=4.5, e=600, v=600)],
  stair=[(5200, 3480), (5200, 4800), (6000, 4800), (6000, 3710)]),
 "R": dict(  # 片流れ（南へ下る）、LDK の上に 3×3 間の吹抜け。1 階は根太床、2 階は根太レス。べた基礎
  name="片流れ・吹抜け", lv=[550, 3450, 6150], floor=("joist", "joistless"), base="mat",
  f1=[(0, 0), (8, 0), (8, 6), (0, 6)], f2=[(0, 0), (8, 0), (8, 6), (0, 6)], void=(5, 0, 8, 3),
  rooms=[(1, "LDK", (0, 0, 8, 3)), (1, "ホール", (0, 3, 8, 6)), (2, "寝室", (0, 0, 5, 3)), (2, "吹抜け", (5, 0, 8, 3)), (2, "ホール2", (0, 3, 8, 6))],
  op=[W(1, "LDK", "south", 1820, 1690, 2000, 0), W(1, "LDK", "south", 5915, 1690, 2000, 0), W(1, "LDK", "west", 1365, 780, 900, 1100),
      W(1, "ホール", "north", 6370, 900, 2200, 0, "door"), W(1, "ホール", "west", 4095, 600, 700, 1300),
      W(2, "寝室", "south", 1820, 1690, 1100, 900), W(2, "寝室", "west", 1365, 780, 900, 1100), W(2, "吹抜け", "south", 5915, 1690, 1100, 900),
      W(2, "ホール2", "north", 6370, 780, 900, 1100),
      I(1, "LDK", "ホール"), I(2, "寝室", "ホール2")],
  roofs=[dict(r=(0, 0, 8, 6), kind="shed", fall=(0, -1), h=6150, p=1.5, e=600, v=455)],
  stair=[(4550, 4960), (1560, 4960)]),
}
# 壁の構成（mm）：サイディング 16、通気胴縁 18、面材 9、軸 105、せっこうボード 12.5（両側、外壁は内側だけ）
CORE, BOARD, OUT = 105, 12.5, 16 + 18 + 9
# 基礎（計画値）：べた＝立上り 150×400、耐圧盤 150、外周の根入れ 幅 300×深さ 150。布＝立上り 150×600、底盤 450×150
BASE = {"mat": dict(type="mat", stem_width=150, stem_height=400, slab_thickness=150, edge_width=300, edge_depth=150),
        "strip": dict(type="strip", stem_width=150, stem_height=600, footing_width=450, footing_thickness=150)}
# 配筋（公開の作成例の値。設計値ではない）：立上り 上端・下端 D13 各 1、縦 D10@300、耐圧盤 D13@300 両方向／底盤 D10@300・端 D10
BAR = dict(top=dict(bar="D13", count=1), bottom=dict(bar="D13", count=1), vertical=dict(bar="D10", pitch=300, hook=True), grade="SD295", concrete_fc=24, slump=18, source="架空（handcheck3）")
BASE["mat"]["rebar"] = dict(BAR, slab=dict(bar="D13", pitch=300, both_ways=True))
BASE["strip"]["rebar"] = dict(BAR, footing=dict(bar="D10", pitch=300), footing_edge=dict(bar="D10"))
# 耐力壁：外周の隅から 910 ずつ（開口に掛かる所は除く）。P・R は片筋かい 45×90、Q は構造用合板 9 mm
RATE = {"P": "brace_45x90", "Q": "plywood_n50_150", "R": "brace_45x90"}
def line(h, o):
    r = next(r[2] for r in h["rooms"] if r[0] == o["st"] and r[1] == o["room"])
    return {"south": r[1], "north": r[3], "west": r[0], "east": r[2]}[o["side"]]
def walls(h):
    out = []
    for st, pl in ((1, h["f1"]), (2, h["f2"])):
        for (x0, y0), (x1, y1) in zip(pl, pl[1:]+pl[:1]):
            d = "X" if y0 == y1 else "Y"; a, b = sorted((x0, x1) if d == "X" else (y0, y1)); c = y0 if d == "X" else x0
            for s, e in ((a, a+1), (b-1, b)):
                hit = any("side" in o and o["st"] == st and (o["side"] in ("south", "north")) == (d == "X") and line(h, o) == c and o["at"]-o["w"]/2-60 < e*M and o["at"]+o["w"]/2+60 > s*M for o in h["op"])
                if not hit and (st, d, c, s, e) not in out: out.append((st, d, c, s, e))
    return out
