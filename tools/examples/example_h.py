"""例題H（docs/lanes/exampleh.md）：熊本県「確認申請図書の作成例」の建物（熊本 太郎 邸、木造2階建・在来、新2号）を
横浜市の敷地に置いた例題の台本を、MCP のコマンドの列（JSON）として書き出す。

    python tools/examples/example_h.py [--save-to <保存先 .sbr>] [--out calls.json] [--keep-going] [--without-later]

書き出した JSON は tools/handson/mcpcall.py で流す（example_g.py と同じ）：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_h_calls.json --full --var example_h=<保存先 .sbr>

オーナーの決定（docs/406 その 7 の 1）：例題H は熊本の作成例の建物を横浜の敷地に置き、出した PDF を熊本の PDF と紙ごとに比べる。
- 熊本の図面の値は、この例題の入力としてだけ使う（SketchBRep の法令の値には使わない）。出どころは「熊本県 作成例 0-6」などと書く。
- 建物（平面・高さ・仕様）は作成例のまま。横浜に移して変えたのは敷地の条件だけ（用途地域・高度地区・防火・道路・地名・地域区分）。
- 熊本の図に無い物（梁の寸法・非居室の窓の幅・人通口の位置など）は「例題の作り」として決め、記録に書いた。

レーン calls1（docs/lanes/calls1.md）：間取りは `layout_storey`（2 呼び）、機器は `place_device` の devices、水回りは `place_fixture` の fixtures、
採光補正係数は `set_opening_daylight` の items、段階の検査は `permit_checks` の stages で、それぞれ 1 呼びにした（--no-lists で 1 つずつの形に戻す）。
接地外周と建物の結び付きは `set_site_ground` の building・confirm_building_placement で（画面の窓を手で操作する呼びを無くした）。

出窓（居間の東、W1.1×H0.7・FL+800・出幅 300）は `make_bay_window`（docs/437）で入れた（レーン hexample）。
ポーチは main に入った（docs/436）ので `make_porch`（寄り付き型）で入れた。

**後で足す所（LATER）**：断面の位置（docs/437 の決め「熊本に合わせる」）。今のアプリは図面一式に「有効な断面」を 1 つしか
出せない（set_section が他の断面を外す）。2 つ決めると断面図が 1 枚になり、規則 第1条の3 表一の「二面以上」を割るので、
台本には入れていなかった。キッチンの全般換気（室ごとの換気対象の入力）も同じ。アプリ（レーン hdraw）の
set_section {drawing} と set_room_ventilation {whole_house} が main に入った（docs/440）ので、今は台本に入れる
（入れない時は --without-later）。
"""
from __future__ import annotations

import argparse
import json
import math
from pathlib import Path

K = "熊本県 確認申請図書の作成例（熊本 太郎 邸）"   # 出典の頭。後ろに図面番号を付ける
F = "例題H の作り（熊本の図に値が無い所）"          # 熊本の図に無いので例題として決めた値
WD_SOURCE = (K + " 添付2（表計算ツール ver1.3）「床面積当たりの荷重（柱の小径用）」：1階 外周柱 4.628・内部柱 3.323、"
             "2階 外周柱 1.627・内部柱 1.202 kN/m²。外周柱の値を入れた")
COLUMN_SOURCE = ("熊本県 確認申請図書の作成例 添付2 表計算ツール（ver1.3）の前提（2-1 算定式と有効細長比より柱の小径を求める場合："
                 "柱の荷重負担面積 5 m²、すぎ 無等級材 Fc 17.7 N/mm²）")
LW_SOURCE = K + " 0-10 表2・添付2（新しい壁量等の基準に対応した表計算ツール ver1.3 の出力、日本住宅・木材技術センター）"
M = 910
# 通り芯（熊本 0-10・0-9）：X1〜X9 は 910 間隔、X3.5 は X1 から 2,275。Y1〜Y13 は 910 間隔。
# 玄関の土間の框（熊本 0-6 の Y10.5、8,645）を架構の土間の範囲にするため、Y10.5 の線も入れた。
# レーン gridframe：熊本 0-10 の筋かいの端が通り芯の間にある所（Y13 の X7.5＝5,915、X9 の Y2.5＝1,365）の線も入れた。
# 半間の線（X3.5・X7.5・Y2.5・Y10.5）は「柱を自動で立てない通り芯」（secondary_axes）にする：外周を横切る所に柱は立てず、
# 筋かいの端と隅だけに立つ（熊本の柱の位置）。名前は熊本の書き方（set_grid で付ける）。
GX = [0, 910, 1820, 2275, 2730, 3640, 4550, 5460, 5915, 6370, 7280]
GY = [0, 910, 1365, 1820, 2730, 3640, 4550, 5460, 6370, 7280, 8190, 8645, 9100, 10010, 10920]
HALF_X, HALF_Y = [2275, 5915], [1365, 8645]


def axis_names(prefix: str, values: list[int], half: list[int]) -> list[str]:
    """910 の線は 1, 2, …、半間の線は前の線の番号＋.5（熊本の X3.5・Y10.5 の書き方）。"""
    names, n = [], 0
    for v in values:
        if v in half:
            names.append(f"{prefix}{n}.5")
        else:
            n += 1
            names.append(f"{prefix}{n}")
    return names


NAMES_X, NAMES_Y = axis_names("X", GX, HALF_X), axis_names("Y", GY, HALF_Y)
W = 7280                      # 主部・2階の幅と奥行き
YN = 10920                    # 北の張り出し（玄関・水回り）の北の外壁
YE = 10010                    # 玄関の扉の壁（ポーチの奥）
XA, XB = 2275, 4550           # 張り出しの西の外壁（X3.5）、ポーチの東の壁（X6）
# 高さ（熊本 0-3・0-7）：Z=0 は建物の周りの地盤（熊本の BM+400）。1FL は 630（直下の地面から）、階高 2,940、2FL〜軒高 2,806。
FL1, FL2 = 630, 630 + 2940
PLATE = FL2 + 2806            # 6,376（熊本 0-7「GL+400 から 2階軒高 6,376」）
CH = 2400
C1, C2 = FL1 + CH - 50, FL2 + CH - 50   # 天井付けの感知器（天井の面の 50 下。例題G と同じ）
ROAD = -400                   # 熊本の ±0（道路側の低い所）。建物の周り +400 が Z=0


def gi(v: float) -> int:
    return GX.index(v)


def gj(v: float) -> int:
    return GY.index(v)


def call(tool: str, args: dict | None = None, save: str | None = None, stop: bool = True) -> dict:
    c = {"tool": tool, "args": args or {}}
    if save:
        c["save"] = save
    if not stop:
        c["stop_on_error"] = False
    return c


# 1階の外形（ポーチの凹みを除く。熊本 0-5 の床面積 ①＋②＋③ と同じ）：格子の番号。
L_OUTLINE = [[gi(0), gj(0)], [gi(W), gj(0)], [gi(W), gj(YN)], [gi(XB), gj(YN)], [gi(XB), gj(YE)], [gi(XA), gj(YE)],
             [gi(XA), gj(W)], [gi(0), gj(W)]]
L_MM = [[GX[i], GY[j]] for i, j in L_OUTLINE]
# 建築面積の外形（熊本 0-5：7.280×7.280＋5.005×3.640。ポーチの凹みを含む）。下屋の屋根もこの形に描く。
ROOF1_MM = [[0, 0], [W, 0], [W, YN], [XA, YN], [XA, W], [0, W]]

# 耐力壁（熊本 0-10 の壁量平面図を拡大して読んだ。筋かい 45×90 シングル「A」、基準倍率 2.0）。
# レーン gridframe：熊本の柱間のまま入れる（途中に柱の無い 1,365・1,820 の筋かい。架構はその途中に柱を立てず、間柱にする）。
# 長さの合計：1階 X 1,501.5 cm・Y 1,274、2階 X 637・Y 728（どれも熊本 一式 2025-02-20 の 0-10 表3 と同じ）。
# レーン sectab：Y9 の X5 からの筋かいは、図の「A」の字が X6 の上（X5〜X7 の真ん中）にあり、一式の表3（A 1,501.50）とも
# 合う 1,820（X5〜X7）にした（前は個別版 2024-10-24 の表3 1,410 に合わせた 910）。((x0, y0), (x1, y1)) は mm。
# 3 つ目は準耐力壁（熊本の図で「a」「b」の字が付いている柱間）。a は 1階 X 728・Y 819 cm（一式の表3 と同じ。Y9 の a だけは
# 字の X5〜X7 では 773.5 になるので、4 つ目に X5〜X6.5 の区間を書いた：例題の作り）、b は 2階 X 637・Y 728（表3 と同じ）。
BRACES_1 = [
    # X 方向（Y の通り）
    ((0, 0), (910, 0), False), ((2730, 0), (3640, 0), False), ((3640, 0), (4550, 0), True), ((6370, 0), (7280, 0), True),   # Y1
    ((0, 3640), (910, 3640), False), ((910, 3640), (1820, 3640), False),                              # Y5
    ((6370, 4550), (7280, 4550), True),                                                               # Y6
    ((0, 5460), (910, 5460), True), ((910, 5460), (2275, 5460), True),                                # Y7（X2〜X3.5 は 1,365）
    ((0, 7280), (910, 7280), False), ((910, 7280), (2275, 7280), False),                              # Y9（X2〜X3.5 は 1,365）
    # レーン sectab（2 回目の比べ 作-1）：熊本 0-10 は一式（2025-02-20）の表3 を正にする（まとめ役の決め）。一式の 1階 X は
    # A 1,501.50・a 728.00。図の「A a」の字は X6 の上（X5〜X7 の真ん中）にあるので、筋かいは X5〜X7 の 1,820（A が +91）。
    # 準耐力壁 a は字のとおり X5〜X7 にすると 773.5 で表3 の 728 と合わない。X6.5〜X7 は高窓の所（図の細い二重線）なので、
    # a は X5〜X6.5 の 1,365（例題の作り。表3 の合計 728 と合う）。4 つ目は準耐力壁の区間（無い時は筋かいと同じ）。
    ((3640, 7280), (5460, 7280), True, ((3640, 7280), (5005, 7280))), ((6370, 7280), (7280, 7280), True),  # Y9
    ((5915, 10920), (7280, 10920), False),                                                            # Y13（X7.5〜X9、1,365）
    # Y 方向（X の通り）
    ((0, 0), (0, 1820), False), ((0, 3640), (0, 4550), True), ((0, 6370), (0, 7280), False),         # X1（Y1〜Y3 は 1,820）
    ((3640, 0), (3640, 910), True), ((3640, 2730), (3640, 3640), True), ((3640, 6370), (3640, 7280), True),   # X5
    ((7280, 0), (7280, 1365), True), ((7280, 4550), (7280, 5460), True),                              # X9（Y1〜Y2.5 は 1,365）
    ((7280, 9100), (7280, 10920), False),                                                             # X9（Y11〜Y13、1,820）
    ((2275, 8645), (2275, 10010), True),                                                              # X3.5（Y10.5〜Y12、1,365）
    ((4550, 10010), (4550, 10920), True),                                                             # X6
]
BRACES_2 = [
    ((0, 7280), (910, 7280), True), ((4550, 7280), (5460, 7280), True),       # Y9
    ((0, 0), (910, 0), True), ((6370, 0), (7280, 0), True),                   # Y1
    ((5460, 4550), (7280, 4550), True),                                       # Y6（X7〜X9、1,820）
    ((0, 3640), (910, 3640), True),                                           # Y5
    ((0, 0), (0, 910), True), ((0, 6370), (0, 7280), True),                   # X1
    ((7280, 0), (7280, 910), True), ((7280, 6370), (7280, 7280), True),       # X9
    ((3640, 0), (3640, 1820), True), ((3640, 5460), (3640, 7280), True),      # X5（Y1〜Y3・Y7〜Y9、1,820）
]


