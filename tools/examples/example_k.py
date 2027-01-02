"""例題K（docs/lanes/houses2.md）：2 階も L 字の木造 2 階建て（架空）の台本を、MCP のコマンドの列（JSON）として書き出す。

    python tools/examples/example_k.py [--save-to <保存先 .sbr>] [--out calls.json] [--keep-going]
    python tools/handson/mcpcall.py <実行ファイルのフォルダ> tools/examples/example_k_calls.json --var example_k=<保存先 .sbr>

夫婦と子 1 人。1 階 71.2 m²。南東を欠いた L 字で、庭を和室と LDK が囲む。道路は北。
- 1 階：東西 10 間の棟（奥行 7 間）と、南西へ出る 4×4 間の棟。東の 2 間（X9〜X11）は平屋の下屋。
- 2 階：1 階から東の 2 間を除いた L 字。LDK の上の 3×4 間が吹抜け。主寝室の南にバルコニー。
- 1 階の壁の線（Y=4・8 間、X=4・8 間）の上に 2 階の壁を載せる。
- 屋根：2 階は谷のある切妻、下屋は 2 階の東の壁に付く片流れ。どちらも金属板の立平葺き。
値・敷地・人の名前はすべて架空。単位は間（910）で書き、p() で mm にする。
"""
from house_kit import (earth_floor_insulation, first_floor_slab, inner_studs, inner_walls, BACK_DOOR, CEILING, CLOSET, DOOR, ENTRANCE, FOLD, M, OPEN, PASSAGE, SLIDE, SLIDE1, area_m2, call, device, fan,
                       frame_calls, interior_materials, mado, op, other_laws, p, pipe_materials, room, swing_to, write)

F = "架空（例題K）"
NX, NY = 10, 11
W, D = p(NX), p(NY)
FL1 = 561                       # 基礎天端 400＋パッキン 20＋土台 105＋合板 24＋仕上げ 12
FL2 = FL1 + 2900
PLATE = FL2 + 2700
CH = 2400
G1 = [(0, 0), (4, 0), (4, 4), (10, 4), (10, 11), (0, 11)]
G2 = [(0, 0), (4, 0), (4, 4), (8, 4), (8, 11), (0, 11)]
OUT1, OUT2 = ([[p(a), p(b)] for a, b in g] for g in (G1, G2))
# 2 階の床：L 字から吹抜けを除く（吹抜けは床面積に入れない）
FLOOR2 = [[p(a), p(b)] for a, b in ((0, 0), (4, 0), (4, 4), (5, 4), (5, 8), (8, 8), (8, 11), (0, 11))]
LEAN = [[p(8), p(4)], [W, p(4)], [W, D], [p(8), D]]

FAN1 = fan("1階 第3種換気（洗面脱衣室の排気機 150 m³/h）", 150, "壁付けの換気扇でダクトがほぼ無い（製品の静圧－風量から。" + F + "）")
FAN2 = fan("2階 第3種換気（トイレの排気機 100 m³/h）", 100, "壁付けの換気扇でダクトがほぼ無い（製品の静圧－風量から。" + F + "）")
HALL1 = [(1, 4), (4, 4), (4, 8), (6, 8), (6, 9), (4, 9), (4, 11), (2, 11), (2, 9), (0, 9), (0, 6), (1, 6)]
HALL2 = [(0, 4), (5, 4), (5, 8), (3, 8), (3, 11), (2, 11), (2, 9), (0, 9)]
LDK = [(4, 4), (10, 4), (10, 11), (8, 11), (8, 8), (4, 8)]

