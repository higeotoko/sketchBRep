"""例題G（docs/lanes/example-g.md）：1 階が L 字の架空の木造2階建ての台本を、MCP のコマンドの列（JSON）として書き出す。

    python tools/examples/example_g.py [--save-to <保存先 .sbr>] [--out calls.json] [--keep-going]

書き出した JSON は tools/handson/mcpcall.py で流す（何度でも作り直せる）。保存先を入れずに書き出すと
"{example_g}" のままなので、流す時に --var で渡す：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_g_calls.json --full --var example_g=<保存先 .sbr>

Windows のコンソールでは PYTHONIOENCODING=utf-8 を付ける（結果の「²」などで print が落ちる）。レーンで流す時は
SBR_AI_BRIDGE_NAME をレーン専用の名前にして、その名前でアプリ（--ai）を起こしてから流す（docs/lanes/example-g.md）。

例題 E・F と形と条件を変えてある（オーナーの決定 2026-12-02：例題F は変えずに、L 字は例題G として作る。屋根の構成を入れる）：
- 1階は L 字（通り芯 13×10 間の箱から、北東の 8×4 間を欠く）。帯（南）は 13×6 間（11,830×5,460）、袖（北西）は 5×4 間（4,550×3,640）。
  generate_frame の first_floor.outline で作る（docs/lanes/lshape.md）。
- 2階は帯の東の 7×6 間（6,370×5,460）だけ。帯の西の 6 間と袖は平屋（下屋）。
- 屋根：下屋（帯の西の 6 間と袖の L 字）は、2 階の西の外壁（X7）に上端が取り付き西へ下がる片流れ（レーン ownerans1、オーナーの答え
  2026-12-16「参考図面に準じて」：熊本県の作成例の下屋と同じ形。下屋の垂木の上端が 2 階の壁に来て、垂木掛けで受ける）。
  前は L 字の外周に寄棟を描いて上の階の形で切っていた（下屋の棟が 2 階の壁に突き当たり、垂木掛けが付かなかった）。
  2階の上は切妻（棟は東西）。屋根の構成は両方とも「屋根 金属板 立平葺き」（set_roof_type metal_standing_seam）。
- 敷地：20 m×15 m、東に幅員 4 m の道路 1 本。法22条区域（防火・準防火地域の指定なし）、第一種住居地域、横浜市 第5種高度地区。

値はすべて架空。出どころには「架空（通し確認用の例題G）」と書く。
台本は、作る（架構・壁・開口・室・階段・屋根・敷地・申請の入力・設備・壁量・基礎・省エネ）→ 保存 → 段階 1〜12 の照合
→ 図面一式（render_drawing_set・check_drawing_set）→ ファイル/終了、の順。アプリの「作業の復旧」は「あとで」を押す。
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

F = "架空（通し確認用の例題G）"
M = 910
NX, NY = 13, 10                     # 通り芯の箱（間数）
BAR_Y = 6                           # 帯（南）の奥行き 6 間
ARM_X = 5                           # 袖（北西）の幅 5 間
UX0, UX1 = 6, 13                    # 2階の X の範囲（間）
FL1, FL2, PLATE = 600, 3500, 6200
SITE = (-3000, -3000, 20000, 15000)  # 敷地：左下の x, y、幅、奥行き（mm）
CH = 2400                           # 居室の天井高
# 感知器（天井付け）の高さ：天井の面から 50 下（感知器の中心）。例題 E・F は「上の階の FL−100」に置いていて、
# 天井より上（天井裏）になり、上の階の平面図にも出ていた（docs/lanes/example-g.md の見つけた事）。
C1, C2 = FL1 + CH - 50, FL2 + CH - 50


def x(i: float) -> float:
    return i * M


W, D = x(NX), x(NY)                 # 11830 × 9100（箱）
YB, XA = x(BAR_Y), x(ARM_X)         # 5460, 4550
X2 = x(UX0)                         # 5460：2階の西の外壁


def call(tool: str, args: dict | None = None, save: str | None = None, stop: bool = True) -> dict:
    c = {"tool": tool, "args": args or {}}
    if save:
        c["save"] = save
    if not stop:
        c["stop_on_error"] = False
    return c


def br(storey: int, a, b):
    return {"storey": storey, "from": list(a), "to": list(b)}


def cross(storey: int, a, b):
    return [br(storey, a, b), br(storey, b, a)]


# 1階の L 字（通り芯の番号）。右回り・左回りどちらでもよい（lshape）。
L_OUTLINE = [[0, 0], [NX, 0], [NX, BAR_Y], [ARM_X, BAR_Y], [ARM_X, NY], [0, NY]]

# 筋かい（たすき掛け 45×90）。外周と内部の通り。開口の無い柱間に置く（開口の位置は下の OPENINGS と合わせる）。
BRACE_BAYS_1 = [
    # 南（Y1）
    ((0, 0), (1, 0)), ((5, 0), (6, 0)), ((6, 0), (7, 0)), ((9, 0), (10, 0)), ((12, 0), (13, 0)),
    # 帯の北（Y7、X6〜X14）
    ((5, 6), (6, 6)), ((6, 6), (7, 6)), ((9, 6), (10, 6)), ((12, 6), (13, 6)),
    # 袖の北（Y11）
    ((0, 10), (1, 10)), ((2, 10), (3, 10)), ((3, 10), (4, 10)),
    # 西（X1）
    ((0, 0), (0, 1)), ((0, 4), (0, 5)), ((0, 6), (0, 7)), ((0, 9), (0, 10)),
    # 東（X14）
    # （Y4〜Y5 は玄関の扉 AD1 の中を通るので置かない：レーン exinput1、審査 A-4。無くても必要壁量・四分割は足りる）
    ((13, 0), (13, 1)), ((13, 5), (13, 6)),
    # 袖の東（X6、入隅の北）
    ((5, 6), (5, 7)), ((5, 9), (5, 10)),
    # 内部 X7（2階の西の外壁の下）
    ((6, 0), (6, 1)), ((6, 5), (6, 6)),
    # 内部 X11
    ((10, 0), (10, 1)), ((10, 5), (10, 6)),
    # 内部 Y4
    ((6, 3), (7, 3)), ((12, 3), (13, 3)),
    # 内部 Y7（帯と袖の間）・X4（袖の中）
    ((0, 6), (1, 6)), ((3, 7), (3, 8)),
]
BRACE_BAYS_2 = [
    ((6, 0), (7, 0)), ((9, 0), (10, 0)), ((12, 0), (13, 0)),   # 南
    ((6, 6), (7, 6)), ((9, 6), (10, 6)), ((12, 6), (13, 6)),   # 北
    ((6, 0), (6, 1)), ((6, 3), (6, 4)), ((6, 5), (6, 6)),      # 西
    ((13, 2), (13, 3)), ((13, 3), (13, 4)), ((13, 5), (13, 6)),  # 東
    ((10, 0), (10, 1)), ((10, 2), (10, 3)),                    # 内部 X11
    ((6, 3), (7, 3)), ((12, 3), (13, 3)),                      # 内部 Y4
]


def braces():
    out = []
    for a, b in BRACE_BAYS_1:
        out += cross(1, a, b)
    for a, b in BRACE_BAYS_2:
        out += cross(2, a, b)
    return out


def wall_rows():
    """壁量の入力（set_wall_calculation の walls）：筋かいと同じ柱間。"""
    rows = []
    for storey, bays, h in ((1, BRACE_BAYS_1, 2700), (2, BRACE_BAYS_2, 2550)):
        for a, b in bays:
            d = "X" if a[1] == b[1] else "Y"
            rows.append({"id": f"w{len(rows) + 1}", "floor": str(storey), "direction": d, "spec": "brace_cross_45x90",
                         "start": [x(a[0]), x(a[1])], "end": [x(b[0]), x(b[1])], "height_mm": h, "verified": True})
    return rows


FRAME_BASE = {
    "x_bays": NX, "y_bays": NY, "module": M, "storeys": 2, "roof": "gable", "ridge_axis": "x",
    "first_floor": {"outline": L_OUTLINE},
    "second_floor": {"x": [UX0, UX1], "y": [0, BAR_Y]},
    # 内部の通りの土台：X7（2階の西の外壁の下）・X11・Y4（東の 7 間）・Y7（帯と袖の間。入隅から帯の北の外周に続く）・X4（袖の中）。
    "interior_sills": [{"from": [6, 0], "to": [6, 6]}, {"from": [10, 0], "to": [10, 6]}, {"from": [6, 3], "to": [13, 3]},
                       {"from": [0, 6], "to": [5, 6]}, {"from": [3, 6], "to": [3, 10]}],
    # 階段（ホール・階段の北の端、西から東へ上がる）の上の 2 階の床を開ける。
    "floor_openings": [{"storey": 2, "x": [6, 10], "y": [5, 6]}],
    # 1FL は設計で決めた FL1（壁・室・設備と同じ高さ）。床の積み上げ（標準：根太＋合板 12＋仕上げ 12、レーン ownerans1）は
    # 1FL を動かさず、基礎天端の方で合わせる（基礎天端 GL+376。告示1347号の立上り 30 cm 以上は満たす）。
    "levels": {"first_fl": FL1},
}

SLIDE = {"type": "sliding_double"}
DOOR_OUT = {"type": "swing_single", "hinge": "left", "swing": "out"}
DOOR_IN = {"type": "swing_single", "hinge": "left", "swing": "in"}
SLIDE1 = {"type": "sliding_single"}

# 壁の参照：create_wall の返り値。外周は外側が左になる向き（時計回り）で描く：西・袖の北・袖の東・帯の北（下屋）・
# 帯の北（2階の下）・東・南（2階の下）・南（下屋）。帯の北と南は 2 階の西の外壁の線（X7）で分ける。下屋の下の壁だけを
# 下屋の屋根まで立ち上げるため（壁の一部だけが屋根の下にあると fit_walls_to_roof は合わせられない。例題F と同じ）。
EXTERIOR_1 = [[0, 0], [0, D], [XA, D], [XA, YB], [X2, YB], [W, YB], [W, 0], [X2, 0], [0, 0]]
W1_, NA, EA, NBL, NB, E1, S1, S1L = (f"$w1.ids.{i}" for i in range(8))
W2_, N2, E2, S2 = (f"$w2.ids.{i}" for i in range(4))
# docs/410：壁を描いて別の壁を横切ると交点で分かれる。1階の X11 は Y4 を横切るので、初めから Y4 の所で 2 本に分けて描く
# （南が ids.0、北が ids.1）。ほかの内壁は T 字（端が別の壁に当たる）だけで、横切らない。2階の X11 は Y4 で止める（T 字）。
X7_1, Y4_1, X11_1, X11_1N, Y7_1, X4_1 = "$x7a.ids.0", "$y4a.ids.0", "$x11a.ids.0", "$x11a.ids.1", "$y7a.ids.0", "$x4a.ids.0"
Y4_2, X11_2 = "$y4b.ids.0", "$x11b.ids.0"
FIRST = {W1_, NA, EA, NBL, NB, E1, S1, S1L, X7_1, Y4_1, X11_1, X11_1N, Y7_1, X4_1}
NORMAL = {"S": [0, -1, 0], "E": [1, 0, 0], "N": [0, 1, 0], "W": [-1, 0, 0]}

# docs/lanes/sash.md（オーナー 2026-12-04「例題を実在の製品にしてほしい」）：外壁の引違い窓・掃き出し窓は、組み込みの
# サッシのカタログ（wood-sash-library、LIXIL の木造用）の実在の製品を置く（place_openings の 'sash'）。開口は製品の
# 内法基準寸法で、品番・U 値・η・換気に有効な面積が製品から入る。寸法は開口と同じ内法の物（1200 幅は 1195 の
# 11911、780×1100 は 740 の 07411）。扉・室内の建具はカタログに無いので、前のまま（架空の値）。
SASH_PRODUCT = "lixil-thermos2h-sliding-zairai-"
SASH_SIZES = {(1650, 2000): "terrace-16520", (1650, 1100): "mado-16511", (1200, 1100): "mado-11911",
              (780, 900): "mado-07809", (780, 1100): "mado-07411"}
SASH_CHOICE = {"frame": "ブリッジ枠", "glass": 0}  # 法22条区域：防火設備は求められないので サーモスⅡ-H
SASH_HOSTS = (W1_, NA, EA, NBL, NB, E1, S1, S1L, W2_, N2, E2, S2)  # 外壁


# docs/lanes/sash.md（3 回目、オーナー「両方立てて」）：玄関ドアと室内の開き戸も製品に。玄関は法22条区域なので防火設備でないジエスタ2（k2仕様・
# 採光なし、枠外形 924×2330）、室内の開き戸はラシッサ 標準ドア（780 幅 → 07720 の 778、800 幅 → 0820 の 824、高さ 2023）。
# 吊元・開く向きは台本の建具のまま（玄関ドアの勝手の左右は資料で確かめていないので変えない）。引戸はまだ前のまま。
ENTRANCE = {"product": "lixil-giesta2-k2-katabiraki-9242330", "glass": 0}
INTERIOR_DOOR = {780: "lixil-interior-rashissa-door-standard-hata-07720", 800: "lixil-interior-rashissa-door-standard-hata-0820"}


def sash_for(host, w, h, fit):
    """外壁の引違い（窓・掃き出し）・玄関の扉・室内の開き戸なら、カタログの製品の選び方。それ以外は None。"""
    if fit is DOOR_OUT and host in SASH_HOSTS:
        return dict(ENTRANCE)
    if fit is DOOR_IN and w in INTERIOR_DOOR:
        return {"product": INTERIOR_DOOR[w]}
    if fit is not SLIDE or host not in SASH_HOSTS:
        return None
    return dict(SASH_CHOICE, product=SASH_PRODUCT + SASH_SIZES[(w, h)])


def opening_indices(product: bool) -> dict:
    """壁ごとの開口の番号（置いた順に 1 から）：製品を置いた物（product=True）か、そうでない物。"""
    out, count = {}, {}
    for o in OPENINGS:
        host, w, h, fit = o[1], o[4], o[5], o[7]
        count[host] = count.get(host, 0) + 1
        if (sash_for(host, w, h, fit) is not None) == product:
            out.setdefault(host, []).append(count[host])
    return out


# 開口：(名前, 壁, 向き, 平面の位置 [x, y], 幅, 高さ, 窓台, 建具)
OPENINGS = [
    # 1階 南：LDK の掃き出し 2、和室の窓、納戸の窓
    ("LDK 南1", S1L, "S", [1820, 0], 1650, 2000, 0, SLIDE),
    ("LDK 南2", S1L, "S", [3640, 0], 1650, 2000, 0, SLIDE),
    ("和室 南", S1, "S", [7280, 0], 1650, 1100, 900, SLIDE),
    ("納戸 南", S1, "S", [10465, 0], 780, 900, 1200, SLIDE),
    # 1階 東（道路側）：納戸の窓、玄関の扉
    ("納戸 東", E1, "E", [W, 1820], 780, 900, 1200, SLIDE),
    ("玄関", E1, "E", [W, 3640], 780, 2000, 0, DOOR_OUT),
    # 1階 帯の北：ホール
    ("ホール 北", NB, "N", [7735, YB], 780, 900, 1200, SLIDE),
    # 1階 西：LDK・洋室
    ("LDK 西", W1_, "W", [0, 2730], 1650, 1100, 900, SLIDE),
    ("洋室 西", W1_, "W", [0, 7280], 1200, 1100, 900, SLIDE),
    # 1階 袖の北：洋室・洗面
    ("洋室 北", NA, "N", [1365, D], 780, 900, 1200, SLIDE),
    ("洗面 北", NA, "N", [4095, D], 780, 900, 1200, SLIDE),
    # 1階 内部
    ("LDK-洋室", Y7_1, "S", [2275, YB], 780, 2000, 0, DOOR_IN),
    ("LDK-洗面", Y7_1, "S", [3640, YB], 780, 2000, 0, SLIDE1),
    ("LDK-和室", X7_1, "W", [X2, 1820], 1650, 2000, 0, SLIDE),
    ("LDK-ホール", X7_1, "W", [X2, 3640], 780, 2000, 0, DOOR_IN),
    ("和室-ホール", Y4_1, "S", [8190, x(3)], 780, 2000, 0, SLIDE1),
    ("納戸-玄関", Y4_1, "S", [10465, x(3)], 780, 2000, 0, DOOR_IN),
    ("ホール-玄関", X11_1N, "W", [x(10), 3640], 800, 2000, 0, DOOR_IN),
    # 2階 南
    ("主寝室 南", S2, "S", [7280, 0], 1650, 1100, 900, SLIDE),
    ("子供室 南", S2, "S", [10010, 0], 1200, 1100, 900, SLIDE),
    # 2階 東
    ("子供室 東", E2, "E", [W, 1365], 780, 1100, 900, SLIDE),
    # 2階 北
    ("2階ホール 北1", N2, "N", [7735, YB], 780, 900, 1200, SLIDE),
    ("2階ホール 北2", N2, "N", [10465, YB], 780, 900, 1200, SLIDE),
    # 2階 西（下屋の上に出る）
    ("主寝室 西", W2_, "W", [X2, 1820], 780, 900, 1200, SLIDE),
    # 2階 内部
    ("主寝室-ホール", Y4_2, "S", [8190, x(3)], 780, 2000, 0, DOOR_IN),
    ("子供室-ホール", Y4_2, "S", [10465, x(3)], 780, 2000, 0, DOOR_IN),
]

# 開口のある壁（架構を開口つきで作り直す時の opening_hosts）
HOSTS = [W1_, NA, NB, E1, S1, S1L, X7_1, Y4_1, X11_1N, Y7_1, W2_, N2, E2, S2, Y4_2]

# 配置図の排水・擁壁（A8-4、set_site_drainage）。台所（西）・洗面（袖の北）の汚水を北へ回し、東の道路の公共ますへ。
# 納戸・トイレ（帯の東）の汚水は東のますへ。雨水は南東の雨水ますへ。擁壁なし（平坦地、架空）。
DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [-1500, 4550], "name": "No.1"},
        {"kind": "sewage_basin", "at": [-1500, 10200], "name": "No.2"},
        {"kind": "sewage_basin", "at": [4095, 10200], "name": "No.3"},
        {"kind": "sewage_basin", "at": [13800, 10200], "name": "No.4"},
        {"kind": "sewage_basin", "at": [13800, 7000], "name": "No.5"},
        {"kind": "sewage_basin", "at": [13800, 1820], "name": "No.6"},
        {"kind": "public_basin", "at": [16400, 7000], "note": "φ150（架空）"},
        {"kind": "rain_basin", "at": [12800, -1500], "name": "雨水浸透桝1"},
        {"kind": "rain_basin", "at": [-1500, -1500], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [11930, 7800], "name": "雨水浸透桝3"},
        # レーン exinput1：竪樋（規則第1条の3 表一（い）配置図の排出経路）。2 階の切妻は北・南の軒、下屋は西の軒（位置は例題の作り）。
        {"kind": "downspout", "at": [W + 100, -100], "name": "1"},
        {"kind": "downspout", "at": [-100, -100], "name": "2"},
        {"kind": "downspout", "at": [W + 100, YB + 100], "name": "3"},
    ],
    "routes": [
        {"kind": "sewage", "points": [[-1500, 4550], [-1500, 10200], [4095, 10200], [13800, 10200], [13800, 7000],
                                      [16400, 7000]], "pipe": "VUφ100", "slope": "1/100"},
        {"kind": "sewage", "points": [[13800, 1820], [13800, 7000]], "pipe": "VUφ100", "slope": "1/100"},
        {"kind": "rain", "points": [[W + 100, -100], [12800, -1500]], "pipe": "VUφ100", "slope": "1/100"},
        {"kind": "rain", "points": [[-100, -100], [-1500, -1500]], "pipe": "VUφ100", "slope": "1/100"},
        {"kind": "rain", "points": [[W + 100, YB + 100], [11930, 7800]], "pipe": "VUφ100", "slope": "1/100"},
    ],
    "rain_outlet": "敷地内浸透（雨水浸透桝 3 か所）（架空）",
    "sewers": [{"points": [[19000, -6000], [19000, 15000]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True,
    "source": "架空の下水道台帳・現況測量図（例題G）",
}

ROOMS = [
    # (保存名, 名前, 位置, 床, 用途, 床, 壁, 天井, 天井高, 採光の区分, 換気)
    ("rLDK", "LDK", [x(3), x(3)], FL1, "居間・食事室・台所", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "dwelling", "window"),
    ("rWA", "和室", [x(8), x(1.5)], FL1, "和室", "畳", "珪藻土塗り", "杉板張り", 2400, "dwelling", "window"),
    ("rNAN", "納戸・トイレ", [x(11.5), x(1.5)], FL1, "納戸・便所", "クッションフロア", "ビニルクロス", "ビニルクロス", 2400, "none", ""),
    ("rHALL", "ホール・階段", [x(8), x(4.5)], FL1, "廊下・階段", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "none", ""),
    ("rGEN", "玄関", [x(11.5), x(4.5)], FL1, "玄関", "タイル", "ビニルクロス", "ビニルクロス", 2400, "none", ""),
    ("rYO", "洋室", [x(1.5), x(8)], FL1, "寝室", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "dwelling", "window"),
    ("rSEN", "洗面・浴室", [x(4), x(8)], FL1, "洗面所・浴室", "クッションフロア", "ビニルクロス", "バスパネル", 2200, "none", "equipment"),
    ("rMAS", "主寝室", [x(8), x(1.5)], FL2, "寝室", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "dwelling", "window"),
    ("rKID", "子供室", [x(11.5), x(1.5)], FL2, "子供室", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "dwelling", "window"),
    ("rHALL2", "2階ホール", [x(9.5), x(4.5)], FL2, "廊下", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "none", ""),
]

# docs/lanes/fixtures.md：水回りの器具（製品、クリックする所、左右反転）。洗面・浴室（袖の東、2 間×4 間）に UB 1616（北の端）・
# 洗面化粧台 750（西の壁）・洗濯機パン 740×640（東の壁）、納戸・トイレに便器 サティス S（北の壁）、LDK の西の壁にキッチン
# 壁付 I 型 2100。
FIXTURES = [
    ("lidea-1616", (3640, 8900), False),
    ("piara-750", (2850, 6200), False),
    ("pf-7464", (4400, 6300), False),
    ("satis-s", (11400, 2500), False),
    ("sierra-wall-2100", (300, 4400), True),
]

SX, SY, SW, SD = SITE
SITE_PTS = [[SX, SY, 0], [SX + SW, SY, 0], [SX + SW, SY + SD, 0], [SX, SY + SD, 0]]
L_MM = [[x(i), x(j)] for i, j in L_OUTLINE]
# 下屋の外形（帯の西の 6 間と袖）：辺 1（X7、2 階の西の外壁）が上端。
LOWER_MM = [[0, 0], [X2, 0], [X2, YB], [XA, YB], [XA, D], [0, D]]


def dev(kind, pos, air=None, note=None, mount=None):
    a = {"kind": kind, "position": pos}
    if air:
        a["airflow"] = air
    if note:
        a["note"] = note
    if mount:
        a["mount"] = mount
    return call("place_device", a)


def area_m2(pts) -> float:
    s = 0.0
    for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
        s += x0 * y1 - x1 * y0
    return round(abs(s) / 2 / 1e6, 2)


def build(path: str) -> list[dict]:
    c: list[dict] = [
        call("ui_windows"),
        # オーナーの「作業の復旧」は必ず「あとで」（#4）。破棄しない。
        call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False),
        call("ui_windows"),
        # 1. 架構：1階は L 字（first_floor.outline）、2階は帯の東の 7×6 間。
        call("generate_frame", {"system": "timber", "recipe": "post_beam_2storey", "inputs": FRAME_BASE, "preview": True},
             save="pv"),
        call("generate_frame", {"system": "timber", "recipe": "post_beam_2storey", "inputs": FRAME_BASE, "preview": False,
                                "expected_revision": "$pv.revision"}, save="frame"),
        call("get_levels"),
        # 2. 壁：外周と内部の通り。長い壁を先に描き、横切る壁は交点で分けて描く（docs/410）。
        call("create_wall", {"points": EXTERIOR_1, "type": "exterior_siding", "base": FL1, "height": FL2 - FL1}, save="w1"),
        call("create_wall", {"points": [[X2, 0], [X2, YB]], "type": "interior_board", "base": FL1, "height": FL2 - FL1},
             save="x7a"),
        call("create_wall", {"points": [[X2, x(3)], [W, x(3)]], "type": "interior_board", "base": FL1, "height": FL2 - FL1},
             save="y4a"),
        call("create_wall", {"points": [[x(10), 0], [x(10), x(3)], [x(10), YB]], "type": "interior_board", "base": FL1,
                             "height": FL2 - FL1}, save="x11a"),
        call("create_wall", {"points": [[0, YB], [XA, YB]], "type": "interior_board", "base": FL1, "height": FL2 - FL1},
             save="y7a"),
        call("create_wall", {"points": [[x(3), YB], [x(3), D]], "type": "interior_board", "base": FL1, "height": FL2 - FL1},
             save="x4a"),
        call("create_wall", {"points": [[X2, 0], [X2, YB], [W, YB], [W, 0], [X2, 0]], "type": "exterior_siding",
                             "base": FL2, "height": PLATE - FL2}, save="w2"),
        call("create_wall", {"points": [[X2, x(3)], [W, x(3)]], "type": "interior_board", "base": FL2,
                             "height": PLATE - FL2}, save="y4b"),
        call("create_wall", {"points": [[x(10), 0], [x(10), x(3)]], "type": "interior_board", "base": FL2,
                             "height": PLATE - FL2}, save="x11b"),
    ]
    # 3. 開口
    for name, host, side, at, w, h, sill, fit in OPENINGS:
        base = FL1 if host in FIRST else FL2
        args = {"host": host, "face_normal": NORMAL[side], "at": [at[0], at[1], base + sill + h / 2], "sill": sill}
        sash = sash_for(host, w, h, fit)
        args.update({"sash": sash} if sash else {"width": w, "height": h, "fitting": fit})
        c.append(call("place_openings", args))
    # 4. 室・仕上げ・採光の区分
    for key, name, at, base, use, fl, wl, cl, ch, kind, vent in ROOMS:
        c.append(call("create_room", {"at": at, "base": base, "name": name}, save=key))
        # レーン colsize：建具の室内側の材料（令第20条の7、使用建築材料表の行「建具」）。架空の値（区分は set_interior_materials）。
        c.append(call("set_room_finish", {"id": f"${key}.id", "use": use, "floor": fl, "wall": wl, "ceiling": cl,
                                          "ceiling_height": ch, "fittings": "木製建具"}))
        c.append(call("set_room_daylight", {"id": f"${key}.id", "kind": kind, "ventilation": vent}))
    c += [
        # 5. 階段（ホール・階段の北の端、西から東へ上がる）
        # レーン sheeteyes2：登り口の前が 195 しか無かったので、東へ寄せて踏面を 195 に（登り口の前 約 780、2 階の床の穴 X7〜X11 の中）。
        call("create_stair", {"path": [[9040 - 2730, x(5) + 455], [9040, x(5) + 455]], "base": FL1, "top": FL2,
                              "width": 780, "risers": 15, "handrail": "both"}),
        # 6. 屋根：2階の上は切妻（棟は東西）。下屋は L 字（帯の西・袖）の片流れ、上端（X7）が 2 階の西の外壁に取り付く
        #    （辺 1 = X7 が壁の辺）。西へ下がる。熊本県の作成例の下屋と同じ形（レーン ownerans1）。
        call("create_roof", {"outline": [[X2, 0], [W, 0], [W, YB], [X2, YB]], "kind": "gable", "height": PLATE, "pitch": 4,
                             "eave": 600, "gable_eave": 450, "gable_sides": [1, 3]}, save="roof2"),
        # 勾配 1.5 寸：下屋の奥行き 6 間（5,460）を 2 階の壁まで上がるので、4 寸だと壁での高さが FL2＋約 2,180 になり、主寝室の
        # 西の窓（腰 1,200）が屋根の下に隠れる。1.5 寸で壁の所 FL2＋約 820（金属板の立平葺きの勾配の範囲）。
        call("create_roof", {"outline": LOWER_MM, "kind": "shed", "height": FL2, "pitch": 1.5, "eave": 600, "gable_eave": 450,
                             "fall": [-1, 0], "wall_sides": [1]}, save="roof1"),
        call("roof_info", {"id": "$roof1.id"}),
        call("fit_walls_to_roof", {"roof": "$roof2.id"}),
        # 下屋の下の外壁（西・袖の北・袖の東・帯の北の下屋の分・南の下屋の分）を下屋の屋根まで立ち上げる。
        call("fit_walls_to_roof", {"roof": "$roof1.id", "walls": [W1_, NA, EA, NBL, S1L]}),
        # 屋根の構成（docs/lanes/rooflayers.md）：両方とも 金属板 立平葺き。
        call("set_roof_type", {"ids": ["$roof2.id", "$roof1.id"], "type": "metal_standing_seam"}),
        # 下屋が 2 階の壁に当たる所の雨押さえ（docs/405）。
        call("flash_roof", {"id": "$roof1.id"}, stop=False),
        # 7. 架構を開口つき・筋かいつきで作り直す（docs/343）
        call("generate_frame", {"replace": "$frame.frame", "inputs": dict(FRAME_BASE, braces=braces(),
             opening_hosts=HOSTS, omit_columns_in_openings=True), "preview": True}, save="pv2"),
        call("generate_frame", {"replace": "$frame.frame", "inputs": dict(FRAME_BASE, braces=braces(),
             opening_hosts=HOSTS, omit_columns_in_openings=True), "preview": False,
             "expected_revision": "$pv2.apply.expected_revision"}, save="frame2"),
        # 8. 敷地：20 m × 15 m。東に幅員 4 m の道路 1 本。
        call("create_polygon", {"points": SITE_PTS, "name": "敷地"}, save="site"),
        call("set_site_boundary", {"outline": "$site.id", "source": "架空の地積測量図（例題G）"}),
        # 境界標（レーン sheeteyes1）：道路との境の点は金属標、隣地どうしの点はコンクリート杭（架空の測量図の決め）。
        call("set_site_markers", {"points": [{"point": k, "marker": "metal" if k in (2, 3) else "concrete"} for k in (1, 2, 3, 4)],
                                  "source": "架空の地積測量図（例題G）"}),
        call("set_site_north", {"angle": 8, "source": "架空の地積測量図（例題G）", "checked_on": "2026-12-02"}),
        call("set_site_road", {"start": SITE_PTS[1], "end": SITE_PTS[2], "kind": "法42条1項1号道路（架空）", "width_m": 4.0,
                               "frontage_m": SD / 1000, "source": "架空の道路台帳（例題G）"}),
        call("set_site_height_conditions", {"zone": "residential_1", "district": "yokohama_5",
                                            "source": "架空の都市計画図（例題G）"}),
        # docs/lanes/region2.md: the region's rules on the site (横浜市建築基準条例 第3条・第4条): a flat site on its roads.
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "source": "架空の現況測量図（例題G）"}),
        call("set_site_zone", {"zone": "residential", "source": "架空の都市計画図（例題G）"}),
        # 地区計画・建築協定（docs/406 その 13 の 2、docs/lanes/district.md §4）
        call("set_district_plan", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("create_polygon", {"points": [p + [0] for p in L_MM], "name": "接地外周"}, save="contact"),
        call("set_site_ground", {"outline": "$contact.id", "datum": "KBM（架空）", "source": "架空の高低測量（例題G）",
                                 # 測点は接地外周（L 字）の 6 つの隅と同じ点・同じ順（違うと断られる）。
                                 "samples": [p + [z] for p, z in zip(L_MM, (0, 100, 120, 90, 60, 40))], "datum_z": -100}),
        # 接地外周に建物（架構）を関連付ける：画面の「建物の接地外周・高さ」から（例題 E・F と同じ手順）
        call("select", {"ids": []}, stop=False),
        call("ui_trigger", {"action": "siteGroundAction"}),
        call("ui_set", {"window": "建物の接地外周・高さ", "widget": "siteGroundBuilding", "value": "$frame.frame"}),
        call("ui_set", {"window": "建物の接地外周・高さ", "widget": "siteGroundConfirmPlacement", "value": True}, stop=False),
        call("ui_click", {"window": "建物の接地外周・高さ", "widget": "OK"}),
        call("ui_windows"),
        call("set_site_drainage", DRAINAGE),
        call("set_vicinity_map", {"lat": 35.5180, "lon": 139.5950, "zoom": 16, "layer": "pale"}),
        # 延焼ライン：北・西・南の隣地境界線と、東の道路の中心線（法22条区域でも、法23条の外壁の範囲に使う）。
        call("set_fire_spread_conditions", {"boundaries": [{"start": SITE_PTS[2], "end": SITE_PTS[3]},
                                                           {"start": SITE_PTS[3], "end": SITE_PTS[0]},
                                                           {"start": SITE_PTS[0], "end": SITE_PTS[1]}],
                                            "parallel_road_confirmed": True, "source": F}),
        # 高さ：第一種住居地域（道路斜線 1.25・適用距離 20 m、隣地斜線 20 m＋1.25）、第5種高度地区（北側 10 m）。
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": 4000 * 1.25, "slope": 1.25, "width_m": 4, "distance_m": 20,
                                                          "setback_m": 3.564},  # ポーチの先まで（examplefix2。庇の先は 3.575）
                                  "neighbor": {"rise_m": 20, "slope": 1.25},
                                  "north_rise_m": 10, "district": True, "single_north_road": False,
                                  "boundaries": [[SITE_PTS[0], SITE_PTS[1]], [SITE_PTS[2], SITE_PTS[3]],
                                                 [SITE_PTS[3], SITE_PTS[0]]]}),
        # 9. 計画概要
        call("set_project_outline", {"items": {
            "project_name": "架空住宅G新築工事", "client": "架空 建築主G", "designer": "架空設計事務所",
            "supervisor": "架空設計事務所", "contractor": "未定", "structural_review": "not_required",
            "review_exception": "no",  # A5-3 (docs/lanes/intake.md): 第四面 11 イ
            "energy_plan": "not_required", "address": "横浜市港北区架空町4番5", "city_planning": "urbanization",
            "fire_zone": "article22", "main_use": "一戸建ての住宅", "use_code": "08010", "work_kind": "new",
            "structure": "木造", "structural_method": "specification", "start_date": "2027-06-01", "finish_date": "2027-12-20",
            "form_building_above": "2", "form_building_below": "0", "form_building_other": "0",
            # レーン exinput1（審査 A-14・A-9）：指定建蔽率・指定容積率（用途地域に合わせた架空の値）と建築主の住所。
            "designated_coverage": "60", "designated_far": "200", "form_client_kana": "カクウ ケンチクヌシ",
            "form_client_address": "横浜市港北区架空町4番5", "use_district": "residential_1",
            "source": "架空の登記事項証明書・都市計画図（例題G）",
            "form_supervisor_name": "架空 監理者G", "form_supervisor_grade": "second",
            "form_supervisor_authority": "神奈川県知事", "form_supervisor_number": "00004",
            "form_designer_name": "架空 設計者G", "form_designer_grade": "second",
            "form_designer_authority": "神奈川県知事", "form_designer_number": "00005"}}),
        call("set_equipment", {"items": [
            # レーン smallfix10（docs/406 その 16 の 2 と同じ考え）：段階9「換気設備の品番」。例題は架空の品番と書き、出典もそう書く。
            {"kind": "ventilation", "name": "第3種換気（架空）", "count": 2, "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)",
             "source": F + "（品番も架空の品番（例題））"},
            {"kind": "ventilation", "name": "浴室換気扇（架空）", "count": 1, "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)",
             "source": F + "（品番も架空の品番（例題））"},  # 24 時間換気とは別の 1 台（レーン sheeteyes2）
            {"kind": "hot_water", "name": "潜熱回収型給湯器（架空）", "value": "モード熱効率 83.7%", "source": F},
            {"kind": "heating_cooling", "name": "ルームエアコン（架空）", "value": "エネルギー消費効率の区分（い）", "count": 5,
             "source": F},
            {"kind": "lighting", "name": "LED 照明（架空）", "value": "全てLED", "source": F}]}),
        call("set_structural_materials", {"items": [
            {"role": "default", "material": "すぎ", "grade": "E70 機械等級区分", "source": F},
            {"role": "sill", "material": "ひのき", "grade": "無等級（防腐処理）", "source": F},
            {"role": "floor_sheathing", "material": "構造用合板", "grade": "特類 2級 t28", "source": F}]}),
        # docs/404: ビニルクロスは、せっこうボード下地で準不燃材料の認定品とした（架空。製品の認定番号は資料で確かめる）。
        call("set_interior_materials", {"items": [
            {"name": n, "class": "exempt", "mark": m, "source": F,
             **({"fire": "quasi_noncombustible"} if n == "ビニルクロス" else {})} for n, m in (
                ("フローリング", "F☆☆☆☆"), ("ビニルクロス", "F☆☆☆☆"), ("クッションフロア", "F☆☆☆☆"), ("畳", "対象外"),
                ("珪藻土塗り", "対象外"), ("杉板張り", "対象外"), ("タイル", "対象外"), ("バスパネル", "対象外"),
                ("木製建具", "F☆☆☆☆"))]}),
        call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-11-20",
                                       "soil": "関東ローム（架空）", "allowable_kn_m2": 30,
                                       "basis": "SWS試験の結果から（架空）", "improvement": "なし", "frost_depth_mm": 0,
                                       "source": F}),
        call("set_structural_specs", {"roofing": "ガルバリウム鋼板 立平葺き（架空）",
                                      "frame_method": "在来軸組構法（令46条）", "joints": "告示1460号による金物（架空）",
                                      "wall_base": "透湿防水シート・通気胴縁（架空）",
                                      "decay": "土台ひのき・地面から1m以内の柱・筋かいに防腐防蟻剤（架空）", "source": F,
                                      # 令22条：床下の換気は基礎パッキン（架空の製品。1 m あたりの有効面積は製品の資料で確かめる）。
                                      "underfloor_vent": "packing", "packing_cm2_per_m": 75, "rodent_guard": True}),
        # 法22条区域の木造：外壁の延焼のおそれのある部分は準防火構造以上（法23条）、屋根は法22条（告示1361号＝1365号 第1）。
        # 軒裏の規定は掛からない（対象外）ので入れない。外壁は exterior_siding（窯業系サイディング 16）に合う防火構造の仕様（準防火構造より上）。
        call("set_fire_envelope", {"wall": "w_ho_siding", "roof": "r_noncomb", "source": F}),
    ]
    # 10. 設備（感知器と付け方・こんろ・フード・給気口・換気扇・アンダーカット・点検口・給湯器）
    c += [
        # 台所（LDK の西の壁際）は熱感知器、寝室・階段の上端は煙感知器。どれも天井付け（壁・はりから 0.6 m 以上）。
        dev("heat_detector", [1365, x(5), C1], mount="ceiling"),
        dev("smoke_detector", [x(8), 1365, C1], mount="ceiling"),          # 和室
        dev("smoke_detector", [1365, x(8), C1], mount="ceiling"),          # 洋室（袖）
        dev("smoke_detector", [x(7), x(4), C1], mount="ceiling"),          # 1階ホール
        dev("smoke_detector", [x(8), 1365, C2], mount="ceiling"),        # 主寝室
        dev("smoke_detector", [10465, 1365, C2], mount="ceiling"),       # 子供室
        # 2階の階段の上端（東の端 x≒8660）のまわり 0.9 m の中で、東（X11）・北の壁から 0.91 m。
        dev("smoke_detector", [x(9), x(5), C2], mount="ceiling"),
        call("place_device", {"kind": "cooking_appliance", "position": [400, 4680, FL1 + 850],
                              "note": "ガスこんろ 都市ガス 10.78kW（架空）"}, save="stove"),
        # docs/395（火を使用する室）：こんろの燃料と発熱量。
        call("change_device", {"id": "$stove.id", "fuel": "city_gas", "heat": 10.78}),
        call("place_device", {"kind": "range_hood", "position": [250, 4680, FL1 + 2100], "airflow": [-1, 0],
                              "note": "FL+2100（亜鉛鉄板）"}, save="hood"),
        # レンジフード：排気フード イ形、有効換気量（架空の製品資料の値）。告示1826号 第三 の必要換気量と比べる。
        call("change_device", {"id": "$hood.id", "hood": "i", "flow_m3h": 450,
                               "flow_source": "架空のレンジフードの製品資料（静圧－風量。例題G）"}),
        dev("supply_vent", [5125, 150, FL1 + 2100], [0, 1], "100φ FL+2100"),
        dev("supply_vent", [8525, 150, FL1 + 2100], [0, 1], "100φ FL+2100"),
        dev("supply_vent", [150, 5800, FL1 + 2100], [1, 0], "100φ FL+2100"),
        dev("supply_vent", [5775, 150, FL2 + 2100], [0, 1], "100φ FL+2100"),
        dev("supply_vent", [W - 150, 2415, FL2 + 2100], [-1, 0], "100φ FL+2100"),
        dev("exhaust_fan", [3070, D - 150, FL1 + 2100], [0, 1], "100φ FL+2100"),
        dev("exhaust_fan", [11235, YB - 150, FL2 + 2100], [0, 1], "24h 100φ 60 m³/h FL+2100"),
        # レーン exinput1（審査 B-13）：1 階の 24 時間換気の排気機（LDK の西の壁）。前はレンジフードと浴室の換気扇だけだった。
        call("place_device", {"kind": "exhaust_fan", "position": [150, 1525, FL1 + 2100], "airflow": [-1, 0],
                              "note": "24h 100φ 120 m³/h FL+2100"}, save="fan24"),
        # 調理室の換気扇なので有効換気量も入れる（無いと火気使用室の換気が「入力不足」）。
        call("change_device", {"id": "$fan24.id", "flow_m3h": 120, "flow_source": "架空の換気扇の製品資料（静圧－風量。例題G）"}),
        dev("undercut", [3640, YB, FL1 + 100], [0, 1]),
        # 和室 → ホール、洋室 → LDK（換気経路が排気の換気扇までつながるように）。
        dev("undercut", [8190, x(3), FL1 + 100], [0, 1]),
        dev("undercut", [2275, YB, FL1 + 100], [0, -1]),
        dev("undercut", [X2, 3640, FL1 + 100], [-1, 0]),  # ホール → LDK
        dev("undercut", [8190, x(3), FL2 + 100], [0, 1]),
        dev("undercut", [10465, x(3), FL2 + 100], [0, 1]),
        dev("floor_hatch", [6825, 3295, FL1]),
        dev("water_heater", [10465, YB + 300, FL1 + 400]),
    ]
    # 10b. 水回りの器具（docs/lanes/fixtures.md：LIXIL、サイズ違いだけ）。人がツールバーの「水回り」でサイズを選び、室の中を
    # クリックするのと同じ置き方（front を渡さない）。キッチンは左右反転（シンクを南の端に。こんろは機器のこんろ等が北の端）。
    c += [call("place_fixture", {"product": p, "position": [px, py, FL1], **({"mirrored": True} if m else {})})
          for p, (px, py), m in FIXTURES]
    # 10c. 設備図（docs/lanes/mep1.md、規則1条の3 第4項 表一（五）（十））：点（受電点・電力量計・分電盤・水道メーター・止水弁・
    # 通気管・ガス）、配管設備の使用材料表・仕様書、電源の種類。器具の排水は最寄りの汚水ますへ自動でつながる。位置も値も架空。
    MEP_F = "架空（例題）"
    c += [
        dev("water_meter", [15500, 6500, 0], note="20φ（架空）"),
        dev("stop_valve", [15000, 6500, 0], note="20φ（架空）"),
        dev("service_point", [W + 400, 6000, FL2 + 1700], note="架空引込み（架空）"),
        dev("power_meter", [W + 400, 6500, FL1 + 1500]),
        dev("distribution_board", [x(10) + 70, 5300, FL1 + 1800], note="主幹 50A（架空）"),
        dev("vent_pipe", [4550, 7508, FL1], note="VP50（架空）"),
        dev("vent_pipe", [11830, 2503, FL1], note="VP50（架空）"),
        dev("gas_meter", [-400, 5000, 0], note="都市ガス（架空）"),
        dev("gas_cock", [200, 4960, FL1 + 600]),
        call("set_pipe_materials", {"rows": [
            {"system": "service", "place": "屋外埋設", "material": "水道用ポリエチレン二層管", "diameter": "20φ", "source": MEP_F},
            {"system": "water", "place": "床下・壁内", "material": "架橋ポリエチレン管", "diameter": "13・16φ",
             "measure": "保温材付き（防露）", "source": MEP_F},
            {"system": "hot_water", "place": "床下・壁内", "material": "架橋ポリエチレン管", "diameter": "13・16φ",
             "measure": "保温材付き", "source": MEP_F},
            {"system": "drain", "place": "屋外埋設", "material": "硬質ポリ塩化ビニル管（VU）", "diameter": "100φ", "source": MEP_F},
            {"system": "drain", "place": "床下", "material": "硬質ポリ塩化ビニル管（VP）", "diameter": "40・50・75φ", "source": MEP_F},
            {"system": "vent", "place": "壁内", "material": "硬質ポリ塩化ビニル管（VP）", "diameter": "50φ", "source": MEP_F},
            {"system": "gas", "place": "屋外・床下", "material": "ガス用ポリエチレン管・フレキ管（ガス事業者の指定品）", "source": MEP_F}]}),
        call("set_plumbing_spec", {"items": {
            "corrosion": "地中埋設の金属管なし（樹脂管）（架空：例題）",
            "safety_device": "給湯器に逃し弁・過熱防止装置（製品の標準）（架空：例題）",
            "backflow": "水栓は有効な吐水口空間を確保する（架空：例題）",
            "freeze": "屋外露出部の給水管に保温材を巻く（架空：例題）",
            "tank_rust": "該当なし（給水タンクを設けない直結給水のため）（架空：例題）",
            "water_hammer": "給水管にはウォーターハンマー防止措置を行う（水撃防止器）（架空：例題）",
            "gas_joint": "ねじ接合（ガス事業者の施工）（架空：例題）",
            "gas_overflow": "マイコンメーター（ガスメーター）による（架空：例題）",
            "trap": "器具トラップの封水深 50〜100 mm（製品）（架空：例題）"}}),
        call("set_electrical_service", {"supply": "単相3線式 100V/200V", "service": "架空引込み", "source": MEP_F}),
        # 段 2：経路の案（器具・メーター・ますのつながりから。直交・床下・勾配なし）と、排水の算出の基準。政令・告示
        # （令129条の2の4、昭50建告1597号）に管径・勾配の数値が無いので、基準は人が採る物。ここは架空の仮の値。
        call("apply_pipe_routes"),
        call("set_drain_basis", {"name": "例題の仮の基準（架空。実際は申請先・自治体の排水設備の指針による）", "source": MEP_F,
                                 "slopes": [{"max_diameter": 75, "min_slope": "1/50"}, {"max_diameter": 150, "min_slope": "1/100"}]}),
        call("list_pipe_runs", stop=False),
        call("mep_review", stop=False),
    ]
    # 11. 開口の採光・換気・省エネ（法22条区域なので、外壁開口部の防火設備は求められない＝入れない）
    win_hosts = [S1, S1L, E1, NB, W1_, NA, S2, E2, N2, W2_]
    c.append(call("set_room_ventilation", {"id": "$rSEN.id", "fan_m3h": 100, "fan_unit": "浴室換気扇（架空）"}))
    # 居室の機械換気（令20条の8・告示274号）：第3種（給気口＋排気機）。1階は洗面の換気扇、2階はホールの換気扇で、
    # 階ごとに 1 台として合計と比べる。空気圧は告示274号 第1 三 ロ（下地・断熱材も F☆☆☆☆）、能力は壁付けの換気扇で
    # ダクトがほぼ無い「明らか」な場合とした（扱いは審査機関に確かめる、と同じ）。値はすべて架空。
    for key, unit, m3h in (("rLDK", "1階 第3種換気（架空）", 120), ("rWA", "1階 第3種換気（架空）", 120),
                           ("rYO", "1階 第3種換気（架空）", 120), ("rMAS", "2階 第3種換気（架空）", 60),
                           ("rKID", "2階 第3種換気（架空）", 60)):
        c.append(call("set_room_ventilation", {"id": f"${key}.id", "fan_unit": unit, "fan_m3h": m3h, "method": "type3",
                                               "air_pressure": "f3star", "capacity": "obvious",
                                               "capacity_basis": "壁付けの換気扇でダクトがほぼ無い（製品の静圧－風量から。" + F + "）"}))
    # docs/lanes/smallfix3.md：主寝室の西の窓（W2_、下屋の上に出る）にも係数（前は無く、主寝室が未評価だった）。
    # 採光の係数は算定の値（架空）。換気に有効な面積は製品（カタログ）から入っているので、ここでは入れない。
    for h in (S1, S1L, W1_, NA, S2, E2, W2_):
        c.append(call("set_opening_daylight", {"host": h, "factor": 1.0,
                                                "basis": "隣地境界線・道路の反対側の境界線までの水平距離から算定 " + F}))
    # 製品の無い外壁の開口（玄関の扉）だけ、前のとおり架空の性能。
    others = opening_indices(False)
    for h in win_hosts:
        if others.get(h):
            c.append(call("set_opening_performance", {"host": h, "openings": others[h], "u_value": 2.33,
                                                      "glass": "Low-E 複層ガラス A12（架空）", "source": F, "solar_gain": 0.6}))
    # 12. 壁量・基礎・省エネ
    floors = [
        {"id": "1", "name": "1階", "area_m2": area_m2(L_MM), "weight_kn": 240, "wind_x_m2": 39.50, "wind_y_m2": 50.61,  # 見付面積算定図の区画の和（審査 A-1）
         "walls_complete": True, "plan": {"x": [0, W], "y": [0, D]}, "side_areas_m2": "$frame.first_floor.side_areas_m2"},
        {"id": "2", "name": "2階", "area_m2": round((W - X2) * YB / 1e6, 2), "weight_kn": 85, "wind_x_m2": 12.39,
         "wind_y_m2": 18.38, "walls_complete": True, "plan": {"x": [X2, W], "y": [0, YB]}},
    ]
    # docs/lanes/permit-gaps.md：2 階が載らない側端（下屋）は平屋として必要壁量を出す（審査マニュアル p.99 図3-18）。
    # docs/lanes/loads.md：下屋の重さは入れない（モデルから積み上げる：屋根・もや・天井・壁の上半分 × 令84条の表の値）。
    # 人が入れる時は、壁量の画面の「下屋の重さ kN」（lean_to_weight_kn）。入れた値が先に使われる（例題F はそうしている）。
    c += [
        call("set_wall_calculation", {"inputs": {"height_m": 7.4, "co_designated": False, "wind_coefficient_cm_m2": 50,
                                                 "input_basis": "荷重・見付面積は " + F, "floors": floors,
                                                 "walls": wall_rows()}}),
        # docs/lanes/smallfix3.md：布基礎の内側に防湿コンクリート（土間）60。基礎の画面の「防湿コンクリート（土間）の厚さ」と
        # 同じ入力。鋼製束はこの上に立つ（段階8「土台・柱の支え」）。厚さは架空。
        call("generate_foundation", {"inputs": {"frame": "$frame.frame", "damp_proof_thickness": 60}, "preview": True}, save="fd"),
        call("generate_foundation", {"inputs": {"frame": "$frame.frame", "damp_proof_thickness": 60}, "preview": False,
                                     "expected_revision": "$fd.revision"}, save="fdA"),
        # docs/lanes/rebarloft.md：基礎の配筋（告示1347号 第一と照らす）と人通口（内部の立上り、補強は設計の選び）。値は架空
        # （熊本県の作成例・審査マニュアルの形）。画面では ツール › 基礎 › 配筋・人通口。
        call("generate_foundation", {"replace": "$fdA.foundation", "preview": True, "inputs": {
            "rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1},
                      "vertical": {"bar": "D10", "pitch": 300, "hook": True}, "footing": {"bar": "D10", "pitch": 300},
                      "footing_edge": {"bar": "D10"}, "grade": "SD295", "concrete_fc": 24, "slump": 18,
                      "cover_stem": 40, "cover_base": 60, "source": F},
            "passages": [{"at": [x(7.5), x(3)], "reinforcement": {"bar": "D13", "extend": 550, "diagonal": "D10", "anchorage": 400}}]}},
             save="fdR"),
        call("generate_foundation", {"replace": "$fdA.foundation", "preview": False, "expected_revision": "$fdR.revision", "inputs": {
            "rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1},
                      "vertical": {"bar": "D10", "pitch": 300, "hook": True}, "footing": {"bar": "D10", "pitch": 300},
                      "footing_edge": {"bar": "D10"}, "grade": "SD295", "concrete_fc": 24, "slump": 18,
                      "cover_stem": 40, "cover_base": 60, "source": F},
            "passages": [{"at": [x(7.5), x(3)], "reinforcement": {"bar": "D13", "extend": 550, "diagonal": "D10", "anchorage": 400}}]}}),
        call("foundation_ground_table", stop=False),
        # docs/lanes/permit-gaps.md：架構の床束（鋼製束・未選定）に使う製品。構造・材料の入力 › 鋼製束 と同じ入力（値も製品も架空）。
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700,
                                                       "load_kn": 9.0, "source": F}], "use": "鋼製束（架空）"}),
        # docs/lanes/loads.md：荷重の入力（構造・材料の入力 › 荷重 と同じ入力）。屋根の金属板は既定で令84条の「薄鉄板ぶき」。
        # 令84条の表に行が無い物（サイディング・せっこうボード・天井）は、製品の資料の値を入れる所：ここは架空の値。
        call("set_load_inputs", {"parts": {
            "wall_out:exterior_siding": {"n_m2": 200, "source": F}, "wall_in:exterior_siding": {"n_m2": 100, "source": F},
            "wall_out:interior_board": {"n_m2": 100, "source": F}, "wall_in:interior_board": {"n_m2": 100, "source": F},
            "ceiling": {"n_m2": 100, "source": F}, "floor": {"row": "floor_board"}}}),
        # docs/lanes/beamcheck.md：上の階の柱を受ける梁の参考の照合に使う、梁の材（構造・材料の入力 › 梁の材 と同じ入力）。
        # 使用構造材料の「すぎ E70 機械等級区分」に合わせて告示第1452号の行を選ぶ。ヤング係数は告示に無いので架空の値と出典。
        call("set_beam_timber", {"roles": {"default": {"row": "machine/sugi/E70", "e": 7000, "e_source": F}}}),
        call("set_energy_route", {"route": "spec", "region": 6, "source": F}),
        # docs/lanes/smallfix3.md：1 階の床（床ツールの床、合板 24）と床の断熱（大引の間に充填）・工法。外皮の入力表の「床」の行が、
        # 室からの仮の行（「床ツールの床が無い」）でなく、この床と断熱から埋まる。値も製品も架空。
        call("create_slab", {"outline": L_MM, "top": FL1, "thickness": 24}, save="floor1"),
        call("set_insulation", {"ids": ["$floor1.id"], "material": "押出法ポリスチレンフォーム 3種（架空）", "thickness_mm": 65,
                                "conductivity": 0.028, "placement": "fill", "source": F}),
        # 工法・断熱の位置：架構の床は根太レス（合板 24）なので剛床工法（外皮の入力表の「工法」、AI では set_envelope_inputs）。
        call("set_envelope_inputs", {"items": [{"id": "$floor1.id", "method": "rigid"}]}),

        call("set_insulation", {"ids": [W1_, NA, EA, NBL, NB, E1, S1, S1L, W2_, N2, E2, S2], "material": "グラスウール 16K",
                                "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": F}),
        call("set_insulation", {"ids": ["$roof2.id", "$roof1.id"], "material": "グラスウール 16K", "thickness_mm": 180,
                                "conductivity": 0.038, "placement": "fill", "source": F}),
        # docs/lanes/doma.md（docs/428 P0'）：玄関の土間。玄関（3×3 間）のうち、玄関の扉（東の外壁、Y=3640）の前の 2×2 間
        # （X12〜X14・Y4〜Y6 の通り）を土間にする（室の一部）。FL−180 は熊本県の作成例の玄関と同じ数字（法令の値ではない）、
        # 土間コンクリートの厚さ 150 は架空。床組を抜き、周りに土台・立上り、土間コンクリート、上がり框。架構と基礎は同じ入力で
        # 作り直される（1 手）。画面では、床に長方形を描いて選び、ツール › 基礎 ›「土間にする」。
        call("make_earth_floor", {"room": "$rGEN.id", "outline": [[x(11), x(3)], [x(13), x(3)], [x(13), x(5)], [x(11), x(5)]],
                                  "floor_offset": -180, "thickness": 150, "finish": "300角タイル（架空）"}, save="doma"),
        # docs/lanes/porch.md（docs/428 §4 の 6）：玄関の扉（東の外壁、Y=3640）の前のポーチ。ひさし型で、前の両角に柱（105 角）、
        # 庇 出 1,500（柱の外の出は 1 m 未満）。神奈川県取扱基準 図2-9：柱の中心線で囲まれた部分が建築面積に入る
        # （床面積には入れない）。幅 2,000・奥行 910・段は自動。値は架空。
        call("make_porch", {"at": [W, 3640], "width": 2000, "depth": 910, "posts": "front_corners",
                            "canopy": {"depth": 1500, "extra": 700}, "finish": "300角タイル（架空）"}, save="porch"),
        call("porches", stop=False),
        # docs/lanes/baywindow.md（docs/428 §4 の 5）：和室の南の窓（1650×1100、窓台 900）を出窓にする。台形の出窓（袖は 45°で
        # 窓）、外壁面からの出 400（50 cm 未満）、台の上面 FL+900（30 cm 以上）、前面と両袖の窓が見付けの 1/2 以上、屋根は下屋。
        # 住指発第115号 1(10) イ・ロ・ハと神奈川県取扱基準 1-2-10 を満たすので、床面積・建築面積に入らない。寸法は架空。
        call("make_bay_window", {"at": [7280, 0], "z": FL1 + 900 + 550, "shape": "trapezoid", "depth": 400}, save="bay"),
        call("bay_windows", stop=False),
        call("select", {"ids": []}, stop=False),
        call("pin_to_grid", stop=False),
        call("save", {"path": path, "replace": True}),
    ]
    return c


def checks() -> list[dict]:
    """段階 1〜12 と図面一式（render_drawing_set・check_drawing_set）。"""
    return ([call("earth_floors", stop=False)] +  # docs/lanes/doma.md
            [call("check_upper_column_beams", stop=False)] +  # docs/lanes/beamcheck.md
            [call("permit_checks", {"stage": s}, stop=False) for s in range(1, 13)] +
            [call("render_drawing_set"), call("check_drawing_set", {"limit": 80}, stop=False)])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--save-to", default="{example_g}")
    ap.add_argument("--out", default=str(Path(__file__).with_name("example_g_calls.json")))
    ap.add_argument("--keep-going", action="store_true", help="失敗しても次へ進む（作り直しの調べ用）")
    a = ap.parse_args()
    calls = build(a.save_to) + checks() + [call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    if a.keep_going:
        for c in calls:
            c["stop_on_error"] = False
    Path(a.out).write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(a.out, len(calls))


if __name__ == "__main__":
    main()
