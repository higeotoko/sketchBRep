"""家 A（レーン houses6）：L 字の総 2 階。入隅の両側に面材の耐力壁、小屋は登り梁で、軒は桁の上の腕木で受ける。**すべて架空**。

    python tools/examples/houses6/house_a.py
    python tools/examples/houses3/run_cli.py <sbr_cli> tools/examples/houses6/house_a_calls.json --out <dir> --var house_a=<保存先 .sbr>

設計の考え
- 1 階・2 階とも同じ L（910 で 9×9 間から、南東の 5×5 間を欠く）。1 つの階 46.37 m²、延べ 92.74 m²。翼はどちらも幅 4 間で、棟の高さがそろう。
- 屋根は切妻 4 寸の L（入隅から谷 1 本、北西の角に隅棟 1 本。妻は南と東）。棟は X3 通りと Y8 通り。登り梁は桁の内側で止め、軒の出 600 は腕木で受ける。
- 入隅は X5・Y6。東の面（Y5〜Y6）と南の面（X5〜X6）の両方に、外側から構造用合板。どちらも数えない壁になるので、壁量はほかの壁で足りるようにする。
- 主寝室は登り梁の下の勾配天井。
単位は間（910）で書き、p() で mm にする。
"""
from common import (FL1, bearing, call, device, earth_floor_insulation, fan, foundation, mat, mm, other_laws, outside_districts, p, papers,
                    pipe_materials, plate, write, CEILING)
from house_kit import CLOSET, DOOR, ENTRANCE, FOLD, OPEN, SLIDE1, WC_DOOR, first_floor_slab, mado, op, room, wc_marks

F = "架空（houses6 家A）"
FL2, PLATE = FL1 + 2950, FL1 + 2950 + 2700
OUT = mm([(0, 0), (4, 0), (4, 5), (9, 5), (9, 9), (0, 9)])
SITE = [[-1800, -4500], [10200, -4500], [10200, 10400], [-1800, 10400]]
FAN1 = fan("1階 第3種換気（便所の排気機 120 m³/h）", 120, f"壁付けの換気扇でダクトがほぼ無い（{F}）")
FAN2 = fan("2階 第3種換気（2階便所の排気機 120 m³/h）", 120, f"壁付けの換気扇でダクトがほぼ無い（{F}）")
HAB = {"daylight": "dwelling", "vent": "window"}