ROOMS1 = [
    room("和室", (1, 0, 4, 4), "和室", "tatami", daylight="dwelling", vent="window", ventilation=FAN1, openings=[
        op("和室 南1", "south", at=1.5, sill=900, fit=mado("mado-07411")),
        op("和室 南2", "south", at=2.5, sill=900, fit=mado("mado-07411")),   # X3 通りに、バルコニーの跳ね出し梁の根元を受ける柱を立てる
         op("和室 東", "east", at=2, sill=900, fit=mado("mado-16511")),
        op("和室 入口", to="玄関・ホール", at=2.5, size=(780, 2000), fit=SLIDE1)]),
    room("床の間", (0, 0, 1, 2), "床の間", "tatami", openings=[op("床の間", to="和室", at=1, size=(1650, 2000), fit=OPEN)]),
    room("押入", (0, 2, 1, 4), "収納", "closet", openings=[op("押入", to="和室", at=3, size=(1650, 1800), fit=SLIDE)]),
    room("LDK", LDK, "居間・食事室・台所", daylight="dwelling", vent="window", ventilation=FAN1, at=(7, 6), openings=[
        op("LDK 南1", "south", at=6, fit=mado("terrace-16520")), op("LDK 南2", "south", at=8.5, sill=900, fit=mado("mado-07411")),
        op("LDK 東", "east", at=6, sill=900, fit=mado("mado-16511")), op("キッチン 東", "east", at=9.5, sill=1300, fit=mado("mado-07407")),
        op("勝手口", "north", at=8.5, fit=BACK_DOOR), op("LDK 入口", to="玄関・ホール", at=6.5, fit=DOOR)]),
    room("トイレ", (0, 4, 1, 6), "便所", "wet", vent="equipment", openings=[
        op("トイレ 西", "west", at=4.5, sill=1300, fit=mado("mado-06007")), op("トイレ 入口", to="玄関・ホール", at=5.5, size=(780, 2000), fit=SLIDE1)]),
    room("玄関・ホール", HALL1, "玄関・廊下・階段", at=(3, 6), openings=[op("玄関", "north", at=3, fit=ENTRANCE)]),
    room("玄関収納", (0, 9, 2, 11), "収納", "closet", openings=[op("玄関収納 入口", to="玄関・ホール", at=9.5, fit=DOOR)]),
    room("洗面脱衣室", (4, 9, 6, 11), "洗面所", "wet", vent="equipment", openings=[
        op("洗面 北", "north", at=4.5, sill=1300, fit=mado("mado-07407")), op("洗面 入口", to="玄関・ホール", at=4.5, fit=DOOR)]),
    room("浴室", (6, 9, 8, 11), "浴室", "bath", ch=2200, vent="equipment", ventilation={"fan_m3h": 100, "fan_unit": "浴室換気扇（架空）"},
         openings=[op("浴室 北", "north", at=7.5, sill=1300, fit=mado("mado-07407")),
                   op("浴室 入口", to="洗面脱衣室", at=9.5, size=(700, 2000), fit=FOLD)]),
    room("食品庫", (6, 8, 8, 9), "収納", "closet", openings=[op("食品庫 入口", to="LDK", at=8.5, fit=DOOR)]),
]
ROOMS2 = [
    room("WIC", (0, 0, 1, 4), "収納", "closet", openings=[op("WIC 入口", to="主寝室", at=3.5, fit=DOOR)]),
    room("主寝室", (1, 0, 4, 4), "寝室", daylight="dwelling", vent="window", ventilation=FAN2, openings=[
        op("主寝室 南", "south", at=2, fit=mado("terrace-16520")), op("主寝室 東", "east", at=2, sill=900, fit=mado("mado-16511")),
        op("主寝室 入口", to="ホール", at=2.5, fit=DOOR)]),
    room("ホール", HALL2, "廊下・階段", at=(3, 6), openings=[
        op("ホール 南", "south", at=4.5, sill=1100, fit=mado("mado-06009")), op("ホール 西", "west", at=4.5, sill=1100, fit=mado("mado-07409"))]),
    room("吹抜け", (5, 4, 8, 8), "吹抜け", "void", openings=[
        op("吹抜け 南", "south", at=6, sill=900, fit=mado("mado-16511")),
        op("吹抜け 腰壁の上1", to="ホール", at=5, sill=1100, size=(1650, 1200), fit=OPEN),
        op("吹抜け 腰壁の上2", to="ホール", at=7, sill=1100, size=(1650, 1200), fit=OPEN)]),
    room("納戸", (0, 9, 2, 10), "収納", "closet", openings=[op("納戸 入口", to="ホール", at=9.5, fit=DOOR)]),
    room("トイレ", (0, 10, 2, 11), "便所", "wet", vent="equipment", openings=[
        op("トイレ 西", "west", at=10.5, sill=1300, fit=mado("mado-06007")), op("トイレ 入口", to="ホール", at=10.5, size=(780, 2000), fit=SLIDE1)]),
    room("クローゼット", (3, 8, 4, 11), "収納", "closet", openings=[op("クローゼット 入口", to="子供室", at=9.5, fit=CLOSET)]),
    room("子供室", (4, 8, 8, 11), "寝室", daylight="dwelling", vent="window", ventilation=FAN2, openings=[
        op("子供室 北", "north", at=6, sill=900, fit=mado("mado-16511")), op("子供室 東", "east", at=9.5, sill=1100, fit=mado("mado-07409")),
        op("子供室 入口", to="ホール", at=4.5, fit=DOOR)]),
]
R1 = {r["name"]: f"$l1.rooms.{i}.id" for i, r in enumerate(ROOMS1)}
# 外周 1 周の壁（layout_storey の答えの順：左下から時計回り）。1 階は X=8 間で北と南の壁を 2 枚に分ける（下屋の屋根に合わせる所）。
# 1 階：西・北（2 階の下）・北（下屋）・東・南（下屋）・南（LDK、2 階の下）・和室の東・和室の南
W1, N1, N1L, E1, S1L, S1, E1W, S1W = (f"$l1.walls.0.ids.{i}" for i in range(8))
W2, N2, E2, S2, E2W, S2W = (f"$l2.walls.0.ids.{i}" for i in range(6))
EXT1, EXT2 = [W1, N1, N1L, E1, S1L, S1, E1W, S1W], [W2, N2, E2, S2, E2W, S2W]


def line(a, b):
    return {"from": list(a), "to": list(b)}


SILLS = [line(a, b) for a, b in (
    ((0, 4), (4, 4)), ((1, 0), (1, 6)), ((0, 2), (1, 2)), ((0, 6), (2, 6)), ((4, 4), (4, 11)), ((2, 6), (2, 11)), ((0, 9), (8, 9)),
    ((4, 8), (8, 8)), ((8, 8), (8, 11)), ((6, 8), (6, 11)))]