def braces():
    out = []
    for storey, bays in ((1, BRACES_1), (2, BRACES_2)):
        for a, b, *_ in bays:
            out.append({"storey": storey, "from": [gi(a[0]), gj(a[1])], "to": [gi(b[0]), gj(b[1])]})
    return out


def brace_columns():
    """筋かいの両端の柱（通り芯の交点）。外周の交点は元から立つ。内部の通りの筋かいの端に、その階だけの柱を立てる
    （熊本 0-10 の柱の位置。2 階の筋かいの端の下の 1 階は室や開口なので、1 階には立てない）。"""
    points = []
    for storey, bays in ((1, BRACES_1), (2, BRACES_2)):
        for a, b, *_ in bays:
            for p in (a, b):
                q = {"at": [gi(p[0]), gj(p[1])], "storey": storey}
                if q not in points:
                    points.append(q)
    return points


def wall_rows():
    """壁量の入力（set_wall_calculation の walls）：筋かいと同じ柱間。高さ（height_mm）は横架材の上端の間（例題の架構の値 1階 2,940・2階 2,846 mm）。
    準耐力壁（熊本 表1 の a・b：石膏ボード 12.5 床勝ち大壁、基準倍率 0.9、係数 0.6、下地張材の実高さ 240 cm、
    横架材間内法は例題の架構の値 1階 2,740・2階 2,606 mm。熊本は 278.6・270.0 cm）は、熊本の図で「a」「b」の付いた柱間に、筋かいと別の行で入れる。"""
    rows = []
    for storey, bays, h, clear in ((1, BRACES_1, 2940, 2740), (2, BRACES_2, 2846, 2606)):
        for a, b, semi, *span in bays:
            d = "X" if a[1] == b[1] else "Y"
            rows.append({"id": f"w{len(rows) + 1}", "floor": str(storey), "direction": d, "spec": "brace_45x90",
                         "start": list(a), "end": list(b), "height_mm": h, "verified": True})
            if semi:
                sa, sb = span[0] if span else (a, b)
                rows.append({"id": f"s{len(rows) + 1}", "floor": str(storey), "direction": d, "spec": "brace_45x90",
                             "start": list(sa), "end": list(sb), "height_mm": h, "verified": True,
                             "semi": {"clear_height_mm": clear, "layers": [
                                 {"material": "board", "table2_item": "12", "base_ratio": 0.9,
                                  "base_source": "告示1100号 別表第二(十二) せっこうボード 12 mm 以上（" + K + " 0-10 表1）",
                                  "faces": 1, "heights_mm": [2400]}]}})
    return rows


FRAME_BASE = {
    "grid": "$grid.grid", "storeys": 2, "roof": "gable", "ridge_axis": "x",
    "first_floor": {"outline": L_OUTLINE},
    "second_floor": {"x": [gi(0), gi(W)], "y": [gj(0), gj(W)]},
    # 熊本 0-3：基礎の地上高さ 450、土台 桧 120、床 構造用合板 24（根太レス）＋フローリング 15 → 1FL 630。
    # レーン gridframe：合板 24（sections.floor_sheathing）が床の高さに効くようになった。450＋20（パッキン）＋120＋24＋16＝630
    # （仕上げ厚 16：フローリング 15 と、1FL 630 に合わせる 1。熊本の基礎パッキンの厚さは図に無い）。
    "foundation_top": 450, "finish_thickness": 16, "storey_height": 2940, "eave_height": 2806, "roof_pitch": 4,
    "first_floor_system": "joistless", "second_floor_system": "joistless",
    # 熊本 0-2：横架材 杉 120×120〜240、通し柱 杉 120、管柱 杉 105。梁ごとの寸法は熊本に無いので、幅 120 にそろえた（例題の作り）。
    "sections": {"floor_sheathing": "PLYWOOD-24", "floor_beam": "TIMBER-120x240", "eave_beam": "TIMBER-120x240",
                 "rim_beam": "TIMBER-120x240", "roof_beam": "TIMBER-120x240"},
    # 熊本 0-6・0-10：通し柱は X1Y1・X1Y9・X9Y9 の 3 本（○）。X9Y1 は出隅柱（◇）。
    "through_columns": [[gi(0), gj(0)], [gi(0), gj(W)], [gi(W), gj(W)]],
    # レーン gridframe：半間の線は柱を自動で立てない（筋かいの端・隅・columns だけ）。
    "secondary_axes": {"x": [n for n, v in zip(NAMES_X, GX) if v in HALF_X], "y": [n for n, v in zip(NAMES_Y, GY) if v in HALF_Y]},
    "interior_sills": [
        {"from": [gi(3640), gj(0)], "to": [gi(3640), gj(7280)]},     # X5（和室・LD／食堂・キッチン）
        {"from": [gi(0), gj(3640)], "to": [gi(3640), gj(3640)]},     # Y5（和室の北）
        {"from": [gi(910), gj(0)], "to": [gi(910), gj(3640)]},       # X2（押入・床の間）
        {"from": [gi(0), gj(1820)], "to": [gi(910), gj(1820)]},      # Y3（押入／床の間）
        {"from": [gi(0), gj(5460)], "to": [gi(2730), gj(5460)]},     # Y7（納戸の北）
        {"from": [gi(2730), gj(3640)], "to": [gi(2730), gj(6370)]},  # X4（納戸・物入の東）
        {"from": [gi(0), gj(6370)], "to": [gi(2730), gj(6370)]},     # Y8（階段の南）
        {"from": [gi(3640), gj(4550)], "to": [gi(7280), gj(4550)]},  # Y6（キッチン／食堂・居間）
        {"from": [gi(2275), gj(7280)], "to": [gi(7280), gj(7280)]},  # Y9（張り出しの南、2階の北の外壁の下）
        {"from": [gi(5460), gj(7280)], "to": [gi(5460), gj(10920)]}, # X7（洗面・浴室／トイレ）
        {"from": [gi(5460), gj(9100)], "to": [gi(7280), gj(9100)]},  # Y11（浴室の南）
        {"from": [gi(4550), gj(8190)], "to": [gi(4550), gj(10010)]}, # X6（玄関／トイレ）
        {"from": [gi(4550), gj(8190)], "to": [gi(5460), gj(8190)]},  # Y10（トイレの南）
    ],
    # 階段（折り返し、1階は Y8〜Y9 の帯、2階は X1〜X3.5×Y7〜Y9）の上の 2 階の床を開ける。
    "floor_openings": [{"storey": 2, "x": [gi(0), gi(2275)], "y": [gj(5460), gj(7280)]}],
}

SLIDE = {"type": "sliding_double"}
SLIDE1 = {"type": "sliding_single"}
DOOR_IN = {"type": "swing_single", "hinge": "left", "swing": "in"}
FOLD = {"type": "folding"}
OPEN = {"type": "none"}

# 壁の参照（layout_storey の答えの walls[0].ids[j]：外周 1 周の壁を点の順に）。1 階の外周は 9 枚、2 階は 4 枚。
# 1 階の外周の 9 枚は (0,0)→北→東→南の順（点：(0,0) (0,W) (XA,W) (XA,YE) (XB,YE) (XB,YN) (W,YN) (W,W) (W,0) (0,0)）：
# 0 西・1 北（主部の西側）・2 張り出しの西・3 ポーチの奥・4 ポーチの東・5 北（張り出し）・6 張り出しの東・7 東（主部）・8 南。
W1, N1W, XA_, NE_, XB_, N1, E1N, E1, S1 = (f"$l1.walls.0.ids.{i}" for i in range(9))
W2, N2, E2, S2 = (f"$l2.walls.0.ids.{i}" for i in range(4))
EXT_1 = [E1, S1, W1, N1W, XA_, NE_, XB_, N1, E1N]
EXT_2 = [W2, N2, E2, S2]

# docs/lanes/sash.md：外壁の窓は LIXIL サーモスⅡ-H（在来）の実在の製品。熊本 0-8 の寸法（1.6×1.8・1.5×0.7）は
# テラス 16018・窓 15007 の内法基準寸法と同じ。熊本はアルミ枠（金属製建具 U=4.1）で、製品はアルミ樹脂複合（記録の「違い」）。
SASH = "lixil-thermos2h-sliding-zairai-"
SASH_CHOICE = {"frame": "ブリッジ枠", "glass": 0}           # 法22条区域：防火設備は求められない
ENTRANCE = {"product": "lixil-giesta2-k2-katabiraki-9242330", "glass": 0}   # 熊本：金属製フラッシュ、片開き（例題G と同じ製品）
# katteguchi-decisions.md 1：勝手口は サーモスⅡ-H 勝手口ドア（中桟腰パネル付）07420。吊元は熊本の平面の読みで左（L）。
BACK_DOOR = {"product": "lixil-thermos2h-doors-zairai-back_door_mid_rail-07420", "hand": "L", "glass": 0}
INTERIOR_DOOR = {"product": "lixil-interior-rashissa-door-standard-hata-07720"}

# 室（熊本 0-2・0-6・0-8）：(保存名, 名前, 位置, 床, 用途, 床, 壁, 天井, 天井高, 採光の区分, 換気)
ROOMS = [
    ("rWA", "和室6帖", [2275, 1820], FL1, "和室", "スタイロ畳 55", "ビニルクロス", "ビニルクロス", CH, "dwelling", "window"),
    ("rOSH", "押入", [455, 2730], FL1, "押入", "合板", "合板", "合板", CH, "none", ""),
    ("rTOKO", "床の間", [455, 910], FL1, "床の間", "銘木貼地板", "ビニルクロス", "ビニルクロス", CH, "none", ""),
    ("rNAN", "納戸", [1365, 4550], FL1, "納戸", "フローリング", "ビニルクロス", "ビニルクロス", CH, "none", ""),
    ("rMONO", "物入", [1365, 5915], FL1, "物入", "フローリング", "ビニルクロス", "ビニルクロス", CH, "none", ""),
    ("rLD", "食堂・居間", [5460, 2275], FL1, "居間・食事室", "フローリング", "ビニルクロス", "ビニルクロス", CH, "dwelling",
     "window"),
    # 熊本 0-8 の採光・換気の表にキッチンは無い（食堂・居間だけ）。熊本の扱いに合わせて採光の区分は入れない（例題の作り）。
    ("rK", "キッチン", [5460, 6370], FL1, "台所", "フローリング", "ビニルクロス", "ビニルクロス", CH, "none", ""),
    ("rHALL", "玄関・ホール", [3185, 8190], FL1, "玄関・廊下・階段", "フローリング", "ビニルクロス", "ビニルクロス", CH,
     "none", ""),
    ("rSEN", "洗面脱衣室", [6370, 7735], FL1, "洗面所", "塩ビ床材", "ビニルクロス", "ビニルクロス", CH, "none", "equipment"),
    ("rBATH", "浴室", [6370, 10010], FL1, "浴室", "システムバス", "システムバス", "システムバス", 2200, "none", "equipment"),
    ("rWC1", "トイレ", [5005, 9555], FL1, "便所", "塩ビ床材", "ビニルクロス", "ビニルクロス", CH, "none", "equipment"),
    ("rYO2", "洋室②8帖", [1820, 1820], FL2, "寝室", "フローリング", "ビニルクロス", "ビニルクロス", CH, "dwelling", "window"),
    ("rMAS", "主寝室10帖", [5460, 2275], FL2, "寝室", "フローリング", "ビニルクロス", "ビニルクロス", CH, "dwelling", "window"),
    ("rYO1", "洋室①6帖", [5460, 5915], FL2, "寝室", "フローリング", "ビニルクロス", "ビニルクロス", CH, "dwelling", "window"),
    # レーン sectab（2 回目の比べ 見3）：室名は熊本 0-6・0-8 のとおり（階は図名・表の階の欄が言う）。
    ("rWC2", "トイレ", [455, 4550], FL2, "便所", "塩ビ床材", "ビニルクロス", "ビニルクロス", CH, "none", "equipment"),
    ("rMONO2", "物入", [2275, 4095], FL2, "物入", "フローリング", "ビニルクロス", "ビニルクロス", CH, "none", ""),
    ("rHALL2", "ホール", [3185, 5915], FL2, "廊下・階段", "フローリング", "ビニルクロス", "ビニルクロス", CH, "none", ""),
]

