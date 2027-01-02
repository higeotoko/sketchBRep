"""家 B（レーン houses6）：平屋に近い 2 階建て。居間の床を 600 下げ、基礎の底も掘り下げる。居間・食堂は勾配天井、妻に傾いた窓。**すべて架空**。

    python tools/examples/houses6/house_b.py
    python tools/examples/houses3/run_cli.py <sbr_cli> tools/examples/houses6/house_b_calls.json --out <dir> --var house_b=<保存先 .sbr>

設計の考え
- 1 階 11×6 間（910）で 54.65 m²、2 階は東の 4×6 間だけで 19.87 m²。延べ 74.52 m²。
- 西の 7 間は平屋。棟が東西（Y4 通り）の切妻 4 寸で、2 階の西の壁に突き当たる。登り梁で、居間と食堂は勾配天井。
- 居間（西の 4 間）は 1FL−600。基礎の底も同じだけ掘り下げる（lower_floor の dig）。食堂との境は壁の無い線（divide_room）で、3 段の段を置く。
- 西の妻壁に、屋根なりに上の辺が傾いた窓を棟の両側に 1 つずつ。
- 2 階の屋根は南北に棟の切妻 4 寸（和小屋）。
単位は間（910）で書き、p() で mm にする。
"""
from common import (CEILING, FL1, bearing, call, device, earth_floor_insulation, fan, foundation, mat, mm, other_laws, outside_districts, p, papers,
                    pipe_materials, plate, write)
from house_kit import DOOR, ENTRANCE, FOLD, OPEN, SLIDE1, first_floor_slab, mado, op, room

F = "架空（houses6 家B）"
FL2, PLATE = FL1 + 2950, FL1 + 2950 + 2700
DROP = 600
OUT, UP, LOW = mm([(0, 0), (11, 0), (11, 6), (0, 6)]), mm([(7, 0), (11, 0), (11, 6), (7, 6)]), mm([(0, 0), (7, 0), (7, 6), (0, 6)])
SITE = [[-3000, -5000], [12500, -5000], [12500, 7700], [-3000, 7700]]
FAN1 = fan("1階 第3種換気（便所の排気機 120 m³/h）", 120, f"壁付けの換気扇でダクトがほぼ無い（{F}）")
FAN2 = fan("2階 第3種換気（2階ホールの排気機 60 m³/h）", 60, f"壁付けの換気扇でダクトがほぼ無い（{F}）")
HAB = {"daylight": "dwelling", "vent": "window"}

ROOMS1 = [
    room("食堂・台所", [(0, 0), (7, 0), (7, 3), (4, 3), (4, 6), (0, 6)], "居間・食堂・台所", ch=2400, ventilation=FAN1, at=(5.5, 1.5), **HAB, openings=[
        op("居間 南", "south", at=2, sill=300, fit=mado("mado-16513")), op("居間 北", "north", at=2, sill=900, fit=mado("mado-16511")),
        op("食堂 南", "south", at=5, fit=mado("terrace-16520")), op("食堂 入口", to="ホール", at=4.6, fit=DOOR)]),
    room("玄関", (7, 0, 9, 2), "玄関", openings=[
        op("玄関", "south", at=8, fit=ENTRANCE), op("上がり口", to="ホール", at=8, size=(1650, 2200), fit=OPEN)]),
    room("ホール", [(7, 2), (9, 2), (9, 4), (4, 4), (4, 3), (7, 3)], "廊下", at=(8, 3), openings=[]),
    room("階段室", (9, 2, 11, 4), "階段", openings=[op("階段 上り口", to="ホール", at=2.5, size=(740, 2200), fit=OPEN)]),
    room("納戸", (9, 0, 11, 2), "収納", "closet", openings=[
        op("納戸 東", "east", at=0.5, sill=1300, fit=mado("mado-07407")), op("納戸 入口", to="玄関", at=1, fit=DOOR)]),
    room("便所", (4, 4, 5, 6), "便所", "wet", openings=[
        op("便所 北", "north", at=4.5, sill=1200, fit=mado("mado-06907")), op("便所 入口", to="ホール", at=4.5, size=(650, 2000), fit=SLIDE1)]),
    room("浴室", (5, 4, 7, 6), "浴室", "bath", ch=2150, openings=[
        op("浴室 北", "north", at=6, sill=1000, fit=mado("mado-07407")), op("浴室 入口", to="洗面脱衣室", at=4.5, size=(750, 1900), fit=FOLD)]),
    room("洗面脱衣室", (7, 4, 9, 6), "洗面脱衣室", "wet", openings=[
        op("洗面 北", "north", at=8.5, sill=1200, fit=mado("mado-07407")), op("洗面 入口", to="ホール", at=7.5, size=(720, 2000), fit=SLIDE1)]),
    room("書庫", (9, 4, 11, 6), "収納", "closet", openings=[
        op("書庫 東", "east", at=4.5, sill=1300, fit=mado("mado-07407")), op("書庫 入口", to="洗面脱衣室", at=5, size=(720, 2000), fit=SLIDE1)]),
]
ROOMS2 = [
    room("寝室", (7, 0, 11, 2), "寝室", ventilation=FAN2, **HAB, openings=[
        op("寝室 南", "south", at=9, sill=900, fit=mado("mado-16511")), op("寝室 東", "east", at=0.5, sill=900, fit=mado("mado-07411")),
        op("寝室 入口", to="2階ホール", at=8.5, size=(720, 2000), fit=SLIDE1)]),
    room("2階ホール", (7, 2, 9, 4), "廊下", openings=[]),
    room("2階階段", (9, 2, 11, 4), "階段", openings=[op("階段 下り口", to="2階ホール", at=3.5, size=(740, 2200), fit=OPEN)]),
    room("書斎", (7, 4, 11, 6), "書斎", ventilation=FAN2, **HAB, openings=[
        op("書斎 北", "north", at=9, sill=900, fit=mado("mado-16511")), op("書斎 東", "east", at=4.5, sill=900, fit=mado("mado-07411")),
        op("書斎 入口", to="2階ホール", at=8.5, size=(720, 2000), fit=SLIDE1)]),
]
R1 = {r["name"]: f"$s1.rooms.{i}.id" for i, r in enumerate(ROOMS1)}
R2 = {r["name"]: f"$s2.rooms.{i}.id" for i, r in enumerate(ROOMS2)}