COLUMNS = ([{"at": [i, j], "storey": 1} for i, j in (
    (1, 2), (1, 4), (1, 5), (1, 6), (2, 4), (3, 4), (2, 9), (2, 10), (4, 5), (4, 6), (4, 7), (4, 8), (4, 9),
    (4, 10), (5, 8), (6, 8), (7, 8), (8, 8), (8, 9), (8, 10), (5, 9), (6, 9), (7, 9), (6, 10), (1, 9))] +
    [{"at": [i, j], "storey": 2} for i, j in (
        (1, 1), (1, 2), (1, 3), (1, 4), (2, 4), (3, 4), (5, 8), (6, 8), (7, 8), (4, 8), (3, 8), (2, 9), (2, 10), (3, 9), (3, 10),
        (1, 9), (5, 6))])
FRAME = {
    "x_bays": NX, "y_bays": NY, "module": M, "storeys": 2, "roof": "gable", "ridge_axis": "x", "roof_pitch": 4,
    "first_floor": {"outline": [list(q) for q in G1]}, "second_floor": {"outline": [list(q) for q in G2]},
    "foundation_top": FL1 - 161, "finish_thickness": 12, "storey_height": FL2 - FL1, "eave_height": PLATE - FL2,
    "first_floor_system": "joistless", "second_floor_system": "joistless",
    "sections": {"sill": "TIMBER-105x105", "floor_sheathing": "PLYWOOD-24", "column": "TIMBER-105x105", "through_column": "TIMBER-105x105",
                 "floor_beam": "TIMBER-105x300", "rim_beam": "TIMBER-105x300", "eave_beam": "TIMBER-105x240", "roof_beam": "TIMBER-105x240"},
    "through_columns": "corners", "interior_sills": SILLS, "columns": COLUMNS, "interior_studs": inner_studs(ROOMS1) + inner_studs(ROOMS2, 2),
    "roof_sway": {"members": "nuki", "when": "over600"},   # 小屋組の振れ止め（令46条3項）
    # LDK の上の 2 階の東の壁（X9 通り、Y5〜Y9）は、柱を LDK に立てず胴差で受ける
    # 玄関・ホールの上を通る X4 の梁（支えの間 6,370、2 階の柱 3 本を受ける）は、たわみのためにせいを上げる
    "member_sections": {"floor/2/beam/3": "TIMBER-105x390"},
    "no_first_storey_columns": [[8, 5], [8, 6], [8, 7], [2, 6], [3, 9], [3, 10]],   # 階段の下り口と上がり框の所も柱を立てず梁で受ける
    "floor_openings": [{"storey": 2, "x": [0, 2], "y": [6, 9]}, {"storey": 2, "x": [5, 8], "y": [4, 8]}],
}

X, S = "brace_cross_45x90", "brace_45x90"
BEARING1 = [
    (X, (0, 0), (1, 0)), (X, (3, 0), (4, 0)),                                          # 南（和室）
    (X, (4, 4), (5, 4)), (X, (7, 4), (8, 4)), (X, (9, 4), (10, 4)),                    # 南（LDK）
    (X, (1, 11), (2, 11)), (X, (5, 11), (6, 11)), (X, (6, 11), (7, 11)), (X, (9, 11), (10, 11)),   # 北
    (S, (0, 4), (1, 4)), (S, (4, 4), (3, 4)), (X, (4, 8), (5, 8)), (X, (7, 8), (8, 8)),            # 内部 X 方向
    (X, (0, 0), (0, 1)), (X, (0, 3), (0, 4)), (X, (0, 6), (0, 7)), (X, (0, 10), (0, 11)),           # 西
    (X, (10, 4), (10, 5)), (X, (10, 7), (10, 8)), (X, (10, 10), (10, 11)),                          # 東
    (X, (4, 0), (4, 1)), (X, (4, 3), (4, 4)), (S, (4, 5), (4, 4)), (S, (4, 7), (4, 8)),             # X5 通り
    (X, (8, 9), (8, 10)), (X, (8, 10), (8, 11)),                                                    # X9 通り（2 階の東の壁の下）
]
BEARING2 = [
    (S, (0, 0), (1, 0)), (S, (4, 0), (3, 0)), (X, (7, 4), (8, 4)),
    (S, (0, 11), (1, 11)), (S, (4, 11), (5, 11)), (S, (8, 11), (7, 11)), (S, (5, 8), (6, 8)), (S, (8, 8), (7, 8)),
    (S, (0, 0), (0, 1)), (S, (0, 3), (0, 4)), (S, (0, 7), (0, 6)), (S, (0, 9), (0, 10)),
    (S, (4, 0), (4, 1)), (S, (4, 4), (4, 3)), (X, (8, 8), (8, 9)), (X, (8, 11), (8, 10)),
]
WIND1, WIND2 = (56.41, 45.29), (23.46, 19.70)


def bearing_calls():
    walls = [{"kind": k, "storey": n, "from": [p(a[0]), p(a[1])], "to": [p(b[0]), p(b[1])], "verified": True}
             for n, rows in ((1, BEARING1), (2, BEARING2)) for k, a, b in rows]
    return [call("add_bearing_walls", {"walls": walls, "preview": True}, save="bw"),
            call("add_bearing_walls", {"walls": walls, "preview": False, "expected_revision": "$bw.revision"}, save="bwA")]