# 水回り（docs/lanes/fixtures.md、LIXIL）：浴室 1,820 角に UB 1616、洗面に洗面化粧台 750・洗濯機パン、トイレ 2 か所、
# キッチン（熊本 0-6：食堂・居間との境のカウンターに流しとガスこんろ、長さ約 2,700）は壁付 I 型 2700。
FIXTURES = [
    ("lidea-1616", (6370, 10010, FL1), False),
    ("piara-750", (6950, 7680, FL1), False),
    ("pf-7464", (6950, 8650, FL1), False),
    ("satis-s", (5005, 10600, FL1), False),
    ("satis-s", (455, 3950, FL2), False),
    ("sierra-wall-2700", (5800, 4900, FL1), False),
]

# 敷地（熊本 0-4）：建物の西・東とも境界から 1,860、南 2,500、北は道路後退線まで 西側 1,480・東側 1,380。
# 辺の長さ 11.000／14.900／14.800 は熊本と同じ。北は 法42条2項道路（現況 3.8 m、中心から 2.0 m 後退）、西は里道。
SW_, SE_, NE_P, NW_P = [-1860, -2500, 0], [9140, -2500, 0], [9140, YN + 1380, 0], [-1860, YN + 1480, 0]
SITE_PTS = [SW_, SE_, NE_P, NW_P]
ROAD_CENTER_Y = YN + 1430 + 2000    # 後退線から 2,000（西 12,400・東 12,300 の中ほど）

# 接地外周と測点（熊本 0-4 の平均地盤面の式）：北の凹み（張り出しの西の 3.64 m と、主部の北の西の 2.275 m）は ±0、ほかは +400。
# 測点は頂点ごとなので、高さの変わる所に 10 mm の点を足した（熊本の「二重線＝+400」の境）。高さは基準（熊本の ±0）から。
CONTACT = [(0, 0, 400), (W, 0, 400), (W, YN, 400), (XA, YN, 400), (XA, YN - 10, 0), (XA, W, 0), (10, W, 0), (0, W, 400)]

DRAINAGE = {
    # 熊本 0-4・0-13：汚水・雑排水は東の通路を北へ、最終汚水桝から公共下水道へ。雨水は浸透桝 3 か所。位置は配置図の目視。
    "points": [
        {"kind": "sewage_basin", "at": [7870, 2000], "name": "No.1"},
        {"kind": "sewage_basin", "at": [7870, 5000], "name": "No.2"},
        {"kind": "sewage_basin", "at": [7870, 8500], "name": "No.3"},
        {"kind": "sewage_basin", "at": [7870, 11470], "name": "最終汚水桝"},
        {"kind": "public_basin", "at": [7870, 13300], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [8630, 11200], "name": "雨水浸透桝1"},
        {"kind": "rain_basin", "at": [-1350, -1900], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [8630, -1900], "name": "雨水浸透桝3"},
        # レーン rule13b（規則第1条の3 表一（い）配置図「…排出経路」）：竪樋は熊本の図で位置を読んでいないので例題の作り
        # （設計の選び）。浸透桝の近くの外壁の角 3 か所（南西・南東・北東）。
        {"kind": "downspout", "at": [-100, -100], "name": "1"},
        {"kind": "downspout", "at": [W + 100, -100], "name": "2"},
        {"kind": "downspout", "at": [W + 100, YN + 100], "name": "3"},
    ],
    "routes": [
        {"kind": "sewage", "points": [[7870, 2000], [7870, 5000], [7870, 8500], [7870, 11470], [7870, 13300]],
         "pipe": "VUφ100", "slope": "1/100"},
        {"kind": "rain", "points": [[8630, -1900], [8630, 11200]], "pipe": "VUφ100", "slope": "1/100"},
    ],
    "sewers": [{"points": [[-3000, ROAD_CENTER_Y], [10500, ROAD_CENTER_Y]], "label": "公共下水道（分流式・汚水）（架空）"}],
    "no_retaining_wall": True,
    # レーン rule13b：雨水の放流先（熊本 0-4・0-13 の「雨水は浸透桝 3 か所」）。
    "rain_outlet": "敷地内浸透（雨水浸透桝 3 か所）",
    "source": K + " 0-4 配置図・0-13 設備平面図（位置は目視）",
}

def road_y(x):
    """道路後退線（敷地の北の辺）の y。"""
    return round(NW_P[1] + (NE_P[1] - NW_P[1]) * (x - NW_P[0]) / (NE_P[0] - NW_P[0]))


# レーン exinput1：新しいフェンスは、ポーチの東の壁（X6）から東だけ。熊本 0-4 の図では、その西は玄関へ上がる段と「駐車場スペース」で、
# 道に開いている（前は端から端まで入れていて、玄関から道へ出られなかった）。
# 塀（bay-porch-fence-decisions.md 1：熊本の配置図どおり）：北の道路後退線の既存 CB 8 段 H1,600 を撤去してフェンス H1,500 を
# 既存 CB 2 段（H400、1 段 200）の上に。東の隣地境界の既存 CB 2 段（土圧は 2 段まで）。
FENCES = {"fences": [
    {"points": [[XB, road_y(XB)], NE_P[:2]], "structure": "cb_fence", "status": "new", "base_existing": True,
     "wall_height_mm": 400, "fence_height_mm": 1500, "name": "北 フェンス",
     "note": "既存 CB 2 段の上に H1,500 を新設。西は玄関の段と駐車場の口（塀なし）"},
    {"points": [NW_P[:2], NE_P[:2]], "structure": "reinforced_cb", "status": "remove", "wall_height_mm": 1600,
     "name": "北 既存 CB 8 段", "note": "現況 CB 8 段 H=1,600（現行基準に不適合）。完了までに撤去（玄関の段と駐車場の口の所は下の 2 段も）"},
    {"points": [SE_[:2], NE_P[:2]], "structure": "reinforced_cb", "status": "existing", "wall_height_mm": 400,
     "name": "東 既存 CB 2 段", "note": "土圧がかかるのは 2 段まで"}],
    "source": K + " 0-4 配置図・0-7 西側立面図"}

# 敷地内の通路と主な出入口（令第128条。排煙の無窓の居室があるので、令第127条で当たる。レーン exinput1）：玄関の扉からポーチと段を
# 通って北の道路まで、まっすぐ。有効幅 1,000 は例題の作り（ポーチの西の壁に当たらない幅。要る幅は 900）。
# 主な出入口は入れない：アプリが玄関の外の扉（AD2）を見つけて印を描く。
PASSAGE = {"passages": [{"points": [[2957.5, YE + 96], [2957.5, road_y(2957.5)]], "width_mm": 1000, "to": "road",
                         "note": "玄関ポーチと段を通る"}],
           "source": K + " 0-4 配置図（ポーチ・段の位置）。有効幅は例題の作り"}

# 外構（外構図・外構表。レーン exinput1）：位置は熊本 0-4 の「駐車場スペース」（±0 の所）と、ポーチの前の段（UP）。仕上げ・厚さ・台数は例題の作り。
EXTERIOR = {"works": [
    {"kind": "parking", "points": [[NW_P[0], W], [XA, W], [XA, road_y(XA)], NW_P[:2]], "status": "new", "cars": 1,
     "finish": "コンクリート直押え（例題の作り）", "thickness_mm": 120, "name": "駐車場スペース", "note": "道路と同じ高さ（±0）"},
    {"kind": "approach", "points": [[XA, YN], [XB, YN], [XB, road_y(XB)], [XA, road_y(XA)]], "status": "new",
     "finish": "300角磁器タイル（例題の作り）", "name": "玄関の段", "note": "道路 ±0 から建物の周り +400 へ上がる。段の数・寸法は未入力"}],
    "none": ["gate", "gate_post"],
    "source": K + " 0-4 配置図（位置は目視）"}

# 小屋裏物置（熊本 0-6・0-7）：2 階中央の上、3.64×1.82＝6.62 m²、最高の内法高さ 1,350、平均 1.10 m、可動ハシゴ。
ATTIC = {"items": [{"name": "小屋裏物置（ロフト）", "level": "木造架構 1 2FL", "outline": [[1820, 2730], [5460, 2730], [5460, 4550], [1820, 4550]],
                    "floor_z": PLATE, "h_max": 1350, "h_avg": 1100, "access": "ladder", "window_area_m2": 0}],
         "source": K + " 0-6 平面図・0-7 断面図"}

# 出窓（熊本 0-6・0-8・0-13：食堂・居間の東、窓台 FL+800（＞300）、出幅 外壁面より 300（＜500）、窓 1.1×0.7、出窓の天井 1.2 m）。
# 窓台の高さと窓の大きさは開口（OPENINGS の「食堂・居間 東 出窓」）のまま。形は熊本の図から確定できない（台形にも見える）ので、
# 正面の窓が熊本の採光の窓 1.1×0.7 と同じになる箱型にした（例題の作り）。屋根は出窓の下屋（既定）。
BAY = call("make_bay_window", {"host": E1, "at": [W, 3868], "z": FL1 + 800 + 350, "shape": "box", "depth": 300,
                               "name": "出窓（食堂・居間 東）"})

# 断面の位置（docs/437：熊本 0-7 の 1面・2面に合わせ、階段と小屋裏物置を切る）。熊本の 1面は折れた切り方なので、直線で
# A-A 東西：Y8.5 の少し南（y＝6,600、2 本目の段の歩行線の上。階段の段の形・2 階ホール・キッチン・洋室①）、
# B-B 南北：X5〜X6 の間（x＝4,095。玄関・ホール・キッチン・食堂居間・洋室①・主寝室・小屋裏物置。熊本の 2面と同じ並び）。
# 今のアプリは有効な断面を 1 つしか持てないので LATER（モジュールの説明）。形はレーン hdraw の入力に合わせた
# （set_section の drawing: true は、後の set_section でも図面一式に残る。並んだ順に A-A・B-B）。
# キッチン（熊本では全般換気の対象。example-h-final-compare §2 #11。採光の表には無い）は、hdraw の set_room_ventilation で
# 全般換気だけに入れる（採光の区分は「なし」のまま）。
LATER = [
    call("set_section", {"origin": [0, 6600, 0], "normal": [0, -1, 0], "name": "A-A", "drawing": True}),
    # レーン sectab（2 回目の比べ §3）：熊本 0-7 の 2面は西から東を見て北が左。アプリは −normal の向きに見るので [-1,0,0]。
    call("set_section", {"origin": [4095, 0, 0], "normal": [-1, 0, 0], "name": "B-B", "drawing": True}),
]