ROOMS1 = [
    room("LDK", (0, 0, 4, 7), "居間・食事室・台所", ventilation=FAN1, **HAB, openings=[
        op("LDK 南", "south", at=2, fit=mado("terrace-16520")), op("LDK 東", "east", at=2, sill=900, fit=mado("mado-16511")),
        op("LDK 西", "west", at=3, sill=900, fit=mado("mado-16511")), op("台所 西", "west", at=6, sill=1100, fit=mado("mado-07409")),
        op("LDK 入口", to="ホール", at=6.3, fit=DOOR)]),
    room("玄関", (5, 5, 7, 6), "玄関", openings=[
        op("玄関", "south", at=6, fit=ENTRANCE), op("上がり口", "north", to="ホール", at=6, size=(1650, 2200), fit=OPEN)]),
    room("ホール", [(4, 5), (5, 5), (5, 6), (7, 6), (7, 7), (4, 7)], "廊下", at=(4.5, 6), openings=[]),
    room("便所", (4, 7, 5, 9), "便所", "wet", openings=[
        op("便所 北", "north", at=4.5, sill=1200, fit=mado("mado-06907")), op("便所 入口", to="ホール", at=4.5, size=(650, 2000), fit=SLIDE1)]),
    room("階段室", (5, 7, 7, 9), "階段", openings=[op("階段 上り口", to="ホール", at=5.5, size=(740, 2200), fit=OPEN)]),
    room("和室", (7, 5, 9, 9), "和室", "tatami", ventilation=FAN1, **HAB, openings=[
        op("和室 南", "south", at=8, sill=900, fit=mado("mado-16511")), op("和室 東", "east", at=7, sill=900, fit=mado("mado-16511")),
        op("和室 入口", to="ホール", at=6.5, size=(720, 2000), fit=SLIDE1)]),
    room("浴室", (0, 7, 2, 9), "浴室", "bath", ch=2150, openings=[
        op("浴室 西", "west", at=7.5, sill=1000, fit=mado("mado-07407")), op("浴室 入口", to="洗面脱衣室", at=7.6, size=(750, 1900), fit=FOLD)]),
    room("洗面脱衣室", (2, 7, 4, 9), "洗面脱衣室", "wet", openings=[
        op("洗面 北", "north", at=3, sill=1200, fit=mado("mado-07407")), op("洗面 入口", to="LDK", at=3.5, size=(720, 2000), fit=SLIDE1)]),
]
ROOMS2 = [
    room("主寝室", (0, 0, 4, 4), "寝室", ch=3000, ventilation=FAN2, **HAB, openings=[
        op("主寝室 南", "south", at=2, sill=900, fit=mado("mado-16511")),
        op("主寝室 東", "east", at=2, sill=900, fit=mado("mado-16511")), op("主寝室 西", "west", at=3, sill=900, fit=mado("mado-16511")),
        op("主寝室 入口", to="2階ホール", at=3.5, size=(720, 2000), fit=SLIDE1), op("WIC 入口", to="WIC", at=1.5, fit=DOOR)]),
    room("WIC", (0, 4, 3, 7), "収納", "closet", openings=[op("WIC 西", "west", at=6, sill=1300, fit=mado("mado-07407"))]),
    room("2階ホール", [(3, 4), (4, 4), (4, 6), (7, 6), (7, 7), (3, 7)], "廊下", at=(3.5, 6), openings=[]),
    room("納戸", (4, 5, 7, 6), "収納", "closet", openings=[
        op("納戸 南", "south", at=6, sill=1300, fit=mado("mado-07407")), op("納戸 入口", "north", to="2階ホール", at=6, fit=CLOSET)]),
    room("子供室1", (0, 7, 4, 9), "寝室", ventilation=FAN2, **HAB, openings=[
        op("子供室1 北", "north", at=2, sill=900, fit=mado("mado-16511")), op("子供室1 西", "west", at=7.5, sill=900, fit=mado("mado-07411")),
        op("子供室1 入口", to="2階ホール", at=3.5, size=(720, 2000), fit=SLIDE1)]),
    room("2階便所", (4, 7, 5, 9), "便所", "wet", openings=[
        op("2階便所 北", "north", at=4.5, sill=1200, fit=mado("mado-06907")), op("2階便所 入口", to="2階ホール", at=4.5, size=(650, 2000), fit=SLIDE1)]),
    room("2階階段", (5, 7, 7, 9), "階段", openings=[op("階段 下り口", to="2階ホール", at=6.5, size=(740, 2200), fit=OPEN)]),
    room("子供室2", (7, 5, 9, 9), "寝室", ventilation=FAN2, **HAB, openings=[
        op("子供室2 南", "south", at=8, sill=900, fit=mado("mado-16511")), op("子供室2 東", "east", at=7, sill=900, fit=mado("mado-16511")),
        op("子供室2 入口", to="2階ホール", at=6.5, size=(720, 2000), fit=SLIDE1)]),
]
R1 = {r["name"]: f"$s1.rooms.{i}.id" for i, r in enumerate(ROOMS1)}
R2 = {r["name"]: f"$s2.rooms.{i}.id" for i, r in enumerate(ROOMS2)}

FRAME = {
    "roof": "gable", "roof_pitch": 4, "foundation_top": 400, "first_floor_board": 24, "finish_thickness": 12,
    "first_floor_system": "joistless", "second_floor_system": "joistless", "omit_columns_in_openings": True,
    "columns": [{"at": [2, 4], "storey": 2}],  # 棟木を受ける（主寝室と WIC の境。無いと棟木の支点の間が 4,550 mm で、令84条の表 4 m を越える）
    "roof_framing": "noboribari", "noboribari": {"eave_joint": "arms", "eave_arm_hardware": "未選定（設計で決める）"},
    "sections": {"sill": "TIMBER-120x120", "floor_sheathing": "PLYWOOD-24", "column": "TIMBER-120x120", "through_column": "TIMBER-120x120",
                 "floor_beam": "TIMBER-120x300", "rim_beam": "TIMBER-120x300", "eave_beam": "TIMBER-120x240", "roof_beam": "TIMBER-120x240",
                 "sloped_beam": "TIMBER-120x180", "eave_arm": "TIMBER-90x90"},
}

