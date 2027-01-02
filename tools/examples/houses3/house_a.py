"""houses3 の家 A（架空）：平屋・片流れ 2 寸・真北が +Y から 25 度・敷地は歪んだ四角、の家を MCP の呼びの列（JSON）にする。

    python tools/examples/houses3/house_a.py            → house_a_calls.json（作る所だけ。点検と紙は --open で別に流す）
    python tools/examples/houses3/run_cli.py <sbr_cli> house_a_calls.json --var house_a=<保存先 .sbr>

人・地番・登録番号・資料はすべて架空。市（川崎市麻生区）は、地域のデータを引くためだけに実在の名を使う。

設計の考え：夫婦＋子 1 人の平屋。12×8 間（10,920×7,280、79.49 m²）。
- 屋根は 1 枚の片流れ。南東（モデルの −Y。道路と庭の側）が高く、北西（+Y。隣地の側）へ 2 寸で下がる。金属板 立平葺き。
  高い側の窓から日を入れ、低い側を北の隣地へ向ける。小屋組は和小屋（束立て）、天井は水平 2,400、断熱は天井。
- 梁は Y=4 間の壁で受ける（最大 3,640）。耐力壁は外周の構造用合板 2.5 倍と、内部の筋かい 45×90。
- 真北は +Y から時計回りに 25 度。だから壁の向きは +Y＝北西、+X＝北東、−Y＝南東、−X＝南西（8 方位の境 22.5 度を超える）。
- 敷地は 4 つの辺のどれも平行でない四角。南東の辺が幅員 5 m の道路。
単位は間（910）で書き、p() で mm にする。
"""
import json
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from house_kit import (BACK_DOOR, CEILING, CLOSET, DOOR, ENTRANCE, FOLD, M, PASSAGE, WC_DOOR, area_m2, call, device,  # noqa: E402,F401
                       earth_floor_insulation, fan, first_floor_slab, interior_materials, mado, op, other_laws, p, pipe_materials, room,
                       swing_to, wc_marks)

F = "架空（houses3 の家A）"
NX, NY = 12, 8
W, D = p(NX), p(NY)
FL1, EAVE, CH = 561, 2800, 2400
PLATE = FL1 + EAVE
PITCH = 2
OUT = [[0, 0], [W, 0], [W, D], [0, D]]
FAN = fan("第3種換気（洗面脱衣室の排気機 150 m³/h）", 150, "壁付けの換気扇でダクトがほぼ無い（製品の静圧－風量から。" + F + "）")

HALL = [(2, 4), (7, 4), (7, 0), (9, 0), (9, 4), (10, 4), (10, 5), (4, 5), (4, 6), (2, 6)]
ROOMS = [
    room("LDK", (0, 0, 7, 4), "居間・食事室・台所", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("LDK 南1", "south", at=2, fit=mado("terrace-16520")),
        op("LDK 南2", "south", at=5, fit=mado("terrace-16520")),
        op("LDK 西", "west", at=2, sill=1300, fit=mado("mado-15007")),
        op("LDK 入口", "east", to="玄関・ホール", at=3.5, fit=DOOR)]),
    room("玄関・ホール", HALL, "玄関・廊下", openings=[op("玄関", "south", at=8, fit=ENTRANCE)], at=(8, 1)),
    room("主寝室", (9, 0, 12, 4), "寝室", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("主寝室 南", "south", at=10, fit=mado("terrace-16520")),
        op("主寝室 東", "east", at=2, sill=900, fit=mado("mado-16511")),
        op("主寝室 入口", "west", to="玄関・ホール", at=3.5, fit=DOOR)]),
    room("クローゼット", (10, 4, 12, 5), "収納", "closet", openings=[op("クローゼット 入口", to="主寝室", at=11, fit=CLOSET)]),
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
    room("収納", (3, 6, 4, 8), "収納", "closet", openings=[op("収納 入口", to="玄関・ホール", at=3.5, fit=DOOR)]),
    room("洋室1", (4, 5, 8, 8), "寝室", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("洋室1 北", "north", at=6, sill=900, fit=mado("mado-16511")),
        op("洋室1 入口", "south", to="玄関・ホール", at=5.5, fit=DOOR)]),
    room("洋室2", (8, 5, 12, 8), "書斎", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("洋室2 北", "north", at=10, sill=900, fit=mado("mado-16511")),
        op("洋室2 東", "east", at=6.5, sill=900, fit=mado("mado-07409")),
        op("洋室2 入口", to="玄関・ホール", at=8.5, fit=DOOR)]),
]
RID = {r["name"]: f"$l1.rooms.{i}.id" for i, r in enumerate(ROOMS)}
EXT = [f"$l1.walls.0.ids.{i}" for i in range(4)]