# ---- レーン layout1・calls1：間取り（layout_storey）-----------------------------------------------------------------
LISTS = True   # main() の --no-lists で False：機器・水回り・採光補正係数・段階の検査を 1 つずつの呼びにする

HALL1 = [[2730, 3640], [3640, 3640], [3640, 7280], [5460, 7280], [5460, 8190], [4550, 8190], [4550, 10010], [2275, 10010],
         [2275, 7280], [0, 7280], [0, 6370], [2730, 6370]]       # 玄関・ホール：階段のある帯、廊下、玄関、トイレの前（折れた形）
HALL2 = [[910, 3640], [1820, 3640], [1820, 4550], [2730, 4550], [2730, 3640], [3640, 3640], [3640, 7280], [0, 7280],
         [0, 5460], [910, 5460]]                                   # 2 階のホール：階段（吹抜けの上）を含む（階段の脇の壁は walls で足す）
RECT = {"rWA": [910, 0, 3640, 3640], "rOSH": [0, 1820, 910, 3640], "rTOKO": [0, 0, 910, 1820], "rNAN": [0, 3640, 2730, 5460],
        "rMONO": [0, 5460, 2730, 6370], "rLD": [3640, 0, W, 4550], "rK": [3640, 4550, W, W], "rHALL": {"points": HALL1},
        "rSEN": [5460, W, W, 9100], "rBATH": [5460, 9100, W, YN], "rWC1": [4550, 8190, 5460, YN],
        "rYO2": [0, 0, 3640, 3640], "rMAS": [3640, 0, W, 4550], "rYO1": [3640, 4550, W, W], "rWC2": [0, 3640, 910, 5460],
        "rMONO2": [1820, 3640, 2730, 4550], "rHALL2": {"points": HALL2}}


def op(name, side=None, to=None, at=None, sill=0, size=None, fit=None, no_fitting=False):
    """layout_storey の室の開口 1 つ。size があれば幅×高さと建具（fitting）、無ければ製品（sash）。"""
    d = {"name": name}
    if side:
        d["side"] = side
    if to:
        d["to"] = to
    if at is not None:
        d["at"] = at
    d["sill"] = sill
    if size:
        d.update({"width": size[0], "height": size[1], "fitting": fit})
    else:
        d["sash"] = fit
    if no_fitting:
        d["no_fitting"] = True
    return d


def mado(code, **kw):
    return dict(SASH_CHOICE, product=SASH + code)


# 室ごとの開口（熊本 0-6・0-8）。外壁は side（室のどの辺か）と at（南北の辺は x、東西の辺は y）、内壁は to（相手の室）と at。
OPEN_OF = {
    "rWA": [op("和室 南 掃出し", "south", at=1820, fit=mado("terrace-16018")),
            op("和室 入口", to="玄関・ホール", at=3185, size=(780, 2000), fit=SLIDE1)],
    "rOSH": [op("押入", to="和室6帖", at=2730, size=(1650, 1800), fit=SLIDE)],
    "rTOKO": [op("床の間", to="和室6帖", at=910, size=(1650, 2000), fit=OPEN, no_fitting=True)],
    "rNAN": [op("納戸 西", "west", at=5005, sill=1300, fit=mado("mado-07407")),
             op("納戸 入口", to="玄関・ホール", at=4095, fit=INTERIOR_DOOR)],
    "rMONO": [op("物入 入口", to="玄関・ホール", at=5915, fit=INTERIOR_DOOR)],
    "rLD": [op("食堂・居間 南 掃出し", "south", at=5460, fit=mado("terrace-16018")),
            # 出窓（熊本 0-6：FL+800、出幅 300、W1.1×H0.7）。開口を置いてから、保存の前に make_bay_window で出窓にする（BAY）。
            op("食堂・居間 東 出窓", "east", at=3868, sill=800, size=(1100, 700), fit={"type": "window"}),
            op("食堂・居間 入口", to="玄関・ホール", at=4095, fit=INTERIOR_DOOR),
            # キッチンと食堂・居間の境（熊本 0-6：X5〜X6 は通り抜け、X6〜X8 はカウンター。壁は無い）。室を分けるため、壁を立てて
            # 建具の無い開口を 2 つ開けた（例題の作り）。X6 のカウンターの端の壁で分かれるので、開口も 2 つ。
            op("キッチン－食堂・居間（通り抜け）", to="キッチン", at=4095, size=(700, 2000), fit=OPEN, no_fitting=True),
            op("キッチン－食堂・居間（カウンター）", to="キッチン", at=5500, size=(1600, 2000), fit=OPEN, no_fitting=True)],
    "rK": [op("勝手口", "east", at=5915, fit=BACK_DOOR),
           op("キッチン－洗面", to="洗面脱衣室", at=5915, fit=INTERIOR_DOOR)],
    "rHALL": [op("玄関", "north", at=2957.5, fit=ENTRANCE),
              op("ホール－洗面", to="洗面脱衣室", at=7735, fit=INTERIOR_DOOR)],
    "rSEN": [op("洗面 東", "east", at=8645, sill=1300, fit=mado("mado-07407"))],
    "rBATH": [op("浴室 入口", to="洗面脱衣室", at=6370, size=(700, 2000), fit=FOLD)],
    "rWC1": [op("トイレ 北", "north", at=5005, sill=1300, fit=mado("mado-06007")),
             op("トイレ 入口", to="玄関・ホール", at=5005, fit=INTERIOR_DOOR)],
    # 2階 外壁（熊本 0-8 の 2 階の窓の方位は §6 #7：平面の方位を採る）
    "rYO2": [op("洋室② 西", "west", at=2775, sill=1300, fit=mado("mado-15007")),
             op("洋室② 南", "south", at=1820, sill=1300, fit=mado("mado-15007")),
             op("洋室② 入口", to="ホール", at=3185, fit=INTERIOR_DOOR)],
    "rMAS": [op("主寝室 東", "east", at=2730, sill=1300, fit=mado("mado-15007")),
             op("主寝室 南 掃出し", "south", at=5460, fit=mado("terrace-16018")),
             op("主寝室 入口", to="ホール", at=4095, fit=INTERIOR_DOOR)],
    "rYO1": [op("洋室① 北", "north", at=6370, sill=1300, fit=mado("mado-15007")),
             op("洋室① 東", "east", at=5460, sill=1300, fit=mado("mado-15007")),
             op("洋室① 入口", to="ホール", at=5005, fit=INTERIOR_DOOR)],
    "rWC2": [op("トイレ（2階）西", "west", at=4550, sill=1300, fit=mado("mado-06007")),
             op("トイレ（2階）入口", to="ホール", at=5005, fit=INTERIOR_DOOR)],
    "rMONO2": [op("物入（2階）", to="ホール", at=2275, size=(780, 2000), fit=SLIDE)],
}


def finish_of(use, fl, wl, cl, ch):
    """set_room_finish の値（熊本 0-2 内部仕上表 2 の下地・巾木ほか。docs/lanes/sheetnotes.md）。"""
    finish = {"floor": fl, "wall": wl, "ceiling": cl, "ceiling_height": ch}
    if fl in ("フローリング", "スタイロ畳 55", "銘木貼地板", "塩ビ床材", "合板"):
        finish["floor_base"] = "構造用合板 24mm"
    # レーン sheets3（製図レビュー3 N-12・S-1）：熊本の図に無い巾木・廻り縁は例題の作り（設計の選び。法の値ではない）。
    finish.update({"フローリング": {"skirting": "木製巾木"}, "スタイロ畳 55": {"skirting": "畳寄せ"},
                   "銘木貼地板": {"skirting": "雑巾摺り"}, "塩ビ床材": {"skirting": "ソフト巾木 H60"},
                   "合板": {"skirting": "なし"}}.get(fl, {}))
    if wl == "ビニルクロス":
        finish["wall_base"] = "プラスターボード 12.5mm"
    elif wl == "合板":
        finish["wall_base"] = "なし"
    if cl == "ビニルクロス":
        finish["ceiling_base"] = "プラスターボード 9.5mm"
        finish["cornice"] = "木製廻り縁" if use == "和室" else "樹脂製廻り縁"
    elif cl == "合板":
        finish["ceiling_base"] = "なし"
        finish["cornice"] = "なし"
    # レーン hlast：建具の室内側の材料（使用建築材料表の行「建具」）。
    finish["fittings"] = "木製建具"
    return finish


# 換気（set_room_ventilation と同じ値）：浴室の換気扇、第3種換気の対象室（熊本 0-8）、キッチンの全般換気（熊本の対象）。
def ventilation_of(key):
    if key == "rBATH":
        return {"fan_m3h": 100, "fan_unit": "浴室換気乾燥暖房機（常時換気機能付）"}
    if key == "rK":
        return {"whole_house": "include"}
    fans = {"rLD": ("1階 第3種換気（トイレの排気機 80 m³/h）", 80), "rWA": ("1階 第3種換気（トイレの排気機 80 m³/h）", 80),
            "rYO1": ("2階 第3種換気（トイレの排気機 75 m³/h）", 75), "rYO2": ("2階 第3種換気（トイレの排気機 75 m³/h）", 75),
            "rMAS": ("2階 第3種換気（トイレの排気機 75 m³/h）", 75)}
    if key in fans:
        return {"fan_unit": fans[key][0], "fan_m3h": fans[key][1], "method": "type3", "air_pressure": "f3star",
                "capacity": "obvious", "capacity_basis": "壁付けの換気扇でダクトがほぼ無い（" + K + " 0-8）"}
    return None


def room_of(key):
    for k, name, at, base, use, fl, wl, cl, ch, kind, vent in ROOMS:
        if k == key:
            r = {"name": name, "use": use, "at": at, "finish": finish_of(use, fl, wl, cl, ch),
                 "daylight": {"kind": kind, "ventilation": vent}, "openings": OPEN_OF.get(key, [])}
            rect = RECT[key]
            r.update(rect if isinstance(rect, dict) else {"rect": rect})
            v = ventilation_of(key)
            if v:
                r["ventilation"] = v
            return r
    raise KeyError(key)


KEYS1 = ["rWA", "rOSH", "rTOKO", "rNAN", "rMONO", "rLD", "rK", "rHALL", "rSEN", "rBATH", "rWC1"]
KEYS2 = ["rYO2", "rMAS", "rYO1", "rWC2", "rMONO2", "rHALL2"]


def room_id(key):
    """layout_storey の答えの rooms（渡した順）から、室の id。"""
    return f"$l1.rooms.{KEYS1.index(key)}.id" if key in KEYS1 else f"$l2.rooms.{KEYS2.index(key)}.id"