P, H, S, X = "plywood_n50_150", "plywood_cn50_75_9", "brace_45x90", "brace_cross_45x90"
BEARING = [
    # 入隅の両側（数えない壁になる）
    *[(n, P, a, b) for n in (1, 2) for a, b in (((4, 4), (4, 5)), ((4, 5), (5, 5)))],
    # 1 階
    (1, H, (0, 0), (1, 0)), (1, H, (3, 0), (4, 0)), (1, P, (0, 9), (1, 9)), (1, P, (1, 9), (2, 9)), (1, P, (5, 9), (6, 9)), (1, P, (6, 9), (7, 9)),
    (1, P, (7, 9), (8, 9)), (1, P, (8, 9), (9, 9)),
    (1, X, (0, 7), (1, 7)), (1, X, (7, 7), (6, 7)),
    (1, P, (0, 0), (0, 1)), (1, P, (0, 1), (0, 2)), (1, P, (0, 4), (0, 5)), (1, P, (0, 8), (0, 9)), (1, P, (4, 0), (4, 1)), (1, H, (9, 5), (9, 6)), (1, P, (9, 8), (9, 9)),
    (1, S, (5, 7), (5, 8)), (1, S, (5, 9), (5, 8)), (1, S, (7, 9), (7, 8)),
    # 2 階
    (2, P, (0, 9), (1, 9)), (2, P, (3, 9), (4, 9)), (2, P, (5, 9), (6, 9)), (2, P, (8, 9), (9, 9)), (2, S, (0, 4), (1, 4)), (2, P, (0, 0), (1, 0)), (2, P, (3, 0), (4, 0)), (2, S, (6, 7), (5, 7)),
    (2, P, (0, 0), (0, 1)), (2, P, (0, 4), (0, 5)), (2, P, (0, 8), (0, 9)), (2, P, (4, 0), (4, 1)), (2, P, (9, 5), (9, 6)), (2, P, (9, 8), (9, 9)),
]


def site():
    s = SITE
    return [
        call("set_project_outline", {"items": {**plate("A", F), "address": "兵庫県加古川市架空町9999番（架空）", "power_frequency": "60",
                                               "use_district": "low_1", "designated_coverage": "50", "designated_far": "100", "height_limit": "10"}}),
        call("set_site_boundary", {"points": s, "source": F}, save="site"),
        call("set_site_region", {"accept": ["seismic_z", "wind_v0", "energy_zone", "snow"]}),
        call("set_site_markers", {"points": [{"point": k, "marker": "concrete"} for k in (1, 2, 3, 4)], "source": F}),
        call("set_site_road", {"start": s[0], "end": s[1], "width_m": 5, "frontage_m": 12, "kind": "法42条1項1号道路（市道、架空）", "surface_z": 0, "source": F}),
        call("set_site_north", {"angle": 0, "source": F, "checked_on": "2026-12-26"}),
        call("set_levels", {"levels": [{"name": "GL", "elevation": 0}, {"name": "1FL", "elevation": FL1}, {"name": "2FL", "elevation": FL2},
                                       {"name": "桁天端", "elevation": PLATE}]}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "none", "source": F}),
        call("set_site_zone", {"zone": "residential", "source": F}),
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "source": F}),
        *outside_districts(F),
    ]


def shape():
    def t(x, y):
        return [[p(5) + 487.5, p(7)], [p(5) + 487.5, p(7) + 1332.5], [p(5) + 1332.5, p(7) + 1332.5], [p(5) + 1332.5, p(7)]]
    types = {"exterior_type": "exterior_siding", "interior_type": "interior_board", "core": 120}
    return [
        call("layout_storey", {"level": "1FL", "rooms": ROOMS1, **types}, save="s1"), call("layout_storey", {"level": "2FL", "rooms": ROOMS2, **types}, save="s2"),
        *wc_marks("s1", ROOMS1), *wc_marks("s2", ROOMS2), call("mitre_wall_corners", {}),
        *first_floor_slab(OUT, FL1),
        call("define_type", {"name": "2階床", "part": "floor", "thickness": 36, "layers": [
            {"name": "フローリング", "thickness": 12}, {"name": "構造用合板", "thickness": 24}]}),
        call("create_slab", {"outline": OUT, "top": FL2, "thickness": 36}, save="slab2"), call("set_type_name", {"ids": ["$slab2.id"], "name": "2階床"}),
        call("create_stair", {"path": t(5, 7), "base": FL1, "top": FL2, "width": 845, "turns": 3, "risers": 15, "handrail": "left"}, save="stair"),
        call("open_floor_for_stair", {"stair": "$stair.id", "slabs": ["$slab2.id"]}),
        call("create_roof", {"outline": OUT, "kind": "gable", "gable_sides": [0, 3], "height": PLATE, "pitch": 4, "eave": 600, "gable_eave": 450}, save="roof"),
        call("set_roof_type", {"ids": ["$roof.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv0"),
        # 腕木のせいだけ屋根が上がる（答えの roof_adjust のとおり）
        call("change_roof", "$pv0.noboribari.0.roof_adjust.change_roof"),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv"),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": False, "expected_revision": "$pv.revision"}, save="frame"),
        call("pin_to_grid", {}),
    ]


DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [-900, 9000], "name": "No.1"}, {"kind": "sewage_basin", "at": [4100, 9300], "name": "No.2"},
        {"kind": "sewage_basin", "at": [-900, 5400], "name": "No.3"}, {"kind": "sewage_basin", "at": [-900, -3500], "name": "最終汚水桝"},
        {"kind": "public_basin", "at": [-900, -4900], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [4300, 2000], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [9500, 4000], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [9300, 9500], "name": "雨水浸透桝3"}, {"kind": "rain_basin", "at": [-1300, 700], "name": "雨水浸透桝4"},
        {"kind": "downspout", "at": [p(4) + 150, 300], "name": "1"}, {"kind": "downspout", "at": [p(9) - 300, p(5) - 150], "name": "2"},
        {"kind": "downspout", "at": [p(9) - 300, p(9) + 150], "name": "3"}, {"kind": "downspout", "at": [-150, 300], "name": "4"}],
    "routes": [
        {"kind": "sewage", "points": [[4100, 9300], [-900, 9000], [-900, 5400], [-900, -3500], [-900, -4900]], "pipe": "VUφ100", "slope": "1/50"},
        *[{"kind": "rain", "points": [a, b], "pipe": "VUφ100", "slope": "1/100"} for a, b in (
            ([p(4) + 150, 300], [4300, 2000]), ([p(9) - 300, p(5) - 150], [9500, 4000]), ([p(9) - 300, p(9) + 150], [9300, 9500]), ([-150, 300], [-1300, 700]))]],
    "sewers": [{"points": [[-1800, -7000], [10200, -7000]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True, "rain_outlet": "敷地内浸透（雨水浸透桝 4 か所）", "source": F}


def outside():
    s = SITE
    z = [q + [0] for q in s]
    return [
        call("set_site_ground", {"datum": "KBM（架空）", "source": F, "samples": [q + [0] for q in OUT], "datum_z": 0, "building": "$frame.frame",
                                 "confirm_building_placement": True}, save="ground"),
        call("set_site_drainage", DRAINAGE),
        call("set_fire_spread_conditions", {"boundaries": [{"start": z[i], "end": z[(i + 1) % 4]} for i in (1, 2, 3)], "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": 5000 * 1.25, "slope": 1.25, "width_m": 5, "distance_m": 20, "setback_m": 0},
                                  "north_rise_m": 5, "district": False, "boundaries": [[z[i], z[(i + 1) % 4]] for i in (1, 2, 3)]}),
        call("set_exterior_works", {"works": [
            {"kind": "approach", "points": [[4900, -4500], [6000, -4500], [6000, 3300], [4900, 3300]], "finish": "洗い出し", "name": "アプローチ"},
            {"kind": "parking", "points": [[6800, -4500], [9600, -4500], [9600, 800], [6800, 800]], "finish": "コンクリート金ごて", "cars": 1}],
            "none": ["gate", "gate_post"], "source": F}),
        call("set_site_fences", {"none": True, "source": F}),
    ]


FIXTURES = [("lidea-1616", (p(1), p(8), FL1)), ("piara-750", (p(2.4), p(8.4), FL1)), ("pf-6464", (p(3.5), p(8.5), FL1)),
            ("satis-s", (p(4.5), p(8.4), FL1)), ("satis-s", (p(4.5), p(8.4), FL2)), ("sierra-wall-2250", (350, p(5.2), FL1))]


def devices():
    c1, c2, h1, h2, s = FL1 + 2350, FL2 + 2350, FL1 + 2100, FL2 + 2100, "100φ FL+2100"
    more = {"flow_source": F}
    d = [device("smoke_detector", *q, mount="ceiling") for q in ((p(8) - 200, p(7), c1), (p(8) - 200, p(7), c2), (p(2), p(8), c2), (p(5.5), p(6.5), c2))]
    d += [device("smoke_detector", p(2), p(2.5), FL2 + 2950, mount="ceiling"), device("heat_detector", p(1.6), p(5.2), c1, mount="ceiling"),
          device("cooking_appliance", 400, p(5.3), FL1 + 850, note="IHクッキングヒーター 3口（架空）", fuel="electric"),
          device("range_hood", 300, p(5.3), h1, [-1, 0], "150φ FL+2100", flow_m3h=400, **more),
          device("exhaust_fan", p(4.8), p(9) - 150, h1, [0, 1], "24h 100φ 120 m³/h", flow_m3h=120, **more),
          device("exhaust_fan", p(4.8), p(9) - 150, h2, [0, 1], "24h 100φ 120 m³/h", flow_m3h=120, **more),
          device("exhaust_fan", 150, p(8.7), FL1 + 2000, [-1, 0], "浴室 100φ 100 m³/h", flow_m3h=100, **more),
          device("floor_hatch", p(3), p(6.4), FL1, note="600×600"), device("ceiling_hatch", p(5.5), p(5.5), FL2 + 2400, note="450×450"),
          device("water_heater", 1500, p(9) + 600, 0, note="エコキュート（架空）"), device("water_meter", 3000, -4000, 0, note="20φ（架空）"),
          device("stop_valve", 3000, -3600, 0, note="20φ（架空）"), device("service_point", p(9) + 200, p(6), FL2 + 2200, note="架空引込み"),
          device("power_meter", p(9) + 150, p(5.5), FL1 + 1200), device("distribution_board", p(4) + 100, p(6.2), FL1 + 1900, note="主幹 60A（架空）")]
    d += [device("supply_vent", x, y, z, a, s) for x, y, z, a in (
        (p(4) - 150, p(0.5), h1, [-1, 0]), (p(9) - 150, p(5.5), h1, [-1, 0]), (150, p(0.5), h2, [1, 0]), (150, p(8.7), h2, [1, 0]), (p(9) - 150, p(5.5), h2, [-1, 0]))]
    d += [device("undercut", x, y, z, a, "アンダーカット 10mm") for x, y, z, a in (
        (p(4), p(6.5), FL1, [1, 0]), (p(7), p(6.5), FL1, [-1, 0]), (p(4.5), p(7), FL1, [0, 1]), (p(3.5), p(4), FL2, [0, 1]), (p(3.5), p(7), FL2, [0, -1]),
        (p(7), p(6.5), FL2, [-1, 0]), (p(4.5), p(7), FL2, [0, 1]))]
    return d


def services():
    return [*papers(F, 3, 4, "浴室・便所・2階便所"), call("place_device", {"devices": devices()}, save="dev"),
            call("place_fixture", {"fixtures": [{"product": a, "position": list(q)} for a, q in FIXTURES]}),
            *pipe_materials(F), call("apply_daylight_factors", {})]


def ground_floor():
    return [
        *foundation(mat(F)),
        call("make_earth_floor", {"room": R1["玄関"], "floor_offset": -180, "thickness": 150}, save="doma"),
        call("fit_walls_to_sill", {}),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700, "load_kn": 9.0, "source": F}],
                                         "use": "鋼製束（架空）"}),
        call("make_porch", {"at": [p(6), p(5)], "width": 1820, "depth": 1200, "canopy": {"depth": 900, "extra": 300}, "finish": "300角タイル"}, save="porch"),
    ]


