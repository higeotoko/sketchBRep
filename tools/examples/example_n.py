"""例題N（登り梁）（docs/406 その 22、docs/lanes/nobori5.md）：例題F（example_f.py）の写しで、2階の切妻の屋根を
登り梁にした架空の木造2階建ての台本を、MCP のコマンドの列（JSON）として書き出す。

例題F から変えた所（ほかは例題F と同じ。例題F の台本は変えない）：
- 7. の架構の作り直しで roof_framing {main: noboribari, lower: wagoya}（2階の切妻＝登り梁、下屋＝和小屋のまま）。
  登り梁 105×240 @910、桁へ渡り腮（欠き 30）、棟木に乗せる、中間の母屋なし（値は例題の作り。断面はスパンから決めていない）。
- 登り梁が桁に載る高さへ屋根を上げる（プレビューの noboribari[0].roof_adjust.change_roof をそのまま change_roof に渡す。
  docs/lanes/nobori1.md §1-3）。上げた屋根に 2階の壁を合わせ直してから、架構を作る。
- 主寝室（2階 南西 4×4 間）を勾配天井にする（nobori4 の set_room_finish ceiling_shape: sloped、docs/lanes/exn2.md）。
  LATER（下）に置き、既定で入れる。入れない時は --without-later（例題H と同じ形）。
- 2階の屋根の構成は「登り梁 金属板 立平葺き」（metal_standing_seam_nobori、野地を登り梁に直張り、垂木の層なし）。
  下屋（和小屋）は「屋根 金属板 立平葺き」のまま。構成は架構（登り梁）を作る前に選ぶ（屋根の厚さで roof_adjust が変わる）。
- 棟木の下まで伸びる柱（2階 Y5 の X3・X4・X5・X8）は 120 角（member_sections。105 角では柱の小径が規定外。まとめ役の答え 2026-12-10）。

元の例題F の説明：
例題F（A9-1、docs/369）：一から作る架空の木造2階建ての台本を、MCP のコマンドの列（JSON）として書き出す。

    python tools/examples/example_n.py [--save-to <保存先 .sbr>] [--out calls.json] [--keep-going]

書き出した JSON は tools/handson/mcpcall.py で流す（何度でも作り直せる）。保存先を入れずに書き出すと
"{example_n}" のままなので、流す時に --var で渡す：

    python tools/handson/mcpcall.py <stage dir> tools/examples/example_n_calls.json --full --var example_n=<保存先 .sbr>

例題E（docs/346〜368）と形を変えてある：
- 1階は 12×8 間（10,920×7,280）の長方形。2階は西の 8×8 間（7,280×7,280）だけで、東の 4 間は下屋（片流れ）。
- 角地：南に幅員 6 m、東に幅員 4.5 m の道路。
- 準防火地域、第一種中高層住居専用地域。
- 内部の通り（X5・X9・Y5）に土台（interior_sills）と耐力壁（筋かい）。
- 配置図の排水（汚水ます・雨水ます・公共ます・排水管・公共下水道）と擁壁（A8-4）。

台本は、作る（架構・壁・開口・室・階段・屋根・敷地・申請の入力・設備・壁量・基礎・省エネ）→ 保存 → 段階 1〜12 の照合
→ 図面一式（render_drawing_set・check_drawing_set）→ ファイル/終了、の順。アプリの「作業の復旧」は「あとで」を押す。

値はすべて架空。出どころには「架空（通し確認用の例題N）」と書く。
1階の L 字は generate_frame が長方形しか作れないので使わない（docs/361 C の行）。
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

F = "架空（通し確認用の例題N）"
M = 910
NX, NY = 12, 8          # 1階の間数
UX, UY = 8, 8           # 2階の間数（西側）
W1, D = NX * M, NY * M  # 10920 × 7280
W2 = UX * M             # 7280
FL1, FL2, PLATE = 600, 3500, 6200
SITE = (-3000, -3500, 18000, 14000)  # 敷地：左下の x, y、幅、奥行き（mm）
# 感知器の高さ：天井の面から 50 下（感知器の中心。天井高 2,400 の室に置く）。前は「上の階の FL−100」で天井裏になり、
# 上の階の平面図にも出ていた（docs/lanes/example-g.md の見つけた事 1、docs/lanes/gfix.md）。
C1, C2 = FL1 + 2400 - 50, FL2 + 2400 - 50


def x(i: float) -> float:
    return i * M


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


# 筋かい（たすき掛け 45×90）。外周と内部の通り。開口の無い柱間に置く（開口の位置は下の OPENINGS と合わせる）。
BRACE_BAYS_1 = [
    # 南（Y1）：X1-2, X6-7, X10-11
    ((0, 0), (1, 0)), ((5, 0), (6, 0)), ((10, 0), (11, 0)),
    # 北（Y9）：X1-2, X3-4, X6-7, X11-12
    ((0, 8), (1, 8)), ((2, 8), (3, 8)), ((5, 8), (6, 8)), ((10, 8), (11, 8)),
    # 西（X1）：Y1-2, Y4-5, Y5-6, Y8-9
    ((0, 0), (0, 1)), ((0, 3), (0, 4)), ((0, 4), (0, 5)), ((0, 7), (0, 8)),
    # 東（X13）：Y1-2, Y8-9
    ((12, 0), (12, 1)), ((12, 7), (12, 8)),
    # 内部 X9（2階の東の外壁の下）：Y1-2, Y4-5, Y7-8
    ((8, 0), (8, 1)), ((8, 3), (8, 4)), ((8, 6), (8, 7)),
    # 内部 X5：Y6-7
    ((4, 5), (4, 6)),
    # 内部 Y5：X2-3, X7-8
    ((1, 4), (2, 4)), ((6, 4), (7, 4)),
]
BRACE_BAYS_2 = [
    ((0, 0), (1, 0)), ((7, 0), (8, 0)),            # 南
    ((0, 8), (1, 8)), ((3, 8), (4, 8)), ((7, 8), (8, 8)),  # 北
    ((0, 0), (0, 1)), ((0, 7), (0, 8)),            # 西
    ((8, 0), (8, 1)), ((8, 7), (8, 8)),            # 東
    ((4, 0), (4, 1)), ((2, 4), (3, 4)),            # 内部 X5・Y5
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
    "second_floor": {"x": [0, UX], "y": [0, UY]},
    # 内部の通りの土台：X9（2階の東の外壁の下）・X5・Y5。耐力壁（筋かい）をこの上に置く。
    "interior_sills": [{"from": [8, 0], "to": [8, 8]}, {"from": [4, 0], "to": [4, 8]}, {"from": [0, 4], "to": [12, 4]}],
    # 階段（ホール・階段の北の端、西から東へ上がる）の上の 2 階の床を開ける。
    "floor_openings": [{"storey": 2, "x": [4, 8], "y": [7, 8]}],
    # 1FL は設計で決めた FL1（壁・室・設備と同じ高さ）。床の積み上げ（標準：根太＋合板 12＋仕上げ 12、レーン ownerans1）は
    # 1FL を動かさず、基礎天端の方で合わせる（基礎天端 GL+376。告示1347号の立上り 30 cm 以上は満たす）。
    "levels": {"first_fl": FL1},
}

# 例題N（登り梁）：2階の切妻（最上階の屋根の区域 main）だけ登り梁。下屋（lower）は和小屋のまま（docs/406 その 22-5）。
# 値は例題の作り（架空）。断面 105×240 は nobori1 の既定（形を作る仮の値、スパンからは決めていない）。
NOBORI = {"spacing": 910, "eave_joint": "watariago", "seat_depth": 30, "ridge_joint": "on_ridge", "purlins": "none",
          # 端の緊結（令47条1項・平12建告1460号 三号、審査 A-12）。品名は架空、耐力は比べていない。
          "eave_hardware": "登り梁受け金物＋羽子板ボルト M12（架空の製品）",
          "ridge_hardware": "羽子板ボルト M12 両側（架空の製品）"}
ROOF_FRAMING = {"main": "noboribari", "lower": "wagoya"}

SLIDE = {"type": "sliding_double"}
DOOR_OUT = {"type": "swing_single", "hinge": "left", "swing": "out"}
DOOR_IN = {"type": "swing_single", "hinge": "left", "swing": "in"}
SLIDE1 = {"type": "sliding_single"}

# 壁の参照：create_wall の返り値。外周は外側が左になる向き（時計回り）で描くので 西・北・東・南 の順。
# 1階の北と南は下屋の始まり（X9）で分ける。下屋の下の壁だけを、下屋の屋根まで立ち上げるため
# （壁の一部だけが屋根の下にあると、fit_walls_to_roof は合わせられない）。
W1_, N1, N1L, E1, S1L, S1 = "$w1.ids.0", "$w1.ids.1", "$w1.ids.2", "$w1.ids.3", "$w1.ids.4", "$w1.ids.5"
EXTERIOR_1 = [[0, 0], [0, D], [W2, D], [W1, D], [W1, 0], [W2, 0], [0, 0]]
W2_, N2, E2, S2 = "$w2.ids.0", "$w2.ids.1", "$w2.ids.2", "$w2.ids.3"
# docs/410: Y5 を横切る X9（1階）・X5（2階）は、Y5 の所で 2 本に分けて描く（南が ids.0、北が ids.1）。
# 壁を描いて別の壁を横切ると交点で分かれる（docs/409、レーン corners）ので、どちらに開口を置くかを台本で決めておく。
Y5_1, X9_1, X9_1N, X5_1 = "$y5a.ids.0", "$x9a.ids.0", "$x9a.ids.1", "$x5a.ids.0"
Y5_2, X5_2, X5_2N = "$y5b.ids.0", "$x5b.ids.0", "$x5b.ids.1"
NORMAL = {"S": [0, -1, 0], "E": [1, 0, 0], "N": [0, 1, 0], "W": [-1, 0, 0]}
# docs/lanes/fixtures.md（2、オーナー 2026-12-05「便所の室は壁で分けて足して」）：便所の室の壁（南 → 東 → 北）。東が ids.1。
WC_PTS = [[0, x(5)], [x(1), x(5)], [x(1), x(7)], [0, x(7)]]
WC_E = "$wc.ids.1"

# 開口：(名前, 壁, 向き, 平面の位置 [x, y], 幅, 高さ, 窓台, 建具, 居室の窓か)
OPENINGS = [
    # 1階 南：LDK の掃き出し 2、和室の窓
    ("LDK 南1", S1, "S", [2275, 0], 1650, 2000, 0, SLIDE, True),
    ("LDK 南2", S1, "S", [6370, 0], 1650, 2000, 0, SLIDE, True),
    ("和室 南", S1L, "S", [8190, 0], 1650, 1100, 900, SLIDE, True),
    # 1階 東（東の道路側）：和室の窓、玄関の扉
    ("和室 東", E1, "E", [W1, 2275], 1200, 1100, 900, SLIDE, True),
    ("玄関", E1, "E", [W1, 5460], 800, 2000, 0, DOOR_OUT, False),
    # 1階 北
    ("洗面 北", N1, "N", [1365, D], 780, 900, 1200, SLIDE, False),
    ("ホール 北", N1, "N", [x(7) + 455, D], 780, 900, 1200, SLIDE, False),
    ("納戸 北", N1L, "N", [8190, D], 780, 900, 1200, SLIDE, False),
    # 1階 西
    ("LDK 西", W1_, "W", [0, 1820], 1650, 1100, 900, SLIDE, True),
    ("洗面 西", W1_, "W", [0, 5460], 780, 900, 1200, SLIDE, False),  # docs/lanes/fixtures.md（2）：便所の窓になる
    # 1階 内部
    ("LDK-洗面", Y5_1, "S", [2730, x(4)], 780, 2000, 0, SLIDE1, False),
    # docs/lanes/fixtures.md（2、オーナー「便所の室は壁で分けて足して」）：便所の戸（洗面・浴室から入る。室内の開き戸の製品）
    ("便所", WC_E, "E", [910, 5050], 780, 2000, 0, DOOR_IN, False),  # 南の壁の厚みに掛からない所
    ("LDK-ホール", Y5_1, "S", [5005, x(4)], 780, 2000, 0, DOOR_IN, False),
    ("和室-納戸", Y5_1, "S", [9555, x(4)], 780, 2000, 0, SLIDE1, False),
    ("LDK-和室", X9_1, "W", [W2, 1820], 1650, 2000, 0, SLIDE, False),
    ("ホール-玄関", X9_1N, "W", [W2, 4550], 800, 2000, 0, DOOR_IN, False),
    # 2階 南
    ("主寝室 南", S2, "S", [2275, 0], 1650, 1100, 900, SLIDE, True),
    # docs/lanes/smallfix3.md：子供室は採光の参考値を外れた（1.81／1.89 m²）ので、窓を 1650×1100 → 1650×1200 に（窓台 900 → 800、
    # 窓の上端 2000 はそのまま）。有効面積 1.65×1.20×1.0 = 1.98 m²。
    # docs/lanes/sash.md：カタログに 1650×1200 は無いので 1650×1300（16513）・窓台 700（上端 2000 のまま）。
    ("子供室 南", S2, "S", [5005, 0], 1650, 1300, 700, SLIDE, True),
    # 2階 北
    ("納戸2 北", N2, "N", [1820, D], 780, 900, 1200, SLIDE, False),
    ("2階ホール 北", N2, "N", [5460, D], 780, 900, 1200, SLIDE, False),
    # 2階 西
    ("主寝室 西", W2_, "W", [0, 1820], 1200, 1100, 900, SLIDE, True),
    # 2階 内部
    ("主寝室-納戸", Y5_2, "S", [3185, x(4)], 780, 2000, 0, DOOR_IN, False),
    ("子供室-ホール", Y5_2, "S", [5460, x(4)], 780, 2000, 0, DOOR_IN, False),
    ("納戸-ホール", X5_2N, "W", [x(4), 5005], 780, 2000, 0, DOOR_IN, False),
]

# 開口のある壁（架構を開口つきで作り直す時の opening_hosts）


# docs/lanes/sash.md（オーナー 2026-12-04「例題を実在の製品にしてほしい」）：外壁の引違い窓・掃き出し窓は、組み込みの
# サッシのカタログ（wood-sash-library、LIXIL の木造用）の実在の製品を置く（place_openings の 'sash'）。開口は製品の
# 内法基準寸法で、品番・U 値・η・換気に有効な面積・防火設備（大臣認定番号）が製品から入る。寸法は開口と同じ内法の物（1200 幅は 1195 の
# 11911、1650×1300 は 16513）。扉・室内の建具はカタログに無いので、前のまま（架空の値）。
SASH_PRODUCT = "lixil-fgh-sliding-zairai-"
SASH_SIZES = {(1650, 2000): "terrace-16520", (1650, 1100): "mado-16511", (1650, 1300): "mado-16513",
              (1200, 1100): "mado-11911", (780, 900): "mado-07809"}
SASH_CHOICE = {"frame": "ブリッジ枠", "glass": 0, "grade": "網入り"}  # 準防火地域：防火戸FG-H、網入りの認定（EB-2718-1 など）


# ガラスの行：認定に合う最初の行（16520 の網入りの認定 EB-2719-1 は室内側 4・5 mm なので 2 行目の 網6.8+11+4）。
SASH_GLASS = {"terrace-16520": 1}


# docs/lanes/sash.md（3 回目、オーナー「両方立てて」）：玄関ドアと室内の開き戸も製品に。玄関は準防火地域なので防火設備のジエスタ2防火戸（k2仕様・
# 採光なし、枠外形 924×2330）、室内の開き戸はラシッサ 標準ドア（780 幅 → 07720 の 778、800 幅 → 0820 の 824、高さ 2023）。
# 吊元・開く向きは台本の建具のまま（玄関ドアの勝手の左右は資料で確かめていないので変えない）。引戸はまだ前のまま。
ENTRANCE = {"product": "lixil-giesta2-fire-k2-katabiraki-9242330", "glass": 0}
INTERIOR_DOOR = {780: "lixil-interior-rashissa-door-standard-hata-07720", 800: "lixil-interior-rashissa-door-standard-hata-0820"}


def sash_for(host, w, h, fit):
    """外壁の引違い（窓・掃き出し）・玄関の扉・室内の開き戸なら、カタログの製品の選び方。それ以外は None。"""
    if fit is DOOR_OUT and host in SASH_HOSTS:
        return dict(ENTRANCE)
    if fit is DOOR_IN and w in INTERIOR_DOOR:
        return {"product": INTERIOR_DOOR[w]}
    if fit is not SLIDE or host not in SASH_HOSTS:
        return None
    size = SASH_SIZES[(w, h)]
    return dict(SASH_CHOICE, product=SASH_PRODUCT + size, glass=SASH_GLASS.get(size, SASH_CHOICE["glass"]))


def opening_indices(product: bool) -> dict:
    """壁ごとの開口の番号（置いた順に 1 から）：製品を置いた物（product=True）か、そうでない物。"""
    out, count = {}, {}
    for o in OPENINGS:
        host, w, h, fit = o[1], o[4], o[5], o[7]
        count[host] = count.get(host, 0) + 1
        if (sash_for(host, w, h, fit) is not None) == product:
            out.setdefault(host, []).append(count[host])
    return out
SASH_HOSTS = (S1, S1L, E1, N1, N1L, W1_, S2, N2, W2_)  # 外壁
HOSTS = [W1_, N1, N1L, E1, S1L, S1, Y5_1, X9_1, X9_1N, X5_1, WC_E, W2_, N2, E2, S2, Y5_2, X5_2, X5_2N]
# 棟木（Y5、7,280 の通し）を受ける 2 階の柱：2 階の間仕切り（Y5）の上の X3・X5・X8。X7 は子供室の戸（Y5、X 5,070〜5,850）の中で、
# omit_columns_in_openings に省かれる（3 回目の写し。記録 §4 の 4）ので X8 にした。和小屋の例題F には要らない
# （小屋束で受ける）。1 回目の写しの run で unsupported 7 か所と言われたので足した（docs/lanes/nobori5.md §2）。
# 柱は棟木の下端まで伸びる（nobori1 の棟持ち柱、結果の raised_columns）。
RIDGE_POSTS = [{"at": [i, 4], "storey": 2} for i in (2, 4, 7)]
# 棟持ち柱は 120 角（まとめ役の答え、2026-12-10）：2FL から棟木の下まで約 3.9 m で、105 角では柱の小径（令43条1項）が規定外。
# X4（筋かい Y5・X3〜X4 の端の柱）も棟木の下まで伸びるので同じ 120 角（レーン exinput1、審査 A-13）。
POST_SECTIONS = {f"column/{i}/4/2": "TIMBER-120x120" for i in (2, 3, 4, 7)}
NOBORI_INPUTS = dict(FRAME_BASE, braces=braces(), opening_hosts=HOSTS, omit_columns_in_openings=True,
                     roof_framing=ROOF_FRAMING, noboribari=NOBORI, columns=RIDGE_POSTS, member_sections=POST_SECTIONS)

# 例題N：主寝室（2階 南西 X1〜X5・Y1〜Y5）を勾配天井にする（nobori4、docs/lanes/nobori4.md §1-3）。天井の下面＝屋根の下面から
# 登り梁のせい（鉛直）を引いた所。天井高（ROOMS の 2,400）を残すとそれより上が水平になる（台形の天井）ので 0（入れない）にする。
# 平均天井高（令21条2項、容積÷床面積）は室の表・照合の行に出る。天井の板は make_ceilings（主寝室だけ）。
# 感知器（主寝室の中央 X3・Y3）は勾配天井の面から 50 下へ動かす（SLOPED_DETECTOR_Z、写しで読んだ天井の高さから）。
# LATER は既定で入れる。入れない時は --without-later（例題H と同じ形）。
# 写しの sloped_ceiling：天井の面 z = 6,146.5 + 0.4·y（world mm、主寝室の面は 1 枚）。中央 (1,820, 1,820) で 6,874.5、その 50 下。
SLOPED_DETECTOR_Z = 6825
LATER = [
    call("set_room_finish", {"id": "$rMAS.id", "ceiling_shape": "sloped", "ceiling_height": 0}),
    call("make_ceilings", {"rooms": ["$rMAS.id"]}),
    call("sloped_ceiling", {"room": "$rMAS.id"}, stop=False),
    call("change_device", {"id": "$sdMAS.id", "position": [x(2), x(2), SLOPED_DETECTOR_Z]}),
]

# 配置図の排水・擁壁（A8-4、set_site_drainage）。汚水ますを建物の北と東に回し、東の道路の公共ますへ。
# 雨水は南の道路側の雨水ますへ。西の隣地境界に既存の擁壁（架空）。
STAIR = [[x(4) + 455, 6235], [x(4) + 455, x(7) + 455], [x(4) + 455 + 390 + 2145, x(7) + 455]]
DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [-1500, 5460], "name": "No.1"},
        {"kind": "sewage_basin", "at": [-1500, 8600], "name": "No.2"},
        {"kind": "sewage_basin", "at": [5460, 8600], "name": "No.3"},
        {"kind": "sewage_basin", "at": [13200, 8600], "name": "No.4"},
        {"kind": "sewage_basin", "at": [13200, 5460], "name": "No.5"},
        {"kind": "public_basin", "at": [14400, 5460], "note": "φ200（架空）"},
        {"kind": "rain_basin", "at": [12500, -1500], "name": "雨水浸透桝1"},
        {"kind": "rain_basin", "at": [-1500, -1500], "name": "雨水浸透桝2"},
        # レーン exinput1：竪樋（規則第1条の3 表一（い）配置図の排出経路）。2 階の切妻は北・南の軒、下屋は東の軒（位置は例題の作り）。
        {"kind": "downspout", "at": [-100, D + 100], "name": "1"},
        {"kind": "downspout", "at": [-100, -100], "name": "2"},
        {"kind": "downspout", "at": [W1 + 100, -100], "name": "3"},
    ],
    "routes": [
        {"kind": "sewage", "points": [[-1500, 5460], [-1500, 8600], [5460, 8600], [13200, 8600], [13200, 5460],
                                      [14400, 5460]], "pipe": "VUφ100", "slope": "1/100"},
        {"kind": "rain", "points": [[W1 + 100, -100], [12500, -1500]], "pipe": "VUφ100", "slope": "1/100"},
        {"kind": "rain", "points": [[-100, D + 100], [-700, D + 100], [-700, -1500], [-1500, -1500]], "pipe": "VUφ100",
         "slope": "1/100"},
        {"kind": "rain", "points": [[-100, -100], [-700, -100]], "pipe": "VUφ100", "slope": "1/100"},
    ],
    "rain_outlet": "敷地内浸透（雨水浸透桝 2 か所）（架空）",
    "sewers": [{"points": [[16300, -6500], [16300, 13000]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "retaining_walls": [{"points": [[-3000, 10500], [-3000, -3500]], "height_mm": 1000, "structure": "RC造",
                         "existing": True, "note": "（隣地側が低い）"}],
    "source": "架空の下水道台帳・現況測量図（例題N）",
}

ROOMS = [
    # (保存名, 名前, 位置, 床, 用途, 床, 壁, 天井, 天井高, 採光の区分, 換気)
    ("rLDK", "LDK", [x(3), x(2)], FL1, "居間・食事室・台所", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "dwelling", "window"),
    ("rWA", "和室", [x(10), x(2)], FL1, "和室", "畳", "珪藻土塗り", "杉板張り", 2400, "dwelling", "window"),
    ("rSEN", "洗面・浴室", [x(2), x(6)], FL1, "洗面所・浴室", "クッションフロア", "ビニルクロス", "バスパネル", 2200, "none", "equipment"),
    ("rWC", "便所", [455, 5460], FL1, "便所", "クッションフロア", "ビニルクロス", "ビニルクロス", 2200, "none", ""),  # docs/lanes/fixtures.md（2）
    ("rHALL", "ホール・階段", [x(6), x(6)], FL1, "廊下・階段", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "none", ""),
    ("rGEN", "玄関・納戸", [x(10), x(6)], FL1, "玄関・納戸", "タイル", "ビニルクロス", "ビニルクロス", 2400, "none", ""),
    ("rMAS", "主寝室", [x(2), x(2)], FL2, "寝室", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "dwelling", "window"),
    ("rKID", "子供室", [x(6), x(2)], FL2, "子供室", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "dwelling", "window"),
    ("rNAN", "納戸", [x(2), x(6)], FL2, "納戸", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "none", ""),
    ("rHALL2", "2階ホール", [x(6), x(6)], FL2, "廊下", "フローリング", "ビニルクロス", "ビニルクロス", 2400, "none", ""),
]

# docs/lanes/fixtures.md：水回りの器具（製品、クリックする所）。洗面・浴室（西北の 4×4 間）に UB 1616（北東の角）・洗面化粧台
# 750（西の壁）・洗濯機パン 740×640（南の壁）、LDK の北の壁（Y5）にキッチン 壁付 I 型 2250（シンクは東の端。こんろは機器の
# こんろ等が西の端 x=910 にある）。
FIXTURES = [
    ("lidea-1616", (3400, 7000)),
    ("piara-750", (3500, 4300)),  # 西の壁の所が便所になったので、東の壁（X5）に
    ("pf-7464", (1400, 3750)),
    ("sierra-wall-2250", (1185, 3500)),
    ("amage-tank", (455, 6200)),  # 便所（2）：北の壁に背を付け、南（戸の側）を向く。窓は西の「洗面 西」
]

SX, SY, SW, SD = SITE
SITE_PTS = [[SX, SY, 0], [SX + SW, SY, 0], [SX + SW, SY + SD, 0], [SX, SY + SD, 0]]


def dev(kind, pos, air=None, note=None, save=None):
    a = {"kind": kind, "position": pos}
    if air:
        a["airflow"] = air
    if note:
        a["note"] = note
    return call("place_device", a, save=save)


def build(path: str) -> list[dict]:
    c: list[dict] = [
        call("ui_windows"),
        # オーナーの「作業の復旧」は必ず「あとで」（#4）。破棄しない。
        call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False),
        call("ui_windows"),
        # 1. 架構：1階 12×8 間、2階は西の 8×8 間。東の 4 間は下屋（1 階だけ）。
        call("generate_frame", {"system": "timber", "recipe": "post_beam_2storey", "inputs": FRAME_BASE, "preview": True},
             save="pv"),
        call("generate_frame", {"system": "timber", "recipe": "post_beam_2storey", "inputs": FRAME_BASE, "preview": False,
                                "expected_revision": "$pv.revision"}, save="frame"),
        call("get_levels"),
        # 2. 壁：外周と内部の通り
        call("create_wall", {"points": EXTERIOR_1, "type": "exterior_siding",
                             "base": FL1, "height": FL2 - FL1}, save="w1"),
        call("create_wall", {"points": [[0, x(4)], [W1, x(4)]], "type": "interior_board", "base": FL1,
                             "height": FL2 - FL1}, save="y5a"),
        call("create_wall", {"points": [[W2, 0], [W2, x(4)], [W2, D]], "type": "interior_board", "base": FL1,
                             "height": FL2 - FL1}, save="x9a"),
        call("create_wall", {"points": [[x(4), x(4)], [x(4), D]], "type": "interior_board", "base": FL1,
                             "height": FL2 - FL1}, save="x5a"),
        # docs/lanes/fixtures.md（2）：便所の室。洗面・浴室の西の端 1 間×2 間（X1〜X2、Y6〜Y8）を壁で分ける（南・東・北の 3 枚）。
        call("create_wall", {"points": WC_PTS, "type": "interior_board", "base": FL1, "height": FL2 - FL1}, save="wc"),
        call("create_wall", {"points": [[0, 0], [0, D], [W2, D], [W2, 0], [0, 0]], "type": "exterior_siding",
                             "base": FL2, "height": PLATE - FL2}, save="w2"),
        call("create_wall", {"points": [[0, x(4)], [W2, x(4)]], "type": "interior_board", "base": FL2,
                             "height": PLATE - FL2}, save="y5b"),
        call("create_wall", {"points": [[x(4), 0], [x(4), x(4)], [x(4), D]], "type": "interior_board", "base": FL2,
                             "height": PLATE - FL2}, save="x5b"),
    ]
    # 3. 開口
    for name, host, side, at, w, h, sill, fit, _ in OPENINGS:
        base = FL1 if host in (S1, S1L, E1, N1, N1L, W1_, Y5_1, X9_1, X9_1N, X5_1, WC_E) else FL2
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
        # レーン sheeteyes2：上がり切った所から東の壁まで 375 しか無かったので、登り口をホールの側（南）にして、角を回り段で東へ。
        call("create_stair", {"path": STAIR, "base": FL1, "top": FL2, "width": 780, "risers": 15, "turns": 3, "handrail": "both"}),
        # 6. 屋根：2階の上は切妻（棟は東西）、下屋は東へ流れる片流れ（4 寸）で 2 階の壁に当たる。
        call("create_roof", {"outline": [[0, 0], [W2, 0], [W2, D], [0, D]], "kind": "gable", "height": PLATE, "pitch": 4,
                             "eave": 600, "gable_eave": 450, "gable_sides": [1, 3]}, save="roof2"),
        # 下屋は 1 階の外周全部に描いて、上の階（2 階の壁が囲む形）で切る（docs/399、docs/406 の 5A）。
        # 切った辺（X9 の 2 階の壁）は「壁に付く辺」になり、前の台本の手で描いた屋根（外周を X9 から、
        # wall_sides: auto）と同じ屋根になる（tests/test_roof_cut.cpp の RoofsCut.TheCutRoofIsTheRoofDrawnByHandAtTheWall）。
        call("create_roof", {"outline": [[0, 0], [W1, 0], [W1, D], [0, D]], "kind": "shed", "height": FL2,
                             "pitch": 4, "eave": 600, "gable_eave": 450, "fall": [1, 0]},
             save="roof1"),
        call("cut_roof_by_upper_storey", {"id": "$roof1.id"}),
        # 屋根の構成（docs/lanes/rooflayers.md、docs/406 決まった事・その 2 の 2）：2 枚とも「屋根 金属板 立平葺き」。
        # 屋根の厚さが層の合計になるので、壁を屋根に合わせる前に入れる。
        # 例題N：2階の屋根は登り梁＋野地直張りの構成（nobori4、垂木の層なし。登り梁の天端＝野地板の下）。下屋は和小屋の構成。
        call("set_roof_type", {"ids": ["$roof2.id"], "type": "metal_standing_seam_nobori"}),
        call("set_roof_type", {"ids": ["$roof1.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof2.id"}),
        # 下屋の下の壁（北・東・南）を下屋の屋根まで立ち上げる（妻側が三角になる）。
        call("fit_walls_to_roof", {"roof": "$roof1.id", "walls": [N1L, E1, S1L]}),
        # 7. 架構を開口つき・筋かいつき・登り梁で作り直す（docs/343、docs/lanes/nobori1.md）
        # 7a. プレビューで、登り梁が桁に載る屋根の高さ（roof_adjust）を読む。
        call("generate_frame", {"replace": "$frame.frame", "inputs": NOBORI_INPUTS, "preview": True}, save="pvN"),
        # 7b. 屋根を上げる（画面ではプレビューの時の「屋根を次の高さにします…」の「はい」と同じ）。軒高（申請の値）は桁の天端のまま。
        call("change_roof", {"id": "$roof2.id", "height": "$pvN.noboribari.0.roof_adjust.change_roof.height"}),
        call("fit_walls_to_roof", {"roof": "$roof2.id"}),
        call("generate_frame", {"replace": "$frame.frame", "inputs": NOBORI_INPUTS, "preview": True}, save="pv2"),
        call("generate_frame", {"replace": "$frame.frame", "inputs": NOBORI_INPUTS, "preview": False,
                                "expected_revision": "$pv2.apply.expected_revision"}, save="frameN"),
        # 読み返し：1 本ごとの勾配・水平の長さ・両端の天端（nobori1 の sloped_beams）。
        call("sloped_beams", stop=False),
        # 小屋伏図を「桁の高さ」と「登り梁」の 2 枚に分ける（docs/lanes/nobori3.md。西ノ島 S-17／S-18 の分け方）。
        call("set_drawing_choices", {"roof_framing_sheets": "split"}),
        # 8. 敷地：18 m × 14 m の角地。南に幅員 6 m、東に幅員 4.5 m の道路。
        call("create_polygon", {"points": SITE_PTS, "name": "敷地"}, save="site"),
        call("set_site_boundary", {"outline": "$site.id", "source": "架空の地積測量図（例題N）"}),
        # 境界標（レーン sheeteyes1）：道路との境の点は金属標、隣地どうしの点はコンクリート杭（架空の測量図の決め）。
        call("set_site_markers", {"points": [{"point": k, "marker": "metal" if k in (1, 2, 3) else "concrete"} for k in (1, 2, 3, 4)],
                                  "source": "架空の地積測量図（例題N）"}),
        call("set_site_north", {"angle": -12, "source": "架空の地積測量図（例題N）", "checked_on": "2026-11-30"}),
        call("set_site_road", {"start": SITE_PTS[0], "end": SITE_PTS[1], "kind": "法42条1項1号道路（架空）", "width_m": 6.0,
                               "frontage_m": SW / 1000, "source": "架空の道路台帳（例題N）"}),
        call("set_site_road", {"start": SITE_PTS[1], "end": SITE_PTS[2], "kind": "法42条1項1号道路（架空）", "width_m": 4.5,
                               "frontage_m": SD / 1000, "source": "架空の道路台帳（例題N）", "another": True}),
        call("set_site_height_conditions", {"zone": "mid_high_1", "district": "yokohama_3", "source": "架空の都市計画図（例題N）"}),
        # docs/lanes/region2.md: the region's rules on the site (横浜市建築基準条例 第3条・第4条): a flat site on its roads.
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "source": "架空の現況測量図（例題N）"}),
        call("set_site_zone", {"zone": "residential", "source": "架空の都市計画図（例題N）"}),
        # 地区計画・建築協定（docs/406 その 13 の 2、docs/lanes/district.md §4）
        call("set_district_plan", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("create_polygon", {"points": [[0, 0, 0], [W1, 0, 0], [W1, D, 0], [0, D, 0]], "name": "接地外周"}, save="contact"),
        call("set_site_ground", {"outline": "$contact.id", "datum": "KBM（架空）", "source": "架空の高低測量（例題N）",
                                 "samples": [[0, 0, 0], [W1, 0, 150], [W1, D, 200], [0, D, 50]], "datum_z": -100}),
        # 接地外周に建物（架構）を関連付ける：画面の「建物の接地外周・高さ」から（例題Eと同じ手順）
        call("select", {"ids": []}, stop=False),
        call("ui_trigger", {"action": "siteGroundAction"}),
        call("ui_set", {"window": "建物の接地外周・高さ", "widget": "siteGroundBuilding", "value": "$frame.frame"}),
        call("ui_set", {"window": "建物の接地外周・高さ", "widget": "siteGroundConfirmPlacement", "value": True}, stop=False),
        call("ui_click", {"window": "建物の接地外周・高さ", "widget": "OK"}),
        call("ui_windows"),
        call("set_site_drainage", DRAINAGE),
        call("set_vicinity_map", {"lat": 35.4660, "lon": 139.6220, "zoom": 16, "layer": "pale"}),
        call("set_fire_spread_conditions", {"boundaries": [{"start": SITE_PTS[2], "end": SITE_PTS[3]},
                                                           {"start": SITE_PTS[3], "end": SITE_PTS[0]}],
                                            "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": 6000 * 1.25, "slope": 1.25, "width_m": 6, "distance_m": 20,
                                                          "setback_m": 2.9},
                                  "north_rise_m": 10, "district": True, "single_north_road": False,
                                  "boundaries": [[SITE_PTS[2], SITE_PTS[3]], [SITE_PTS[3], SITE_PTS[0]]],
                                  # docs/lanes/height2.md (令132条): 東の道路の路面の中心も敷地と同じ高さ（架空）。後退距離は
                                  # 入れない（0：安全側）。
                                  "roads": [{"road": 2, "road_z": 0}]}),
        # 9. 計画概要
        call("set_project_outline", {"items": {
            "project_name": "架空住宅N新築工事", "client": "架空 建築主N", "designer": "架空設計事務所",
            "supervisor": "架空設計事務所", "contractor": "未定", "structural_review": "not_required",
            "review_exception": "no",  # A5-3 (docs/lanes/intake.md): 第四面 11 イ
            "energy_plan": "not_required", "address": "横浜市西区架空町2番3", "city_planning": "urbanization",
            "fire_zone": "quasi_fire", "main_use": "一戸建ての住宅", "use_code": "08010", "work_kind": "new",
            "structure": "木造", "structural_method": "specification", "start_date": "2027-05-01", "finish_date": "2027-11-30",
            "form_building_above": "2", "form_building_below": "0", "form_building_other": "0",
            # レーン exinput1（審査 A-14・A-9）：指定建蔽率・指定容積率（用途地域に合わせた架空の値）と建築主の住所。
            "designated_coverage": "60", "designated_far": "150", "form_client_kana": "カクウ ケンチクヌシ",
            "form_client_address": "横浜市西区架空町2番3", "use_district": "mid_high_1",
            "source": "架空の登記事項証明書・都市計画図（例題N）",
            "form_supervisor_name": "架空 監理者N", "form_supervisor_grade": "second",
            "form_supervisor_authority": "神奈川県知事", "form_supervisor_number": "00002",
            "form_designer_name": "架空 設計者N", "form_designer_grade": "second",
            "form_designer_authority": "神奈川県知事", "form_designer_number": "00003"}}),
        call("set_equipment", {"items": [
            {"kind": "ventilation", "name": "第3種換気（架空）", "count": 2, "value": "比消費電力 0.3 W/(m3/h)", "source": F},
            {"kind": "ventilation", "name": "浴室換気扇（架空）", "count": 1, "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)",
             "source": F + "（品番も架空の品番（例題））"},  # 24 時間換気とは別の 1 台（レーン sheeteyes2）
            {"kind": "hot_water", "name": "潜熱回収型給湯器（架空）", "value": "モード熱効率 83.7%", "source": F},
            {"kind": "heating_cooling", "name": "ルームエアコン（架空）", "value": "エネルギー消費効率の区分（い）", "count": 4,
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
        call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-10-15",
                                       "soil": "関東ローム（架空）", "allowable_kn_m2": 30,
                                       "basis": "SWS試験の結果から（架空）", "improvement": "なし", "frost_depth_mm": 0,
                                       "source": F}),
        call("set_structural_specs", {"roofing": "ガルバリウム鋼板 立平葺き（架空）",
                                      "frame_method": "在来軸組構法（令46条）", "joints": "告示1460号による金物（架空）",
                                      "wall_base": "透湿防水シート・通気胴縁（架空）",
                                      "decay": "土台ひのき・地面から1m以内の柱・筋かいに防腐防蟻剤（架空）", "source": F,
                                      # docs/415: 床下の換気（令第22条）。例題G と同じ基礎パッキン（架空）。
                                      "underfloor_vent": "packing", "packing_cm2_per_m": 75, "rodent_guard": True}),
        # docs/404: 準防火地域の外壁・軒裏・屋根（docs/lanes/fire.md）。外壁は exterior_siding（窯業系サイディング 16）に合う告示の仕様。
        call("set_fire_envelope", {"wall": "w_ho_siding", "eave": "e_gb_metal", "roof": "r_noncomb", "source": F}),
    ]
    # 10. 設備（感知器・こんろ・フード・給気口・換気扇・アンダーカット・点検口・給湯器）
    c += [
        dev("heat_detector", [x(1), x(1), C1]),
        dev("smoke_detector", [x(10), x(2), C1]),
        dev("smoke_detector", [x(6), x(6), C1]),
        dev("smoke_detector", [x(2), x(2), C2], save="sdMAS"),
        dev("smoke_detector", [x(6), x(2), C2]),
        # docs/410: 2 階の階段の上端（階段とまわり 0.9 m、消防法施行令 第5条の7・省令第7条第1号）の中で、
        # 東・北の壁から 0.91 m（天井付けは壁から 0.6 m 以上）。前は (x6, x5) で上端の範囲の外だった。
        dev("smoke_detector", [x(7), x(7), C2]),
        call("place_device", {"kind": "cooking_appliance", "position": [x(1), x(4) - 485, FL1 + 850],
                              "note": "ガスこんろ 都市ガス 10.78kW（架空）"}, save="stove"),
        # docs/415: こんろの燃料・発熱量とレンジフード（令第20条の3、例題G と同じ入れ方）。
        call("change_device", {"id": "$stove.id", "fuel": "city_gas", "heat": 10.78}),
        call("place_device", {"kind": "range_hood", "position": [x(1), x(4) - 335, FL1 + 2100], "airflow": [-1, 0],
                              "note": "FL+2100（亜鉛鉄板）"}, save="hood"),
        call("change_device", {"id": "$hood.id", "hood": "i", "flow_m3h": 450,
                               "flow_source": "架空のレンジフードの製品資料（静圧－風量。例題N）", "duct": "φ150 亜鉛鉄板（西の外壁へ。架空）"}),
        dev("supply_vent", [3935, 150, FL1 + 2100], [0, 1], "100φ・防火覆い付 FL+2100"),
        dev("supply_vent", [W1 - 150, 340, FL1 + 2100], [-1, 0], "100φ・防火覆い付 FL+2100"),
        dev("supply_vent", [150, 3025, FL2 + 2100], [1, 0], "100φ・防火覆い付 FL+2100"),
        dev("supply_vent", [3910, 150, FL2 + 2100], [0, 1], "100φ・防火覆い付 FL+2100"),
        # docs/lanes/fixtures.md（2）：洗面・浴室の換気扇。前の x(7) は便所の北の壁の線の上になったので、300 北へ（洗面・浴室の中）。
        dev("exhaust_fan", [3025, D - 150, FL1 + 2100], [0, 1], "100φ・防火覆い付 FL+2100"),
        dev("exhaust_fan", [4785, D - 150, FL2 + 2100], [0, 1], "24h 100φ 80 m³/h・防火覆い付 FL+2100"),
        # レーン exinput1（審査 B-13）：1 階の 24 時間換気の排気機（LDK の南の壁）。前はレンジフードと浴室の換気扇だけだった。
        call("place_device", {"kind": "exhaust_fan", "position": [1180, 150, FL1 + 2100], "airflow": [0, -1],
                              "note": "24h 100φ 120 m³/h・防火覆い付 FL+2100"}, save="fan24"),
        # 調理室の換気扇なので有効換気量も入れる（無いと火気使用室の換気が「入力不足」）。
        call("change_device", {"id": "$fan24.id", "flow_m3h": 120, "flow_source": "架空の換気扇の製品資料（静圧－風量。例題N）"}),
        dev("undercut", [2730, x(4), FL1 + 100], [0, 1]),
        dev("undercut", [3185, x(4), FL2 + 100], [0, 1]),
        dev("undercut", [5460, x(4), FL2 + 100], [0, 1]),
        dev("undercut", [W2, 1820, FL1 + 100], [-1, 0]),
        dev("undercut", [x(4), 5005, FL2 + 100], [1, 0]),
        dev("floor_hatch", [x(6), 4205, FL1]),
        dev("water_heater", [2275, D + 300, FL1 + 400]),
    ]
    # 10b. 水回りの器具（docs/lanes/fixtures.md：LIXIL、サイズ違いだけ）。人がツールバーの「水回り」でサイズを選び、室の中を
    # クリックするのと同じ置き方（front を渡さない）：ユニットバスは室のクリックした側に寄せ、ほかは近くの壁に背を付ける。
    # 例題F には便所の室が無いので便器は置かない（docs/lanes/fixtures.md のオーナーに聞く事）。
    c += [call("place_fixture", {"product": p, "position": [px, py, FL1]}) for p, (px, py) in FIXTURES]
    # 11. 開口の採光・換気・省エネ・防火設備
    win_hosts = [S1, S1L, E1, N1, N1L, W1_, S2, N2, W2_]
    c.append(call("set_room_ventilation", {"id": "$rSEN.id", "fan_m3h": 100, "fan_unit": "浴室換気扇（架空）"}))
    # docs/415: 居室の機械換気（令第20条の8）：方式・天井裏等との空気圧・能力の確かめ方（例題G と同じ入れ方）。
    basis = "壁付けの換気扇でダクトがほぼ無い（製品の静圧－風量から。" + F + "）"
    for key, storey, m3h in (("rLDK", 1, 120), ("rWA", 1, 120), ("rMAS", 2, 80), ("rKID", 2, 80)):  # 2階は経路の室も入れて 63.6〜70.1 m³/h 要る（審査 A-2）
        c.append(call("set_room_ventilation", {"id": f"${key}.id", "fan_unit": f"{storey}階 第3種換気（架空）", "fan_m3h": m3h,
                                               "method": "type3", "air_pressure": "f3star", "capacity": "obvious",
                                               "capacity_basis": basis}))
    # 採光の係数は算定の値（架空）。換気に有効な面積は製品（カタログ）から入っているので、ここでは入れない。
    for h in (S1, S1L, W1_, S2, W2_):
        c.append(call("set_opening_daylight", {"host": h, "factor": 1.0,
                                                "basis": "隣地境界線・道路の反対側の境界線までの水平距離から算定 " + F}))
    c.append(call("set_opening_daylight", {"host": E1, "openings": [1], "factor": 1.0,
                                           "basis": "道路の反対側の境界線までの水平距離から算定 " + F}))
    # 製品の無い外壁の開口（玄関の扉）だけ、前のとおり架空の性能と防火設備。
    others = opening_indices(False)
    for h in win_hosts:
        if not others.get(h):
            continue
        c.append(call("set_opening_performance", {"host": h, "openings": others[h], "u_value": 2.33,
                                                  "glass": "Low-E 複層ガラス A12（架空）", "source": F, "solar_gain": 0.6}))
        c.append(call("set_opening_fire_equipment", {"host": h, "openings": others[h],
                                                     "spec": "アルミサッシ＋複層ガラス A12（網入厚6.8含）",
                                                     "certification": "EB-0000（架空）", "source": F}))
    # 12. 壁量・基礎・省エネ
    floors = [
        {"id": "1", "name": "1階", "area_m2": round(W1 * D / 1e6, 2), "weight_kn": 230, "wind_x_m2": 42.44, "wind_y_m2": 56.11,  # 見付面積算定図の区画の和（審査 A-1）
         "walls_complete": True, "plan": {"x": [0, W1], "y": [0, D]}},
        {"id": "2", "name": "2階", "area_m2": round(W2 * D / 1e6, 2), "weight_kn": 90, "wind_x_m2": 18.44, "wind_y_m2": 24.74,
         "walls_complete": True, "plan": {"x": [0, W2], "y": [0, D]}},
    ]
    # docs/lanes/permit-gaps.md：2 階が載らない側端（下屋）は平屋として必要壁量を出す（審査マニュアル p.99 図3-18）。
    # 下屋を平屋として見た時の重さ（屋根・天井・壁の上半分）を、壁量の画面の「下屋の重さ kN」と同じに入れる（架空：1.2 kN/m²）。
    floors[0]["lean_to_weight_kn"] = round(round((W1 - W2) * D / 1e6, 2) * 1.2, 1)
    c += [
        call("set_wall_calculation", {"inputs": {"height_m": 7.764, "co_designated": False, "wind_coefficient_cm_m2": 50,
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
            "passages": [{"at": [x(3), x(4)], "reinforcement": {"bar": "D13", "extend": 550, "diagonal": "D10", "anchorage": 400}}]}},
             save="fdR"),
        call("generate_foundation", {"replace": "$fdA.foundation", "preview": False, "expected_revision": "$fdR.revision", "inputs": {
            "rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1},
                      "vertical": {"bar": "D10", "pitch": 300, "hook": True}, "footing": {"bar": "D10", "pitch": 300},
                      "footing_edge": {"bar": "D10"}, "grade": "SD295", "concrete_fc": 24, "slump": 18,
                      "cover_stem": 40, "cover_base": 60, "source": F},
            "passages": [{"at": [x(3), x(4)], "reinforcement": {"bar": "D13", "extend": 550, "diagonal": "D10", "anchorage": 400}}]}}),
        call("foundation_ground_table", stop=False),
        # docs/lanes/permit-gaps.md：架構の床束（鋼製束・未選定）に使う製品。構造・材料の入力 › 鋼製束 と同じ入力（値も製品も架空）。
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700,
                                                       "load_kn": 9.0, "source": F}], "use": "鋼製束（架空）"}),
        # docs/lanes/loads.md：荷重の入力（構造・材料の入力 › 荷重 と同じ入力）。屋根の金属板は既定で令84条の「薄鉄板ぶき」。
        # 令84条の表に行が無い物（サイディング・せっこうボード・天井）は、製品の資料の値を入れる所：ここは架空の値。
        call("set_load_inputs", {"parts": {
            "wall_out:exterior_siding": {"n_m2": 200, "source": F}, "wall_in:exterior_siding": {"n_m2": 100, "source": F},
            "wall_out:interior_board": {"n_m2": 100, "source": F}, "wall_in:interior_board": {"n_m2": 100, "source": F},
            "ceiling": {"n_m2": 100, "source": F}, "floor": {"row": "floor_board"},
            # 例題N：登り梁の構成（metal_standing_seam_nobori）には既定の行が無い（アプリは金属板＝薄鉄板ぶきを元の構成だけに当てる）。
            # 例題の作りとして元と同じ「薄鉄板ぶき」を選ぶ（行の字は「下地及びたるきを含み」。登り梁の重さは別：docs/lanes/exn2.md）。
            "roof:metal_standing_seam_nobori": {"row": "roof_thin_steel"}}}),
        # docs/lanes/beamcheck.md：上の階の柱を受ける梁の参考の照合に使う、梁の材（構造・材料の入力 › 梁の材 と同じ入力）。
        # 使用構造材料の「すぎ E70 機械等級区分」に合わせて告示第1452号の行を選ぶ。ヤング係数は告示に無いので架空の値と出典。
        call("set_beam_timber", {"roles": {"default": {"row": "machine/sugi/E70", "e": 7000, "e_source": F}}}),
        call("set_energy_route", {"route": "spec", "region": 6, "source": F}),
        # docs/lanes/smallfix3.md：1 階の床（床ツールの床、合板 24）と床の断熱（大引の間に充填）・工法。外皮の入力表の「床」の行が、
        # 室からの仮の行（「床ツールの床が無い」）でなく、この床と断熱から埋まる。値も製品も架空。
        call("create_slab", {"outline": [[0, 0], [W1, 0], [W1, D], [0, D]], "top": FL1, "thickness": 24}, save="floor1"),
        call("set_insulation", {"ids": ["$floor1.id"], "material": "押出法ポリスチレンフォーム 3種（架空）", "thickness_mm": 65,
                                "conductivity": 0.028, "placement": "fill", "source": F}),
        # 工法・断熱の位置：架構の床は根太レス（合板 24）なので剛床工法（外皮の入力表の「工法」、AI では set_envelope_inputs）。
        call("set_envelope_inputs", {"items": [{"id": "$floor1.id", "method": "rigid"}]}),

        call("set_insulation", {"ids": [S1, S1L, E1, N1, N1L, W1_, S2, E2, N2, W2_], "material": "グラスウール 16K",
                                "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": F}),
        call("set_insulation", {"ids": ["$roof2.id", "$roof1.id"], "material": "グラスウール 16K", "thickness_mm": 180,
                                "conductivity": 0.038, "placement": "fill", "source": F}),
        # docs/lanes/doma.md（docs/428 P0'）：玄関の土間。「玄関・納戸」は 1 室（4×4 間）なので、玄関の扉（東の外壁、Y=5460）の前の
        # 2×2 間（X11〜X13・Y6〜Y8 の通り）だけを土間にする（室の一部）。FL−180 は熊本県の作成例の玄関と同じ数字（法令の値ではない）、
        # 土間コンクリートの厚さ 150 は架空。床組を抜き、周りに土台・立上り、土間コンクリート、上がり框。架構と基礎は同じ入力で
        # 作り直される（1 手）。画面では、床に長方形を描いて選び、ツール › 基礎 ›「土間にする」。
        call("make_earth_floor", {"room": "$rGEN.id", "outline": [[x(10), x(5)], [x(12), x(5)], [x(12), x(7)], [x(10), x(7)]],
                                  "floor_offset": -180, "thickness": 150, "finish": "300角タイル（架空）"}, save="doma"),
        # docs/lanes/porch.md（docs/428 §4 の 6）：玄関の扉（東の外壁、Y=5460）の前のポーチ。ひさし型（庇 出 1,000、柱なし）、
        # 幅 1,820・奥行 910（熊本県の作成例のポーチの奥行と同じ数字）、床は扉の奥の土間に合わせる（GL+420＝FL−180）、
        # 段は自動（蹴上 140 の 2 段）。仕上げの 300 角タイルは熊本の作成例の書き方で、値は架空。庇の出が 1 m 未満なので
        # 建築面積にも床面積にも入らない（段階 3・6 の行）。画面では、壁を選び開口の行の「この扉にポーチを付ける...」。
        call("make_porch", {"at": [W1, 5460], "width": 1820, "depth": 910, "canopy": {"depth": 1000, "extra": 510},
                            "finish": "300角タイル（架空）"}, save="porch"),
        call("porches", stop=False),
        # docs/lanes/baywindow.md（docs/428 §4 の 5）：和室の南の窓（1650×1100、窓台 900、LIXIL の引違い 16511）を出窓にする。
        # 箱の出窓、外壁面からの出 400（50 cm 未満）、台の上面 FL+900（30 cm 以上）、前面は開口と同じ引違い（見付けの 1/2 以上）、
        # 屋根は下屋。住指発第115号 1(10) イ・ロ・ハと神奈川県取扱基準 1-2-10 を満たすので、床面積・建築面積に入らない
        # （段階 3・6 の行と求積図の注に、満たした値が出る）。室の天井高は和室の仕上げから。出・壁の厚さなどの寸法は架空。
        # 画面では、壁を選び、窓の開口の行の「この窓を出窓にする...」。
        call("make_bay_window", {"at": [8190, 0], "z": FL1 + 900 + 550, "shape": "box", "depth": 400}, save="bay"),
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
            # 例題N：登り梁の照合 NOB-01〜06（docs/lanes/nobori2.md）。読むだけ。
            [call("check_frame", {"system": "timber", "frame": "$frame.frame"}, stop=False)] +
            [call("permit_checks", {"stage": s}, stop=False) for s in range(1, 13)] +
            [call("render_drawing_set"), call("check_drawing_set", {"limit": 80}, stop=False)])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--save-to", default="{example_n}")
    ap.add_argument("--out", default=str(Path(__file__).with_name("example_n_calls.json")))
    ap.add_argument("--keep-going", action="store_true", help="失敗しても次へ進む（作り直しの調べ用）")
    ap.add_argument("--without-later", action="store_true",
                    help="勾配天井（主寝室、LATER）を入れない（例題F と同じ水平の天井で比べる時だけ）")
    a = ap.parse_args()
    body = build(a.save_to)
    if not a.without_later:
        body[-1:-1] = LATER  # 保存の前
    calls = body + checks() + [call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    if a.keep_going:
        for c in calls:
            c["stop_on_error"] = False
    Path(a.out).write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(a.out, len(calls))


if __name__ == "__main__":
    main()