def layout_calls(h1, h2):
    """1 階・2 階の壁・開口・室・仕上げ・採光の区分・換気を、階ごとに 1 呼びで（レーン layout1）。"""
    return [
        call("layout_storey", {"base": FL1, "height": h1, "exterior_type": "exterior_siding", "interior_type": "interior_board",
                               "split_at": [[W, W]],     # 東の外壁は主部（2 階の下）と張り出し（下屋の下）の 2 枚（屋根に合わせる所が違う）
                               "walls": [{"points": [[4550, 4550], [4550, 5460]]}],   # X6：カウンターの端の壁
                               "rooms": [room_of(k) for k in KEYS1]}, save="l1"),
        call("layout_storey", {"base": FL2, "height": h2, "exterior_type": "exterior_siding", "interior_type": "interior_board",
                               "walls": [{"points": [[910, 5460], [2275, 5460]]},      # Y7（階段の南）
                                         {"points": [[2275, 6370], [2275, W]]}],       # 階段の東
                               "rooms": [room_of(k) for k in KEYS2]}, save="l2"),
    ]


def lump_devices(calls):
    """機器の呼び（place_device とその後の change_device）を、続く物ごとに 1 つの place_device {devices} にする。"""
    out, group, by_save = [], [], {}

    def flush():
        if group:
            out.append(call("place_device", {"devices": list(group)}))
            group.clear()

    for c in calls:
        if c["tool"] == "place_device":
            item = dict(c["args"])
            group.append(item)
            if c.get("save"):
                by_save[c["save"]] = item
        elif c["tool"] == "change_device" and str(c["args"].get("id", "")).startswith("$") and \
                c["args"]["id"][1:].split(".")[0] in by_save:
            by_save[c["args"]["id"][1:].split(".")[0]].update({k: v for k, v in c["args"].items() if k != "id"})
        else:
            flush()
            out.append(c)
    flush()
    return out


def dev(kind, pos, air=None, note=None, mount=None, save=None):
    a = {"kind": kind, "position": pos}
    if air:
        a["airflow"] = air
    if note:
        a["note"] = note
    if mount:
        a["mount"] = mount
    return call("place_device", a, save=save)


def area_m2(pts) -> float:
    """面積（m²）を申請の紙の書き方で：小数第3位以下を切り捨て（熊本 0-1・0-5 の 69.14、レーン hlast：壁量計算表の床面積を
    計画概要と同じ値に。四捨五入の 69.15 が壁量計算表にだけ出ていた）。"""
    s = 0.0
    for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
        s += x0 * y1 - x1 * y0
    return math.floor(abs(s) / 2 / 1e4 + 1e-7) / 100


def wall(points, base, height, kind="interior_board", save=None):
    return call("create_wall", {"points": points, "type": kind, "base": base, "height": height}, save=save)