FRAME = {
    "roof": "gable", "roof_pitch": 4, "foundation_top": 400, "first_floor_board": 24, "finish_thickness": 12,
    "first_floor_system": "joistless", "second_floor_system": "joistless", "omit_columns_in_openings": True,
    "roof_framing": {"main": "wagoya", "lower": "noboribari"}, "noboribari": {"eave_joint": "nosekake"},
    "sections": {"sill": "TIMBER-120x120", "floor_sheathing": "PLYWOOD-24", "column": "TIMBER-120x120", "through_column": "TIMBER-120x120",
                 "floor_beam": "TIMBER-120x300", "rim_beam": "TIMBER-120x300", "eave_beam": "TIMBER-120x240", "roof_beam": "TIMBER-120x240",
                 "sloped_beam": "TIMBER-120x180"},
}

P, S, X = "plywood_n50_150", "brace_45x90", "brace_cross_45x90"
BEARING = [
    *[(1, P, (i, 0), (i + 1, 0)) for i in (0, 3, 9, 10)], *[(1, P, (i, 6), (i + 1, 6)) for i in (0, 3, 7, 9, 10)],
    *[(1, P, (0, k), (0, k + 1)) for k in (0, 5)], *[(1, P, (11, k), (11, k + 1)) for k in (1, 2, 3, 5)],
    (1, S, (4, 4), (4, 5)), (1, S, (4, 6), (4, 5)), (1, X, (7, 0), (7, 1)), (1, X, (7, 5), (7, 6)), (1, S, (9, 4), (9, 3)),
    *[(2, P, (i, 0), (i + 1, 0)) for i in (7, 10)], *[(2, P, (i, 6), (i + 1, 6)) for i in (7, 10)],
    *[(2, P, (11, k), (11, k + 1)) for k in (1, 3, 5)], *[(2, P, (7, k), (7, k + 1)) for k in (1, 4)],  # X8 の隅（Y1〜Y2・Y6〜Y7）は下屋の火打、Y4〜Y5 は下屋の棟木が面材に入って、壁量に数えられないので入れない
]


