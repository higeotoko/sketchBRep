"""例題J（docs/lanes/houses2.md）：平屋・寄棟・瓦の家（架空）の台本を、MCP のコマンドの列（JSON）として書き出す。

    python tools/examples/example_j.py [--save-to <保存先 .sbr>] [--out calls.json] [--keep-going]
    python tools/handson/mcpcall.py <実行ファイルのフォルダ> tools/examples/example_j_calls.json --var example_j=<保存先 .sbr>

夫婦 2 人の平屋。13×8 間（11,830×7,280、86.12 m²）。道路は北、庭は南。
- 南の 4 間に LDK（16 帖）・WIC・主寝室。北の 4 間に水回り・玄関・洋室 2 つ。梁は Y=4 間の壁で受けるので、最大 3,640。
- 耐力壁は外周の構造用合板（告示1100号 別表第二、N50 @150、2.5 倍）と内部の筋かい（45×90、2 倍）。開口の無い柱間だけに置く。
- 断熱は天井（屋根の垂木の間には入れない）・外壁の充填・床。
値・敷地・人の名前はすべて架空。単位は間（910）で書き、p() で mm にする。
"""
from house_kit import (earth_floor_insulation, first_floor_slab, inner_studs, inner_walls, BACK_DOOR, CEILING, CLOSET, DOOR, ENTRANCE, FOLD, M, PASSAGE, SLIDE1, WC_DOOR, area_m2, call, device, fan, frame_calls,
                       interior_materials, mado, op, other_laws, p, pipe_materials, room, swing_to, wc_marks, write)

F = "架空（例題J）"
NX, NY = 13, 8
W, D = p(NX), p(NY)
FL1 = 561                       # 基礎天端 400＋パッキン 20＋土台 105＋合板 24＋仕上げ 12
EAVE = 2800                     # 1FL から桁の天端
PLATE = FL1 + EAVE
CH = 2400
OUT = [[0, 0], [W, 0], [W, D], [0, D]]

HALL = [(2, 4), (10, 4), (10, 5), (6, 5), (6, 8), (4, 8), (4, 6), (2, 6)]
FAN = fan("第3種換気（洗面脱衣室の排気機 150 m³/h）", 150, "壁付けの換気扇でダクトがほぼ無い（製品の静圧－風量から。" + F + "）")

ROOMS = [
    room("LDK", (0, 0, 8, 4), "居間・食事室・台所", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("LDK 南1", "south", at=3, fit=mado("terrace-16520")),
        op("LDK 南2", "south", at=6, fit=mado("terrace-16520")),
        op("LDK 西", "west", at=2, sill=1300, fit=mado("mado-15007")),
        op("LDK 入口", to="玄関・ホール", at=5.5, fit=DOOR)]),
    room("WIC", (8, 0, 9, 4), "収納", "closet", openings=[op("WIC 入口", to="主寝室", at=2.5, fit=DOOR)]),
    room("主寝室", (9, 0, 13, 4), "寝室", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("主寝室 南", "south", at=11, fit=mado("terrace-16520")),
        op("主寝室 東", "east", at=2, sill=900, fit=mado("mado-16511")),
        op("主寝室 入口", to="玄関・ホール", at=9.5, fit=DOOR)]),
    room("洗面脱衣室", (0, 4, 2, 6), "洗面所", "wet", vent="equipment", openings=[
        op("洗面 西", "west", at=5.5, sill=1300, fit=mado("mado-07407")),
        op("洗面 入口", to="玄関・ホール", at=4.5, fit=DOOR)]),
    room("浴室", (0, 6, 2, 8), "浴室", "bath", ch=2200, vent="equipment",
         ventilation={"fan_m3h": 100, "fan_unit": "浴室換気扇（架空）"}, openings=[
        op("浴室 北", "north", at=1.5, sill=1300, fit=mado("mado-07407")),
        op("浴室 入口", to="洗面脱衣室", at=0.5, size=(700, 2000), fit=FOLD)]),
    room("トイレ", (2, 6, 3, 8), "便所", "wet", vent="equipment", openings=[
        op("トイレ 北", "north", at=2.5, sill=1300, fit=mado("mado-06007")),
        op("トイレ 入口", to="玄関・ホール", at=2.5, fit=WC_DOOR)]),
    room("玄関収納", (3, 6, 4, 8), "収納", "closet", openings=[
        op("玄関収納 入口", to="玄関・ホール", at=6.5, fit=DOOR)]),
    room("玄関・ホール", HALL, "玄関・廊下", openings=[op("玄関", "north", at=5, fit=ENTRANCE)], at=(5, 5)),
    room("洋室2", (6, 5, 9, 8), "書斎", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("洋室2 北", "north", at=8, sill=900, fit=mado("mado-16511")),
        op("洋室2 入口", "south", to="玄関・ホール", at=7.5, fit=DOOR)]),
    room("クローゼット", (10, 4, 13, 5), "収納", "closet", openings=[
        op("クローゼット 入口", to="洋室1", at=11.5, fit=CLOSET)]),
    room("洋室1", (9, 5, 13, 8), "寝室", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("洋室1 北", "north", at=11, sill=900, fit=mado("mado-16511")),
        op("洋室1 東", "east", at=6.5, sill=900, fit=mado("mado-07409")),
        op("洋室1 入口", to="玄関・ホール", at=9.5, fit=DOOR)]),
]
RID = {r["name"]: f"$l1.rooms.{i}.id" for i, r in enumerate(ROOMS)}
EXT = [f"$l1.walls.0.ids.{i}" for i in range(4)]        # 外周 1 周：西・北・東・南