def build(path: str) -> list[dict]:
    h1, h2 = FL2 - FL1, PLATE - FL2
    c: list[dict] = [
        # 0. 通り芯（熊本 0-10：X1〜X9 と X3.5、Y1〜Y13 と Y10.5・Y11.5）
        call("create_grid", {"origin": [0, 0, 0], "x_spacings": [b - a for a, b in zip(GX, GX[1:])],
                             "y_spacings": [b - a for a, b in zip(GY, GY[1:])]}, save="grid"),
        # 通り芯の名前を熊本の書き方に（X3.5・X7.5・Y2.5・Y10.5）。架構を作る前なので、線は作り直しで良い。
        call("set_grid", {"grid": "$grid.grid", "x": [{"name": n, "position": v} for n, v in zip(NAMES_X, GX)],
                          "y": [{"name": n, "position": v} for n, v in zip(NAMES_Y, GY)]}),
        # 1. 架構
        call("generate_frame", {"system": "timber", "recipe": "post_beam_2storey", "inputs": FRAME_BASE, "preview": True},
             save="pv"),
        call("generate_frame", {"system": "timber", "recipe": "post_beam_2storey", "inputs": FRAME_BASE, "preview": False,
                                "expected_revision": "$pv.revision"}, save="frame"),
        call("get_levels"),
        # 2〜4. 間取り：壁（熊本 0-6・0-10）・開口・室・仕上げ・採光の区分・換気を、階ごとに 1 呼びで（layout_storey）。外周 1 階は
        #    主部と張り出し（下屋の下）の 2 枚に分ける（split_at）。内壁は 1 本の線に 1 枚（長い物から。docs/410）。
        *layout_calls(h1, h2),
    ]
    c += [
        # 5. 階段（熊本 0-6・0-7：折り返し、1階は Y8〜Y9 の帯を西へ、Y7〜Y8 を東へ戻って 2 階のホールへ。蹴上 210×14 段、
        #    有効幅 766、手すり。踏面 227.5 は形から出る値で比べる）。折り返しは 1 点まわり（間の直線なし）：2 本の歩行線の
        #    間を幅と同じ 780 にする（間を 910 にすると間に 130 の短い踏面が出る）。
        # レーン sectab（2 回目の比べ 作-2）：熊本 0-6 の 2 階の図で、西の折り返しは段の線の無い踊り場（回り段ではない）。
        # 踊り場 1 つ（turns landing）で、14 段の踏面 12 を 2 本の直線に 6 段ずつ：1,365 ÷ 6 ＝ 227.5（熊本 0-7 の踏面）。
        # 直線は踊り場の端（455＋390＝845）から 1,365 の x＝2,210 まで。
        call("create_stair", {"path": [[2210, 6830], [455, 6830], [455, 6050], [2210, 6050]], "base": FL1, "top": FL2,
                              "width": 780, "risers": 14, "turns": "landing", "handrail": "both"}),
        # 6. 屋根（熊本 0-4・0-6・0-7）：2 階は方形（寄棟を正方形に）、1 階は建築面積の外形に寄棟を描いて 2 階の形で切る（下屋）。
        #    勾配 4/10、軒の出 750。構成は化粧スレート（熊本 0-2）。
        call("create_roof", {"outline": [[0, 0], [W, 0], [W, W], [0, W]], "kind": "hip", "height": PLATE, "pitch": 4,
                             "eave": 750}, save="roof2"),
        call("create_roof", {"outline": ROOF1_MM, "kind": "hip", "height": FL2, "pitch": 4, "eave": 750}, save="roof1"),
        call("cut_roof_by_upper_storey", {"id": "$roof1.id"}, save="cut"),
        call("roof_info", {"id": "$roof1.id"}),
        call("fit_walls_to_roof", {"roof": "$roof2.id"}),
        call("fit_walls_to_roof", {"roof": "$roof1.id", "walls": [XA_, NE_, XB_, N1, E1N]}),
        call("set_roof_type", {"ids": ["$roof2.id", "$roof1.id"], "type": "slate"}),
        call("flash_roof", {"id": "$roof1.id"}, stop=False),
        # 6b. バルコニー（熊本 0-6：主寝室の南、X5〜X9、出 910、床 2FL−100、手すり FL+1,100）
        call("create_balcony", {"host": S2, "at": [5460, -455], "width": 3640, "depth": 910, "top": FL2 - 100,
                                "rail": "bars", "rail_height": 1100}),
        # 7. 架構を開口つき・筋かいつきで作り直す（docs/343）
        call("generate_frame", {"replace": "$frame.frame", "inputs": dict(FRAME_BASE, braces=braces(), columns=brace_columns(),
             opening_hosts=EXT_1 + EXT_2, omit_columns_in_openings=True), "preview": True}, save="pv2"),
        call("generate_frame", {"replace": "$frame.frame", "inputs": dict(FRAME_BASE, braces=braces(), columns=brace_columns(),
             opening_hosts=EXT_1 + EXT_2, omit_columns_in_openings=True), "preview": False,
             "expected_revision": "$pv2.apply.expected_revision"}, save="frame2"),
        # 8. 敷地（熊本 0-4 の形、横浜の地域：記録の「敷地の決め方」）
        call("create_polygon", {"points": SITE_PTS, "name": "敷地"}, save="site"),
        call("set_site_boundary", {"outline": "$site.id", "source": K + " 0-4 配置図の敷地の形（横浜に置いた架空の敷地）"}),
        # 境界標（レーン sheeteyes1）：道路との境の点は金属標、隣地どうしの点はコンクリート杭（架空の測量図の決め）。
        call("set_site_markers", {"points": [{"point": k, "marker": "metal" if k in (3, 4) else "concrete"} for k in (1, 2, 3, 4)],
                                  "source": "架空の測量（例題H の敷地の決め）"}),
        # 熊本 0-4 の方位は数値が無い（目視で図の上から東へ約 25°）。目視の値（記録）。
        call("set_site_north", {"angle": 25, "source": K + " 0-4 配置図の方位記号（目視）", "checked_on": "2026-12-06"}),
        call("set_site_road", {"start": NW_P, "end": NE_P, "kind": "法42条2項道路（市道、架空）", "width_m": 4.0,
                               "frontage_m": 11.0, "source": K + " 0-4（現況 3.8 m、中心線から 2.0 m 後退。後退後の幅）"}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "yokohama_1",
                                            "source": "例題H の敷地の決め（横浜市 第一種低層住居専用地域 50/100・第1種高度地区。架空の地番）"}),
        # 横浜市建築基準条例 第3条（がけ）：南の隣地は −1,600〜−1,700（熊本 0-4）。建物の周り +400 から 2.0〜2.1 m 下。
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "yes", "height_mm": 2100, "distance_mm": 2500,
                                    "side": "above", "measure": "none",
                                    "place": "南の隣地との境"},
                                    "source": K + " 0-4 配置図（南の隣地 −1,600・−1,700）"}),
        call("set_site_zone", {"zone": "residential", "source": "例題H の敷地の決め（第一種低層住居専用地域）"}),
        # 地区計画・建築協定（docs/406 その 13 の 2、docs/lanes/district.md §4）
        call("set_district_plan", {"status": "inside", "name": "栄長尾台地区地区計画（例題のために借りた値）", "subarea": "A地区", "ordinance": "横浜市地区計画の区域内における建築物等の制限に関する条例", "source": {"title": "横浜市地区計画の区域内における建築物等の制限に関する条例 別表第2・第6・第7・第10（栄長尾台地区 A地区）", "url": "https://cgi.city.yokohama.lg.jp/somu/reiki/reiki_honbun/g202RG00000907.html", "version": "2026.10.01 内容現在", "checked_on": "2026-12-07", "note": "例題のために実在の地区の値を借りた。この敷地（架空の地番）は実在の区域ではない"}, "items": {"use": {"text": "次に掲げる建築物以外のもの 1 住宅 2 住宅で事務所、店舗その他これらに類する用途を兼ねるもののうち令第130条の3に規定するもの 3 共同住宅 4 学校、図書館その他これらに類するもの 5 巡査派出所、公衆電話所その他これらに類する令第130条の4に規定する公益上必要なもの 6 前各号の建築物に附属するもの", "verdict": "ok"}, "min_site_area": {"m2": 150, "per_unit_m2": 75, "exempt_text": "公益上必要な建築物の敷地、居住者の共同の利便に供する建築物の敷地、土地区画整理法の換地処分・仮換地で全部を一の敷地として使用するもの"}, "wall_position": {"road_m": 1.0, "neighbor_m": 0.6, "exceptions": ["centerline_3m", "storage_2_3m_5m2", "carport_2_3m"]}, "max_height": "none", "max_coverage_pct": "none", "max_far_pct": "none", "fence": {"open_required": True, "road_only": True, "text": "生け垣、フェンスその他これらに類する開放性のあるもの(道路に面するものに限る。)"}}, "notification_only": [{"item": "形態又は意匠", "text": "1 建築物の屋根、外壁及び屋外広告物の色彩は、刺激的なものは用いないものとする。2 屋外広告物の大きさ及び形状は、景観に配慮したものとする。"}], "procedures": {"notification": "planned"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("create_polygon", {"points": [[p[0], p[1], 0] for p in CONTACT], "name": "接地外周"}, save="contact"),
        call("set_site_ground", {"outline": "$contact.id", "datum": "熊本 0-4 の ±0（道路側の低い所）",
                                 "source": K + " 0-4 配置図・平均地盤面の式",
                                 "samples": [list(p) for p in CONTACT], "datum_z": ROAD,
                                 # レーン calls1：建物との結び付きを同じ呼びで（前は画面の窓を ui_* の 5 手で操作していた）。
                                 # 接地外周の形と測点は上の値のとおりで確かめてある。
                                 "building": "$frame.frame", "confirm_building_placement": True}),
        call("set_site_drainage", DRAINAGE),
        call("set_site_fences", FENCES),
        call("set_site_passage", PASSAGE),
        call("set_exterior_works", EXTERIOR),
        call("set_vicinity_map", {"lat": 35.5560, "lon": 139.5310, "zoom": 16, "layer": "pale"}),
        # 延焼ライン：東・南・西（里道は法上の道路ではない＝隣地扱い）の境界と、北の道路の中心線。
        call("set_fire_spread_conditions", {"boundaries": [{"start": SE_, "end": NE_P}, {"start": SW_, "end": SE_},
                                                           {"start": NW_P, "end": SW_}],
                                            "parallel_road_confirmed": True, "source": K + " 0-4"}),
        # 高さ：一低層（道路斜線 1.25・適用距離 20 m、隣地斜線なし、絶対高さ 10 m）、横浜 第1種高度地区（北 5 m＋0.6）。
        # 道路斜線は道路の中心の高さ（熊本 ±0）から、後退距離はこのモデルの建物から道路境界までの最短 603（熊本 0-7 は 630）。
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": ROAD + 4000 * 1.25, "slope": 1.25, "width_m": 4,
                                                          "distance_m": 20, "setback_m": 0.603},
                                  "north_rise_m": 5, "district": True, "single_north_road": True,
                                  "boundaries": [[SE_, NE_P], [SW_, SE_], [NW_P, SW_]]}),
        # 9. 計画概要（熊本 0-1。建築主・地名は架空、横浜）
        call("set_project_outline", {"items": {
            "project_name": "例題H 新築工事（熊本県作成例の建物・架空）", "client": "架空 建築主H", "designer": "架空設計事務所",
            "supervisor": "架空設計事務所", "contractor": "未定", "structural_review": "not_required",
            "review_exception": "no", "energy_plan": "not_required", "address": "横浜市青葉区架空町8番1",
            # レーン hexample：熊本 0-1 の住居表示（熊本は地名地番と同じ形の伏字）。例題H の架空の地名で。
            "residence": "横浜市青葉区架空町8番1号",
            # 法22条区域は申請書 第三面 5「その他の区域、地域、地区又は街区」に書く（fire_zone の article22 と同じ決め。
            # 熊本 0-1 は「その他の指定 なし」＋防火地域「指定なし」で、法22条区域は 0-3 の欄の見出しにある）。
            "other_zones": "法第22条区域",
            "city_planning": "urbanization", "fire_zone": "article22", "main_use": "一戸建ての住宅", "use_code": "08010",
            "work_kind": "new", "structure": "木造", "structural_method": "specification", "start_date": "2027-06-01", "finish_date": "2027-12-20",
            "form_building_above": "2", "form_building_below": "0", "form_building_other": "0",
            "source": "例題H の敷地の決め（架空の登記事項証明書・都市計画図）",
            "form_supervisor_name": "架空 監理者H", "form_supervisor_grade": "first",
            "form_supervisor_authority": "国土交通大臣", "form_supervisor_number": "00008",
            "form_designer_name": "架空 設計者H", "form_designer_grade": "first",
            "form_designer_authority": "国土交通大臣", "form_designer_number": "00008",
            # docs/lanes/sheetnotes.md：電源周波数（横浜は 50 Hz。熊本 0-8 は 60 Hz＝土地の違い）と外部仕上げ（熊本 0-2 外部仕上表）。
            "power_frequency": "50",
            "ext_foundation": "鉄筋コンクリート造べた基礎",
            "ext_soffit": "繊維混入ケイ酸カルシウム板張 厚11mm（MN-8579）",
            "ext_fascia": "ケイ酸カルシウム板サイディング張り 厚12mm",
            "ext_gutter": "軒樋 塩ビ製 120角、縦樋 塩ビ製 φ50",
            "ext_shutter": "なし",
            "ext_porch": "300角タイル貼り",
            # レーン hexample：熊本 0-2 外部仕上表の「ベランダ」の行（下地だけが書いてある）。
            "ext_balcony": "床 T1構造用合板 厚12mm 二重張り下地",
            # レーン sitedraw：熊本 0-1 の都市計画の行（指定 50/100、高さ 10 m、外壁の後退 1.0 m、風致 指定なし）と設備概要。
            # 例題H の敷地の決め（§1）で熊本と同じ条件にした値。給湯は 0-12 のエコキュート（0-1 はガス給湯器、§6 #6）。
            "designated_coverage": "50", "designated_far": "100", "height_limit": "10", "wall_setback": "1.0",
            "scenic_district": "指定なし", "supply_water": "給水本管より", "supply_hot_water": "電気ヒートポンプ給湯機（エコキュート）より",
            "supply_drainage": "汚水雑排水〜下水道本管", "supply_gas": "厨房用〜都市ガス13A"}}),
        # 熊本 0-12・添付3：給湯はエコキュート（0-1 はガス給湯器。§6 #6 で 0-12 を採った）。
        call("set_equipment", {"items": [
            # レーン hlast（docs/406 その 16 の 2）：熊本 0-6 は品番を伏字（○○○-△△）にしているので、例題には架空の品番と書く。
            # レーン sheets3（製図レビュー3 E-3・S-1）：位置と制御方法は熊本の図に無いので例題の作り（設計の選び）。
            {"kind": "ventilation", "name": "壁付式第三種換気設備（センサー24換気）", "model": "架空の品番（例題）", "value": "0.5 回/h", "count": 2,
             "location": "トイレ（1階・2階）壁付け（給気口は各居室）", "control": "24時間連続運転", "source": K + " 0-8・0-12"},
            {"kind": "hot_water", "name": "電気ヒートポンプ給湯機（エコキュート）", "value": "JIS 効率 3.8", "location": "屋外 東側",
             "control": "リモコン（湯温・時間）", "source": K + " 0-12"},
            {"kind": "heating_cooling", "name": "ルームエアコン", "value": "エネルギー消費効率の区分（い）", "count": 5,
             "location": "各居室 壁掛け", "control": "リモコン（温度・運転モード）", "source": K + " 0-12"},
            {"kind": "lighting", "name": "LED 照明", "value": "非居室すべて LED", "location": "各室 天井",
             "control": "壁スイッチ（入切）。トイレ・玄関は人感センサー", "source": K + " 0-12"}]}),
        call("set_structural_materials", {"items": [
            {"role": "default", "material": "すぎ", "grade": "無等級", "source": K + " 0-2・0-3"},
            {"role": "sill", "material": "ひのき", "grade": "無等級", "source": K + " 0-2"},
            {"role": "floor_sheathing", "material": "構造用合板", "grade": "t24", "source": K + " 0-2"}]}),
        call("set_interior_materials", {"items": [
            {"name": n, "class": "exempt", "mark": m, "source": K + " 0-2",
             **({"fire": "quasi_noncombustible"} if n == "ビニルクロス" else {})} for n, m in (
                ("フローリング", "F☆☆☆☆"), ("ビニルクロス", "F☆☆☆☆"), ("塩ビ床材", "F☆☆☆☆"), ("スタイロ畳 55", "F☆☆☆☆"),
                ("合板", "F☆☆☆☆"), ("銘木貼地板", "F☆☆☆☆"), ("システムバス", "対象外"), ("木製建具", "F☆☆☆☆"))]}),
        call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-11-20",
                                       "soil": "砂質地盤（GL−0.5 m）", "allowable_kn_m2": 30,
                                       "basis": "SWS試験の結果から（熊本 0-3 の値）", "improvement": "なし", "frost_depth_mm": 0,
                                       "source": K + " 0-3"}),
        call("set_structural_specs", {"roofing": "住宅屋根用化粧スレート（彩色平型）葺き",
                                      "frame_method": "在来軸組構法（令46条）",
                                      "joints": "告示1460号 表(1)〜(3)による金物",
                                      "wall_base": "透湿防水シート・通気胴縁 18",
                                      "decay": "1階床組・柱・間柱 GL+1 m まで防腐防蟻、土壌処理", "source": K + " 0-2・0-3",
                                      # 熊本 0-3：基礎断熱工法・気密パッキン（docs/lanes/sheetnotes.md で入れられるようになった）。
                                      "underfloor_vent": "airtight", "rodent_guard": True,
                                      "rafter_tie": "ひねり金物 ST-15（たるき−軒桁）",
                                      "water_heater": "平12建告第1388号の構造方法に従い設置（貯湯タンクをアンカーボルトで固定）",
                                      "supply_pipe": "引込 硬質ポリ塩化ビニル管（VP）、敷地内 耐衝撃性硬質塩化ビニル管、住戸内 架橋ポリエチレン管",
                                      "drain_pipe": "硬質塩化ビニル製排水管 勾配 1/100 以上、コンクリート製桝・硬質塩化ビニル製桝"}),
        # 法22条区域：外壁は防火構造（窯業系サイディング 18、PC030BE-9201）、屋根は不燃（化粧スレート）。
        # レーン sheets3（製図レビュー3 S-5・S-1）：軒裏は熊本の図に無いので例題の作り（設計の選び）。外壁を野地板まで張り上げ、
        # 小屋裏と防火上有効に遮る納まり（告示1359号 第2 柱書き）。法22条区域なので軒裏の規定は掛からないが、立面図に明示する。
        call("set_fire_envelope", {"wall": "w_ho_siding", "eave": "e_shielded", "roof": "r_noncomb",
                                   "source": K + " 0-2・0-3。軒裏は " + F}),
    ]
    # 10. 設備（熊本 0-6：住警器 S＝光電式煙（和室・寝室 3・階段）、H＝定温式熱（キッチン）、第3種換気、火気使用室）
    c += [
        dev("heat_detector", [4455, 6080, C1], mount="ceiling"),            # キッチン
        dev("smoke_detector", [2210, 600 + 600, C1], mount="ceiling"),       # 和室
        dev("smoke_detector", [5490, 6840 - 300, C2], mount="ceiling"),      # 洋室①
        dev("smoke_detector", [1810, 1400, C2], mount="ceiling"),            # 洋室②
        dev("smoke_detector", [5450, 1400, C2], mount="ceiling"),            # 主寝室
        dev("smoke_detector", [3010, 6400, C2], mount="ceiling"),            # 階段の上（2階ホール）
        dev("cooking_appliance", [6680, 4900, FL1 + 850], note="ガスこんろ 都市ガス13A（熊本 0-6：Q＝8.6）", save="stove"),
        call("change_device", {"id": "$stove.id", "fuel": "city_gas", "heat": 8.6}),
        dev("range_hood", [6680, 4800, FL1 + 2100], [1, 0], "FL+2100", save="hood"),
        call("change_device", {"id": "$hood.id", "duct": "φ150 亜鉛鉄板（東の外壁へ。架空）"}),
        call("change_device", {"id": "$hood.id", "hood": "i", "flow_m3h": 611.0,
                               "flow_source": K + " 0-6（設置換気扇 611.0 m³/h。製品は熊本で ○○○-△△）"}),
        dev("supply_vent", [3300, 150, FL1 + 2100], [0, 1], "100φ"),          # 和室（熊本は床の間の西の壁。和室の南の壁に）
        dev("supply_vent", [W - 150, 1230, FL1 + 2100], [-1, 0], "100φ"),     # 食堂・居間
        dev("supply_vent", [W - 150, 6520, FL1 + 2100], [-1, 0], "100φ"),     # キッチン
        dev("supply_vent", [150, 580, FL2 + 2100], [1, 0], "100φ"),           # 洋室②
        dev("supply_vent", [W - 150, 6600, FL2 + 2100], [-1, 0], "100φ"),     # 洋室①
        dev("supply_vent", [W - 150, 1495, FL2 + 2100], [-1, 0], "100φ"),     # 主寝室
        dev("exhaust_fan", [4910, YN - 150, FL1 + 2200], [0, 1], "24h 100φ 80 m³/h"),   # 1階トイレ
        dev("exhaust_fan", [455, 4300, FL2 + 2100], [-1, 0], "24h 100φ 75 m³/h"),       # 2階トイレ（西）
        dev("undercut", [3185, 3640, FL1 + 100], [0, 1]),     # 和室 → ホール
        dev("undercut", [3640, 4095, FL1 + 100], [-1, 0]),    # 食堂・居間 → ホール
        dev("undercut", [5460, 7735, FL1 + 100], [-1, 0]),    # 洗面 → ホール
        dev("undercut", [5005, 8190, FL1 + 100], [0, 1]),     # ホール → トイレ
        dev("undercut", [3185, 3640, FL2 + 100], [0, 1]),     # 洋室② → ホール
        dev("undercut", [3640, 4095, FL2 + 100], [-1, 0]),    # 主寝室 → ホール
        dev("undercut", [3640, 5005, FL2 + 100], [-1, 0]),    # 洋室① → ホール
        dev("undercut", [910, 5005, FL2 + 100], [-1, 0]),     # ホール → トイレ
        dev("floor_hatch", [5460, 6025, FL1]),
        dev("water_heater", [W + 500, 8000, 0]),
    ]
    c += [call("place_fixture", {"product": p, "position": list(pos), **({"mirrored": True} if m else {})})
          for p, pos, m in FIXTURES]
    # 10c. 設備図（docs/lanes/mep1.md、規則1条の3 第4項 表一（五）（十））。熊本 0-1・0-13：給水 VP20A、量水器は北東、都市ガス
    # 13A（厨房用）、電力・弱電は架空引込で受電点は西。位置は目視の概略、ほかの値は架空（例題）。2 階の便所は排水立て管（PS）へ。
    MEP_K = K + " 0-1・0-13（位置は目視）"
    MEP_F = "架空（例題）"
    c += [
        dev("water_meter", [7300, 12500, 0], note="20A（" + MEP_K + "）"),
        dev("stop_valve", [7000, 12100, 0], note="20A（架空）"),
        dev("service_point", [-400, 6000, FL2 + 1700], note="電力・弱電 架空引込（" + MEP_K + "）"),
        dev("power_meter", [-400, 6500, FL1 + 1500]),
        dev("distribution_board", [1200, 7000, FL1 + 1800], note="（架空）"),
        dev("drain_stack", [455, 3400, FL1], note="PS1（架空）"),
        dev("vent_pipe", [7100, 9300, FL1], note="VP50（架空）"),
        dev("vent_pipe", [455, 3200, FL2], note="伸頂通気 VP50（架空）"),
        dev("gas_meter", [W + 300, 5200, 0], note="都市ガス 13A（" + MEP_K + "）"),
        dev("gas_cock", [6680, 5150, FL1 + 600]),
        call("set_pipe_materials", {"rows": [
            {"system": "service", "place": "屋外埋設", "material": "硬質ポリ塩化ビニル管（VP）", "diameter": "20A", "source": MEP_K},
            # 敷地内の給水管は HIVP（2026-12-22 の回答。仕様表と同じ）。呼び径は決まっていないので入れない（未入力）。
            {"system": "water", "place": "屋外埋設（敷地内）", "material": "耐衝撃性硬質塩化ビニル管（HIVP）", "source": K + " 0-2・0-3"},
            {"system": "water", "place": "床下・壁内", "material": "架橋ポリエチレン管", "diameter": "13・16A",
             "measure": "保温材付き（防露）", "source": MEP_F},
            {"system": "hot_water", "place": "床下・壁内", "material": "架橋ポリエチレン管", "diameter": "13・16A",
             "measure": "保温材付き", "source": MEP_F},
            {"system": "drain", "place": "屋外埋設", "material": "硬質ポリ塩化ビニル管（VU）", "diameter": "100φ", "source": K + " 0-4"},
            {"system": "drain", "place": "床下・PS", "material": "硬質ポリ塩化ビニル管（VP）", "diameter": "40・50・75φ", "source": MEP_F},
            {"system": "vent", "place": "PS・壁内", "material": "硬質ポリ塩化ビニル管（VP）", "diameter": "50φ", "source": MEP_F},
            {"system": "gas", "place": "屋外・床下", "material": "ガス用ポリエチレン管・フレキ管（都市ガス 13A、ガス事業者の指定品）",
             "source": MEP_F}]}),
        call("set_plumbing_spec", {"items": {
            "corrosion": "地中埋設の金属管なし（樹脂管）（架空：例題）",
            "safety_device": "給湯機（エコキュート）の逃し弁・減圧弁（製品の標準）（架空：例題）",
            "backflow": "水栓は有効な吐水口空間を確保する（架空：例題）",
            "freeze": "屋外露出部の給水管に保温材を巻く（架空：例題）",
            "tank_rust": "該当なし（給水タンクを設けない直結給水のため）（架空：例題）",
            "water_hammer": "給水管にはウォーターハンマー防止措置を行う（水撃防止器）（架空：例題）",
            "gas_joint": "ねじ接合（ガス事業者の施工）（架空：例題）",
            "gas_overflow": "マイコンメーター（ガスメーター）による（架空：例題）",
            "trap": "器具トラップの封水深 50〜100 mm（製品）（架空：例題）"}}),
        call("set_electrical_service", {"supply": "単相3線式 100V/200V（架空）", "service": "架空引込み", "source": MEP_K}),
        # 段 2：経路の案（器具・メーター・ますのつながりから。直交・床下・勾配なし）と、排水の算出の基準。政令・告示
        # （令129条の2の4、昭50建告1597号）に管径・勾配の数値が無いので、基準は人が採る物。ここは架空の仮の値。
        # レーン sheets3（製図レビュー3 S-1）：排水管の勾配は例題の作り（設計の選び。下の仮の基準の 100φ の値）。
        call("apply_pipe_routes", {"drain_slope": "1/50"}),
        call("set_drain_basis", {"name": "例題の仮の基準（架空。実際は申請先・自治体の排水設備の指針による）", "source": MEP_F,
                                 "slopes": [{"max_diameter": 75, "min_slope": "1/50"}, {"max_diameter": 150, "min_slope": "1/100"}]}),
        call("list_pipe_runs", stop=False),
        call("mep_review", stop=False),
    ]
    # 11. 開口の採光・換気・省エネ
    # 室ごとの換気（浴室の換気扇・第3種換気の対象室・キッチンの全般換気）は、間取りの呼び（layout_storey の rooms）に入れた。
    # 採光補正係数（熊本 0-8 の式と値。隣地境界までの距離は熊本と同じ敷地の形なので同じ）。2 階は上限 3.0。
    for host, idx, f, basis in ((S1, [1], 0.97, "0-8：6×1.75/4.42−1.4"), (S1, [2], 1.03, "0-8：6×1.75/4.31−1.4（バルコニー先端から）"),
                                (E1, [1], 0.35, "0-8：6×1.1/3.76−1.4（換気 1.1×0.7×1/2）"),
                                (W2, [1], 3.0, "0-8：上限"), (N2, [1], 3.0, "0-8：上限"), (E2, [1, 2], 3.0, "0-8：上限"),
                                (S2, [1, 2], 3.0, "0-8：上限")):
        args = {"host": host, "openings": idx, "factor": f, "basis": K + " " + basis}
        if host == E1:
            args["ventilation_m2"] = 0.385   # 出窓の仮の開口（製品が無いので換気の面積を入れる。熊本 0-8 の 0.38）
        c.append(call("set_opening_daylight", args))
    # 係数はこのモデルの寸法から出し直す（熊本の値は軒・バルコニーの出が違い、3 か所で大きすぎた。換気の面積は上の入力のまま）。
    c.append(call("apply_daylight_factors", {}))
    # 製品の無い外壁の開口（出窓の仮の開口）：熊本 0-12 の ② 金属製建具 Low-E 二重複層 A6 日射取得型 U=4.1 η=0.51。
    c.append(call("set_opening_performance", {"host": E1, "openings": [1], "u_value": 4.1, "glass": "Low-E 二重複層 A6（日射取得型）",
                                              "source": K + " 0-12", "solar_gain": 0.51}))
    # 12. 壁量・基礎・省エネ
    floors = [
        # レーン gridframe：熊本は表計算ツール（日本住宅・木材技術センター ver1.3、添付2）の「階の床面積に乗ずる数値」
        # 1階 35・2階 23 を使う。その値を直に入れる（lw_cm_m2 と出典 lw_source）。Σw の逆算は止めた。
        # 1 階の北の側端（2 階が載らない）は熊本 0-11 の平屋扱いの係数 17 を lean_to_cm_m2 に。
        {"id": "1", "name": "1階", "area_m2": area_m2(L_MM), "lw_cm_m2": 35, "lw_source": LW_SOURCE, "lean_to_cm_m2": 17, "lean_to_source": K + " 0-11",
        # 見付面積は、このモデルの見付面積算定図の区画の和（熊本 0-10 表2 は 49.78・39.76、2 階 17.51・17.51 で、軒の出の違いだけ小さい）。
         "wind_x_m2": 52.34, "wind_y_m2": 41.53,
         "walls_complete": True, "plan": {"x": [0, W], "y": [0, YN]}, "side_areas_m2": "$frame.first_floor.side_areas_m2",
         # レーン hlast：柱の小径の Wd（告示1349号）。熊本 添付2 の表計算ツール「床面積当たりの荷重（柱の小径用）」の外周柱の値
         # （内部柱 3.323 より大きい方。アプリの入力は階に 1 つ）。
         "wd_n_m2": 4628, "wd_source": WD_SOURCE},
        {"id": "2", "name": "2階", "area_m2": area_m2([(0, 0), (W, 0), (W, W), (0, W)]), "lw_cm_m2": 23, "lw_source": LW_SOURCE, "wind_x_m2": 18.64, "wind_y_m2": 18.58,
         "walls_complete": True, "plan": {"x": [0, W], "y": [0, W]},
         "wd_n_m2": 1627, "wd_source": WD_SOURCE},   # 2 階 外周柱 1.627 kN/m²（内部柱 1.202）
    ]
    mat = {"type": "mat", "frame": "$frame.frame", "stem_width": 150, "stem_height": 600, "slab_thickness": 180, "edge_depth": 200,
           "passages": [{"at": [3640, 5005], "width": 600}],
           "earth_floors": [{"outline": [[XA, 8645], [XB, 8645], [XB, YE], [XA, YE]], "top_z": FL1 - 180, "thickness": 150,
                             "room": room_id("rHALL")}]}
    rebar = {"rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1},
                       "vertical": {"bar": "D10", "pitch": 300, "hook": True}, "web": {"bar": "D10", "count": 1},
                       "slab": {"bar": "D13", "pitch": 300, "both_ways": True, "layers": 2},
                       "grade": "SD295", "concrete_fc": 24, "slump": 18,
                       # レーン hlast（docs/406 その 16 の 1）：熊本の図にかぶり厚さの値が無いので、令第79条の最低の値（土に接する
                       # 立上り 4 cm・基礎 6 cm。e-Gov 法令 API 2026-12-08 で条文を読んだ）。
                       "cover_stem": 40, "cover_base": 60,
                       "source": K + " 0-3 基礎断面詳細図。かぶり厚さは建築基準法施行令 第79条第1項の最低の値（布基礎の立上り 4 cm・"
                                     "基礎 6 cm。e-Gov 2026-12-08 確認。熊本の図に値が無い：例題の作り）"},
             "passages": [{"at": [3640, 5005], "width": 600,
                           "reinforcement": {"bar": "D13", "extend": 550, "diagonal": "D10", "anchorage": 400}}]}
    c += [
        call("set_wall_calculation", {"inputs": {"height_m": 8.005, "co_designated": False, "wind_coefficient_cm_m2": 50,
                                                 "input_basis": "見付面積は見付面積算定図の区画の和。床面積に乗ずる数値は 0-10 表2・添付2 の 35・23（入力の値）",
                                                 "floors": floors,
                                                 "walls": wall_rows(),
                                                 # レーン colsize（docs/406 その 19）：柱の小径は熊本の表計算ツールと同じ第2項
                                                 # （告示1349号 第一第2項、国住指第147号の座屈の式）。Ae 5 m²・すぎ 無等級 Fc 17.7 は
                                                 # ツールの前提（2-1）。Fc もツールの値として出典つきで入れる（告示1452号 第五号 すぎの
                                                 # 無等級材の Fc と同じ値。構造材料の入力 すぎ 無等級 から出る値とも同じ）。
                                                 "column_size": {"route": "actual_load", "ae_m2": 5, "ae_source": COLUMN_SOURCE,
                                                                 "fc_n_mm2": 17.7, "fc_source": COLUMN_SOURCE}}}),
        call("set_attic_storages", ATTIC),
        # 玄関の土間（熊本 0-7：FL−180）。玄関の扉の内の X3.5〜X6・Y10.5〜Y12（框の線、熊本 0-6）。厚さ 150 は例題の作り。
        call("make_earth_floor", {"room": room_id("rHALL"), "outline": [[XA, 8645], [XB, 8645], [XB, YE], [XA, YE]],
                                  "floor_offset": -180, "thickness": 150, "finish": "300角磁器タイル（例題の作り）"}, save="doma"),
        # 基礎より先に土間にする（べた基礎を後で作る。基礎の土間コンクリートは earth_floors で同じ範囲を渡す）。
        # 熊本 0-3：鉄筋コンクリート造べた基礎。立上り 150、地上高さ 450、根入れ 300、底盤 150（立上りは底盤の上 600）。
        call("generate_foundation", {"inputs": mat, "preview": True}, save="fd"),
        call("generate_foundation", {"inputs": mat, "preview": False, "expected_revision": "$fd.revision"}, save="fdA"),
        call("generate_foundation", {"replace": "$fdA.foundation", "preview": True, "inputs": dict(mat, **rebar)}, save="fdR"),
        call("generate_foundation", {"replace": "$fdA.foundation", "preview": False, "expected_revision": "$fdR.revision",
                                     "inputs": dict(mat, **rebar)}, save="fdB"),
        # レーン examplefix2：Y9 通りの人通口は土台の継手にふさがれる。基礎が書き留めた所を、作り直す架構の継手がよけ、もう一度作る基礎がそこへ置く。
        call("generate_frame", {"replace": "$frame.frame", "inputs": {}, "preview": True}, save="frJ"),
        call("generate_frame", {"replace": "$frame.frame", "inputs": {}, "preview": False, "expected_revision": "$frJ.apply.expected_revision"}),
        call("generate_foundation", {"replace": "$fdB.foundation", "inputs": {}, "preview": True}, save="fdJ"),
        call("generate_foundation", {"replace": "$fdB.foundation", "inputs": {}, "preview": False, "expected_revision": "$fdJ.apply.expected_revision"}),
        call("foundation_ground_table", stop=False),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700,
                                                       "load_kn": 9.0, "source": F}], "use": "鋼製束（架空）"}),
        # 荷重（令84条の行・仕上げの重さ）は熊本に値が無いので入れない（下屋は 0-11 の係数 17 を直に入れた）。
        call("set_beam_timber", {"roles": {"default": {"row": "ungraded/sugi"}}}),   # 熊本 0-2：杉 無等級
        # 省エネ：仕様基準、地域区分 6（横浜。熊本は 7）。
        call("set_energy_route", {"route": "spec", "region": 6, "source": "例題H の敷地の決め（横浜市＝6 地域）"}),
        call("set_insulation", {"ids": EXT_1 + EXT_2, "material": "高性能グラスウール 14K", "thickness_mm": 95,
                                "conductivity": 0.038, "placement": "fill", "source": K + " 0-12（R=2.5）"}),
        call("set_insulation", {"ids": ["$roof2.id", "$roof1.id"], "material": "高性能グラスウール 14K 95＋95", "thickness_mm": 190,
                                "conductivity": 0.038, "placement": "fill", "source": K + " 0-12（屋根断熱 R=5.0）"}),
        # 基礎断熱（熊本 0-12：外周、押出法ポリスチレンフォーム 3種bA 50、R=1.8。熊本の字は「ポリエチレン」：§3 の読み）。
        call("envelope_inputs", save="env"),
        call("set_insulation", {"ids": ["$env.foundation.stem"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 50,
                                "conductivity": 0.028, "placement": "inside", "source": K + " 0-12（R=1.8）"}, stop=False),
        call("set_envelope_inputs", {"items": [{"id": "$env.foundation.stem", "foundation": "whole"}]}, stop=False),
        # ポーチ（熊本 0-6・0-2：寄り付き、X3.5〜X6、奥行 910、300 角タイル、段あり）。
        call("make_porch", {"at": [2957.5, YE], "shift": 2957.5 - (XA + XB) / 2, "type": "recessed", "width": XB - XA, "depth": YN - YE,
                            "recess": {"width": XB - XA, "depth": YN - YE}, "finish": "300角磁器タイル"}, save="porch"),
        call("porches", stop=False),
        # 勝手口の外の段（katteguchi-decisions.md 3：地面の段）
        call("make_porch", {"at": [W, 5915], "type": "ground"}, stop=False),
        call("select", {"ids": []}, stop=False),
        call("pin_to_grid", stop=False),
        BAY,
        call("bay_windows", stop=False),
        call("save", {"path": path, "replace": True}),
    ]
    return regroup(c) if LISTS else c