def site():
    s = SITE
    return [
        call("set_project_outline", {"items": {**plate("B", F), "address": "兵庫県高砂市架空町9999番（架空）", "power_frequency": "60",
                                               "use_district": "low_1", "designated_coverage": "50", "designated_far": "100", "height_limit": "10"}}),
        call("set_site_boundary", {"points": s, "source": F}, save="site"),
        call("set_site_region", {"accept": ["seismic_z", "wind_v0", "energy_zone", "snow"]}),
        call("set_site_markers", {"points": [{"point": k, "marker": "concrete"} for k in (1, 2, 3, 4)], "source": F}),
        call("set_site_road", {"start": s[0], "end": s[1], "width_m": 6, "frontage_m": 15.5, "kind": "法42条1項1号道路（市道、架空）", "surface_z": 0, "source": F}),
        call("set_site_north", {"angle": 0, "source": F, "checked_on": "2026-12-26"}),
        call("set_levels", {"levels": [{"name": "GL", "elevation": 0}, {"name": "1FL", "elevation": FL1}, {"name": "2FL", "elevation": FL2},
                                       {"name": "桁天端", "elevation": PLATE}]}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "none", "source": F}),
        call("set_site_zone", {"zone": "residential", "source": F}),
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "source": F}),
        *outside_districts(F),
    ]


def sloped_window(y):
    """西の妻壁の三角の所の、屋根なりの高窓（桁の天端＝2FL の上に載る。桁をまたぐ窓は架構の答えが「桁が横切る」と言う）。"""
    return {"at": [0, y, FL2 + 200], "width": 700, "height": 500, "sill": FL2 + 120 - FL1, "top_under": "roof", "top_clearance": 350, "face_normal": [-1, 0, 0],
            "fitting": {"type": "window"}}