# 敷地：15.0 m × 17.0 m。北に幅員 6 m の道路。車は東の空き。
X0, X1, Y0, Y1 = -1800, 13200, -4000, 13000
SITE = [[X0, Y0, 0], [X1, Y0, 0], [X1, Y1, 0], [X0, Y1, 0]]
ROAD_Z = -100
DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [-800, 4500], "name": "No.1"}, {"kind": "sewage_basin", "at": [-800, 10700], "name": "No.2"},
        {"kind": "sewage_basin", "at": [9900, 8800], "name": "No.3"}, {"kind": "sewage_basin", "at": [9900, 11600], "name": "No.4"},
        {"kind": "sewage_basin", "at": [5900, 11600], "name": "No.5"}, {"kind": "sewage_basin", "at": [4300, 12400], "name": "最終汚水桝"},
        {"kind": "public_basin", "at": [4300, 13500], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [-1100, -900], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [4500, -900], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [10200, 2700], "name": "雨水浸透桝3"}, {"kind": "rain_basin", "at": [700, 11400], "name": "雨水浸透桝4"},
        {"kind": "downspout", "at": [-100, -100], "name": "1"}, {"kind": "downspout", "at": [p(4) + 100, -100], "name": "2"},
        {"kind": "downspout", "at": [W + 100, p(4) - 100], "name": "3"}, {"kind": "downspout", "at": [-100, D + 100], "name": "4"}],
    "routes": [
        {"kind": "sewage", "points": [[-800, 4500], [-800, 10700], [-800, 12400], [4300, 12400], [4300, 13500]], "pipe": "VUφ100", "slope": "1/50"},
        {"kind": "sewage", "points": [[9900, 8800], [9900, 11600], [5900, 11600], [4300, 12400]], "pipe": "VUφ100", "slope": "1/50"},
        *[{"kind": "rain", "points": [a, b], "pipe": "VUφ100", "slope": "1/100"} for a, b in (
            ([-100, -100], [-1100, -900]), ([p(4) + 100, -100], [4500, -900]), ([W + 100, p(4) - 100], [10200, 2700]), ([-100, D + 100], [700, 11400]))]],
    "sewers": [{"points": [[X0 - 1000, 16000], [X1 + 1000, 16000]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True, "rain_outlet": "敷地内浸透（雨水浸透桝 4 か所）", "source": "架空の下水道台帳・現況測量図（例題K）"}

FIXTURES = [
    ("lidea-1616", (p(7), p(10), FL1), False), ("piara-750", (p(5.8), p(10.4), FL1), False), ("pf-6464", (p(4.2), p(10.3), FL1), False),
    ("satis-s", (p(0.5), p(4.3), FL1), False), ("satis-s", (p(0.3), p(10.5), FL2), False), ("sierra-wall-2250", (W - 300, p(9.2), FL1), False)]


def devices():
    c1, c2, h1, h2 = FL1 + CH - 50, FL2 + CH - 50, FL1 + 2100, FL2 + 2100
    s = "100φ FL+2100"
    return [
        device("heat_detector", p(9), p(9), c1, mount="ceiling"), device("smoke_detector", p(2.5), p(2.6), c1, mount="ceiling"),
        device("smoke_detector", p(2.5), p(2.6), c2, mount="ceiling"), device("smoke_detector", p(6), p(9.4), c2, mount="ceiling"),
        device("smoke_detector", p(1), p(5), c2, mount="ceiling"),
        device("cooking_appliance", W - 400, 9443, FL1 + 850, note="IHクッキングヒーター 3口（架空）", fuel="electric"),
        device("range_hood", W - 250, 9443, h1, [1, 0], "150φ FL+2100", flow_m3h=400, flow_source="架空の製品資料（例題K）"),
        device("supply_vent", 3045, 150, h1, [0, 1], s), device("supply_vent", 3970, p(4) + 150, h1, [0, 1], s),
        device("supply_vent", 3345, 150, h2, [0, 1], s), device("supply_vent", 3935, D - 150, h2, [0, -1], s),
        device("exhaust_fan", 4880, D - 150, h1, [0, 1], "24h 100φ 150 m³/h FL+2100"),
        device("exhaust_fan", 5790, D - 150, h1, [0, 1], "浴室 100φ 100 m³/h"), device("exhaust_fan", 150, 4845, h1, [-1, 0], "便所 100φ"),
        device("exhaust_fan", 1205, D - 150, h2, [0, 1], "24h 100φ 100 m³/h FL+2100"),
        device("undercut", p(2.5), p(4), FL1 + 100, [0, 1]), device("undercut", p(4), p(6.5), FL1 + 100, [-1, 0]),
        device("undercut", p(4.5), p(9), FL1 + 100, [0, 1]), device("undercut", p(2.5), p(4), FL2 + 100, [0, 1]),
        device("undercut", p(4.5), p(8), FL2 + 100, [0, -1]), device("undercut", p(2), p(10.5), FL2 + 100, [-1, 0]),
        device("floor_hatch", p(5), p(9.5), FL1), device("ceiling_hatch", p(5.3), p(10), FL1 + CH, note="450×450"),
        device("ceiling_hatch", p(0.5), p(2), FL2 + CH, note="450×450"),
        device("water_heater", W + 600, p(7), 0, note="エコキュート（架空）"),
        device("water_meter", 1200, 12500, 0, note="20φ（架空）"), device("stop_valve", 1200, 12000, 0, note="20φ（架空）"),
        device("service_point", 300, D + 400, FL2 + 2200, note="架空引込み（架空）"), device("power_meter", 700, D + 200, FL1 + 1500),
        device("distribution_board", p(1), p(10.8), FL1 + 1800, note="主幹 60A（架空）"),
        device("drain_stack", p(0.2), p(10.2), FL1, note="PS（土間収納の隅、架空）"), device("vent_pipe", p(0.2), p(10.8), FL2, note="伸頂通気 VP50（架空）")]


NO_LIGHTS = ("床の間", "押入", "食品庫", "納戸", "クローゼット", "吹抜け")

def build(path):
    more = dict(FRAME, opening_hosts=EXT1 + EXT2 + inner_walls("l1", (1, 1, 2, 1, 1, 2, 1, 1, 1, 1, 1, 1)) + inner_walls("l2", (1,) * 9), omit_columns_in_openings=True)
    return [
        # 1. 架構と間取り
        *frame_calls(FRAME, {"system": "timber", "recipe": "post_beam_2storey"}),
        call("layout_storey", {"base": FL1, "height": FL2 - FL1, "exterior_type": "exterior_siding", "interior_type": "interior_board",
                               "split_at": [[p(8), D], [p(8), p(4)]], "rooms": ROOMS1}, save="l1"),
        call("layout_storey", {"base": FL2, "height": PLATE - FL2, "exterior_type": "exterior_siding", "interior_type": "interior_board",
                               "rooms": ROOMS2}, save="l2"),
        # 2. 階段：ホールから北へ上がり、踊り場で折り返して南へ。16 段、踏面 269。
        call("create_stair", {"path": [[1300, p(6)], [1300, 7735], [520, 7735], [520, p(6)]], "base": FL1, "top": FL2, "width": 780,
                              "risers": 16, "turns": "landing", "handrail": "both"}, save="stair"),
        call("create_slab", {"outline": FLOOR2, "top": FL2, "thickness": 24}, save="slab2"),
        call("open_floor_for_stair", {"stair": "$stair.id", "slabs": ["$slab2.id"]}),
        # 2 階のホールの穴の縁（東と南）の腰壁（レーン sheeteyes2）。東は納戸の角の壁の軸の続き、南は上がり口の所まで。
        call("create_wall", {"points": [[1820, 8190], [1820, 6472], [910, 6472]], "type": "interior_board", "base": FL2, "height": 1100}),
        # 3. 屋根
        call("create_roof", {"outline": OUT2, "kind": "gable", "height": PLATE, "pitch": 4, "eave": 600, "gable_eave": 450,
                             "gable_sides": [0, 3]}, save="roof2"),
        call("create_roof", {"outline": LEAN, "kind": "shed", "height": FL2, "pitch": 1.5, "eave": 600, "gable_eave": 450, "fall": [1, 0],
                             "wall_sides": [3]}, save="roof1"),
        call("set_roof_type", {"ids": ["$roof2.id", "$roof1.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof2.id"}),
        call("fit_walls_to_roof", {"roof": "$roof1.id", "walls": [N1L, E1, S1L]}),
        call("flash_roof", {"id": "$roof1.id"}),
        # 4. バルコニー（主寝室の南、出 910）
        call("create_balcony", {"host": S2W, "at": [p(2), -455], "width": 1820, "depth": 910, "top": FL2 - 100, "rail": "bars",
                                "rail_height": 1100, "waterproof": "FRP防水", "drain": "排水口 1 か所・オーバーフロー管（架空）"}, save="balcony"),
        *frame_calls(more, {"replace": "$frame.frame"}),
        swing_to("l2", ROOMS2, "納戸 入口", 1.8, 9.5),     # 幅 1 間弱の廊下をふさがないよう、室の側へ開く
        call("pin_to_grid", {}),
        # 5. 敷地
        call("create_polygon", {"points": SITE, "name": "敷地"}, save="site"),
        call("set_site_boundary", {"outline": "$site.id", "source": "架空の地積測量図（例題K）"}),
        # 境界標（レーン sheeteyes1）：道路との境の点は金属標、隣地どうしの点はコンクリート杭（架空の測量図の決め）。
        call("set_site_markers", {"points": [{"point": k, "marker": "metal" if k in (3, 4) else "concrete"} for k in (1, 2, 3, 4)],
                                  "source": "架空の地積測量図（例題K）"}),
        call("set_site_north", {"angle": 0, "source": "架空の地積測量図（例題K）", "checked_on": "2026-12-24"}),
        call("set_site_road", {"start": SITE[2], "end": SITE[3], "kind": "法42条1項1号道路（市道、架空）", "width_m": 6.0, "surface_z": ROAD_Z,
                               "frontage_m": (X1 - X0) / 1000, "source": "架空の道路台帳（例題K）"}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "none", "source": "架空の都市計画図（例題K）"}),
        call("set_site_zone", {"zone": "residential", "source": "架空の都市計画図（例題K）"}),
        call("set_district_plan", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("create_polygon", {"points": [q + [0] for q in OUT1], "name": "接地外周"}, save="contact"),
        call("set_site_ground", {"outline": "$contact.id", "datum": "KBM（架空）", "source": "架空の高低測量（例題K）",
                                 "samples": [q + [0] for q in OUT1], "datum_z": 0, "building": "$frame.frame",
                                 "confirm_building_placement": True}),
        call("set_site_drainage", DRAINAGE),
        # 架空の敷地なので、家の建っていない所（公園の中）を指す
        call("set_vicinity_map", {"lat": 35.8700, "lon": 139.6440, "zoom": 16, "layer": "pale"}),
        call("set_fire_spread_conditions", {"boundaries": [{"start": SITE[0], "end": SITE[1]}, {"start": SITE[1], "end": SITE[2]},
                                                           {"start": SITE[3], "end": SITE[0]}],
                                            "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": ROAD_Z + 6000 * 1.25, "slope": 1.25, "width_m": 6, "distance_m": 20,
                                                          "setback_m": 1.99},
                                  "north_rise_m": 5, "district": False, "single_north_road": True,
                                  "boundaries": [[SITE[0], SITE[1]], [SITE[1], SITE[2]], [SITE[3], SITE[0]]]}),
        call("set_exterior_works", {"works": [
            {"kind": "parking", "points": [[10400, 7500], [12900, 7500], [12900, 13000], [10400, 13000]], "finish": "土間コンクリート", "cars": 1,
             "slope": "2%", "fall": [[11650, 7500], [11650, 13000]], "name": "駐車"},
            {"kind": "approach", "points": [[2000, 11300], [3500, 11300], [3500, 13000], [2000, 13000]], "finish": "300角タイル", "name": "アプローチ"},
            {"kind": "tree", "points": [[7000, 0], [9500, -1500]], "finish": "アオダモ", "height_mm": 3500, "spread_mm": 1800}],
            "heights": [{"at": [2700, 13000], "height_mm": -50, "name": "道路境界"}, {"at": [6500, 1500], "height_mm": 0, "name": "庭"}],
            "none": ["gate", "gate_post"], "source": F}),
        call("set_site_fences", {"none": True, "source": F}),
        # 6. 計画概要・設備・材料
        call("set_project_outline", {"items": {
            "project_name": "架空住宅K新築工事", "client": "架空 建築主K", "designer": "架空設計事務所", "supervisor": "架空設計事務所",
            "contractor": "未定", "structural_review": "not_required", "review_exception": "no", "energy_plan": "not_required",
            "address": "埼玉県さいたま市浦和区架空町2番3", "residence": "埼玉県さいたま市浦和区架空町2番3号", "city_planning": "urbanization",
            "fire_zone": "article22", "other_zones": "法第22条区域", "main_use": "一戸建ての住宅", "use_code": "08010", "work_kind": "new",
            "structure": "木造", "structural_method": "specification", "start_date": "2027-06-01", "finish_date": "2027-12-20",
            "form_building_above": "2", "form_building_below": "0", "form_building_other": "0", "source": "架空の都市計画図（例題K）",
            "form_supervisor_name": "架空 監理者K", "form_supervisor_grade": "second", "form_supervisor_authority": "埼玉県知事",
            "form_supervisor_number": "00003", "form_designer_name": "架空 設計者K", "form_designer_grade": "second",
            "form_designer_authority": "埼玉県知事", "form_designer_number": "00004", "power_frequency": "50",
            "ext_foundation": "鉄筋コンクリート造べた基礎", "ext_soffit": "ケイ酸カルシウム板 厚12mm", "ext_fascia": "窯業系 破風板 厚18mm",
            "ext_gutter": "軒樋 塩ビ製 120角、縦樋 塩ビ製 φ60", "ext_shutter": "なし", "ext_porch": "300角タイル貼り",
            "ext_balcony": "床 FRP防水、手すり アルミ製 H1,100", "designated_coverage": "50", "designated_far": "100", "height_limit": "10",
            "wall_setback": "1.0", "scenic_district": "指定なし", "supply_water": "給水本管より",
            "supply_hot_water": "電気ヒートポンプ給湯機（エコキュート）より", "supply_drainage": "汚水雑排水〜下水道本管",
            "supply_gas": "なし（オール電化）"}}),
        call("set_site_region", {"former": {"wind_v0": "浦和市"}, "accept": ["seismic_z", "energy_zone"]}),
        call("set_site_ordinance", {"area": {"id": "urawa_iwatsuki"}}),
        call("set_equipment", {"items": [
            {"kind": "ventilation", "name": "壁付け第3種換気（架空）", "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)", "count": 2,
             "location": "洗面脱衣室・2階トイレ 壁付け", "control": "24時間連続運転", "source": F},
            {"kind": "ventilation", "name": "局所換気扇（架空）", "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)", "count": 2, "location": "浴室・1階トイレ 壁付け", "control": "壁スイッチ", "source": F},
            {"kind": "hot_water", "name": "電気ヒートポンプ給湯機（エコキュート）", "value": "JIS 効率 3.8", "count": 1, "location": "屋外 東側",
             "control": "リモコン（湯温・時間）", "source": F},
            {"kind": "heating_cooling", "name": "ルームエアコン", "value": "エネルギー消費効率の区分（い）", "count": 4,
             "location": "各居室 壁掛け", "control": "リモコン（温度・運転モード）", "source": F},
            {"kind": "lighting", "name": "LED 照明", "value": "非居室すべて LED", "location": "各室 天井", "control": "壁スイッチ（入切）",
             "source": F}]}),
        call("set_structural_materials", {"items": [
            {"role": "default", "material": "すぎ", "grade": "無等級", "source": F},
            {"role": "sill", "material": "ひのき", "grade": "無等級", "source": F},
            *[{"role": q, "material": "すぎ", "grade": "JAS 機械等級区分 E70", "source": F} for q in ("eave_beam", "roof_beam")],
            # 玄関・ホールの上に支えの間 6.4 m の梁が有るので、床の梁と胴差は集成材（たわみ）
            *[{"role": q, "material": "オウシュウアカマツ（対称異等級構成集成材）", "grade": "JAS E135-F375", "source": F} for q in ("rim_beam", "floor_beam")],
            {"role": "floor_sheathing", "material": "構造用合板", "grade": "特類 2級", "source": F}]}),
        interior_materials(F),
        call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-11-20", "soil": "関東ローム（架空）",
                                       "allowable_kn_m2": 30, "basis": "SWS試験の結果から（架空）", "improvement": "なし",
                                       "frost_depth_mm": 0, "source": F}),
        call("set_structural_specs", {
            "roofing": "ガルバリウム鋼板 立平葺き", "frame_method": "在来軸組構法（令46条）", "joints": "告示1460号による金物",
            "wall_base": "透湿防水シート・通気胴縁 18", "decay": "土台ひのき・地面から1m以内の柱・筋かいに防腐防蟻剤", "source": F,
            "underfloor_vent": "packing", "packing_cm2_per_m": 75, "rodent_guard": True, "rafter_tie": "ひねり金物 ST-15（たるき−軒桁）",
            "water_heater": "平12建告第1388号の構造方法に従い設置（貯湯タンクをアンカーボルトで固定）",
            "supply_pipe": "引込 水道用ポリエチレン二層管、住戸内 架橋ポリエチレン管", "drain_pipe": "硬質塩化ビニル管 勾配 1/50 以上、塩ビ製桝",
            "floor_nailing": "N75 @150", "beam_notch": "中央部の下側に欠き込みなし", "brace_notch": "欠き込みなし（たすき掛けは間柱を欠く）",
            "floor_bracing": "火打梁・床下地合板、小屋組に振れ止め", "column_notch": "所要断面積の 1/3 以上の欠き取りなし"}),
        call("set_fire_envelope", {"wall": "w_ho_siding", "eave": "e_shielded", "roof": "r_noncomb", "source": F}),
        call("place_device", {"devices": devices()}),
        call("place_fixture", {"fixtures": [{"product": a, "position": list(q), **({"mirrored": True} if m else {})}
                                            for a, q, m in FIXTURES]}),
        *pipe_materials(F),
        call("apply_daylight_factors", {}),
        # 7. 壁量
        call("set_load_inputs", {"parts": {
            "wall_out:exterior_siding": {"n_m2": 200, "source": F}, "wall_in:exterior_siding": {"n_m2": 150, "source": F},
            "wall_out:interior_board": {"n_m2": 100, "source": F}, "wall_in:interior_board": {"n_m2": 100, "source": F},
            "ceiling": {"n_m2": 100, "source": F}, "floor": {"row": "floor_board"},
            "floor_upper": {"row": "floor_board"}}}),
        call("set_wall_calculation", {"inputs": {
            "height_m": 7.514, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": "見付面積は見付面積算定図の区画の和（" + F + "）",
            "floors": [{"id": "1", "name": "1階", "area_m2": area_m2(OUT1), "wind_x_m2": WIND1[0], "wind_y_m2": WIND1[1], "walls_complete": True,
                        "plan": {"x": [0, W], "y": [0, D]}, "side_areas_m2": "$frame2.first_floor.side_areas_m2",
                        "wd_n_m2": 3457, "wd_source": "壁量計算表の重さ 211.4 kN に積載の差（令85条（ろ）1,300 − （は）600 N/m²）× 2階 49.68 m² を足し、71.21 m² で割った（" + F + "）"},
                       {"id": "2", "name": "2階", "area_m2": area_m2(FLOOR2), "wind_x_m2": WIND2[0], "wind_y_m2": WIND2[1], "walls_complete": True,
                        "plan": {"x": [0, p(8)], "y": [0, D]}, "side_areas_m2": SIDE2,
                        "wd_n_m2": 1350, "wd_source": "壁量計算表の重さ 66.6 kN ÷ 床面積 49.68 m²（" + F + "）"}], "walls": []}}),
        *bearing_calls(),
        call("set_beam_timber", {"roles": {"default": {"row": "machine/sugi/E70"},
                                          **{q: {"row": "glulam/sym/E135-F375", "lamina": "spruce"} for q in ("rim_beam", "floor_beam")}}}),
        # 8. 1 階の床・土間・基礎・ポーチ（床が先。土間は床を抜いて作る）
        *first_floor_slab(OUT1, FL1),
        *foundation_calls(),
        call("make_earth_floor", {"room": R1["玄関・ホール"], "outline": [[p(2), p(9)], [p(4), p(9)], [p(4), D], [p(2), D]],
                                  "floor_offset": -180, "thickness": 150, "finish": "300角タイル（架空）"}, save="doma"),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700,
                                                       "load_kn": 9.0, "source": F}], "use": "鋼製束（架空）"}),
        call("make_porch", {"at": [p(3), D], "width": 1820, "depth": 1200, "canopy": {"depth": 900, "extra": 450},
                            "finish": "300角タイル"}, save="porch"),
        call("make_porch", {"at": [p(8.5), D], "type": "ground"}, stop=False),
        # 9. 断熱・省エネ：外壁・床は充填、下屋と 2 階は天井。
        call("set_energy_route", {"route": "spec", "region": 6, "source": F}),
        call("make_ceilings", {"rooms": list(R1.values())}, save="ceil1"),
        call("make_ceilings", {"rooms": [f"$l2.rooms.{i}.id" for i in range(len(ROOMS2))]}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028,
                                "placement": "fill", "source": F}),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}, {"id": "$slab2.id", "adjacent": "none"}]}),
        call("set_insulation", {"ids": EXT1 + EXT2, "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038,
                                "placement": "fill", "source": F}),
        call("set_insulation", {"ids": "$ceil.ids", **CEILING, "source": F}),
        call("set_insulation", {"ids": ["$roof1.id"], "material": "フェノールフォーム保温板 1種2号", "thickness_mm": 90, "conductivity": 0.020,
                                "placement": "outside", "source": F}),
        *earth_floor_insulation(F),
        other_laws(F),
        call("apply_room_devices", {"rooms": [{"room": f"$l{n}.rooms.{i}.id"} for n, rows in ((1, ROOMS1), (2, ROOMS2)) for i, r in enumerate(rows)
                                               if r["name"] not in NO_LIGHTS]}),
        # 自動は吹抜け・階段の下（天井が無い所）に照明を置かない（答えの notes に出る）ので、LDK の東側の天井と X5 通りの壁に足す。
        # 2 m² に満たない収納には自動の案が無いので、人感センサー付きの照明を 1 灯ずつ。
        *[call("place_device_row", {"kind": "downlight", "from": [x, y, z], "to": [x, y, z], "count": 1, "note": "人感センサー付き"})
          for x, y, z in ((p(7), p(8.5), FL1), (p(1), p(9.5), FL2))],
        call("place_device_row", {"kind": "downlight", "from": [p(9), p(4.8), FL1], "to": [p(9), p(7.2), FL1], "count": 3}, save="ldk1"),
        call("place_device_row", {"kind": "wall_light", "from": [p(4) + 100, p(5.2), FL1], "to": [p(4) + 100, p(7.4), FL1], "count": 2, "height": 2000}, save="ldk2"),
        call("place_device_row", {"kind": "switch", "from": [p(4) + 100, p(5.9), FL1], "to": [p(4) + 100, p(5.9), FL1], "count": 1}, save="ldksw"),
        call("set_light_switches", {"items": [{"lights": ["$ldk1.ids.0", "$ldk1.ids.1", "$ldk1.ids.2", "$ldk2.ids.0", "$ldk2.ids.1"], "switches": ["$ldksw.ids.0"]}]}),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        # 10. 断面 2 面
        call("set_section", {"origin": [0, p(5.5), 0], "normal": [0, -1, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [p(3) + 200, 0, 0], "normal": [1, 0, 0], "name": "B-B", "drawing": True}),
        call("save", {"path": path, "replace": True}),
    ]