def line(a, b):
    return {"from": list(a), "to": list(b)}


SILLS = [line(a, b) for a, b in (
    ((0, 4), (13, 4)), ((6, 5), (13, 5)), ((0, 6), (4, 6)), ((8, 0), (8, 4)), ((9, 0), (9, 4)), ((2, 4), (2, 8)),
    ((3, 6), (3, 8)), ((4, 6), (4, 8)), ((6, 5), (6, 8)), ((9, 5), (9, 8)), ((10, 4), (10, 5)))]
# 内部の柱：小屋梁を受ける Y=4 間の壁は 1 間ごと、ほかは壁の交わる所と端。
COLUMNS = ([[i, 4] for i in range(1, 13)] + [[6, 5], [7, 5], [8, 5], [9, 5], [10, 5]] +
           [[1, 6], [2, 6], [3, 6], [4, 6], [2, 5], [2, 7], [3, 7], [4, 7], [6, 6], [6, 7], [9, 6], [9, 7]] +
           [[8, 1], [8, 2], [8, 3], [9, 1], [9, 2], [9, 3]])

FRAME = {
    "x_bays": NX, "y_bays": NY, "module": M, "storeys": 1, "roof": "gable", "ridge_axis": "x", "roof_pitch": 4,
    "foundation_top": FL1 - 161, "finish_thickness": 12, "eave_height": EAVE, "first_floor_system": "joistless",
    "sections": {"sill": "TIMBER-105x105", "floor_sheathing": "PLYWOOD-24", "eave_beam": "TIMBER-105x240",
                 "roof_beam": "TIMBER-105x240", "column": "TIMBER-105x105", "through_column": "TIMBER-105x105"},
    "interior_sills": SILLS, "columns": COLUMNS, "interior_studs": inner_studs(ROOMS),
    "roof_sway": {"members": "nuki", "when": "over600"},   # 小屋組の振れ止め（令46条3項）
}

# 耐力壁：(種類, 端, 端)。どれも開口の無い柱間。
PLY, BRACE = "plywood_n50_150", "brace_45x90"
BEARING = (
    [(PLY, (i, 0), (i + 1, 0)) for i in (0, 1, 4, 7, 8, 9, 12)] +          # 南
    [(PLY, (i, 8), (i + 1, 8)) for i in (0, 3, 6, 9, 12)] +                 # 北
    [(PLY, (0, j), (0, j + 1)) for j in (0, 3, 4, 6, 7)] +                  # 西
    [(PLY, (13, j), (13, j + 1)) for j in (0, 3, 4, 5, 7)] +                # 東
    [(BRACE, (6, 4), (7, 4)), (BRACE, (8, 4), (7, 4)), (BRACE, (2, 4), (3, 4)), (BRACE, (12, 4), (11, 4)),   # 内部 Y4
     (BRACE, (8, 0), (8, 1)), (BRACE, (8, 4), (8, 3)), (BRACE, (4, 8), (4, 7)), (BRACE, (6, 5), (6, 6)),       # 内部 X
     (BRACE, (9, 8), (9, 7))])