def shape():
    types = {"exterior_type": "exterior_siding", "interior_type": "interior_board", "core": 120}
    x0, y0 = p(9), p(2)
    return [
        call("layout_storey", {"level": "1FL", "rooms": ROOMS1, "split_at": [[p(7), 0], [p(7), p(6)]], **types}, save="s1"),
        call("layout_storey", {"level": "2FL", "rooms": ROOMS2, **types}, save="s2"),
        call("mitre_wall_corners", {}),
        *first_floor_slab(OUT, FL1),
        call("define_type", {"name": "2階床", "part": "floor", "thickness": 36, "layers": [
            {"name": "フローリング", "thickness": 12}, {"name": "構造用合板", "thickness": 24}]}),
        call("create_slab", {"outline": UP, "top": FL2, "thickness": 36}, save="slab2"), call("set_type_name", {"ids": ["$slab2.id"], "name": "2階床"}),
        call("create_stair", {"path": [[x0, y0 + 487.5], [x0 + 1332.5, y0 + 487.5], [x0 + 1332.5, y0 + 1332.5], [x0, y0 + 1332.5]], "base": FL1, "top": FL2,
                              "width": 845, "turns": 3, "risers": 15, "handrail": "left"}, save="stair"),
        call("open_floor_for_stair", {"stair": "$stair.id", "slabs": ["$slab2.id"]}),
        call("create_roof", {"outline": UP, "kind": "gable", "ridge": "long", "height": PLATE, "pitch": 4, "eave": 600, "gable_eave": 450}, save="roof"),
        # 平屋の側：桁の天端は 2FL の高さ（架構の決まり）。東の辺は 2 階の壁に突き当たる
        call("create_roof", {"outline": LOW, "kind": "gable", "gable_sides": [1, 3], "wall_sides": [1], "height": FL2, "pitch": 4, "eave": 600, "gable_eave": 450}, save="lean"),
        call("set_roof_type", {"ids": ["$roof.id", "$lean.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}), call("fit_walls_to_roof", {"roof": "$lean.id"}), call("flash_roof", {"id": "$lean.id"}),
        call("place_openings", sloped_window(p(2.5)), save="win1"), call("place_openings", sloped_window(p(3.5)), save="win2"),
        call("divide_room", {"points": [[p(4), 0], [p(4), p(3)]], "base": FL1, "name": "居間", "at": [p(2), p(3)]}, save="living"),
        call("set_room_finish", {"id": "$living.room", "use": "居間", "floor": "フローリング", "floor_base": "構造用合板 24mm", "skirting": "木製巾木", "wall": "ビニルクロス",
                                 "wall_base": "せっこうボード 12.5mm", "ceiling": "ビニルクロス", "ceiling_base": "せっこうボード 9.5mm", "cornice": "樹脂製廻り縁",
                                 "fittings": "木製建具", "ceiling_height": 2400}),
        call("set_room_daylight", {"id": "$living.room", "kind": "dwelling", "ventilation": "window"}),
        call("set_room_ventilation", {"id": "$living.room", **FAN1}),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv0"),
        # 登り梁を桁に乗せる分だけ、平屋の側の屋根を上げる（答えの roof_adjust のとおり）
        call("change_roof", "$pv0.noboribari.0.roof_adjust.change_roof"), call("fit_walls_to_roof", {"roof": "$lean.id"}),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv"),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": False, "expected_revision": "$pv.revision"}, save="frame"),
        call("pin_to_grid", {}),
    ]


DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [4100, 6300], "name": "No.1"}, {"kind": "sewage_basin", "at": [8200, 6300], "name": "No.2"},
        {"kind": "sewage_basin", "at": [11200, 6300], "name": "No.3"}, {"kind": "sewage_basin", "at": [11200, -4000], "name": "最終汚水桝"},
        {"kind": "public_basin", "at": [11200, -5400], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [-1500, -1500], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [-1500, 6900], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [11900, 2700], "name": "雨水浸透桝3"},
        {"kind": "downspout", "at": [300, -150], "name": "1"}, {"kind": "downspout", "at": [300, p(6) + 150], "name": "2"},
        {"kind": "downspout", "at": [p(11) + 150, 300], "name": "3"}],
    "routes": [
        {"kind": "sewage", "points": [[4100, 6300], [8200, 6300], [11200, 6300], [11200, -4000], [11200, -5400]], "pipe": "VUφ100", "slope": "1/50"},
        *[{"kind": "rain", "points": [a, b], "pipe": "VUφ100", "slope": "1/100"} for a, b in (
            ([300, -150], [-1500, -1500]), ([300, p(6) + 150], [-1500, 6900]), ([p(11) + 150, 300], [11900, 2700]))]],
    "sewers": [{"points": [[-3000, -8000], [12500, -8000]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True, "rain_outlet": "敷地内浸透（雨水浸透桝 3 か所）", "source": F}


def outside():
    z = [q + [0] for q in SITE]
    return [
        call("set_site_ground", {"datum": "KBM（架空）", "source": F, "samples": [q + [0] for q in OUT], "datum_z": 0, "building": "$frame.frame",
                                 "confirm_building_placement": True}, save="ground"),
        call("set_site_drainage", DRAINAGE),
        call("set_fire_spread_conditions", {"boundaries": [{"start": z[i], "end": z[(i + 1) % 4]} for i in (1, 2, 3)], "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": 6000 * 1.25, "slope": 1.25, "width_m": 6, "distance_m": 20, "setback_m": 0},
                                  "north_rise_m": 5, "district": False, "boundaries": [[z[i], z[(i + 1) % 4]] for i in (1, 2, 3)]}),
        call("set_exterior_works", {"works": [
            {"kind": "approach", "points": [[6700, -5000], [7900, -5000], [7900, -1300], [6700, -1300]], "finish": "洗い出し", "name": "アプローチ"},
            {"kind": "parking", "points": [[8400, -5000], [10900, -5000], [10900, 0], [8400, 0]], "finish": "コンクリート金ごて", "cars": 1}],
            "none": ["gate", "gate_post"], "source": F}),
        call("set_site_fences", {"none": True, "source": F}),
    ]


FIXTURES = [("lidea-1616", (p(6), p(5), FL1)), ("piara-750", (p(8.5), p(5.6), FL1)), ("pf-6464", (p(7.5), p(5.5), FL1)),
            ("satis-s", (p(4.5), p(5.4), FL1)), ("sierra-wall-2250", (p(6.6), p(1.4), FL1))]


def devices():
    c1, c2, h1, h2, s = FL1 + 2350, FL2 + 2350, FL1 + 2100, FL2 + 2100, "100φ FL+2100"
    more = {"flow_source": F}
    d = [device("smoke_detector", *q, mount="ceiling") for q in ((p(9), p(1), c2), (p(9), p(5), c2), (p(8), p(3), c2))]
    d += [device("heat_detector", p(6), p(1.5), FL1 + 3000, mount="ceiling"),
          device("cooking_appliance", p(6.6), 500, FL1 + 850, note="IHクッキングヒーター 3口（架空）", fuel="electric"),
          # わざと壁から離して置く：site_fit_fixes が壁のそばへ動かす案を出すかを見る
          device("range_hood", p(6.6), p(1), h1, [0, -1], "150φ FL+2100", flow_m3h=400, **more),
          device("exhaust_fan", p(4.8), p(6) - 150, h1, [0, 1], "24h 100φ 120 m³/h", flow_m3h=120, **more),
          device("exhaust_fan", 150 + p(7), p(3.75), h2, [-1, 0], "24h 100φ 60 m³/h", flow_m3h=60, **more),
          device("exhaust_fan", p(6.7), p(6) - 150, FL1 + 2000, [0, 1], "浴室 100φ 100 m³/h", flow_m3h=100, **more),
          # わざと大引の上に置く：site_fit_fixes が空いた所へ動かす案を出すかを見る
          device("floor_hatch", p(8), p(5), FL1, note="600×600"), device("ceiling_hatch", p(8), p(2.6), FL2 + 2400, note="450×450"),
          device("water_heater", 9300, p(6) + 700, 0, note="エコキュート（架空）"), device("water_meter", 6000, -4400, 0, note="20φ（架空）"),
          device("stop_valve", 6000, -4000, 0, note="20φ（架空）"), device("service_point", p(11) + 200, p(5), FL2 + 2200, note="架空引込み"),
          device("power_meter", p(11) + 150, p(4.5), FL1 + 1200), device("distribution_board", p(7) + 100, p(3.7), FL1 + 1900, note="主幹 60A（架空）")]
    d += [device("supply_vent", x, y, z, a, s) for x, y, z, a in (
        (150, p(0.4), h1, [1, 0]), (p(6.3), 150, h1, [0, 1]), (p(11) - 150, p(1.5), h2, [-1, 0]), (p(11) - 150, p(5.7), h2, [-1, 0]))]
    d += [device("undercut", x, y, z, a, "アンダーカット 10mm") for x, y, z, a in (
        (p(4.6), p(3), FL1, [0, 1]), (p(4.5), p(4), FL1, [0, 1]), (p(8.5), p(2), FL2, [0, 1]), (p(8.5), p(4), FL2, [0, -1]))]
    return d


def services():
    return [*papers(F, 3, 3, "浴室・便所・2階ホール"), call("place_device", {"devices": devices()}, save="dev"),
            call("place_fixture", {"fixtures": [{"product": a, "position": list(q)} for a, q in FIXTURES]}),
            *pipe_materials(F), call("apply_daylight_factors", {})]


def ground_floor():
    return [
        *foundation(mat(F)),
        call("make_earth_floor", {"room": R1["玄関"], "floor_offset": -180, "thickness": 150}, save="doma"),
        # 掘らずに下げると断る事を見てから、掘り下げる
        call("lower_floor", {"room": "$living.room", "drop": DROP}, save="refused", stop=False),
        call("lower_floor", {"room": "$living.room", "drop": DROP, "dig": True}, save="low"),
        call("place_device", {"devices": [device("floor_hatch", p(2.5), p(1.5), FL1 - DROP, note="600×600")]}),  # 掘り下げた所の床下へ入る口
        call("create_stair", {"path": [[p(4) - 700, p(2)], [p(4) - 100, p(2)]], "base": FL1 - DROP, "top": FL1, "width": 1200, "risers": 3, "style": "block"}, save="step"),
        call("fit_walls_to_sill", {}),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700, "load_kn": 9.0, "source": F}],
                                         "use": "鋼製束（架空）"}),
        call("make_porch", {"at": [p(8), 0], "width": 1820, "depth": 1200, "canopy": {"depth": 900, "extra": 300}, "finish": "300角タイル"}, save="porch"),
    ]