def strength():
    def f(i, k):
        return f"$sa.suggested_wall_floors.{i}.{k}"
    floors = [{"id": str(i + 1), "name": f"{i + 1}階", "wind_x_m2": f(i, "wind_x_m2"), "wind_y_m2": f(i, "wind_y_m2"), "plan": f(i, "plan"), "walls_complete": True}
              for i in (0, 1)]
    return [
        call("structure_assist", {"brief": True}, save="sa"),
        call("set_wall_calculation", {"inputs": {"height_m": 8.0, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": F, "floors": floors}}),
        *bearing(BEARING, F),
    ]


def comfort():
    return [
        call("set_energy_route", {"route": "spec", "region": 6, "source": F}),
        call("set_room_finish", {"id": R2["主寝室"], "ceiling_shape": "sloped", "ceiling_height": 0}),
        call("make_ceilings", {"rooms": list(R1.values())}, save="ceil1"), call("make_ceilings", {"rooms": list(R2.values())}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028, "placement": "fill", "source": F}),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}, {"id": "$slab2.id", "adjacent": "none"}]}),
        *[call("set_insulation", {"ids": f"${s}.walls.0.ids", "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": F})
          for s in ("s1", "s2")],
        call("set_insulation", {"ids": "$ceil.ids", **CEILING, "source": F}),
        *earth_floor_insulation(F), other_laws(F),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        call("set_section", {"origin": [p(2.6), 0, 0], "normal": [1, 0, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [0, p(6.4), 0], "normal": [0, -1, 0], "name": "B-B", "drawing": True}),
    ]


if __name__ == "__main__":
    write("house_a", site() + shape() + outside() + services() + ground_floor() + strength() + comfort())