def bearing_calls():
    walls = [{"kind": k, "storey": 1, "from": [p(a[0]), p(a[1])], "to": [p(b[0]), p(b[1])], "verified": True}
             for k, a, b in BEARING]
    return [call("add_bearing_walls", {"walls": walls, "preview": True}, save="bw"),
            call("add_bearing_walls", {"walls": walls, "preview": False, "expected_revision": "$bw.revision"}, save="bwA")]


# 敷地：17.0 m × 16.0 m。北に幅員 6 m の道路。
X0, X1, Y0, Y1 = -2400, 14600, -5200, 10800
SITE = [[X0, Y0, 0], [X1, Y0, 0], [X1, Y1, 0], [X0, Y1, 0]]
ROAD_Z = -100                   # 道路の中心の高さ（敷地の地盤 ±0 から）

DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [-700, 1400], "name": "No.1"}, {"kind": "sewage_basin", "at": [-700, 5000], "name": "No.2"},
        {"kind": "sewage_basin", "at": [-700, 8100], "name": "No.3"}, {"kind": "sewage_basin", "at": [2300, 8100], "name": "No.4"},
        {"kind": "sewage_basin", "at": [2300, 10200], "name": "最終汚水桝"},
        {"kind": "public_basin", "at": [2300, 11300], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [-1500, -1500], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [13300, -1500], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [13300, 8700], "name": "雨水浸透桝3"}, {"kind": "rain_basin", "at": [-1500, 7400], "name": "雨水浸透桝4"},
        {"kind": "downspout", "at": [-100, -100], "name": "1"}, {"kind": "downspout", "at": [W + 100, -100], "name": "2"},
        {"kind": "downspout", "at": [W + 100, D + 100], "name": "3"}, {"kind": "downspout", "at": [-100, D + 100], "name": "4"}],
    "routes": [
        {"kind": "sewage", "points": [[-700, 1400], [-700, 5000], [-700, 8100], [2300, 8100], [2300, 10200], [2300, 11300]],
         "pipe": "VUφ100", "slope": "1/50"},
        *[{"kind": "rain", "points": [a, b], "pipe": "VUφ100", "slope": "1/100"} for a, b in (
            ([-100, -100], [-1500, -1500]), ([W + 100, -100], [13300, -1500]), ([W + 100, D + 100], [13300, 8700]),
            ([-100, D + 100], [-1500, 7400]))]],
    "sewers": [{"points": [[X0 - 1000, 13800], [X1 + 1000, 13800]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True, "rain_outlet": "敷地内浸透（雨水浸透桝 4 か所）", "source": "架空の下水道台帳・現況測量図（例題J）"}

FIXTURES = [
    ("lidea-1616", (p(1), p(7), FL1), False), ("piara-750", (p(1.5), p(5.9), FL1), False), ("pf-6464", (420, p(4) + 420, FL1), False),
    ("satis-s", (p(2.5), p(7.7), FL1), False), ("sierra-wall-2550", (300, 1700, FL1), False)]


def devices():
    c, h = FL1 + CH - 50, FL1 + 2100
    supply = "100φ FL+2100"
    return [
        device("heat_detector", 1500, 2700, c, mount="ceiling"),
        device("smoke_detector", p(11), p(2.6), c, mount="ceiling"), device("smoke_detector", p(11), p(6.3), c, mount="ceiling"),
        device("smoke_detector", p(7.5), p(6.3), c, mount="ceiling"),
        device("cooking_appliance", 400, 685, FL1 + 850, note="IHクッキングヒーター 3口（架空）", fuel="electric"),
        device("range_hood", 250, 685, h, [-1, 0], "150φ FL+2100", flow_m3h=400, flow_source="架空の製品資料（例題J）"),
        device("supply_vent", 3935, 150, h, [0, 1], supply), device("supply_vent", 8485, 150, h, [0, 1], supply),
        device("supply_vent", 5755, D - 150, h, [0, -1], supply), device("supply_vent", W - 150, 4845, h, [-1, 0], supply),
        device("exhaust_fan", 150, 3935, h, [-1, 0], "24h 100φ 150 m³/h FL+2100"),
        device("exhaust_fan", 295, D - 150, h, [0, 1], "浴室 100φ 100 m³/h"),
        device("exhaust_fan", p(2.2), D - 150, h + 90, [0, 1], "便所 100φ"),
        device("undercut", p(5.5), p(4), FL1 + 100, [0, 1]), device("undercut", p(9.5), p(4), FL1 + 100, [0, 1]),
        device("undercut", p(7.5), p(5), FL1 + 100, [0, -1]), device("undercut", p(9.5), p(5), FL1 + 100, [0, -1]),
        device("undercut", p(2), p(4.5), FL1 + 100, [-1, 0]),
        device("floor_hatch", p(1.3), p(4.6), FL1), device("ceiling_hatch", p(1), p(5), FL1 + CH, note="450×450"),
        device("water_heater", -1400, 6200, 0, note="エコキュート（架空）"),
        device("water_meter", 6500, 10200, 0, note="20φ（架空）"), device("stop_valve", 6100, 9900, 0, note="20φ（架空）"),
        device("service_point", W - 300, D + 400, FL1 + 2600, note="架空引込み（架空）"),
        device("power_meter", W - 700, D + 200, FL1 + 1500),
        device("distribution_board", p(3.5), p(6.2), FL1 + 1800, note="主幹 60A（架空）"),
        device("vent_pipe", p(2.8), p(7.8), FL1, note="VP50（架空）")]


NO_LIGHTS = ("クローゼット", "玄関収納")

def build(path):
    more = dict(FRAME, opening_hosts=EXT + inner_walls("l1", (1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1)), omit_columns_in_openings=True)
    c = [
        # 1. 架構と間取り
        *frame_calls(FRAME, {"system": "timber", "recipe": "post_beam_2storey"}),
        call("layout_storey", {"base": FL1, "height": EAVE, "exterior_type": "exterior_siding", "interior_type": "interior_board",
                               "rooms": ROOMS}, save="l1"),
        # 2. 屋根：寄棟 4 寸、軒の出 600、桟瓦
        call("create_roof", {"outline": OUT, "kind": "hip", "height": PLATE, "pitch": 4, "eave": 600}, save="roof"),
        call("set_roof_type", {"ids": ["$roof.id"], "type": "clay_tile"}),
        call("set_roof_tiles", {"ids": ["$roof.id"], "shape": "F", "nails": "2"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}),
        *frame_calls(more, {"replace": "$frame.frame"}),
        *wc_marks("l1", ROOMS),
        swing_to("l1", ROOMS, "洋室2 入口", 7.2, 5.5),
        swing_to("l1", ROOMS, "洋室1 入口", 9.2, 5.5),        # 室の側へ開く（廊下の突き当たりで主寝室の戸をふさがない）
        call("pin_to_grid", {}),
        # 3. 敷地
        call("create_polygon", {"points": SITE, "name": "敷地"}, save="site"),
        call("set_site_boundary", {"outline": "$site.id", "source": "架空の地積測量図（例題J）"}),
        # 境界標（レーン sheeteyes1）：道路との境の点は金属標、隣地どうしの点はコンクリート杭（架空の測量図の決め）。
        call("set_site_markers", {"points": [{"point": k, "marker": "metal" if k in (3, 4) else "concrete"} for k in (1, 2, 3, 4)],
                                  "source": "架空の地積測量図（例題J）"}),
        call("set_site_north", {"angle": 0, "source": "架空の地積測量図（例題J）", "checked_on": "2026-12-24"}),
        call("set_site_road", {"start": SITE[2], "end": SITE[3], "kind": "法42条1項1号道路（市道、架空）", "width_m": 6.0, "surface_z": ROAD_Z,
                               "frontage_m": (X1 - X0) / 1000, "source": "架空の道路台帳（例題J）"}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "none", "source": "架空の都市計画図（例題J）"}),
        call("set_site_zone", {"zone": "residential", "source": "架空の都市計画図（例題J）"}),
        call("set_district_plan", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("create_polygon", {"points": [q + [0] for q in OUT], "name": "接地外周"}, save="contact"),
        call("set_site_ground", {"outline": "$contact.id", "datum": "KBM（架空）", "source": "架空の高低測量（例題J）",
                                 "samples": [q + [0] for q in OUT], "datum_z": 0, "building": "$frame.frame",
                                 "confirm_building_placement": True}),
        call("set_site_drainage", DRAINAGE),
        call("set_vicinity_map", {"lat": 36.3700, "lon": 140.4500, "zoom": 16, "layer": "pale"}),
        call("set_fire_spread_conditions", {"boundaries": [{"start": SITE[0], "end": SITE[1]}, {"start": SITE[1], "end": SITE[2]},
                                                           {"start": SITE[3], "end": SITE[0]}],
                                            "parallel_road_confirmed": True, "source": F}),
        # 一低層：道路斜線 1.25・20 m、北側 5 m＋1.25。後退は下の点検で図の値に合わせる。
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": ROAD_Z + 6000 * 1.25, "slope": 1.25, "width_m": 6, "distance_m": 20,
                                                          "setback_m": 1.4},
                                  "north_rise_m": 5, "district": False, "single_north_road": True,
                                  "boundaries": [[SITE[0], SITE[1]], [SITE[1], SITE[2]], [SITE[3], SITE[0]]]}),
        call("set_exterior_works", {"works": [
            {"kind": "parking", "points": [[8800, 8500], [14300, 8500], [14300, 10800], [8800, 10800]], "finish": "土間コンクリート", "cars": 1,
             "slope": "2%", "fall": [[11500, 8500], [11500, 10800]], "name": "駐車"},
            {"kind": "approach", "points": [[3800, 8400], [5300, 8400], [5300, 10800], [3800, 10800]], "finish": "300角タイル", "name": "アプローチ"},
            {"kind": "tree", "points": [[4500, -3500], [10500, -3500]], "finish": "ソヨゴ", "height_mm": 3000, "spread_mm": 1500}],
            "heights": [{"at": [4500, 10800], "height_mm": -50, "name": "道路境界"}, {"at": [6000, -4000], "height_mm": 0, "name": "庭"}],
            "none": ["gate", "gate_post"], "source": F}),
        call("set_site_fences", {"none": True, "source": F}),
        # 4. 計画概要・設備・材料
        call("set_project_outline", {"items": {
            "project_name": "架空住宅J新築工事", "client": "架空 建築主J", "designer": "架空設計事務所", "supervisor": "架空設計事務所",
            "contractor": "未定", "structural_review": "not_required", "review_exception": "no", "energy_plan": "not_required",
            "address": "茨城県水戸市架空町1番1", "residence": "茨城県水戸市架空町1番1号", "city_planning": "urbanization", "fire_zone": "article22",
            "other_zones": "法第22条区域", "main_use": "一戸建ての住宅", "use_code": "08010", "work_kind": "new", "structure": "木造",
            "structural_method": "specification", "start_date": "2027-06-01", "finish_date": "2027-12-20",
            "form_building_above": "1", "form_building_below": "0", "form_building_other": "0", "source": "架空の都市計画図（例題J）",
            "form_supervisor_name": "架空 監理者J", "form_supervisor_grade": "second", "form_supervisor_authority": "茨城県知事",
            "form_supervisor_number": "00001", "form_designer_name": "架空 設計者J", "form_designer_grade": "second",
            "form_designer_authority": "茨城県知事", "form_designer_number": "00002", "power_frequency": "50",
            "ext_foundation": "鉄筋コンクリート造べた基礎", "ext_soffit": "ケイ酸カルシウム板 厚12mm", "ext_fascia": "窯業系 破風板 厚18mm",
            "ext_gutter": "軒樋 塩ビ製 120角、縦樋 塩ビ製 φ60", "ext_shutter": "なし", "ext_porch": "300角タイル貼り",
            "designated_coverage": "50", "designated_far": "100", "height_limit": "10", "wall_setback": "1.0", "scenic_district": "指定なし",
            "supply_water": "給水本管より", "supply_hot_water": "電気ヒートポンプ給湯機（エコキュート）より",
            "supply_drainage": "汚水雑排水〜下水道本管", "supply_gas": "なし（オール電化）"}}),
        call("set_site_region", {"accept": ["seismic_z", "wind_v0", "energy_zone"]}),
        call("set_equipment", {"items": [
            {"kind": "ventilation", "name": "壁付け第3種換気（架空）", "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)", "count": 1,
             "location": "洗面脱衣室 壁付け", "control": "24時間連続運転", "source": F},
            {"kind": "ventilation", "name": "局所換気扇（架空）", "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)", "count": 2, "location": "浴室・トイレ 壁付け", "control": "壁スイッチ", "source": F},
            {"kind": "hot_water", "name": "電気ヒートポンプ給湯機（エコキュート）", "value": "JIS 効率 3.8", "count": 1, "location": "屋外 西側",
             "control": "リモコン（湯温・時間）", "source": F},
            {"kind": "heating_cooling", "name": "ルームエアコン", "value": "エネルギー消費効率の区分（い）", "count": 4,
             "location": "各居室 壁掛け", "control": "リモコン（温度・運転モード）", "source": F},
            {"kind": "lighting", "name": "LED 照明", "value": "非居室すべて LED", "location": "各室 天井", "control": "壁スイッチ（入切）",
             "source": F}]}),
        call("set_structural_materials", {"items": [
            {"role": "default", "material": "すぎ", "grade": "無等級", "source": F},
            {"role": "sill", "material": "ひのき", "grade": "無等級", "source": F},
            *[{"role": q, "material": "すぎ", "grade": "JAS 機械等級区分 E70", "source": F} for q in ("eave_beam", "roof_beam")],
            *[{"role": q, "material": "構造用合板", "grade": "特類 2級", "source": F} for q in ("floor_sheathing", "wall_panel")]]}),
        interior_materials(F),
        call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-11-20", "soil": "ローム（架空）",
                                       "allowable_kn_m2": 30, "basis": "SWS試験の結果から（架空）", "improvement": "なし",
                                       "frost_depth_mm": 0, "source": F}),
        call("set_structural_specs", {
            "roofing": "粘土瓦（桟瓦 F形）", "frame_method": "在来軸組構法（令46条）", "joints": "告示1460号による金物",
            "wall_base": "透湿防水シート・通気胴縁 18", "decay": "土台ひのき・地面から1m以内の柱・筋かい・合板に防腐防蟻剤", "source": F,
            "underfloor_vent": "packing", "packing_cm2_per_m": 75, "rodent_guard": True, "rafter_tie": "ひねり金物 ST-15（たるき−軒桁）",
            "water_heater": "平12建告第1388号の構造方法に従い設置（貯湯タンクをアンカーボルトで固定）",
            "supply_pipe": "引込 水道用ポリエチレン二層管、住戸内 架橋ポリエチレン管", "drain_pipe": "硬質塩化ビニル管 勾配 1/50 以上、塩ビ製桝",
            "floor_nailing": "N75 @150", "beam_notch": "中央部の下側に欠き込みなし", "brace_notch": "欠き込みなし",
            "floor_bracing": "火打梁・床下地合板、小屋組に振れ止め", "column_notch": "所要断面積の 1/3 以上の欠き取りなし"}),
        call("set_fire_envelope", {"wall": "w_ho_siding", "eave": "e_shielded", "roof": "r_noncomb", "source": F}),
        call("place_device", {"devices": devices()}),
        call("place_fixture", {"fixtures": [{"product": a, "position": list(q), **({"mirrored": True} if m else {})}
                                            for a, q, m in FIXTURES]}),
        *pipe_materials(F),
        call("apply_daylight_factors", {}),
        # 5. 壁量：床の重さは入れない（部位の重さから拾う）。
        call("set_load_inputs", {"parts": {
            "wall_out:exterior_siding": {"n_m2": 200, "source": F}, "wall_in:exterior_siding": {"n_m2": 150, "source": F},
            "wall_out:interior_board": {"n_m2": 100, "source": F}, "wall_in:interior_board": {"n_m2": 100, "source": F},
            "ceiling": {"n_m2": 100, "source": F}, "floor": {"row": "floor_board"}}}),
        call("set_wall_calculation", {"inputs": {
            "height_m": 4.933, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": "見付面積は見付面積算定図の区画の和（" + F + "）",
            "floors": [{"id": "1", "name": "1階", "area_m2": area_m2(OUT), "wind_x_m2": WIND[0], "wind_y_m2": WIND[1], "walls_complete": True,
                        "plan": {"x": [0, W], "y": [0, D]},
                        "wd_n_m2": 1620, "wd_source": "壁量計算表の重さ 139.0 kN ÷ 床面積 86.12 m²（平屋なので積載は無い。" + F + "）"}], "walls": []}}),
        *bearing_calls(),
        call("set_beam_timber", {"roles": {"default": {"row": "machine/sugi/E70"}}}),
        # 6. 1 階の床・土間・基礎・ポーチ（床が先。土間は床を抜いて作る）
        *first_floor_slab(OUT, FL1),
        *foundation_calls(),
        call("make_earth_floor", {"room": RID["玄関・ホール"], "outline": [[p(4), p(6)], [p(6), p(6)], [p(6), p(8)], [p(4), p(8)]],
                                  "floor_offset": -180, "thickness": 150}, save="doma"),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700,
                                                       "load_kn": 9.0, "source": F}], "use": "鋼製束（架空）"}),
        call("make_porch", {"at": [p(5), D], "width": 1820, "depth": 1200, "canopy": {"depth": 900, "extra": 450},
                            "finish": "300角タイル"}, save="porch"),
        # 7. 断熱・省エネ
        call("set_energy_route", {"route": "spec", "region": 5, "source": F}),
        call("make_ceilings", {}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028,
                                "placement": "fill", "source": F}),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}]}),
        call("set_insulation", {"ids": EXT, "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038,
                                "placement": "fill", "source": F}),
        call("set_insulation", {"ids": "$ceil.ids", **CEILING, "source": F}),
        *earth_floor_insulation(F),
        other_laws(F),
        call("apply_room_devices", {"rooms": [{"room": f"$l1.rooms.{i}.id"} for i, r in enumerate(ROOMS) if r["name"] not in NO_LIGHTS]}),
        # 2 m² に満たない収納には自動の案が無いので、人感センサー付きの照明を 1 灯。
        call("place_device_row", {"kind": "downlight", "from": [p(3.5), p(7), FL1], "to": [p(3.5), p(7), FL1], "count": 1, "note": "人感センサー付き"}),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        # 8. 断面 2 面・照明
        call("set_section", {"origin": [0, p(2.5), 0], "normal": [0, -1, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [p(5) + 200, 0, 0], "normal": [1, 0, 0], "name": "B-B", "drawing": True}),
        call("save", {"path": path, "replace": True}),
    ]
    return c


WIND = (18.94, 32.44)
MAT = {"type": "mat", "frame": "$frame.frame", "stem_width": 150, "stem_height": 550, "slab_thickness": 150,
       "passages": [{"at": q, **PASSAGE} for q in ([p(3), 6010], [p(3.5), p(6)])]}
REBAR = {"rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1},
                   "vertical": {"bar": "D10", "pitch": 200, "hook": True}, "web": {"bar": "D10", "count": 1},
                   "slab": {"bar": "D13", "pitch": 200, "both_ways": True, "layers": 1}, "grade": "SD295", "concrete_fc": 24, "slump": 18,
                   "cover_stem": 40, "cover_base": 60, "source": F}}


def foundation_calls():
    a = dict(MAT, **REBAR)
    return [call("generate_foundation", {"inputs": a, "preview": True}, save="fd"),
            call("generate_foundation", {"inputs": a, "preview": False, "expected_revision": "$fd.revision"}, save="fdA")]


if __name__ == "__main__":
    write("example_j", build)