def strength():
    def f(i, k):
        return f"$sa.suggested_wall_floors.{i}.{k}"
    floors = [{"id": str(i + 1), "name": f"{i + 1}階", "wind_x_m2": f(i, "wind_x_m2"), "wind_y_m2": f(i, "wind_y_m2"), "plan": f(i, "plan"), "walls_complete": True}
              for i in (0, 1)]
    return [
        call("structure_assist", {"brief": True}, save="sa"),
        call("set_wall_calculation", {"inputs": {"height_m": 7.7, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": F, "floors": floors}}),
        *bearing(BEARING, F),
    ]


def comfort():
    return [
        call("set_energy_route", {"route": "spec", "region": 6, "source": F}),
        call("set_room_finish", {"ids": ["$living.room", R1["食堂・台所"]], "ceiling_shape": "sloped", "ceiling_height": 0}),
        call("make_ceilings", {}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028, "placement": "fill", "source": F}),
        call("set_insulation", {"ids": ["$low.floor"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028, "placement": "fill", "source": F}, stop=False),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}, {"id": "$slab2.id", "adjacent": "none"}]}),
        *[call("set_insulation", {"ids": f"${s}.walls.0.ids", "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": F})
          for s in ("s1", "s2")],
        call("set_insulation", {"ids": "$ceil.ids", **CEILING, "source": F}),
        *earth_floor_insulation(F), other_laws(F),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        call("set_section", {"origin": [0, p(1.6), 0], "normal": [0, -1, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [p(2.4), 0, 0], "normal": [1, 0, 0], "name": "B-B", "drawing": True}),
    ]


if __name__ == "__main__":
    write("house_b", site() + shape() + outside() + services() + ground_floor() + strength() + comfort())
