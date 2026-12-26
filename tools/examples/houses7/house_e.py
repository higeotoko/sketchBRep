"""家 E（レーン houses7、docs/lanes/houses7.md）：大きめの 2 階建て。**すべて架空**（人・地番・調査の値も。市は地域のデータを引くためだけ）。

    python tools/examples/houses7/house_e.py [出す先 calls.json]
    python tools/examples/houses6/review.py <sbr_cli> tools/examples/houses7/house_e_calls.json house_e <出す所>

設計の考え
- 1 階は 14×9 間の箱から、南東を 5×1 間だけ引っ込める（そこが玄関。上は 2 階が張り出す）。延べ 約 176 m2。
- 2 階は 12×9 間（西の 2 間を除く）。西の 2 間は、南の 4 間が「下に室がある」バルコニー、北の 5 間が片流れの下屋。
- LDK の上に 4×4 間の吹抜け。南に、下に室が無い跳ね出しのバルコニー（出 910）。
- 折り返し階段（踊り場つき、16 段）。和室 6 帖＋床の間＋押入。棟の下に小屋裏収納（はしご）。
- 屋根は切妻 5 寸（棟は X 方向）と、西の下屋（2 寸）。
単位は間（910）で書き、p() で mm にする。
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "houses6"))
from kit import FORM, write  # noqa: E402
from common import (CEILING, call, device, earth_floor_insulation, fan, foundation, mat, other_laws, outside_districts, p, papers,  # noqa: E402
                    pipe_materials, plate)
from house_kit import (BACK_DOOR, CLOSET, DOOR, ENTRANCE, FOLD, OPEN, SLIDE, SLIDE1, WC_DOOR, first_floor_slab, mado, op, room, wc_marks)  # noqa: E402

F = "架空の前提（家E・houses7）"
NX, NY = 14, 9
W, D = p(NX), p(NY)
FL1 = 576
FL2 = FL1 + 2950
PLATE = FL2 + 2750
G1 = [(0, 0), (9, 0), (9, 1), (14, 1), (14, 9), (0, 9)]
OUT1 = [[p(a), p(b)] for a, b in G1]
OUT2 = [[p(2), 0], [W, 0], [W, D], [p(2), D]]
FLOOR2 = [[p(a), p(b)] for a, b in ((2, 0), (5, 0), (5, 4), (9, 4), (9, 0), (14, 0), (14, 9), (2, 9))]      # 吹抜け（X5〜X9・Y0〜Y4）を除く
LEAN = [[0, p(4)], [p(2), p(4)], [p(2), D], [0, D]]
SITE = [[-2600, -6500], [15800, -6500], [15800, 10300], [-2600, 10300]]
FAN1 = fan("1階 第3種換気（洗面脱衣室の排気機 200 m³/h）", 200, f"壁付けの換気扇でダクトがほぼ無い（{F}）")
FAN2 = fan("2階 第3種換気（2階便所の排気機 180 m³/h）", 180, f"壁付けの換気扇でダクトがほぼ無い（{F}）")
HAB = {"daylight": "dwelling", "vent": "window"}
SL = (720, 2000)

ROOMS1 = [
    room("和室", (1, 0, 4, 4), "和室", "tatami", ventilation=FAN1, **HAB, openings=[
        op("和室 南", "south", at=2, sill=400, fit=mado("mado-16515")),
        op("和室 入口", to="LDK", at=1.5, size=(1600, 2000), fit=SLIDE)]),
    room("床の間", (0, 0, 1, 2), "床の間", "tatami", openings=[op("床の間", to="和室", at=1, size=(1600, 2000), fit=OPEN)]),
    room("押入", (0, 2, 1, 4), "収納", "closet", openings=[op("押入", to="和室", at=3, size=(1600, 1800), fit=SLIDE)]),
    room("LDK", [(4, 0), (9, 0), (9, 5), (7, 5), (7, 9), (4, 9)], "居間・食事室・台所", ventilation=FAN1, at=(6.5, 2.5), **HAB, openings=[
        op("LDK 南1", "south", at=5, fit=mado("terrace-16520")), op("LDK 南2", "south", at=8, fit=mado("terrace-16520")),
        op("LDK 入口", to="ホール", at=4.5, fit=DOOR), op("台所 北", "north", at=5.5, sill=1100, fit=mado("mado-16507")),
        op("食品庫 入口", to="食品庫", at=5.5, size=SL, fit=SLIDE1)]),
    room("食品庫", [(7, 5), (9, 5), (9, 7), (8, 7), (8, 9), (7, 9)], "収納", "closet", at=(8, 6)),
    room("玄関", (9, 1, 11, 3), "玄関", openings=[
        op("玄関", "south", at=10, fit=ENTRANCE), op("上がり口", to="ホール", at=10, size=(1500, 2200), fit=OPEN)]),
    room("玄関収納", (11, 1, 14, 3), "収納", "closet", openings=[
        op("玄関収納 東", "east", at=1.5, sill=1300, fit=mado("mado-07407")), op("玄関収納 入口", to="玄関", at=2.4, size=SL, fit=SLIDE1)]),
    room("ホール", [(9, 3), (11, 3), (11, 6), (12, 6), (12, 9), (11, 9), (11, 7), (9, 7)], "廊下", at=(10, 5), openings=[
        op("ホール 北", "north", at=11.5, sill=1300, fit=mado("mado-06007"))]),
    room("洋室", (11, 3, 14, 6), "寝室", ventilation=FAN1, **HAB, openings=[
        op("洋室 東", "east", at=4, sill=900, fit=mado("mado-16511")), op("洋室 入口", to="ホール", at=5.5, fit=DOOR)]),
    room("物入", (12, 6, 14, 8), "収納", "closet", openings=[op("物入 入口", to="ホール", at=7, fit=DOOR)]),
    room("便所", (12, 8, 14, 9), "便所", "wet", openings=[
        op("便所 東", "east", at=8.5, sill=1200, fit=mado("mado-06007")), op("便所 入口", to="ホール", at=8.5, size=(650, 2000), fit=SLIDE1)]),
    room("階段室", (8, 7, 11, 9), "階段", openings=[op("階段 上り口", to="ホール", at=8.5, size=(740, 2200), fit=OPEN)]),
    room("洗面脱衣室", (2, 4, 4, 7), "洗面脱衣室", "wet", openings=[op("洗面 入口", to="LDK", at=6.5, size=SL, fit=SLIDE1)]),
    room("浴室", (0, 4, 2, 6), "浴室", "bath", ch=2150, openings=[
        op("浴室 西", "west", at=4.6, sill=1000, fit=mado("mado-07407")), op("浴室 入口", to="洗面脱衣室", at=5.4, size=(700, 1900), fit=FOLD)]),
    room("納戸", (0, 6, 2, 9), "収納", "closet", openings=[
        op("納戸 西", "west", at=7.5, sill=1300, fit=mado("mado-07405")), op("納戸 入口", to="洗面脱衣室", at=6.5, size=SL, fit=SLIDE1)]),
    room("家事室", (2, 7, 4, 9), "収納", "closet", openings=[
        op("勝手口", "north", at=2.5, fit=BACK_DOOR), op("家事室 入口", to="LDK", at=8.5, size=SL, fit=SLIDE1)]),
]
ROOMS2 = [
    room("主寝室", (2, 0, 5, 5), "寝室", ventilation=FAN2, **HAB, openings=[
        op("主寝室 西", "west", at=2, fit=mado("terrace-16520")), op("主寝室 南", "south", at=3, sill=900, fit=mado("mado-16511")),
        op("主寝室 入口", to="2階ホール", at=4.5, size=SL, fit=SLIDE1), op("WIC 入口", to="WIC", at=3.2, fit=DOOR)]),
    room("WIC", (2, 5, 4, 9), "収納", "closet", openings=[op("WIC 北", "north", at=2.5, sill=1300, fit=mado("mado-07407"))]),
    room("吹抜け", (5, 0, 9, 4), "吹抜け", "void", openings=[
        op("吹抜け 南", "south", at=7, sill=900, fit=mado("mado-16513")),
        *[op(f"吹抜け 腰壁の上{n + 1}", to="2階ホール", at=5.5 + n, sill=1100, size=(760, 1200), fit=OPEN) for n in range(4)]]),   # 間の柱で小屋ばりを受ける
    room("2階ホール", [(5, 4), (12, 4), (12, 9), (11, 9), (11, 5), (5, 5)], "廊下", at=(9, 4.5), openings=[
        op("2階ホール 北", "north", at=11.5, sill=1100, fit=mado("mado-06009"))]),
    room("子供室1", (4, 5, 8, 9), "寝室", ventilation=FAN2, **HAB, openings=[
        op("子供室1 北1", "north", at=5, sill=900, fit=mado("mado-16511")), op("子供室1 北2", "north", at=7.5, sill=900, fit=mado("mado-07411")),
        op("子供室1 入口", to="2階ホール", at=5.5, fit=DOOR)]),
    room("2階便所", (8, 5, 9, 7), "便所", "wet", openings=[op("2階便所 入口", to="2階ホール", at=8.5, size=(650, 2000), fit={"type": "swing_single", "hinge": "left", "swing": "out"})]),
    room("2階納戸", (9, 5, 11, 7), "収納", "closet", openings=[op("2階納戸 入口", to="2階ホール", at=10, fit=CLOSET)]),
    room("2階階段", (8, 7, 11, 9), "階段", openings=[
        op("2階階段 北", "north", at=9.5, sill=1100, fit=mado("mado-07407")), op("階段 下り口", to="2階ホール", at=7.5, size=(740, 2200), fit=OPEN)]),
    room("子供室2", (9, 0, 14, 4), "寝室", ventilation=FAN2, **HAB, openings=[
        op("子供室2 南1", "south", at=10, fit=mado("terrace-16520")), op("子供室2 南2", "south", at=12.5, sill=900, fit=mado("mado-07411")),
        op("子供室2 東", "east", at=2, sill=900, fit=mado("mado-07411")), op("子供室2 入口", to="2階ホール", at=10.5, fit=DOOR)]),
    room("書斎", (12, 4, 14, 7), "書斎", ventilation=FAN2, **HAB, openings=[
        op("書斎 東", "east", at=5.5, sill=900, fit=mado("mado-16511")), op("書斎 入口", to="2階ホール", at=5.5, fit=DOOR)]),
    room("書庫", (12, 7, 14, 9), "収納", "closet", openings=[op("書庫 入口", to="2階ホール", at=7.5, fit=DOOR)]),
]
R1 = {r["name"]: f"$s1.rooms.{i}.id" for i, r in enumerate(ROOMS1)}
R2 = {r["name"]: f"$s2.rooms.{i}.id" for i, r in enumerate(ROOMS2)}

FRAME = {
    "roof": "gable", "roof_pitch": 5, "ridge_axis": "x", "foundation_top": 400, "first_floor_board": 24, "finish_thickness": 12,
    "first_floor_system": "joistless", "second_floor_system": "joistless", "omit_columns_in_openings": True, "stock_length": 6000,
    "columns": [{"at": [5, 4], "storey": 1}],                       # LDK の中の独立柱：吹抜けの隅の床梁（支えの間 8.19 m）を受ける
    "roof_sway": {"members": "nuki", "when": "over600"},
    "sections": {"sill": "TIMBER-120x120", "floor_sheathing": "PLYWOOD-24", "column": "TIMBER-120x120", "through_column": "TIMBER-120x120",
                 "floor_beam": "TIMBER-120x300", "rim_beam": "TIMBER-120x300", "eave_beam": "TIMBER-120x240", "roof_beam": "TIMBER-120x240"},
}

P, S, X = "plywood_cn50_75_9", "brace_45x90", "brace_cross_45x90"
BEARING = [
    # 1 階 X 方向
    *[(1, P, (i, 0), (i + 1, 0)) for i in (0, 3, 6)], *[(1, P, (i, 1), (i + 1, 1)) for i in (11, 12, 13)],
    *[(1, P, (i, 9), (i + 1, 9)) for i in (0, 3, 7, 8, 9, 12, 13)], (1, X, (3, 4), (2, 4)), (1, X, (12, 3), (13, 3)), (1, X, (9, 7), (10, 7)),
    # 1 階 Y 方向
    *[(1, P, (0, k), (0, k + 1)) for k in (0, 1, 3, 8)], *[(1, P, (14, k), (14, k + 1)) for k in (2, 6, 7)],
    (1, X, (4, 3), (4, 4)), (1, X, (4, 7), (4, 8)), (1, X, (9, 0), (9, 1)), (1, X, (9, 2), (9, 3)), (1, X, (11, 4), (11, 5)), (1, S, (7, 6), (7, 7)),
    # 2 階 X 方向
    *[(2, P, (i, 0), (i + 1, 0)) for i in (4, 5, 8, 11, 13)], *[(2, P, (i, 9), (i + 1, 9)) for i in (3, 6, 8, 12, 13)], (2, S, (12, 4), (13, 4)),
    # 2 階 Y 方向
    *[(2, P, (2, k), (2, k + 1)) for k in (0, 5, 8)], *[(2, P, (14, k), (14, k + 1)) for k in (0, 3, 7, 8)], (2, S, (5, 0), (5, 1)), (2, S, (9, 0), (9, 1)),
]


def site():
    s = SITE
    return [
        call("set_project_outline", {"items": {**plate("E", F), "project_name": "架空の家 7E 新築工事", **FORM, "form_building_main_structure": "other", "form_building_article61": "not_applicable",
                                               "form_building_article21_27": "not_applicable", "address": "栃木県宇都宮市架空町9999番（架空）", "power_frequency": "50",
                                               "use_district": "low_1", "designated_coverage": "50", "designated_far": "80", "height_limit": "10",
                                               "ext_balcony": "床 FRP防水、手すり アルミ製 H1,100"}}),
        call("set_site_boundary", {"points": s, "source": F}, save="site"),
        call("set_site_region", {"accept": ["seismic_z", "wind_v0", "energy_zone", "snow"]}),
        call("set_site_markers", {"points": [{"point": k, "marker": "concrete"} for k in (1, 2, 3, 4)], "source": F}),
        call("set_site_road", {"start": s[0], "end": s[1], "width_m": 6, "frontage_m": 18.4, "kind": "法42条1項1号道路（市道、架空）", "surface_z": -50, "source": F}),
        call("set_site_north", {"angle": 0, "source": F, "checked_on": "2026-12-26"}),
        call("set_levels", {"levels": [{"name": "GL", "elevation": 0}, {"name": "1FL", "elevation": FL1}, {"name": "2FL", "elevation": FL2},
                                       {"name": "桁天端", "elevation": PLATE}]}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "none", "source": F}),
        call("set_site_zone", {"zone": "residential", "source": F}),
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "source": F}),
        *outside_districts(F),
    ]


STAIR = [[p(11), p(8) + 410], [p(8) + 485, p(8) + 410], [p(8) + 485, p(8) - 410], [p(11), p(8) - 410]]


def shape():
    types = {"exterior_type": "exterior_siding", "interior_type": "interior_board", "core": 120}
    return [
        # 西の壁（X1）と北の壁を、下屋の始まる所で分ける
        call("layout_storey", {"level": "1FL", "rooms": ROOMS1, "split_at": [[0, p(4)], [p(2), D]], **types}, save="s1"),
        call("layout_storey", {"level": "2FL", "rooms": ROOMS2, **types}, save="s2"),
        *wc_marks("s1", ROOMS1), *wc_marks("s2", ROOMS2), call("mitre_wall_corners", {}),
        *first_floor_slab(OUT1, FL1),
        call("define_type", {"name": "2階床", "part": "floor", "thickness": 36, "layers": [
            {"name": "フローリング", "thickness": 12}, {"name": "構造用合板", "thickness": 24}]}),
        call("create_slab", {"outline": FLOOR2, "top": FL2, "thickness": 36}, save="slab2"), call("set_type_name", {"ids": ["$slab2.id"], "name": "2階床"}),
        call("create_stair", {"path": STAIR, "base": FL1, "top": FL2, "width": 820, "turns": "landing", "risers": 16, "handrail": "both"}, save="stair"),
        call("open_floor_for_stair", {"stair": "$stair.id", "slabs": ["$slab2.id"]}),
        call("create_roof", {"outline": OUT2, "kind": "gable", "ridge": "long", "height": PLATE, "pitch": 5, "eave": 600, "gable_eave": 450}, save="roof"),
        call("create_roof", {"outline": LEAN, "kind": "shed", "height": FL2, "pitch": 2, "eave": 450, "gable_eave": 0, "fall": [-1, 0], "wall_sides": [1]}, save="lean"),
        call("set_roof_type", {"ids": ["$roof.id", "$lean.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}), call("fit_walls_to_roof", {"roof": "$lean.id"}), call("flash_roof", {"id": "$lean.id"}),
        # 下に室がある所のバルコニー（和室の西の 2 間の上）と、下に室が無い所の跳ね出し
        call("create_balcony", {"host": "$s2.walls.0.ids.0", "at": [p(1), p(2)], "width": p(4), "depth": p(2), "top": FL2 - 100, "rail": "wall", "rail_height": 1100,
                                "waterproof": "FRP防水 2層", "drain": "排水口 2 か所・オーバーフロー管（架空）"}, save="balW"),
        call("create_balcony", {"host": "$s2.walls.0.ids.3", "at": [p(10), -455], "width": 1820, "depth": 910, "top": FL2 - 100, "rail": "bars", "rail_height": 1100,
                                "waterproof": "FRP防水 2層", "drain": "排水口 1 か所・オーバーフロー管（架空）"}, save="balS"),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv"),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": False, "expected_revision": "$pv.revision"}, save="frame"),
        call("pin_to_grid", {}),
        # 小屋裏収納：子供室2 と 2階ホールの上（棟の下）。はしごで上がる
        call("set_attic_storages", {"items": [{"name": "小屋裏収納", "level": "2FL", "outline": [[p(9), p(3)], [p(13), p(3)], [p(13), p(6)], [p(9), p(6)]],
                                               "floor_z": PLATE + 60, "h_max": 1400, "h_avg": 1250, "access": "ladder"}],
                                    "eighth_zero": True, "source": F}, save="attic"),
    ]


DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [-900, 9100], "name": "No.1"}, {"kind": "sewage_basin", "at": [3200, 9100], "name": "No.2"},
        {"kind": "sewage_basin", "at": [-900, 4200], "name": "No.3"}, {"kind": "sewage_basin", "at": [-900, -5800], "name": "最終汚水桝"},
        {"kind": "sewage_basin", "at": [13600, 9100], "name": "No.4"},
        {"kind": "public_basin", "at": [-900, -6900], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [1500, -1700], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [13700, -900], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [14300, 8700], "name": "雨水浸透桝3"}, {"kind": "rain_basin", "at": [-1700, 7700], "name": "雨水浸透桝4"},
        {"kind": "downspout", "at": [p(2) + 150, -150], "name": "1"}, {"kind": "downspout", "at": [W + 150, -150], "name": "2"},
        {"kind": "downspout", "at": [W + 150, D + 150], "name": "3"}, {"kind": "downspout", "at": [-150, p(8.5)], "name": "4"}],
    "routes": [
        {"kind": "sewage", "points": [[13600, 9100], [3200, 9100], [-900, 9100], [-900, 4200], [-900, -5800], [-900, -6900]], "pipe": "VUφ100", "slope": "1/100"},
        *[{"kind": "rain", "points": [a, b], "pipe": "VUφ100", "slope": "1/100"} for a, b in (
            ([p(2) + 150, -150], [1500, -1700]), ([W + 150, -150], [13700, -900]), ([W + 150, D + 150], [14300, 8700]), ([-150, p(8.5)], [-1700, 7700]))]],
    "sewers": [{"points": [[-2600, -9500], [15800, -9500]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True, "rain_outlet": "敷地内浸透（雨水浸透桝 4 か所）", "source": F}


def outside():
    z = [q + [0] for q in SITE]
    return [
        call("set_site_ground", {"datum": "KBM（架空）", "source": F, "samples": [q + [0] for q in OUT1], "datum_z": 0, "building": "$frame.frame",
                                 "confirm_building_placement": True}, save="ground"),
        call("set_site_drainage", DRAINAGE),
        call("set_fire_spread_conditions", {"boundaries": [{"start": z[i], "end": z[(i + 1) % 4]} for i in (1, 2, 3)], "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": -50 + 6000 * 1.25, "slope": 1.25, "width_m": 6, "distance_m": 20, "setback_m": 0},
                                  "north_rise_m": 5, "district": False, "boundaries": [[z[i], z[(i + 1) % 4]] for i in (1, 2, 3)]}),
        call("set_exterior_works", {"works": [
            {"kind": "approach", "points": [[8400, -6500], [9800, -6500], [9800, -300], [8400, -300]], "finish": "洗い出し", "name": "アプローチ"},
            {"kind": "parking", "points": [[10300, -6500], [15500, -6500], [15500, -1300], [10300, -1300]], "finish": "コンクリート金ごて", "cars": 2}],
            "none": ["gate", "gate_post"], "source": F}),
        call("set_site_fences", {"none": True, "source": F}),
    ]


FIXTURES = [("lidea-1616", (p(1), p(5), FL1)), ("piara-750", (p(2.4), p(4.6), FL1)), ("pf-6464", (p(3.5), p(4.5), FL1)),
            ("satis-s", (p(13.5), p(8.5), FL1)), ("satis-s", (p(8.5), p(6.5), FL2)), ("sierra-wall-2250", (p(5.6), D - 350, FL1))]


def devices():
    c1, c2, h1, h2, s = FL1 + 2350, FL2 + 2350, FL1 + 2100, FL2 + 2100, "100φ FL+2100"
    more = {"flow_source": F}
    d = [device("smoke_detector", *q, mount="ceiling") for q in (
        (p(12.5), p(4.5), c1), (p(2.5), p(2), c1), (p(3.5), p(2.5), c2), (p(6), p(7), c2), (p(11.5), p(2), c2), (p(13), p(5.5), c2), (p(11.5), p(7.5), c2))]
    d += [device("heat_detector", p(5.5), p(6.8), c1, mount="ceiling"),
          device("cooking_appliance", p(6.2), D - 400, FL1 + 850, note="IHクッキングヒーター 3口（架空）", fuel="electric"),
          device("range_hood", p(6.2), D - 300, h1, [0, 1], "150φ FL+2100", flow_m3h=400, **more),
          device("exhaust_fan", 150, p(5.7), FL1 + 2000, [-1, 0], "浴室 100φ 100 m³/h", flow_m3h=100, **more),
          device("exhaust_fan", p(2.2), D - 150, h1, [0, 1], "24h 100φ 200 m³/h", flow_m3h=200, **more),
          device("exhaust_fan", W - 150, p(8.8), h1, [1, 0], "便所 100φ 60 m³/h", flow_m3h=60, **more),
          device("exhaust_fan", p(8.3), p(5.8), c2, [1, 0], note="24h 天井付け 100φ 180 m³/h", flow_m3h=180, **more),
          device("floor_hatch", p(3), p(8), FL1, note="600×600"), device("ceiling_hatch", p(10.5), p(4.5), FL2 + 2400, note="小屋裏収納 はしごユニット 600×1200（架空）"),
          device("ceiling_hatch", p(1), p(7.5), FL1 + 2400, note="450×450"),
          device("water_heater", p(5), D + 700, 0, note="エコキュート（架空）"), device("water_meter", 0, -6000, 0, note="20φ（架空）"),
          device("stop_valve", 0, -5600, 0, note="20φ（架空）"), device("service_point", W + 200, p(3), FL2 + 2200, note="架空引込み"),
          device("power_meter", W + 150, p(2.8), FL1 + 1200), device("distribution_board", p(11) + 100, p(2.6), FL1 + 1900, note="主幹 60A（架空）")]
    d += [device("supply_vent", x, y, z, a, s) for x, y, z, a in (
        (p(6.4), 150, h1, [0, 1]), (p(1.3), 150, h1, [0, 1]), (W - 150, p(3.4), h1, [-1, 0]), (p(2.5), 150, h2, [0, 1]), (p(4.2), D - 150, h2, [0, -1]),
        (W - 150, p(3.3), h2, [-1, 0]), (W - 150, p(4.4), h2, [-1, 0]))]
    d += [device("undercut", x, y, z, a, "アンダーカット 10mm") for x, y, z, a in (
        (p(9), p(4.5), FL1, [-1, 0]), (p(11), p(5.5), FL1, [-1, 0]), (p(12), p(8.5), FL1, [1, 0]), (p(4), p(6.5), FL1, [-1, 0]), (p(5), p(4.5), FL2, [1, 0]),
        (p(5.5), p(5), FL2, [0, -1]), (p(10.5), p(4), FL2, [0, 1]), (p(12), p(5.5), FL2, [-1, 0]), (p(8.5), p(5), FL2, [0, 1]), (p(4), p(1.5), FL1, [1, 0]), (p(4), p(8.5), FL1, [-1, 0]))]
    return d


def services():
    return [*papers(F, 4, 6, "浴室・便所・家事室・2階便所"), call("place_device", {"devices": devices()}, save="dev"),
            call("place_fixture", {"fixtures": [{"product": a, "position": list(q)} for a, q in FIXTURES]}),
            *pipe_materials(F), call("apply_daylight_factors", {})]


def ground_floor():
    return [
        *foundation(mat(F)),
        call("make_earth_floor", {"room": R1["玄関"], "floor_offset": -180, "thickness": 150}, save="doma"),
        call("fit_walls_to_sill", {}),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700, "load_kn": 9.0, "source": F}],
                                         "use": "鋼製束（架空）"}),
        call("make_porch", {"at": [p(10), p(1)], "width": 1820, "depth": 1500, "finish": "300角タイル"}, save="porch"),
        call("make_porch", {"at": [p(2.5), D], "type": "ground"}, stop=False),
    ]


def strength():
    def f(i, k):
        return f"$sa.suggested_wall_floors.{i}.{k}"
    floors = [{"id": f"{i + 1}F", "name": f"{i + 1}階", "wind_x_m2": f(i, "wind_x_m2"), "wind_y_m2": f(i, "wind_y_m2"), "plan": f(i, "plan"), "walls_complete": True}
              for i in (0, 1)]
    walls = [{"kind": k, "storey": n, "from": [p(a[0]), p(a[1])], "to": [p(b[0]), p(b[1])], "verified": True} for n, k, a, b in BEARING]
    return [
        call("structure_assist", {"brief": True}, save="sa"),
        call("set_wall_calculation", {"inputs": {"height_m": 8.5, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": F, "floors": floors}}),
        call("add_bearing_walls", {"walls": walls, "preview": True, "brief": True}, save="bw"),
        call("add_bearing_walls", {"walls": walls, "preview": False, "expected_revision": "$bw.revision", "brief": True}, save="bwA"),
    ]


def comfort():
    return [
        call("set_energy_route", {"route": "spec", "region": 5, "source": F}),
        call("make_ceilings", {"rooms": list(R1.values())}, save="ceil1"), call("make_ceilings", {"rooms": list(R2.values())}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028, "placement": "fill", "source": F}),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}, {"id": "$slab2.id", "adjacent": "none"}]}),
        *[call("set_insulation", {"ids": f"${s}.walls.0.ids", "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": F})
          for s in ("s1", "s2")],
        call("set_insulation", {"ids": "$ceil.ids", **CEILING, "source": F}),
        *earth_floor_insulation(F), other_laws(F),
        call("apply_room_devices", {"rooms": [{"room": v} for d, rows in ((R1, ROOMS1), (R2, ROOMS2)) for (k, v), r in zip(d.items(), rows)
                                              if r["use"] not in ("収納", "床の間", "吹抜け")]}, stop=False),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        call("set_section", {"origin": [p(1.4), 0, 0], "normal": [1, 0, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [0, p(2.6), 0], "normal": [0, -1, 0], "name": "B-B", "drawing": True}),
        call("set_section", {"origin": [p(10.3), 0, 0], "normal": [1, 0, 0], "name": "C-C", "drawing": True}),
    ]


def build():
    return site() + shape() + outside() + services() + ground_floor() + strength() + comfort()


if __name__ == "__main__":
    write("house_e", build())