# 2 階の側端部分（各方向の両端 1/4）の床面積（吹抜けも入れる：大きい方＝安全側）：L 字なので箱の面積では出ない。X の端は西・東の 2 間、Y の端は南・北の 2.75 間。
SIDE2 = {"X": [p(4) * p(2.75) / 1e6, p(8) * p(2.75) / 1e6], "Y": [p(2) * p(11) / 1e6, p(2) * p(7) / 1e6]}
MAT = {"type": "mat", "frame": "$frame.frame", "stem_width": 150, "stem_height": 550, "slab_thickness": 150,
       # 人通口：自動だと耐力壁の柱のそばのボルトに当たる 2 区画と、柱が片側にしか無い所を選ぶ階段の下は、置く所を決める
       "passages": [{"at": q, **PASSAGE} for q in ([p(6), 9460], [p(1), 4910], [p(2), 7640])]}
REBAR = {"rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1},
                   "vertical": {"bar": "D10", "pitch": 200, "hook": True}, "web": {"bar": "D10", "count": 1},
                   "slab": {"bar": "D13", "pitch": 200, "both_ways": True, "layers": 1}, "grade": "SD295", "concrete_fc": 24, "slump": 18,
                   "cover_stem": 40, "cover_base": 60, "source": F}}


def foundation_calls():
    a = dict(MAT, **REBAR)
    return [call("generate_foundation", {"inputs": a, "preview": True}, save="fd"),
            call("generate_foundation", {"inputs": a, "preview": False, "expected_revision": "$fd.revision"}, save="fdA")]


if __name__ == "__main__":
    write("example_k", build)
