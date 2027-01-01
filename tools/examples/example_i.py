"""例題I（docs/lanes/exi.md）：庄原市「刈屋口公営住宅改築工事（2工区）」A タイプの 1 棟（⑦区画、木造平屋 43.68 m²、
べた基礎＋小口径鋼管杭、新3号）の台本を、MCP のコマンドの列（JSON）として書き出す。例題H（example_h.py）と同じ作り。

    python tools/examples/example_i.py [--save-to <保存先 .sbr>] [--out calls.json] [--keep-going]

書き出した JSON は tools/handson/mcpcall.py で流す（example_h.py と同じ）：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_i_calls.json --full --var example_i=<保存先 .sbr>

元の資料：庄原市の工事の発注図（設計図書）。確認申請の図書ではないので、図にある値を例題の入力としてだけ使う
（SketchBRep の法令の値には使わない）。出典は「庄原 A-14」（図番）のように書く。
- 入力は原図の値だけ。原図に無い値は「例題の作り」として決め、出典の欄にそう書いた（理由も）。
- 読めない値は推測しない（入れない＝未入力のまま、アプリがそう言うかを見る）。
  例：敷地の標高（積雪の式に要る）、真北の数値、道路の種別、杭の支持層・許容支持力、窓の U 値、洋室5.5 の西の窓の採光補正係数。
- 原図の中の食い違い（共有ノート example-i-source.md §8）は、どちらを採ったかを出典に書いた。
  杭の本数は杭位置図の黒丸 25 本を位置に、表の 27 本を count_spec に入れた（アプリは「要確認」と言うはず）。
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

S = "庄原市 刈屋口公営住宅改築工事（2工区）A タイプ ⑦～⑧ 発注図"   # 出典の頭。後ろに図番を付ける
F = "例題I の作り（原図に値が無い所）"
# 通り芯（庄原 S-5〜S-8・A-14）：X は ①0・②1,820・③2,730・⑤3,880・⑥5,700（④は図ごとに読みが合わない：
# example-i-source.md §4.1。名前は付けない）。Y は Ⓐ0〜Ⓘ8,645。
# 筋かいの端のための線（S-6・S-7 の柱間 910）と、下駄箱の壁の線 X 2,490（A-14 の北の寸法 2,490・1,390・1,820）は、
# 柱を自動で立てない通り芯（secondary_axes）にした。名前は例題の作り（1a・5a・Aa〜Ac・2b）。
GX = [0, 910, 1820, 2490, 2730, 3880, 4790, 5700]
GY = [0, 910, 1820, 2730, 3185, 3640, 4095, 4550, 5460, 6370, 7280, 8645]
NAMES_X = ["1", "1a", "2", "2b", "3", "5", "5a", "6"]
NAMES_Y = ["A", "Aa", "Ab", "Ac", "B", "C", "D", "E", "F", "G", "H", "I"]
HALF_X, HALF_Y = [910, 2490, 4790], [910, 1820, 2730]
W, D = 5700, 7280            # 主部（庄原 A-14・A-16 ①）
XB, YN = 3880, 8645          # 浴室の張り出し X 3,880〜5,700 × Y 7,280〜8,645（A-16 ②）
# 高さ（庄原 A-17・S-6）：Z=0 は GL（原図の ±0）。基礎天端 GL+400、土台 105、1FL GL+565、軒高（西の桁の上）GL+3,460。
FL1 = 565
PLATE = 3460
CH = 2400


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


# 1階の外形（主部＋浴室の張り出し。庄原 A-16 建物丈量図 ①・②）。ポーチ・スロープ（A：屋根の下の外部）は床に入れない。
L_OUTLINE = [[gi(0), gj(0)], [gi(W), gj(0)], [gi(W), gj(YN)], [gi(XB), gj(YN)], [gi(XB), gj(D)], [gi(0), gj(D)]]
L_MM = [[GX[i], GY[j]] for i, j in L_OUTLINE]
# 屋根（庄原 A-15・A-16・A-17）：片流れ 2/10、西が低い。主部・浴室・ポーチ・スロープの上を 1 枚で覆う（X 0〜5,700 × Y 0〜8,645）。
ROOF_MM = [[0, 0], [W, 0], [W, YN], [0, YN]]

# 耐力壁（庄原 S-6・S-7・S-8）：筋かい 45×90 シングル（倍率 2.0）だけ。1 本 1 区間（910）。
# Y 方向の 6 本は元資料メモで「付近・目視」だった。S-7 の軸組図を拡大して柱の位置を読み直した（記録 §2）：
#   4 通（X 2,730）は Y 0〜910 と Y 1,820〜2,730（メモの 2,275〜3,185 ではない）、6 通は Y 0〜910・2,730〜3,640・
#   3,640〜4,550・6,370〜7,280、1 通は Y 0〜910・6,370〜7,280。
BRACES = [
    # X 方向（Y の通り）
    ((0, 0), (910, 0)), ((4790, 0), (5700, 0)),                          # Ⓐ通（S-6 A通、S-8 41-42・45-46）
    ((0, 4095), (910, 4095)), ((910, 4095), (1820, 4095)),               # Ⓓ通（S-6 D通、S-8 25-26-27）
    ((3880, 5460), (4790, 5460)), ((4790, 5460), (5700, 5460)),          # Ⓕ通（S-6 F通、S-8 19-20-21）
    ((0, 7280), (910, 7280)), ((910, 7280), (1820, 7280)),               # Ⓗ通（S-6 H通、S-8 7-8-9）
    ((3880, 8645), (4790, 8645)), ((4790, 8645), (5700, 8645)),          # Ⓘ通（S-6 I通、S-8 3-4-5）
    # Y 方向（X の通り）
    ((0, 0), (0, 910)), ((0, 6370), (0, 7280)),                          # 1 通（S-7、S-8 38-41・7-14）
    ((2730, 0), (2730, 910)), ((2730, 1820), (2730, 2730)),              # 4 通＝X 2,730（S-7、S-8 39-43・35-37）
    ((5700, 0), (5700, 910)), ((5700, 2730), (5700, 3640)),              # 6 通（S-7、S-8 40-46・30-36）
    ((5700, 3640), (5700, 4550)), ((5700, 6370), (5700, 7280)),          # 6 通（S-8 24-30・13-17）
]


def braces():
    return [{"storey": 1, "from": [gi(a[0]), gj(a[1])], "to": [gi(b[0]), gj(b[1])]} for a, b in BRACES]


def brace_columns():
    """筋かいの両端の柱（内部の通りと、柱を自動で立てない線の上）。"""
    points = []
    for a, b in BRACES:
        for p in (a, b):
            q = {"at": [gi(p[0]), gj(p[1])], "storey": 1}
            if q not in points:
                points.append(q)
    return points


def wall_rows():
    """壁量の入力（set_wall_calculation の walls）：筋かいと同じ柱間。高さは横架材間距離 2,690（庄原 A-17・S-6）。"""
    rows = []
    for a, b in BRACES:
        d = "X" if a[1] == b[1] else "Y"
        rows.append({"id": f"w{len(rows) + 1}", "floor": "1", "direction": d, "spec": "brace_45x90",
                     "start": list(a), "end": list(b), "height_mm": 2690, "verified": True})
    return rows


FRAME_BASE = {
    "grid": "$grid.grid", "storeys": 1, "roof": "shed", "ridge_axis": "y",
    "first_floor": {"outline": L_OUTLINE},
    # 庄原 A-17：基礎天端 GL+400、基礎パッキン 25、土台 105、1FL GL+565（土台天 GL+530 から 35）。
    # パッキン 25（lane frameinputs の sill_packing）で土台天 400＋25＋105＝530。1FL は図の 565 を正にして、合板 24 の上の
    # 仕上げ厚を 11 にした（原図はフロアーパネル 12 で 566 になる：例題の作り、exi2 作-3）。
    "foundation_top": 400, "sill_packing": 25, "finish_thickness": 11, "eave_height": 2895, "roof_pitch": 2,
    "eave_projection": 450, "gable_projection": 400,
    "first_floor_system": "joistless",
    # 庄原 S-5・S-6・S-7：土台 105 角、大引 105 角、柱 105 角、桁梁 105×240、間柱 33×105（lane frameinputs で一覧に入った）。
    # 梁ごとのせい（小屋梁 210・180・150、母屋 105×135）は下の MEMBER_SECTIONS。垂木は図の 50×75 にすると屋根の構成の
    # 垂木の層（60）より厚く、図面の点検が「小屋組の部材が屋根の上面から出ています」と言う（frameinputs 聞く事 6）。
    # 今は 45×60 のまま（例題の作り、作-4。exi2 で確かめた）。
    "sections": {"sill": "TIMBER-105x105", "floor_girder": "TIMBER-105x105", "floor_sheathing": "PLYWOOD-24",
                 "column": "TIMBER-105x105", "stud": "TIMBER-33x105", "eave_beam": "TIMBER-105x240",
                 "roof_beam": "TIMBER-105x240", "roof_post": "TIMBER-105x105", "purlin": "TIMBER-105x105",
                 "rafter": "TIMBER-45x60"},
    "secondary_axes": {"x": [n for n, v in zip(NAMES_X, GX) if v in HALF_X], "y": [n for n, v in zip(NAMES_Y, GY) if v in HALF_Y]},
    # 内部の土台（庄原 S-4 基礎伏図・A-14 の壁の線）
    "interior_sills": [
        {"from": [gi(2730), gj(0)], "to": [gi(2730), gj(6370)]},     # X 2,730（洋室の間・DK／廊下）
        {"from": [gi(0), gj(3185)], "to": [gi(2730), gj(3185)]},     # Y 3,185（洋室5.5 の北）
        {"from": [gi(0), gj(4095)], "to": [gi(1820), gj(4095)]},     # Y 4,095（西の収納の北、筋かい）
        {"from": [gi(1820), gj(3185)], "to": [gi(1820), gj(4095)]},  # X 1,820（西の収納の東）
        {"from": [gi(2730), gj(3640)], "to": [gi(W), gj(3640)]},     # Y 3,640（洋室6.5 の北）
        {"from": [gi(XB), gj(3640)], "to": [gi(XB), gj(D)]},         # X 3,880（廊下・玄関／水回り）
        {"from": [gi(XB), gj(4550)], "to": [gi(W), gj(4550)]},       # Y 4,550（収納／トイレ）
        {"from": [gi(XB), gj(5460)], "to": [gi(W), gj(5460)]},       # Y 5,460（トイレ／洗面、筋かい）
        {"from": [gi(XB), gj(D)], "to": [gi(W), gj(D)]},             # Y 7,280（洗面／浴室）
        {"from": [gi(2490), gj(6370)], "to": [gi(2730), gj(6370)]},  # 下駄箱の南
        {"from": [gi(2490), gj(6370)], "to": [gi(2490), gj(D)]},     # 下駄箱の西（DK／玄関）
    ],
}

# 梁ごとのせい（庄原 S-5 小屋伏図・S-6・S-7、example-i-source.md §7.3 の目視。lane frameinputs の member_sections）。
# キーは架構の部材の frame_key（通り芯の番号から決まる）。アプリの小屋梁は 1 本で端から端まで通る（原図は通りごとに継ぐ）。
#  - 妻側（南 Y 0・北 Y 8,645）の桁 → 105×210。
#  - 小屋梁 Y 4,095・4,550・5,460 → 105×180。Y 3,640 は 240（既定のまま）。
#  原図の「X 2,730 の上の 210（Y 0〜3,640）」「北の屋根の下 210」「ポーチの所 150」は、アプリの架構にその梁が無い（記録 exi2 §3）。
MEMBER_SECTIONS = {
    "roof/main/eaves/0,0-7,0": "TIMBER-105x210", "roof/main/eaves/5,11-7,11": "TIMBER-105x210",
    "roof/main/tie/0/6": "TIMBER-105x180", "roof/main/tie/0/7": "TIMBER-105x180", "roof/main/tie/0/8": "TIMBER-105x180",
}
SLIDE2 = {"type": "sliding_double"}
SLIDE1 = {"type": "sliding_single"}
DOOR_IN = {"type": "swing_single", "hinge": "left", "swing": "in"}
DOOR_OUT = {"type": "swing_single", "hinge": "right", "swing": "out"}
FOLD = {"type": "folding"}
WINDOW = {"type": "window"}

# 壁の参照（create_wall の返り値の何番目）。外周は外側が左になる向き（時計回り）で描く。
EA, SA, WA, NA = (f"$wA.ids.{i}" for i in range(4))     # 主部：東・南・西・北（X 0〜3,880 のポーチ・スロープ側）
WB, NB, EB = (f"$wB.ids.{i}" for i in range(3))         # 浴室：西（X 3,880）・北・東
EXT = [EA, SA, WA, NA, WB, NB, EB]
# 開口のある内壁（架構を作り直す時に、開口の中の柱・間柱を外す）
INNER_HOSTS = ["$wX3.ids.0", "$wX5.ids.0", "$wYB.ids.0", "$wYC.ids.0", "$wYH.ids.0"]

# 開口：(記号, 名前, 位置 [x, y], 窓台, 寸法 (幅, 高さ), 建具)。位置は壁の芯の上（host は点から）。
# 寸法は建具表（庄原 A-23・A-24）。位置は A-14（1/50）・A-19（1/40）の目視（壁の端からの寸法は原図に無い）。
# 製品は入れない（原図は YKK AP 同等の既製品。SketchBRep の製品の一覧は LIXIL だけで、同じ物が無い：記録 §5 抜-4）。
OPENINGS = [
    ("AW1", "洋室5.5帖 南 掃出し", [1830, 0], 0, (1650, 2000), SLIDE2),
    ("AW1", "洋室6.5帖 南 掃出し", [3895, 0], 0, (1650, 2000), SLIDE2),
    ("AW2", "洋室5.5帖 西", [0, 1820], 900, (1650, 1100), SLIDE2),       # 腰 900・上端 2,000（A-16 B-B・A-20）
    ("AW2", "DK 西", [0, 5460], 900, (1650, 1100), SLIDE2),
    ("AW2", "洋室6.5帖 東", [W, 1820], 900, (1650, 1100), SLIDE2),
    # AW3・AW4 の窓台の高さは原図の字に無い（展開図 A-20・A-21 は今回読んでいない）。上端を他の窓と同じ FL+2,000 にした（作）。
    # AW3 縦辷り窓（lane frameinputs の projected）。吊元は A-14 で読み切れず left（作。frameinputs の写しと同じ）。
    ("AW3", "トイレ 東", [W, 5005], 1300, (260, 700), {"type": "projected", "pivot": "vertical", "hinge": "left"}),
    ("AW4", "浴室 東", [W, 7962], 1500, (690, 500), SLIDE2),
    ("AD1", "玄関", [3300, D], 0, (785, 2264), dict(DOOR_OUT, transom=2264 - 1920)),   # 欄間付き。扉 1,920（建具表）
    # AD2 は額縁開口 758×1,870.5（建具表）。0.5 は寸法の入力に入らないので 1,870（作）。
    ("AD2", "浴室 入口", [4350, D], 0, (758, 1870), FOLD),
    ("WD1", "トイレ 入口", [XB, 5005], 0, (770, 2000), DOOR_IN),
    ("WD2", "洋室5.5帖 入口", [2275, 3185], 0, (770, 2000), DOOR_IN),     # 戸は DK 側へ開く（A-14）
    ("WD2", "洋室6.5帖 入口", [3210, 3640], 0, (770, 2000), DOOR_IN),
    ("WD3", "DK 入口", [2730, 4530], 0, (1643, 2000), SLIDE1),
    ("WD4", "洋室5.5帖 収納", [910, 3185], 0, (1643, 2046), SLIDE2),
    ("WD4", "洋室6.5帖 収納", [4790, 3640], 0, (1643, 2046), SLIDE2),
    ("WD5", "洗面・脱衣室 入口", [XB, 6370], 0, (1643, 2000), SLIDE1),
]

# 室（庄原 A-14・A-10 内部仕上表・A-25）：(保存名, 名前, 位置, 用途, 床, 壁, 天井, 天井高, 採光の区分, 換気)
# 廊下と玄関は壁で分かれない（框の線だけ）ので 1 室「廊下・玄関」にした（例題H の「玄関・ホール」と同じ作り）。
ROOMS = [
    ("rY55", "洋室5.5帖", [1365, 1590], "寝室", "表面強化化粧合板フロアーパネル 12", "ビニルクロス", "ビニルクロス", CH,
     "dwelling", "window"),
    ("rY65", "洋室6.5帖", [4215, 1820], "寝室", "表面強化化粧合板フロアーパネル 12", "ビニルクロス", "ビニルクロス", CH,
     "dwelling", "window"),
    ("rDK", "DK", [900, 5500], "台所・食事室", "クッションフロア", "ビニルクロス", "ビニルクロス", CH, "dwelling", "window"),
    ("rHALL", "廊下・玄関", [3300, 5000], "玄関・廊下", "化粧銘木柄合板フロアーパネル 12", "ビニルクロス", "ビニルクロス", CH,
     "none", ""),
    ("rWC", "トイレ", [4790, 5005], "便所", "クッションフロア", "ビニルクロス", "ビニルクロス", 2250, "none", "equipment"),
    ("rSEN", "洗面・脱衣室", [4790, 6370], "洗面所", "クッションフロア", "ビニルクロス", "ビニルクロス", 2250, "none", "equipment"),
    ("rBATH", "浴室", [4790, 7962], "浴室", "ユニットバス", "ユニットバス", "ユニットバス", 0, "none", "equipment"),
    ("rST1", "収納", [910, 3640], "収納", "フロアーパネル 12", "化粧インシュレーションボード 6", "化粧インシュレーションボード 6",
     CH, "none", ""),
    ("rST2", "収納", [4790, 4095], "収納", "フロアーパネル 12", "化粧インシュレーションボード 6", "化粧インシュレーションボード 6",
     CH, "none", ""),
]

# 水回り：原図は UB-1216（高齢者対応・BL）、キッチンセット（長さは A-19 の目視で約 1,950）、洗面化粧台、洗濯機パン、便器。
# 製品の一覧は LIXIL だけなので、寸法の近い物を置いた（品番は例題の作り：記録 §1）。位置は A-19 の目視、壁に付く向きはアプリに任せる。
FIXTURES = [
    ("lidea-1216", (5300, 7962, FL1)),       # 浴槽は東（A-19）
    ("sierra-wall-2100", (1050, 7000, FL1)),  # DK の北の壁。こんろは西の端（A-19）。2,100 は一覧のいちばん短い物
    ("piara-600", (5450, 5930, FL1)),
    ("pf-6464", (5300, 6820, FL1)),
    ("satis-s", (5400, 5005, FL1)),
]

# 敷地（庄原 A-13 敷地丈量図 ⑦区画：三角形 2 つ、底辺 14.52・高さ 7.23 と 7.23、104.97 m²）。辺の長さは原図に無い。
# 対角線 14.52 と両側の高さ 7.23 を満たす長方形（10.723×9.790 m）にした（作）。A-13 の図を目視で測ると東西 約 10.1・南北 約 10.5 m
# で、この形と大きくは違わない。建物の位置は A-12：南の道路境界から 850、東の隣地境界から 650。北・南とも前面道路 5,000。
LOT_W, LOT_D = 9790, 10723
X_E = W + 650
X_W = X_E - LOT_W
Y_S = -850
Y_N = Y_S + LOT_D
SW_, SE_, NE_, NW_ = [X_W, Y_S, 0], [X_E, Y_S, 0], [X_E, Y_N, 0], [X_W, Y_N, 0]
SITE_PTS = [SW_, SE_, NE_, NW_]
# 雨水の排出経路（規則第1条の3 表一（い）配置図、レーン exinput1）。竪樋は西の 2 か所（北西・南西の角、庄原 A-14）。桝・管・放流先は
# 給排水の図（M-1〜M-3）を読んでいないので例題の作り。汚水ますと公共ますも同じ理由で入れない（工程 1 が「入力不足」と言う）。
DRAINAGE = {
    "points": [
        {"kind": "downspout", "at": [-100, -100], "name": "1"},
        {"kind": "downspout", "at": [-100, YN + 100], "name": "2"},
        {"kind": "rain_basin", "at": [-1700, -400], "name": "雨水浸透桝1"},
    ],
    "routes": [
        {"kind": "rain", "points": [[-100, -100], [-1700, -400]], "pipe": "VUφ100", "slope": "1/100"},
        {"kind": "rain", "points": [[-100, YN + 100], [-1700, YN + 100], [-1700, -400]], "pipe": "VUφ100", "slope": "1/100"},
    ],
    "no_retaining_wall": True,
    "rain_outlet": "敷地内浸透（雨水浸透桝 1 か所）（例題の作り）",
    "source": S + " A-14（竪樋の位置）。桝・管・放流先は例題の作り",
}

# 杭（庄原 S-4 杭位置図 1/100、共有ノート pile-source.json）：黒丸 25 個の位置（目視 ±50）。表は「定尺 4m×27本」。
PILES_AT = [[0, 0], [2730, 0], [5700, 0], [0, 1650], [2700, 1890], [5710, 1890], [0, 3185], [1820, 3185],
            [2730, 3640], [3880, 3640], [5700, 3640], [0, 4095], [1820, 4095], [0, 5530], [2730, 5460], [3880, 5460],
            [5700, 5460], [0, 7280], [1330, 7280], [2490, 7280], [3880, 7280], [5700, 7280],
            [3230, 8050], [3880, 8645], [5700, 8645]]
# pile-source.md §3.2 が「合う通り」を挙げた杭は、その通りの交点に置いた（目視の ±50 の差で、杭位置図に 10・20 mm の寸法が
# 出るのを避ける）。通りの字の無い杭（P4・P5・P6・P14・P19）は目視の値のまま。
# 23 番目（3,230・8,050）はポーチの中：ポーチの床の下のテラス基礎（porch_footings）の下に置く（lane porch2）。モデルの杭は 25 本。
PILE_SPEC = {
    "kind": "steel_pipe", "method": "アルファフォースパイラル工法", "install": "rotary", "approval": "certified",
    "pipe_d": 114.3, "pipe_t": 4.5, "wing_d": 300, "wing_t": 9, "length": 4000, "unit_length": 4000,
    "count_spec": 27,
    # 杭位置図の黒丸は 25 個で表の 27 本と合わない：位置は 25 本、図書の本数に 27。証明の機関・番号、鋼種、支持層、杭先端の深さ、
    # 許容支持力、杭頭の納まりは原図に無い（未入力のまま）。
    "source": "庄原 A タイプ S-4 杭位置図（定尺 4m×27本、黒丸 25）",
}


def dev(kind, pos, air=None, note=None, mount=None, save=None):
    a = {"kind": kind, "position": pos}
    if air:
        a["airflow"] = air
    if note:
        a["note"] = note
    if mount:
        a["mount"] = mount
    return call("place_device", a, save=save)


def wall(points, kind="interior_board", save=None):
    return call("create_wall", {"points": points, "type": kind, "base": FL1, "height": PLATE - FL1}, save=save)


def build(path: str, vicinity: tuple[float, float] | None = None) -> list[dict]:
    c: list[dict] = [
        call("ui_windows", stop=False),
        call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False),   # 作業の復旧は「あとで」（破棄しない）
        # 0. 通り芯
        call("create_grid", {"origin": [0, 0, 0], "x_spacings": [b - a for a, b in zip(GX, GX[1:])],
                             "y_spacings": [b - a for a, b in zip(GY, GY[1:])]}, save="grid"),
        call("set_grid", {"grid": "$grid.grid", "x": [{"name": n, "position": v} for n, v in zip(NAMES_X, GX)],
                          "y": [{"name": n, "position": v} for n, v in zip(NAMES_Y, GY)]}),
        # 1. 架構（平屋、片流れ）
        call("generate_frame", {"system": "timber", "recipe": "post_beam_2storey", "inputs": FRAME_BASE, "preview": True},
             save="pv"),
        call("generate_frame", {"system": "timber", "recipe": "post_beam_2storey", "inputs": FRAME_BASE, "preview": False,
                                "expected_revision": "$pv.revision"}, save="frame"),
        call("get_levels"),
        # 2. 壁（庄原 A-14）。外周：主部（A）と浴室の張り出し（B）。内壁は長い物から。
        wall([[W, D], [W, 0], [0, 0], [0, D], [XB, D]], "exterior_siding", "wA"),
        wall([[XB, D], [XB, YN], [W, YN], [W, D]], "exterior_siding", "wB"),
        wall([[2730, 0], [2730, 6370]], save="wX3"),       # X 2,730
        wall([[XB, 3640], [XB, D]], save="wX5"),           # X 3,880
        wall([[0, 3185], [2730, 3185]], save="wYB"),       # Y 3,185
        wall([[2730, 3640], [W, 3640]], save="wYC"),       # Y 3,640
        wall([[0, 4095], [1820, 4095], [1820, 3185]]),   # 西の収納
        wall([[XB, 4550], [W, 4550]]),              # Y 4,550
        wall([[XB, 5460], [W, 5460]]),              # Y 5,460
        wall([[XB, D], [W, D]], save="wYH"),       # Y 7,280（洗面／浴室）
        wall([[2730, 6370], [2490, 6370], [2490, D]]),   # 下駄箱
    ]
    # 3. 開口（host は点から：docs/lanes/mcp-thick.md）。建具表の記号（A-23・A-24）を開口に付ける：壁ごとに置いた順の番号（1〜）。
    count: dict[str, int] = {}
    for n, (mark, name, at, sill, size, fit) in enumerate(OPENINGS):
        z = FL1 + sill + (size[1] / 2 if sill else 1000)
        key = f"x{at[0]}" if at[0] in (0, 2730, XB, W) and at[1] not in (0, 3185, 3640, D) else f"y{at[1]}"
        if key == f"x{W}" and at[1] > D:
            key = "EB"
        if key == f"y{D}" and at[0] < XB:
            key = "NA"
        count[key] = count.get(key, 0) + 1
        c.append(call("place_openings", {"at": [at[0], at[1], z], "sill": sill, "width": size[0], "height": size[1],
                                         "fitting": fit}, save=f"op{n}"))
        c.append(call("set_opening_mark", {"host": f"$op{n}.host", "openings": [count[key]], "mark": mark}))
    # 4. 室・仕上げ・採光の区分
    for key, name, at, use, fl, wl, cl, ch, kind, vent in ROOMS:
        c.append(call("create_room", {"at": at, "base": FL1, "name": name}, save=key))
        finish = {"id": f"${key}.id", "use": use, "floor": fl, "wall": wl, "ceiling": cl}
        if ch:
            finish["ceiling_height"] = ch
        # 庄原 A-10 内部仕上表・A-17：床 構造用合板 24、壁 PB 12.5（外壁面 指定ボード）、天井 PB 9.5、巾木 MDF 化粧巾木 H60〜65。
        if key != "rBATH":
            finish["floor_base"] = "構造用合板 24mm"
        if wl == "ビニルクロス":
            finish["wall_base"] = "せっこうボード 12.5mm"
            finish["skirting"] = "MDF 基材化粧巾木 H60〜65"
        if cl == "ビニルクロス":
            finish["ceiling_base"] = "せっこうボード 9.5mm"
        # 庄原 A-10：建具は既製品（木製建具の扉、樹脂板）。全室 F☆☆☆☆（A-19 特記）。
        finish["fittings"] = "既製品建具"
        c.append(call("set_room_finish", finish))
        c.append(call("set_room_daylight", {"id": f"${key}.id", "kind": kind, "ventilation": vent}))
    c += [
        # 5. 屋根（庄原 A-15・A-16・A-17）：片流れ 2/10、西へ下る。軒の出 450（流れ方向＝西・東）、けらば 400（北・南）。
        #    高さは西の桁の上（軒高 GL+3,460）。東の桁の上は 3,460＋5,700×0.2＝4,600（原図の棟高と同じ）。
        call("create_roof", {"outline": ROOF_MM, "kind": "shed", "height": PLATE, "pitch": 2, "fall": [-1, 0],
                             "eave": 450, "gable_eave": 400}, save="roof"),
        call("roof_info", {"id": "$roof.id"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}),
        # 屋根ふきは着色ガルバリウム鋼板 横葺（A-10）。
        call("set_roof_type", {"ids": ["$roof.id"], "type": "metal_horizontal"}),
        # 6. 架構を開口つき・筋かいつきで作り直す（屋根に合わせて母屋・垂木も）
        call("generate_frame", {"replace": "$frame.frame", "inputs": dict(FRAME_BASE, braces=braces(), columns=brace_columns(),
             opening_hosts=EXT + INNER_HOSTS, omit_columns_in_openings=True, member_sections=MEMBER_SECTIONS), "preview": True}, save="pv2"),
        call("generate_frame", {"replace": "$frame.frame", "inputs": dict(FRAME_BASE, braces=braces(), columns=brace_columns(),
             opening_hosts=EXT + INNER_HOSTS, omit_columns_in_openings=True, member_sections=MEMBER_SECTIONS), "preview": False,
             "expected_revision": "$pv2.apply.expected_revision"}, save="frame2"),
        # 母屋 105×135（S-5 母屋伏図の「105×135」は X 2,730・X 3,880 の 2 通りに 3 か所ずつ）。母屋のキーは屋根の id を含むので、
        # 位置で探して set_frame_member_sections。アプリの母屋は 1 本で通る（原図の 6 か所＝2 本の全長：作）。
        call("query_objects", {"attributes": {"kind": "purlin"}, "region": {"min": [2700, -500, 0], "max": [2760, 9100, 6000]}},
             save="qP3"),
        call("query_objects", {"attributes": {"kind": "purlin"}, "region": {"min": [3850, -500, 0], "max": [3910, 9100, 6000]}},
             save="qP5"),
        call("set_frame_member_sections", {"members": ["$qP3.objects.0.id", "$qP5.objects.0.id"], "section": "TIMBER-105x135",
                                           "preview": True}, save="msP"),
        call("set_frame_member_sections", {"members": ["$qP3.objects.0.id", "$qP5.objects.0.id"], "section": "TIMBER-105x135",
                                           "preview": False, "expected_revision": "$msP.revision"}),
        # 7. 敷地（⑦区画。形は上の SITE_PTS の作り）
        call("create_polygon", {"points": SITE_PTS, "name": "敷地"}, save="site"),
        call("set_site_boundary", {"outline": "$site.id",
                                   "source": "庄原 A タイプ A-13 敷地丈量図（⑦ 104.97 m²、形は例題の作り）"}),
        # 方位：A-12・A-13 の方位記号は図の上が北。区画の列は東へ少し上がる（A-13 の目視で約 5°）。真北の数値は原図に無い（目視の値）。
        # 付近見取図の位置は原図に数値が無い。人が渡した時だけ入れる（--vicinity、住所からは調べない。レーン exinput1）。
        *([call("set_vicinity_map", {"lat": vicinity[0], "lon": vicinity[1], "zoom": 16, "layer": "pale"})] if vicinity else []),
        call("set_site_north", {"angle": 5, "source": S + " A-12・A-13 の方位記号と区画の傾き（目視。数値は原図に無い）",
                                "checked_on": "2026-12-09"}),
        call("set_site_drainage", DRAINAGE),
        call("set_site_road", {"start": SW_, "end": SE_, "kind": "道路（法42条の種別は原図に無い）", "width_m": 5.0,
                               "frontage_m": LOT_W / 1000, "source": S + " A-12 配置図・敷地断面図（前面道路 5,000）"}),
        call("set_site_road", {"start": NW_, "end": NE_, "kind": "道路（法42条の種別は原図に無い）", "width_m": 5.0,
                               "frontage_m": LOT_W / 1000, "another": True,
                               "source": S + " A-12 配置図・敷地断面図（前面道路 5,000）"}),
        # 用途地域・防火（庄原 A-10 設計概要：第一種住居地域、防火地域 指定なし、法22条 指定区域）。市の都市計画図は読めなかった
        # （regionhiro：庄原市の用途地域は「未確認」）ので、原図の値を出典つきで入れる。高度地区は原図に無い（空のまま）。
        call("set_site_height_conditions", {"zone": "residential_1", "district": "",
                                            "source": S + " A-10 設計概要（第一種住居地域。市の都市計画図は読めなかった）"}),
        call("set_site_zone", {"zone": "residential", "source": S + " A-10 設計概要（第一種住居地域）"}),
        # 路地状の敷地ではない（北・南とも道路に 9.79 m 接する：A-12）。がけは無い（A-12 の敷地断面は平ら）。
        # 敷地の標高（積雪の式に要る：regionhiro）は原図に無いので入れない。
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"},
                                    "source": S + " A-12 配置図・敷地断面図（両面道路、敷地は平ら）"}),
        # 接地外周と高さ：A-12 の敷地断面は平らに描いてあり、A-17 の GL は ±0。測点は外周の頂点で全部 0（作：平均地盤面の算定は原図に無い）。
        call("create_polygon", {"points": [[x, y, 0] for x, y in L_MM], "name": "接地外周"}, save="contact"),
        call("set_site_ground", {"outline": "$contact.id", "datum": "GL（原図の ±0）",
                                 "source": "庄原 A タイプ A-12 敷地断面・A-17（敷地は平ら、GL ±0）",
                                 "samples": [[x, y, 0] for x, y in L_MM], "datum_z": 0}),
        call("select", {"ids": []}, stop=False),
        call("ui_trigger", {"action": "siteGroundAction"}, stop=False),
        call("ui_set", {"window": "建物の接地外周・高さ", "widget": "siteGroundBuilding", "value": "$frame2.frame"}, stop=False),
        call("ui_set", {"window": "建物の接地外周・高さ", "widget": "siteGroundConfirmPlacement", "value": True}, stop=False),
        call("ui_click", {"window": "建物の接地外周・高さ", "widget": "OK"}, stop=False),
        call("set_district_plan", {"status": "unchecked", "source": {"title": S + " A-10 設計概要に地区計画の欄が無い（原図に無い）"}},
             stop=False),
        call("set_building_agreement", {"status": "unchecked", "source": {"title": S + " A-10 設計概要に建築協定の欄が無い（原図に無い）"}},
             stop=False),
        call("set_fire_spread_conditions", {"boundaries": [{"start": SE_, "end": NE_}, {"start": NW_, "end": SW_}],
                                            "parallel_road_confirmed": True,
                                            "source": S + " A-12（東西は隣地、北南は前面道路 5,000。形は例題の作り）"}),
        # 道路斜線（A-12：住居系 1.25、適用距離 20 m）。道路と敷地は平ら（GL ±0）。後退距離は、A-12 の 0.421・0.578 が ⑦〜⑧ 共通の
        # 断面の値で ⑦ の辺に当てられないので、この例題の形の軒先から道路境界まで（南 850−400＝0.45、北 1,225−400＝0.825）にした（作）。
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": 5000 * 1.25, "slope": 1.25, "width_m": 5, "distance_m": 20,
                                                          "setback_m": 0.45},
                                  "roads": [{"road": 2, "road_z": 0, "setback_m": 0.825}],
                                  "boundaries": [[SE_, NE_], [NW_, SW_]]}, stop=False),
        # 8. 計画概要（庄原 A-10 設計概要・表題欄）
        call("set_project_outline", {"items": {
            "project_name": "例題I 刈屋口公営住宅改築工事（2工区）A タイプ ⑦区画（庄原市 発注図の建物）",
            "client": "庄原市", "designer": "架空設計事務所（原図は一級建築士事務所）", "supervisor": "未定", "contractor": "未定",
            "structural_review": "not_required", "energy_plan": "not_required",
            "address": "広島県庄原市三日市町496番地1",
            "fire_zone": "article22", "other_zones": "法第22条区域",
            # 1 棟に DK・玄関が 1 つずつ（A-14）なので一戸建ての住宅。原図の用途の字は「公営住宅」。
            "main_use": "一戸建ての住宅", "use_code": "08010",
            "work_kind": "rebuild",    # 工事名「改築工事」（表紙）
            "work_extent": "whole",    # 建物の全部の建て替え（レーン exinput1、審査 A-9）
            "structure": "木造", "form_building_above": "1", "form_building_below": "0", "form_building_other": "0",
            # 新3号（木造平屋 200 m² 以下）、建築士の設計（表題欄 一級建築士事務所）：smallfix7・pile1 の項目
            "building_class": "3", "architect_designed": "yes",
            # 都市計画区域の区分（線引きか）は原図に「計画区域内」だけで、入れていない。
            "source": "庄原 A タイプ A-10 設計概要・表紙",
            "designated_coverage": "60", "designated_far": "200", "wall_setback": "none",   # 外壁の後退線 無し。高さの限度（法55条）は低層の地域だけの欄なので入れない

            "scenic_district": "特に無し",
            "supply_hot_water": "ガス給湯器（LPG）より", "supply_gas": "LPG（ボンベ 屋外置場）",
            "ext_foundation": "鉄筋コンクリート造べた基礎 打放し補修（出隅 45° 面取り）",
            "ext_soffit": "ダイライト軒天30 厚12（軒裏準耐火構造 QF030RS-0281・0336）",
            "ext_fascia": "化粧窯業系不燃破風板 巾210 塗装品",
            "ext_gutter": "角樋 Σ90 同等、竪樋 丸 60φ",
            "ext_porch": "150角磁器質タイル張り"}}),
        call("set_equipment", {"items": [
            {"kind": "ventilation", "name": "排気壁換気扇（トイレ）＋24H 自然給気ユニット（各洋室）", "model": "V-12PD8／FY-GKF3A",
             "value": "42 m³/h", "source": S + " A-19 平面詳細図（原図は 40 m³/h。必要換気量 41.72 に足りないので 42 は例題の作り）"},
            {"kind": "hot_water", "name": "ガス給湯器（LPG）", "source": S + " A-19（効率の値は原図に無い）"}]}),
        # 構造の材料（庄原 S-5・S-7・A-17）。土台は S-5「桧」と A-17「杉」が食い違う：構造図（S-5）を採った。等級は特記の印で読めない。
        call("set_structural_materials", {"items": [
            {"role": "default", "material": "すぎ", "grade": "無等級", "source": S + " S-5・S-7（等級は構造特記の印で読めない：無等級にした＝作）"},
            {"role": "sill", "material": "ひのき", "grade": "無等級", "source": S + " S-5 凡例「土台 105角 桧」（A-17 は杉と書く）"},
            {"role": "floor_sheathing", "material": "構造用合板", "grade": "t24", "source": S + " S-5（構造用合板 厚24 の剛床）"}]}),
        call("set_interior_materials", {"items": [
            {"name": n, "class": "exempt", "mark": "F☆☆☆☆", "source": S + " A-10・A-19 特記（全室 F☆☆☆☆）",
             **({"fire": "quasi_noncombustible"} if n == "ビニルクロス" else {})} for n in (
                "表面強化化粧合板フロアーパネル 12", "化粧銘木柄合板フロアーパネル 12", "フロアーパネル 12", "クッションフロア",
                "ビニルクロス", "化粧インシュレーションボード 6", "既製品建具")] +
            [{"name": "ユニットバス", "class": "exempt", "mark": "対象外", "source": S + " A-10"}]}),
        # 基礎・地盤（庄原 S-4）：地耐力 30 kN/m² 以上（設計の条件の注記。地盤調査の結果は原図に無い）。
        call("set_foundation_ground", {"allowable_kn_m2": 30,
                                       "basis": "S-4 基礎伏図の注記「地耐力30KN/㎡以上とする」（調査の方法・結果は原図に無い）",
                                       "source": S + " S-4"}),
        call("set_structural_specs", {"roofing": "着色ガルバリウム鋼板 t0.4 182 横葺（吊り子無し）",
                                      "frame_method": "在来軸組構法（令46条）",
                                      "joints": "告示1460号 表による金物（S-8：かすがい・CP-L・VP・SB-F）",
                                      "wall_base": "透湿防水シート・通気層 15",
                                      "underfloor_vent": "packing",
                                      "rafter_tie": "垂木 Z マーク捻金物止め",
                                      "source": S + " A-10・A-17・S-4・S-8"}),
        # 法22条区域：外壁は防火構造（窯業系サイディング、PC030BE-9201）、屋根は不燃（金属板）。
        call("set_fire_envelope", {"wall": "w_ho_siding", "roof": "r_noncomb", "source": S + " A-10・A-17"}),
    ]
    # 9. 設備（庄原 A-19・A-10）
    c += [
        # 住宅用火災警報器：A-19 の S は洋室 2 室、A-10 の造り付け家具の欄は DK・洋室×2。種類は原図に無い（凡例は「住宅用火災警報器」
        # だけ）。洋室は寝室なので煙式、DK は台所の熱式にした（作）。A-19 の S の印は X 2,730 の壁から 0.1〜0.3 m の所に描いて
        # あるが、印の位置で付ける位置ではない（省令の 0.6 m 以上）。壁から 0.7 m に置いた（作）。
        dev("smoke_detector", [2030, 1560, FL1 + CH - 50], mount="ceiling"),   # 洋室5.5
        dev("smoke_detector", [3430, 1560, FL1 + CH - 50], mount="ceiling"),   # 洋室6.5
        dev("heat_detector", [1300, 5500, FL1 + CH - 50], mount="ceiling"),    # DK（位置は作）
        dev("cooking_appliance", [400, 6950, FL1 + 850], note="ガスこんろ LPG（庄原 A-19：Q＝8.6）", save="stove"),
        call("change_device", {"id": "$stove.id", "fuel": "lpg", "heat": 8.6}),
        dev("range_hood", [400, 6950, FL1 + 2100], [0, -1], "FL+2100", save="hood"),
        call("change_device", {"id": "$hood.id", "hood": "i", "flow_m3h": 480.0,
                               "flow_source": S + " A-19（使用換気扇 NBH-6387K サンウェーブ 480 m³/h）"}),
        dev("supply_vent", [W - 150, 760, FL1 + 1700], [-1, 0], "24H 自然給気ユニット FY-GKF3A"),   # 洋室6.5 東の壁（天井高の 2/3 以上）
        dev("supply_vent", [150, 760, FL1 + 1700], [1, 0], "24H 自然給気ユニット FY-GKF3A"),       # 洋室5.5 西の壁
        dev("supply_vent", [150, 4500, FL1 + 1000], [1, 0], "給気孔 ガラリ＋レジスター 150φ（実開口 120 cm²）"),   # DK（火気の給気）
        dev("exhaust_fan", [W - 150, 5005, FL1 + 2100], [1, 0], "24h 100φ 42 m³/h V-12PD8"),   # トイレ 東（原図 A-19 は 40。必要 41.72 なので 42＝作。レーン exinput1）
        dev("undercut", [2275, 3185, FL1 + 100], [0, 1]),     # 洋室5.5 → DK
        dev("undercut", [3210, 3640, FL1 + 100], [0, 1]),     # 洋室6.5 → 廊下
        dev("undercut", [XB, 5005, FL1 + 100], [1, 0]),       # 廊下 → トイレ
        dev("floor_hatch", [1300, 5800, FL1]),                # 床下点検口 600×600（A-22。位置は A-19 の目視）
        dev("water_heater", [W + 500, 6400, 0]),              # ガス給湯器（東の外、A-19）
    ]
    c += [call("place_fixture", {"product": p, "position": list(pos)}, stop=False) for p, pos in FIXTURES]
    # 10. 開口の採光・換気（庄原 A-25）。補正係数は原図の式と値。洋室5.5 の西の窓（AW2）は式が 2 つあり
    # ⑦ がどちらか読めないので、モデルから求めた係数を入れる（レーン exinput1。ほかの窓だけでも 1/7 は足りている）。
    c.append(call("set_room_ventilation", {"id": "$rBATH.id", "fan_unit": "ユニットバス付属（AD2 上枠換気ダンパー 120 cm²）"},
                  stop=False))
    for key in ("rY55", "rY65", "rDK"):
        c.append(call("set_room_ventilation", {"id": f"${key}.id", "fan_unit": "第3種換気（トイレの排気機 42 m³/h）", "fan_m3h": 42,
                                               "method": "type3", "air_pressure": "f3star", "capacity": "obvious",
                                               "capacity_basis": "壁付けの換気扇でダクトがほぼ無い（" + S + " A-19）"}, stop=False))
    # 換気に有効な面積（A-25：引違いの窓の 1/2）。AW1 1.65×2.0÷2＝1.65、AW2 1.65×1.1÷2＝0.90（原図の値）。
    for host, idx, v in ((SA, [1, 2], 1.65), (WA, [1, 2], 0.90), (EA, [1], 0.90)):
        c.append(call("set_opening_daylight", {"host": host, "openings": idx, "ventilation_m2": v}, stop=False))
    for host, idx, f, basis in ((SA, [1, 2], 3.0, "A-25：① 5.421/2.794×6−1.4＝10.24→3、③ 5.421/2.382×6−1.4＝12.25→3（上限 3）"),
                                (EA, [1], 3.0, "A-25：④ 3.243/1.463×6−1.4＝11.90→3"),
                                (WA, [1], 3.0, "A-25 の式は読めない。モデルの形から 2.990/1.355×6−1.4＝11.84→3（例題の作り）"),
                                (WA, [2], 3.0, "A-25：⑤ 3.233/1.463×6−1.4＝11.85→3")):
        c.append(call("set_opening_daylight", {"host": host, "openings": idx, "factor": f, "basis": S + " " + basis}, stop=False))
    # 11. 壁量・基礎・省エネ
    floors = [{"id": "1", "name": "1階", "area_m2": 43.98, "walls_complete": True, "plan": {"x": [0, W], "y": [0, YN]},
               "wd_n_m2": 1458, "wd_source": "壁量計算の Lw の行の Σwi 64.1 kN ÷ 床面積 43.98 ㎡（令第84条の表と例題の作りの仕上げの重さから、アプリが出した重さ）", "wind_x_m2": 27.03, "wind_y_m2": 14.50,   # 見付面積算定図の区画の和（モデルの形から。レーン exinput1）
               "side_areas_m2": "$frame.first_floor.side_areas_m2"}]
    # べた基礎（庄原 S-4・A-17）：外周 立上り 150、GL+400、GL−200。内部 立上り 120、スラブ上 350（A-17。S-4 は 340）。耐圧版 150。
    # 外周 幅 150・スラブ上 350（耐圧版の上 GL+50、下 GL−100）。外周の下端 GL−200 は edge_depth 100（幅 150）で合わせた（作）。
    # 内部の立上りは lane porch2 の inner_stem_width 120・inner_stem_height 350（A-17。S-4 は 340）。パッキン 25（架構にそろう）。
    # 人通口（S-6 C通・F通、S-7 4通の「人通口」の位置を目視、幅 600 以下）。
    mat = {"type": "mat", "frame": "$frame2.frame", "stem_width": 150, "stem_height": 350, "slab_thickness": 150,
           "edge_width": 150, "edge_depth": 100, "packing_mm": 25,
           "inner_stem_width": 120, "inner_stem_height": 350,
           "passages": [{"at": [2730, 1370], "width": 600}, {"at": [2730, 4530], "width": 600},
                        {"at": [3460, 3640], "width": 600}, {"at": [4420, 3640], "width": 600},
                        {"at": [4420, 5460], "width": 600}],
           "earth_floors": [{"outline": [[2490, 6370], [XB, 6370], [XB, D], [2490, D]], "top_z": 325, "thickness": 150,
                             "room": "$rHALL.id"}],
           "piles": {"spec": PILE_SPEC, "at": [p for p in PILES_AT if p != [3230, 8050]]}}
    PORCH_FD = {"porch_footings": {"post": {"rebar": "POST D13-4本束ね・補強筋 D13×2", "hardware": "PB-33 又は PB-42"}},
                "piles": {"spec": PILE_SPEC, "at": PILES_AT}}
    rebar = {"rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 2},
                       "vertical": {"bar": "D10", "pitch": 300}, "slab": {"bar": "D10", "pitch": 150, "both_ways": True, "layers": 1},
                       "grade": "SD295", "concrete_fc": 24, "slump": 18, "cover_base": 70,
                       # Fc＝21＋3＝24 の単位は図では N/cm²（書き違い）。立上りのかぶり厚さは今回読んでいない（未入力）。
                       "source": "庄原 A タイプ S-4 基礎一般詳細図・凡例、S-1 かぶり厚さ"}}
    c += [
        # 荷重（令84条の表に行が無い仕上げの重さ）：原図に無いので例題の作り（例題F と同じ値）。無いと Lw・壁量・四分割が未評価のまま。
        call("set_load_inputs", {"parts": {
            "wall_out:exterior_siding": {"n_m2": 200, "source": F}, "wall_in:exterior_siding": {"n_m2": 100, "source": F},
            "wall_out:interior_board": {"n_m2": 100, "source": F}, "wall_in:interior_board": {"n_m2": 100, "source": F},
            "ceiling": {"n_m2": 100, "source": F}, "floor": {"row": "floor_board"}}}),
        call("set_wall_calculation", {"inputs": {"height_m": 4.804, "co_designated": False, "wind_coefficient_cm_m2": 50,
                                                 "input_basis": "原図に壁量計算は無い（比べる相手が無い）。床面積は形から 43.98（原図の 43.68 は 5.70×7.28 の掛け算の誤り）",
                                                 "floors": floors, "walls": wall_rows()}}, stop=False),
        # 玄関の土間（庄原 A-10：玄関 GL+325 → FL 565 から −240）。
        call("make_earth_floor", {"room": "$rHALL.id", "outline": [[2490, 6370], [XB, 6370], [XB, D], [2490, D]],
                                  "floor_offset": -240, "thickness": 150}, save="doma", stop=False),
        call("generate_foundation", {"inputs": mat, "preview": True}, save="fd"),
        call("generate_foundation", {"inputs": mat, "preview": False, "expected_revision": "$fd.revision"}, save="fdA"),
        call("generate_foundation", {"replace": "$fdA.foundation", "preview": True, "inputs": dict(mat, **rebar)}, save="fdR"),
        call("generate_foundation", {"replace": "$fdA.foundation", "preview": False, "expected_revision": "$fdR.revision",
                                     "inputs": dict(mat, **rebar)}),
        call("foundation_piles", stop=False),
        call("foundation_ground_table", stop=False),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（原図の品番なし）", "adjust_min_mm": 200, "adjust_max_mm": 700,
                                                       "load_kn": 9.0, "source": F + "（S-5 凡例「鋼製束」。品番・調整範囲・耐力は原図に無い）"}],
                                         "use": "鋼製束（原図の品番なし）"}, stop=False),
        call("set_beam_timber", {"roles": {"default": {"row": "ungraded/sugi"}}}, stop=False),
        # 省エネ：仕様基準、地域区分 5（A-17 断熱材の表の見出し）。床断熱・天井断熱。
        call("set_energy_route", {"route": "spec", "region": 5, "source": S + " A-17（地域区分 5 地域）"}),
        call("set_insulation", {"ids": EXT, "material": "高性能グラスウール 14K", "thickness_mm": 105, "conductivity": 0.038,
                                "placement": "fill", "source": S + " A-17（R＝2.8、ACN-00109080）"}),
        call("make_ceilings", {}, save="ceil", stop=False),
        call("set_insulation", {"ids": "$ceil.ids", "material": "高性能グラスウール 14K", "thickness_mm": 155, "conductivity": 0.038,
                                "position": "ceiling", "source": S + " A-17（R＝4.1、ACM-00109052）"}, stop=False),
        call("create_slab", {"outline": L_MM, "top": FL1, "thickness": 24}, save="floor1"),
        call("set_insulation", {"ids": ["$floor1.id"], "material": "フェノールフォーム（フクフォーム Eco）", "thickness_mm": 80,
                                "conductivity": 0.036, "placement": "fill", "source": S + " A-17（R＝2.2、JIS A 9521）"}),
        call("set_envelope_inputs", {"items": [{"id": "$floor1.id", "method": "rigid"}]}),
        # ポーチ（庄原 A-14・A-19：X 2,490〜3,880 × Y 7,280〜8,645、+315〜+285、150 角磁器タイル、独立柱 X 2,490）。主屋の屋根の下。
        # shift は扉の中心からのずれで「外から見て右が＋」（北の外から見て右＝西）。中心 3,185 は扉 3,300 の西 115 なので +115
        # （lane ifix：−115 だと東へずれて浴室の壁芯の内と 0.31 m² 重なり、建築面積の足し算が合わなかった：誤-5）。
        # 段は無い（スロープから入る）。独立柱 X 2,490（柱脚金物 PB-33 又は PB-42）。主屋の屋根の下なので canopy 型（ひさしが
        # 無い時は上の屋根）。lane porch2 §4。
        call("make_porch", {"at": [3300, D], "type": "canopy", "width": XB - 2490, "depth": YN - D, "shift": 115,
                            "top": 315, "steps": 0, "posts": [{"at": [2490, YN]}], "finish": "150角磁器質タイル"}, save="porch"),
        # スロープ（A-19：+285・1/12・手摺 指定アルミ、A-14・S-4：独立柱 X 0）。長さは 285×12＝3,420（西の端 X −930。原図の目視の
        # 西の端 X −560 とは 370 違う：まとめ役の決めで A-19 の 3,420 を採る）。
        call("make_slope", {"porch": "$porch.id", "side": "right", "top": 285, "gradient": "1/12", "rails": "outer",
                            "non_slip": True, "posts": [{"at": [0, YN]}],
                            "finish": "コンクリート打放 金鏝押え（中央 モルタル串目荒引）"}, save="slope"),
        call("porches", stop=False),
        # 基礎の作り直し（lane porch2 §4）：独立柱の基礎（S-4 独立柱基礎詳細図：POST D13−4本束ね・補強筋 D13×2、PB-33 又は PB-42）・
        # テラス基礎と、その下の杭 P23 を入れる。
        call("generate_foundation", {"replace": "$fdA.foundation", "preview": True, "inputs": dict(mat, **rebar, **PORCH_FD)},
             save="fdP"),
        call("generate_foundation", {"replace": "$fdA.foundation", "preview": False, "expected_revision": "$fdP.revision",
                                     "inputs": dict(mat, **rebar, **PORCH_FD)}),
        call("foundation_piles", stop=False),
        # 断面の位置（庄原 A-14 の A・B の印、目視）：A-A は東西（Y≈2,090、北を見る。左が西）、B-B は南北（X≈1,500、西を見る。
        # 左が南）。アプリは −normal の向きに見る（example_h.py と同じ）。
        call("set_section", {"origin": [0, 2090, 0], "normal": [0, -1, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [1500, 0, 0], "normal": [1, 0, 0], "name": "B-B", "drawing": True}),
        # 採光の垂直距離の測り先（lane ifix の図面の描き方）：原図 A-15・A-25 は軒裏の側まで測る（h 2,382・2,794）ので「下端」。
        # 初めの「上端」（屋根の上面、安全側）だと 2,501・2,914 で約 120 大きい（exi 誤-7）。
        call("set_drawing_choices", {"daylight_height": "underside"}),
        call("select", {"ids": []}, stop=False),
        call("pin_to_grid", stop=False),
        call("save", {"path": path, "replace": True}),
    ]
    return c


def checks() -> list[dict]:
    """段階 1〜12 と図面一式（render_drawing_set・check_drawing_set）。"""
    return ([call("site_ordinance", stop=False), call("site_region", stop=False), call("earth_floors", stop=False),
             call("area_table", stop=False), call("room_opening_inputs", stop=False),
             call("check_wall_quantity", stop=False), call("envelope_performance", stop=False),
             call("foundation_piles", stop=False), call("permit_intake_review", stop=False)] +
            [call("permit_checks", {"stage": s}, stop=False) for s in range(1, 13)] +
            [call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False)])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--save-to", default="{example_i}")
    ap.add_argument("--out", default=str(Path(__file__).with_name("example_i_calls.json")))
    ap.add_argument("--keep-going", action="store_true", help="失敗しても次へ進む（作り直しの調べ用）")
    ap.add_argument("--vicinity", help="付近見取図の位置「緯度,経度」（WGS84。人が確かめた値）")
    a = ap.parse_args()
    calls = build(a.save_to, tuple(map(float, a.vicinity.split(","))) if a.vicinity else None) + checks() + [call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    if a.keep_going:
        for c in calls:
            c["stop_on_error"] = False
    Path(a.out).write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(a.out, len(calls))


if __name__ == "__main__":
    main()