def regroup(calls):
    """同じ種類の呼びを 1 つの呼びにまとめる（順序に依らない物だけ：機器・水回り・採光補正係数）。1 つずつの形は --no-lists。"""
    out, devs, fixs, days = [], [], [], []
    pos = {}
    for c in calls:
        t = c["tool"]
        bucket = {"place_device": devs, "change_device": devs, "place_fixture": fixs, "set_opening_daylight": days}.get(t)
        if bucket is None:
            out.append(c)
            continue
        key = "dev" if bucket is devs else t
        if key not in pos:
            pos[key] = len(out)
            out.append(None)
        bucket.append(c)
    out[pos["dev"]] = lump_devices(devs)[0]
    out[pos["place_fixture"]] = call("place_fixture", {"fixtures": [c["args"] for c in fixs]})
    out[pos["set_opening_daylight"]] = call("set_opening_daylight", {"items": [c["args"] for c in days]})
    return out


# レーン light1（docs/lanes/light1.md）：--lighting の時だけ。室ごとの案（room_device_proposal と同じ物）を 1 呼びで置き、
# 電灯・コンセント図を図面一式（全部）の最後に入れる。数・高さは目安のまま（熊本の図には無い）＝例題の作り。申請図は変わらない。
LIGHTING_ROOMS = ["和室6帖", "納戸", "食堂・居間", "キッチン", "玄関・ホール", "洗面脱衣室", "浴室", "1FL トイレ",
                  "洋室②8帖", "主寝室10帖", "洋室①6帖", "2FL トイレ", "ホール"]