FRAME = {
    "roof": "shed", "ridge_axis": "x", "roof_pitch": PITCH, "first_floor_system": "joistless", "finish_thickness": 12,
    "sections": {"sill": "TIMBER-105x105", "floor_sheathing": "PLYWOOD-24", "eave_beam": "TIMBER-105x240",
                 "roof_beam": "TIMBER-105x240", "column": "TIMBER-105x105", "through_column": "TIMBER-105x105"},
    "roof_sway": {"members": "nuki", "when": "over600"},
}


def frame_calls():
    a = {"system": "timber", "recipe": "post_beam_2storey", "from_walls": True, "inputs": FRAME}
    return [call("generate_frame", {**a, "preview": True}, save="pv"),
            call("generate_frame", {**a, "preview": False, "expected_revision": "$pv.revision"}, save="frame")]


def shape():
    """1. 高さ・間取り・屋根・架構"""
    return [
        call("set_levels", {"levels": [{"name": "GL", "elevation": 0}, {"name": "1FL", "elevation": FL1},
                                       {"name": "桁天端", "elevation": PLATE}]}),
        call("layout_storey", {"level": "1FL", "exterior_type": "exterior_siding", "interior_type": "interior_board", "rooms": ROOMS},
             save="l1"),
        call("create_roof", {"outline": OUT, "kind": "shed", "height": PLATE, "pitch": PITCH, "eave": 600, "gable_eave": 450, "fall": [0, 1]},
             save="roof"),
        call("set_roof_type", {"ids": ["$roof.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}),
        *frame_calls(),
        *wc_marks("l1", ROOMS),
        call("pin_to_grid", {}),
    ]


# 敷地：4 つの辺がどれも平行でない四角（約 250 m²）。南東の辺が道路。単位 mm。
SW, SE, NE, NW = [-2400, -6400, 0], [13900, -5300, 0], [13200, 9900, 0], [-1500, 10700, 0]
SITE = [SW, SE, NE, NW]
ROAD_Z, ROAD_W = -100, 5.0
FRONTAGE = round(math.dist(SW, SE) / 1000, 2)

DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [2300, 8300], "name": "No.1"}, {"kind": "sewage_basin", "at": [-800, 8300], "name": "No.2"},
        {"kind": "sewage_basin", "at": [-800, 4000], "name": "No.3"}, {"kind": "sewage_basin", "at": [-800, 1400], "name": "No.4"},
        {"kind": "sewage_basin", "at": [-800, -5500], "name": "最終汚水桝"},
        {"kind": "public_basin", "at": [-800, -6800], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [1200, 9700], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [12100, 8900], "name": "雨水浸透桝2"},
        {"kind": "downspout", "at": [400, D + 200], "name": "1"}, {"kind": "downspout", "at": [W - 400, D + 200], "name": "2"}],
    "routes": [
        {"kind": "sewage", "points": [[2300, 8300], [-800, 8300], [-800, 4000], [-800, 1400], [-800, -5500], [-800, -6800]],
         "pipe": "VUφ100", "slope": "1/50"},
        {"kind": "rain", "points": [[400, D + 200], [1200, 9700]], "pipe": "VUφ100", "slope": "1/100"},
        {"kind": "rain", "points": [[W - 400, D + 200], [12100, 8900]], "pipe": "VUφ100", "slope": "1/100"}],
    "sewers": [{"points": [[-3400, -8900], [14900, -7700]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True, "rain_outlet": "敷地内浸透（雨水浸透桝 2 か所）", "source": "架空の下水道台帳・現況測量図（" + F + "）"}


def site():
    """2. 敷地・道路・真北・高さの検討"""
    return [
        call("set_site_boundary", {"points": SITE, "source": "架空の地積測量図（家A）"}),
        call("set_site_markers", {"points": [{"point": k, "marker": "metal" if k in (1, 2) else "concrete"} for k in (1, 2, 3, 4)],
                                  "source": "架空の地積測量図（家A）"}),
        call("set_site_north", {"angle": 25, "source": "架空の真北測量図（家A）", "checked_on": "2026-12-25"}),
        call("set_site_road", {"start": SW, "end": SE, "kind": "法42条1項1号道路（市道、架空）", "width_m": ROAD_W, "surface_z": ROAD_Z,
                               "frontage_m": FRONTAGE, "source": "架空の道路台帳（家A）"}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "kawasaki_1", "source": "架空の都市計画図（家A）"}),
        call("set_site_zone", {"zone": "residential", "source": "架空の都市計画図（家A）"}),
        call("set_district_plan", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の地番のため照合していない（例題の前提）"}}),
        call("set_site_ground", {"datum": "KBM（架空）", "source": "架空の高低測量（家A）", "samples": [q + [0] for q in OUT], "datum_z": 0,
                                 "building": "$frame.frame", "confirm_building_placement": True}),
        call("set_site_drainage", DRAINAGE),
        call("add_roof_part", {"kind": "roof_gutter", "roof": "$roof.id", "all": True, "shape": "box", "width": 120}),
        call("add_roof_part", {"kind": "downspout", "from_drainage": True}),
        call("add_roof_part", {"kind": "ridge_vent", "roof": "$roof.id", "line": "high", "at": [p(6), -600], "length": 1820,
                               "vent_area_cm2": 300, "product": "片流れ用換気棟（架空）"}),
        call("set_fire_spread_conditions", {"boundaries": [{"start": SE, "end": NE}, {"start": NE, "end": NW}, {"start": NW, "end": SW}],
                                            "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": ROAD_Z + ROAD_W * 1000 * 1.25, "slope": 1.25, "width_m": ROAD_W, "distance_m": 20,
                                                          "setback_m": SETBACK}, "north_rise_m": 5, "district": True, "single_north_road": False,
                                  "boundaries": [[SE, NE], [NE, NW], [NW, SW]]}),
        call("set_shadow_conditions", {"far": 80, "excluded": "no", "source": "架空の都市計画図（家A）"}),
        call("set_exterior_works", {"works": [
            {"kind": "parking", "points": [[10300, -5540], [13000, -5360], [13000, -500], [10300, -500]], "finish": "土間コンクリート", "cars": 1,
             "slope": "2%", "fall": [[11600, -500], [11600, -5400]], "name": "駐車"},
            {"kind": "approach", "points": [[6600, -5790], [8000, -5690], [8000, -1700], [6600, -1700]], "finish": "300角タイル", "name": "アプローチ"},
            {"kind": "tree", "points": [[1000, -4000], [5000, -4000]], "finish": "ソヨゴ", "height_mm": 3000, "spread_mm": 1500}],
            "heights": [{"at": [7300, -5740], "height_mm": -50, "name": "道路境界"}, {"at": [3000, -3000], "height_mm": 0, "name": "庭"}],
            "none": ["gate", "gate_post"], "source": F}),
        call("set_site_ordinance", {"cliff": {"is": "no"}, "source": "架空の現況測量図（家A）"}),
        call("set_site_fences", {"none": True, "source": F}),
    ]


SETBACK = 4.0
FIXTURES = [
    ("lidea-1616", (p(1), p(7), FL1)), ("piara-750", (p(1.5), p(5.9), FL1)), ("pf-6464", (420, p(4) + 420, FL1)),
    ("satis-s", (p(2.5), p(7.7), FL1)), ("sierra-wall-2550", (300, 1700, FL1))]


def devices():
    c, h = FL1 + CH - 50, FL1 + 2100
    supply = "100φ FL+2100"
    return [
        device("heat_detector", 1500, 2700, c, mount="ceiling"),
        device("smoke_detector", p(10.5), p(2.6), c, mount="ceiling"), device("smoke_detector", p(6), p(6.3), c, mount="ceiling"),
        device("smoke_detector", p(10), p(6.3), c, mount="ceiling"),
        device("cooking_appliance", 400, 850, FL1 + 850, note="IHクッキングヒーター 3口（架空）", fuel="electric"),
        device("range_hood", 250, 850, h, [-1, 0], "150φ FL+2100", flow_m3h=400, flow_source="架空の製品資料（家A）"),
        device("supply_vent", p(3.5), 150, h, [0, 1], supply), device("supply_vent", p(11.5), 150, h, [0, 1], supply),
        device("supply_vent", p(4.5), D - 150, h, [0, -1], supply), device("supply_vent", p(11.5), D - 150, h, [0, -1], supply),
        device("exhaust_fan", 150, p(4.5), h, [-1, 0], "24h 100φ 150 m³/h FL+2100"),
        device("exhaust_fan", p(0.5), D - 150, h, [0, 1], "浴室 100φ 100 m³/h"),
        device("exhaust_fan", p(2.2), D - 150, h, [0, 1], "便所 100φ"),
        device("undercut", p(7), p(3.5), FL1 + 100, [1, 0]), device("undercut", p(9), p(3.5), FL1 + 100, [-1, 0]),
        device("undercut", p(5.5), p(5), FL1 + 100, [0, -1]), device("undercut", p(8.5), p(5), FL1 + 100, [0, -1]),
        device("undercut", p(2), p(4.5), FL1 + 100, [-1, 0]),
        device("floor_hatch", p(1.3), p(4.6), FL1), device("ceiling_hatch", p(1), p(5), FL1 + CH, note="450×450"),
        device("water_heater", p(4.3), 8300, 0, note="エコキュート（架空）"),
        device("water_meter", 6000, -5200, 0, note="20φ（架空）"), device("stop_valve", 5500, -5000, 0, note="20φ（架空）"),
        device("service_point", W - 300, -400, FL1 + 2600, note="架空引込み（架空）"),
        device("power_meter", W - 450, -200, FL1 + 1500),
        device("distribution_board", p(3.5), p(7.8), FL1 + 1800, note="主幹 60A（架空）"),
        device("vent_pipe", p(2.8), p(7.8), FL1, note="VP50（架空）")]


def papers():
    """3. 計画概要・設備・材料・仕様"""
    return [
        call("set_project_outline", {"items": {
            "project_name": "架空住宅A新築工事", "client": "架空 建築主A", "designer": "架空設計事務所", "supervisor": "架空設計事務所",
            "contractor": "未定", "structural_review": "not_required", "review_exception": "no", "energy_plan": "not_required",
            "address": "神奈川県川崎市麻生区架空町1番1", "residence": "神奈川県川崎市麻生区架空町1番1号", "city_planning": "urbanization", "fire_zone": "article22",
            "other_zones": "法第22条区域、第1種高度地区", "main_use": "一戸建ての住宅", "use_code": "08010", "work_kind": "new", "structure": "木造",
            "structural_method": "specification", "start_date": "2027-06-01", "finish_date": "2027-12-20",
            "form_building_above": "1", "form_building_below": "0", "form_building_other": "0", "source": "架空の都市計画図（家A）",
            "form_supervisor_name": "架空 監理者A", "form_supervisor_grade": "second", "form_supervisor_authority": "神奈川県知事",
            "form_supervisor_number": "00001", "form_designer_name": "架空 設計者A", "form_designer_grade": "second",
            "form_designer_authority": "神奈川県知事", "form_designer_number": "00002", "power_frequency": "50",
            "ext_foundation": "鉄筋コンクリート造べた基礎", "ext_soffit": "ケイ酸カルシウム板 厚12mm", "ext_fascia": "窯業系 破風板 厚18mm",
            "ext_gutter": "軒樋 塩ビ製 120角、縦樋 塩ビ製 φ60", "ext_shutter": "なし", "ext_porch": "300角タイル貼り",
            "designated_coverage": "50", "designated_far": "80", "height_limit": "10", "wall_setback": "1.0", "scenic_district": "指定なし",
            "supply_water": "給水本管より", "supply_hot_water": "電気ヒートポンプ給湯機（エコキュート）より",
            "supply_drainage": "汚水雑排水〜下水道本管", "supply_gas": "なし（オール電化）"}}),
        call("set_site_region", {"accept": "all"}),
        call("set_equipment", {"items": [
            {"kind": "ventilation", "name": "壁付け第3種換気（架空）", "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)", "count": 1,
             "location": "洗面脱衣室 壁付け", "control": "24時間連続運転", "source": F},
            {"kind": "ventilation", "name": "局所換気扇（架空）", "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)", "count": 2,
             "location": "浴室・トイレ 壁付け", "control": "壁スイッチ", "source": F},
            {"kind": "hot_water", "name": "電気ヒートポンプ給湯機（エコキュート）", "value": "JIS 効率 3.8", "count": 1, "location": "屋外 北側",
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
            "roofing": "金属板（立平葺き）", "frame_method": "在来軸組構法（令46条）", "joints": "告示1460号による金物",
            "wall_base": "透湿防水シート・通気胴縁 18", "decay": "土台ひのき・地面から1m以内の柱・筋かい・合板に防腐防蟻剤", "source": F,
            "underfloor_vent": "packing", "packing_cm2_per_m": 75, "rodent_guard": True, "rafter_tie": "ひねり金物 ST-15（たるき−軒桁）",
            "water_heater": "平12建告第1388号の構造方法に従い設置（貯湯タンクをアンカーボルトで固定）",
            "supply_pipe": "引込 水道用ポリエチレン二層管、住戸内 架橋ポリエチレン管", "drain_pipe": "硬質塩化ビニル管 勾配 1/50 以上、塩ビ製桝",
            "floor_nailing": "N75 @150", "beam_notch": "中央部の下側に欠き込みなし", "brace_notch": "欠き込みなし",
            "floor_bracing": "火打梁・床下地合板、小屋組に振れ止め", "column_notch": "所要断面積の 1/3 以上の欠き取りなし"}),
        call("set_fire_envelope", {"wall": "w_ho_siding", "eave": "e_shielded", "roof": "r_noncomb", "source": F}),
        call("place_device", {"devices": devices()}),
        call("place_fixture", {"fixtures": [{"product": a, "position": list(q)} for a, q in FIXTURES]}),
        *pipe_materials(F),
        call("apply_daylight_factors", {}, save="df"),
    ]


# 耐力壁：(種類, 端, 端)。どれも開口の無い柱間。
PLY, BRACE = "plywood_n50_150", "brace_45x90"
BEARING = (
    [(PLY, (i, 0), (i + 1, 0)) for i in (0, 3, 6, 11)] +                    # 南（Y1）
    [(PLY, (i, 8), (i + 1, 8)) for i in (0, 3, 4, 7, 8, 11)] +              # 北（Y9）
    [(PLY, (0, j), (0, j + 1)) for j in (0, 3, 4, 6, 7)] +                  # 西（X1）
    [(PLY, (12, j), (12, j + 1)) for j in (0, 3, 4, 5, 7)] +                # 東（X13）
    [(BRACE, (2, 4), (3, 4)), (BRACE, (4, 4), (3, 4)), (BRACE, (4, 4), (5, 4)), (BRACE, (6, 4), (5, 4)),   # 内部 Y5
     (BRACE, (4, 8), (4, 7)), (BRACE, (8, 8), (8, 7)), (BRACE, (7, 0), (7, 1)), (BRACE, (9, 0), (9, 1))])
WIND = (19.81, 36.66)            # 見付面積算定図の区画の和（structure_assist の 19.42 に、後で足すポーチの庇 0.386 を足した値）


def strength():
    """4. 重さ・風・壁量・耐力壁・横架材"""
    walls = [{"kind": k, "storey": 1, "from": [p(a[0]), p(a[1])], "to": [p(b[0]), p(b[1])], "verified": True} for k, a, b in BEARING]
    return [
        call("set_load_inputs", {"parts": {
            "wall_out:exterior_siding": {"n_m2": 200, "source": F}, "wall_in:exterior_siding": {"n_m2": 150, "source": F},
            "wall_out:interior_board": {"n_m2": 100, "source": F}, "wall_in:interior_board": {"n_m2": 100, "source": F},
            "ceiling": {"n_m2": 100, "source": F}, "floor": {"row": "floor_board"}}}, save="loads"),
        call("structure_assist", {"brief": True}, save="assist"),
        call("set_wall_calculation", {"inputs": {
            "height_m": 5.0, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": "見付面積は見付面積算定図の区画の和（" + F + "）",
            "floors": [{"id": "1", "name": "1階", "wind_x_m2": WIND[0], "wind_y_m2": WIND[1], "walls_complete": True,
                        "plan": {"x": [0, W], "y": [0, D]}, "wd_n_m2": 1110,
                        "wd_source": "壁量計算表の重さ 88.2 kN ÷ 床面積 79.49 m²（平屋なので積載は無い。" + F + "）"}], "walls": []}}),
        call("add_bearing_walls", {"walls": walls, "preview": True}, save="bw"),
        call("add_bearing_walls", {"walls": walls, "preview": False, "expected_revision": "$bw.revision"}, save="bwA"),
        call("set_beam_timber", {"roles": {"default": {"row": "machine/sugi/E70"}}}),
    ]


MAT = {"type": "mat", "frame": "$frame.frame", "stem_width": 150, "stem_height": 550, "slab_thickness": 150, "passages": [],
       "rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1},
                 "vertical": {"bar": "D10", "pitch": 200, "hook": True}, "web": {"bar": "D10", "count": 1},
                 "slab": {"bar": "D13", "pitch": 200, "both_ways": True, "layers": 1}, "grade": "SD295", "concrete_fc": 24, "slump": 18,
                 "cover_stem": 40, "cover_base": 60, "source": F}}


def ground_floor():
    """5. 1 階の床・基礎・土間・ポーチ（床が先。土間は床を抜いて作る）"""
    return [
        *first_floor_slab(OUT, FL1),
        call("generate_foundation", {"inputs": MAT, "preview": True}, save="fd"),
        call("generate_foundation", {"inputs": MAT, "preview": False, "expected_revision": "$fd.revision"}, save="fdA"),
        call("make_earth_floor", {"room": RID["玄関・ホール"], "outline": [[p(7), 0], [p(9), 0], [p(9), p(2)], [p(7), p(2)]],
                                  "floor_offset": -180, "thickness": 150}, save="doma"),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700,
                                                       "load_kn": 9.0, "source": F}], "use": "鋼製束（架空）"}),
        call("make_porch", {"at": [p(8), 0], "width": 1820, "depth": 1500, "canopy": {"depth": 900, "extra": 450}, "finish": "300角タイル"},
             save="porch"),
        call("fit_walls_to_sill", {}),
    ]


def comfort():
    """6. 断熱・省エネ・その他の法令・照明・断面"""
    return [
        call("set_energy_route", {"route": "spec", "region": 6, "source": F}),
        call("make_ceilings", {}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028,
                                "placement": "fill", "source": F}),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}]}),
        call("set_insulation", {"ids": EXT, "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038,
                                "placement": "fill", "source": F}),
        call("set_insulation", {"ids": "$ceil.ids", **CEILING, "source": F}),
        *earth_floor_insulation(F),
        other_laws(F),
        call("apply_room_devices", {"rooms": [{"room": RID[r["name"]]} for r in ROOMS if r["name"] not in ("クローゼット", "収納")]}),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        call("set_section", {"origin": [p(5), 0, 0], "normal": [1, 0, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [0, p(2.5), 0], "normal": [0, -1, 0], "name": "B-B", "drawing": True}),
    ]


def build():
    return (shape() + site() + papers() + strength() + ground_floor() + comfort() + [call("save", {"path": "{house_a}", "replace": True})])


if __name__ == "__main__":
    calls = build()
    out = Path(__file__).with_name("house_a_calls.json")
    out.write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(out, len(calls))