def lighting() -> list[dict]:
    return [call("apply_room_devices", {"rooms": [{"room": r} for r in LIGHTING_ROOMS]}, save="lighting"),
            call("set_drawing_choices", {"electrical_plans": "on"})]


def checks() -> list[dict]:
    """段階 1〜12 と図面一式（render_drawing_set・check_drawing_set）。"""
    return ([call("earth_floors", stop=False), call("attic_storages", stop=False), call("area_table", stop=False),
             call("check_upper_column_beams", stop=False), call("room_opening_inputs", stop=False),
             call("check_wall_quantity", stop=False), call("envelope_performance", stop=False)] +
            ([call("permit_checks", {"stages": list(range(1, 13))}, stop=False)] if LISTS else
             [call("permit_checks", {"stage": s}, stop=False) for s in range(1, 13)]) +
            [call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False)])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--save-to", default="{example_h}")
    ap.add_argument("--out", default=str(Path(__file__).with_name("example_h_calls.json")))
    ap.add_argument("--keep-going", action="store_true", help="失敗しても次へ進む（作り直しの調べ用）")
    ap.add_argument("--without-later", action="store_true",
                    help="断面 2 面・キッチンの全般換気（hdraw の後に入った 3 手）を入れない（前の台本と比べる時だけ）")
    ap.add_argument("--no-lists", action="store_true",
                    help="機器・水回り・採光補正係数・段階の検査を 1 つずつの呼びにする（レーン calls1 の前の形。数え比べ用）")
    ap.add_argument("--lighting", action="store_true",
                    help="照明・スイッチ・コンセント・エアコンを室ごとの案で置き、電灯・コンセント図を図面一式（全部）に入れる（レーン light1）")
    a = ap.parse_args()
    global LISTS
    LISTS = not a.no_lists
    body = build(a.save_to)
    if not a.without_later:
        body[-1:-1] = LATER
    if a.lighting:
        body[-1:-1] = lighting()
    calls = body + checks() + [call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    if a.keep_going:
        for c in calls:
            c["stop_on_error"] = False
    Path(a.out).write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(a.out, len(calls))


if __name__ == "__main__":
    main()
