"""家 D（レーン houses3）：高低差 1.2 m の敷地に建つ、外階段で上がる 2 階建て。**すべて架空**（人・地番・調査の値も）。

設計の考え
- 敷地 14.0×14.5 m。南の道路が低く（路面 -1,200）、奥（北）が高い（±0）。設計 GL ±0 は奥の地面。
- 家は 9.10×5.46 m の総 2 階（延べ 99.37 m2）、切妻 4 寸。家の接する地面は北 ±0、南西 -1,000、南東 -800 と、場所ごとに違う。
- 1FL は設計 GL+560。南は地面から 1.4〜1.6 m 上なので、玄関ポーチへ手すりの付いた外階段で上がる。
- 基礎はべた基礎。低い南の地面より下に底盤が入るよう、立上りを高くする（高基礎）。土は中へ入れない。
- 東の駐車は道路の高さ。奥と西の縁に低い擁壁（500 mm）。
- 市は横浜市（地域のデータを引くため）。地番・人名・調査の値は架空。

    python tools/examples/houses3/house_d.py           -> house_d_calls.json
"""
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from house_kit import (CLOSET, DOOR, ENTRANCE, FOLD, OPEN, WC_DOOR, call, device, earth_floor_insulation, first_floor_slab, interior_materials, mado, op,
                       other_laws, p, pipe_materials, room, wc_marks)  # noqa: E402

SRC = "架空の例題（家 D）の前提"
GL, FL1, FL2, EAVE = 0, 560, 3460, 6110
SITE = [[-2000, -5000], [12000, -5000], [12000, 9500], [-2000, 9500]]
OUT = [[0, 0], [p(10), 0], [p(10), p(6)], [0, p(6)]]


def fan1():
    return {"fan_unit": "24時間換気 1", "fan_m3h": 150, "method": "type3", "air_pressure": "f3star", "capacity": "obvious",
            "capacity_basis": "直接外気に面する壁付けの換気扇（ダクトなし）"}


ROOMS1 = [
    room("LDK", (0, 0, 4, 6), "居間・食堂・台所", daylight="dwelling", vent="window", ventilation=fan1(), openings=[
        op("LDK南", side="south", at=2, sill=900, fit=mado("mado-16511")), op("LDK西", side="west", at=2, sill=900, fit=mado("mado-16511")),
        op("台所北", side="north", at=2.5, sill=1300, fit=mado("mado-07407")), op("LDK戸", to="ホール・階段", at=2.5, fit=DOOR)]),
    room("玄関", (4, 0, 6, 2), "玄関", openings=[
        op("玄関ドア", side="south", at=5, fit=ENTRANCE), op("玄関口", to="ホール・階段", at=5, size=(1500, 2200), fit=OPEN)]),
    room("ホール・階段", [(4, 2), (6, 2), (6, 3), (8, 3), (8, 4), (6, 4), (6, 6), (4, 6)], "廊下・階段", at=(5, 3), openings=[
        op("階段1北", side="north", at=5.5, sill=1300, fit=mado("mado-07407"))]),
    room("和室", [(6, 0), (10, 0), (10, 2), (8, 2), (8, 3), (6, 3)], "居室", kind="tatami", daylight="dwelling", vent="window",
         ventilation=fan1(), at=(7, 1), openings=[
        op("和室南", side="south", at=8, sill=900, fit=mado("mado-16511")), op("和室戸", to="ホール・階段", at=2.5, fit=DOOR),
        op("押入戸", to="押入", at=9, fit=CLOSET)]),
    room("押入", (8, 2, 10, 3), "収納", kind="closet"),
    room("トイレ1", (8, 3, 10, 4), "便所", kind="wet", openings=[
        op("トイレ1東", side="east", at=3.5, sill=1300, fit=mado("mado-07407")), op("トイレ1戸", to="ホール・階段", at=3.5, size=(650, 2000), fit={"type": "swing_single", "hinge": "left", "swing": "out"})]),
    room("洗面脱衣室", (6, 4, 8, 6), "洗面脱衣室", kind="wet", openings=[
        op("洗面北", side="north", at=6.5, sill=1300, fit=mado("mado-07407")), op("洗面戸", to="ホール・階段", at=7.5, size=(650, 2000), fit={"type": "sliding_single", "slide": "left"})]),
    room("浴室", (8, 4, 10, 6), "浴室", kind="bath", ch=2200, openings=[
        op("浴室東", side="east", at=4.5, sill=1300, fit=mado("mado-07407")),
        op("浴室戸", to="洗面脱衣室", at=4.5, size=(700, 2000), fit=FOLD)]),
]
ROOMS2 = [
    room("主寝室", (0, 0, 4, 4), "寝室", daylight="dwelling", vent="window", ventilation=fan1(), openings=[
        op("主寝室南", side="south", at=2, sill=900, fit=mado("mado-16511")), op("主寝室西", side="west", at=2, sill=1100, fit=mado("mado-11909")),
        op("主寝室戸", to="ホール2・階段", at=2.5, fit=DOOR), op("WIC戸", to="WIC", at=2.5, fit=DOOR)]),
    room("WIC", (0, 4, 4, 6), "収納", kind="closet", openings=[op("WIC西", side="west", at=5.5, sill=1300, fit=mado("mado-07407"))]),
    room("ホール2・階段", [(4, 0), (6, 0), (6, 3), (7, 3), (7, 4), (6, 4), (6, 6), (4, 6)], "廊下・階段", at=(5, 2), openings=[
        op("ホール2南", side="south", at=5, sill=900, fit=mado("mado-16511")), op("階段2北", side="north", at=4.5, sill=1300, fit=mado("mado-07407"))]),
    room("子供室1", (6, 0, 10, 3), "寝室", daylight="dwelling", vent="window", ventilation=fan1(), openings=[
        op("子供室1南", side="south", at=8, sill=900, fit=mado("mado-16511")), op("子供室1戸", to="ホール2・階段", at=2.5, fit=DOOR)]),
    room("子供室2", (7, 3, 10, 6), "寝室", daylight="dwelling", vent="window", ventilation=fan1(), at=(8.5, 4.5), openings=[
        op("子供室2東", side="east", at=4, sill=900, fit=mado("mado-16511")), op("子供室2北", side="north", at=8.5, sill=1300, fit=mado("mado-07407")),
        op("子供室2戸", to="ホール2・階段", at=3.5, size=(700, 2000), fit={"type": "swing_single", "hinge": "left", "swing": "in"})]),
    room("トイレ2", (6, 4, 7, 6), "便所", kind="wet", openings=[
        op("トイレ2北", side="north", at=6.5, sill=1300, fit=mado("mado-07407")), op("トイレ2戸", to="ホール2・階段", at=6.5, size=(650, 2000), fit={"type": "swing_single", "hinge": "left", "swing": "out"})]),
]


def site():
    return [
        call("set_project_outline", {"items": {
            "project_name": "（架空）高低差の家 D 新築工事", "client": "架空 太郎", "designer": "架空 花子", "supervisor": "架空 花子",
            "address": "神奈川県横浜市旭区架空台一丁目1番1（架空）", "city_planning": "urbanization", "fire_zone": "article22",
            "main_use": "一戸建ての住宅", "work_kind": "new", "structure": "木造（在来軸組）", "designated_coverage": "50", "designated_far": "80",
            "building_class": "2", "architect_designed": "yes", "power_frequency": "50", "source": SRC,
            "structural_review": "not_required", "energy_plan": "not_required", "start_date": "2027-04-01", "finish_date": "2027-09-30",
            "ext_foundation": "モルタル刷毛引き", "ext_soffit": "けい酸カルシウム板", "ext_fascia": "窯業系破風板", "ext_gutter": "硬質塩化ビニル 角樋"}}),
        call("set_site_boundary", {"points": SITE, "source": SRC}, save="site"),
        call("set_site_road", {"start": SITE[0], "end": SITE[1], "kind": "法42条1項1号（市道・架空）", "width_m": 5.0, "frontage_m": 14.0,
                               "surface_z": -1200, "source": SRC}),
        call("set_site_north", {"angle": 0, "source": SRC, "checked_on": "2026-12-25"}),
        call("set_site_zone", {"zone": "residential", "source": SRC}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "yokohama_1", "source": SRC}),
        call("set_levels", {"levels": [{"name": "GL", "elevation": GL}, {"name": "1FL", "elevation": FL1}, {"name": "2FL", "elevation": FL2},
                                       {"name": "桁天端", "elevation": EAVE}]}),
    ]


def plan():
    c = [call("layout_storey", {"level": "1FL", "exterior_type": "exterior_siding", "interior_type": "interior_board", "core": 120, "rooms": ROOMS1}, save="s1"),
         call("layout_storey", {"level": "2FL", "exterior_type": "exterior_siding", "interior_type": "interior_board", "core": 120, "rooms": ROOMS2}, save="s2")]
    c += wc_marks("s1", ROOMS1) + wc_marks("s2", ROOMS2, 2)
    c += first_floor_slab(OUT, FL1)
    c += [call("define_type", {"name": "2階床", "part": "floor", "layers": [{"name": "フローリング", "thickness": 12}, {"name": "構造用合板", "thickness": 24}]}),
          call("create_slab", {"outline": OUT, "top": FL2, "thickness": 36}, save="slab2"), call("set_type_name", {"ids": ["$slab2.id"], "name": "2階床"}),
          call("create_stair", {"path": [[4095, p(4)], [4095, p(5.5)], [5005, p(5.5)], [5005, p(4)]], "base": FL1, "top": FL2, "width": 750,
                                "risers": 15, "style": "boards", "riser_boards": True, "stringer": "none", "handrail": "left", "open_floor": True}, save="stair"),
          call("create_roof", {"outline": OUT, "height": EAVE, "kind": "gable", "ridge": "long", "pitch": 4, "eave": 600, "gable_eave": 450}, save="roof"),
          call("set_roof_type", {"ids": ["$roof.id"], "type": "slate"}),
          call("fit_walls_to_roof", {"roof": "$roof.id"})]
    return c


def frame():
    inputs = {"roof": "gable", "roof_pitch": 4, "ridge_axis": "x", "eave_projection": 600, "gable_projection": 450, "second_floor_system": "joistless",
              "first_floor_system": "joistless", "omit_columns_in_openings": True,
              "sections": {"column": "TIMBER-120x120", "through_column": "TIMBER-120x120", "sill": "TIMBER-120x120", "floor_beam": "TIMBER-120x390",
                           "rim_beam": "TIMBER-120x330", "eave_beam": "TIMBER-120x240", "roof_beam": "TIMBER-120x240"}}
    return [call("generate_frame", {"from_walls": True, "inputs": inputs, "preview": True, "brief": True}, save="pv"),
            call("generate_frame", {"from_walls": True, "inputs": inputs, "preview": False, "expected_revision": "$pv.revision", "brief": True}, save="frame")]


# 接地外周（基礎の外面）の測点。南の道路の側が低く、奥（北）が設計 GL。西と東で高さが違う。
SAMPLES = [[-75, -75, -1000], [9175, -75, -800], [9175, 2730, -350], [9175, 5535, 0], [-75, 5535, 0], [-75, 2730, -450]]
REBAR = {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1}, "vertical": {"bar": "D10", "pitch": 200, "hook": True},
         "web": {"bar": "D10", "count": 5}, "slab": {"bar": "D13", "pitch": 200, "both_ways": True, "layers": 1, "hook": False},
         "grade": "SD295", "concrete_fc": 21, "slump": 18, "cover_stem": 40, "cover_base": 60, "lap": 40, "anchorage": 40, "source": SRC}


def base():
    """敷地の高さ、基礎（低い南の地面より下に底）、土間、ポーチ、外階段。"""
    inp = {"type": "mat", "frame": "$frame.frame", "stem_height": 1250, "edge_depth": 150, "rebar": REBAR}
    return [
        call("set_site_ground", {"samples": SAMPLES, "datum": "設計GL ±0", "datum_z": GL, "source": "架空の現況測量図"}, save="ground"),
        call("generate_foundation", {"inputs": inp, "brief": True, "preview": True}, save="fp"),
        call("generate_foundation", {"inputs": inp, "brief": True, "preview": False, "expected_revision": "$fp.revision"}, save="fd"),
        call("make_earth_floor", {"room": "$s1.rooms.1.id", "floor_offset": -180}, save="doma"),
        call("fit_walls_to_sill", {}),
        call("make_porch", {"at": [p(5), 0], "ground": -950, "depth": 1200, "width": 1800, "top": FL1 - 200, "steps": 0, "finish": "磁器質タイル",
                            "canopy": {"depth": 900, "thickness": 120, "extra": 200, "above": 150},
                            "name": "玄関ポーチ"}, save="porch"),
        call("create_stair", {"path": [[p(5), -3500], [p(5), -1303]], "base": -1100, "top": FL1 - 200, "width": 1200, "risers": 9,
                              "style": "block", "handrail": "both", "handrail_height": 850}, save="outstair"),
    ]


def gx(i, k):
    return f"X{i + 1}/Y{k + 1}"


def bearing():
    """荷重・壁量・耐力壁。外壁は構造用合板（告示1100号 別表第二 N50@150）、内部は片筋かい 45×90。"""
    w = []

    def add(storey, a, b, kind):
        w.append({"storey": storey, "from": gx(*a), "to": gx(*b), "kind": kind, "verified": True})
    ply, br = "plywood_n50_150", "brace_45x90"
    for i in (0, 3, 6, 9):
        add(1, (i, 0), (i + 1, 0), ply)
        add(2, (i, 0), (i + 1, 0), ply)
    for i in (0, 3, 4, 7, 9):
        add(1, (i, 6), (i + 1, 6), ply)
    for i in (0, 1, 2, 3, 9):
        add(2, (i, 6), (i + 1, 6), ply)
    for k in (0, 3, 4, 5):
        add(1, (0, k), (0, k + 1), ply)
    for k in (0, 3, 4):
        add(2, (0, k), (0, k + 1), ply)
    for k in (0, 1, 2, 5):
        add(1, (10, k), (10, k + 1), ply)
        add(2, (10, k), (10, k + 1), ply)
    add(1, (4, 0), (4, 1), br)
    add(1, (4, 2), (4, 1), br)
    add(1, (4, 4), (4, 5), br)
    add(1, (4, 6), (4, 5), br)
    add(1, (6, 0), (6, 1), br)
    add(1, (6, 2), (6, 1), br)
    add(1, (6, 4), (6, 5), br)
    add(1, (6, 6), (6, 5), br)
    maker = "メーカーの資料の値（架空の例題）"
    parts = {"roof:slate": {"row": "roof_thick_slate"}, "wall_out:exterior_siding": {"n_m2": 200, "source": maker},
             "wall_in:exterior_siding": {"n_m2": 100, "source": maker}, "wall_out:interior_board": {"n_m2": 100, "source": maker},
             "wall_in:interior_board": {"n_m2": 100, "source": maker}, "ceiling": {"row": "ceiling_board"}, "floor": {"row": "floor_board"},
             "floor_upper": {"row": "floor_board"}}
    sugi = {"row": "machine/sugi/E70"}
    return [
        call("set_site_region", {"accept": ["seismic_z", "wind_v0", "energy_zone", "snow"]}),
        call("set_load_inputs", {"parts": parts}),
        call("set_structural_materials", {"items": [
            {"role": "default", "material": "すぎ", "grade": "E70 機械等級区分 JAS", "moisture": "D20", "source": SRC},
            {"role": "sill", "material": "ひのき", "grade": "無等級材", "moisture": "D20", "treatment": "加圧注入 K3", "source": SRC},
            {"role": "floor_beam", "material": "オウシュウアカマツ集成材", "grade": "対称異等級 E135-F375", "source": SRC}]}),
        call("set_beam_timber", {"roles": {"default": sugi, "floor_beam": {"row": "glulam/sym/E135-F375", "lamina": "spruce"}}}),
        call("structure_assist", {"brief": True}, save="sa"),
        call("set_wall_calculation", {"inputs": {"height_m": 7.73, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": SRC, "floors": [
            {"id": "1F", "name": "1階", "wind_x_m2": "$sa.suggested_wall_floors.0.wind_x_m2", "wind_y_m2": "$sa.suggested_wall_floors.0.wind_y_m2",
             "plan": "$sa.suggested_wall_floors.0.plan", "walls_complete": True,
             "wd_n_m2": 4490, "wd_source": "壁量計算の重さ 188.2 kN ＋ 積載の差（令85条（ろ）1,300 −（は）600 N/m2）×2階 49.69 m2 を 49.69 m2 で割った"},
            {"id": "2F", "name": "2階", "wind_x_m2": "$sa.suggested_wall_floors.1.wind_x_m2", "wind_y_m2": "$sa.suggested_wall_floors.1.wind_y_m2",
             "plan": "$sa.suggested_wall_floors.1.plan", "walls_complete": True,
             "wd_n_m2": 1470, "wd_source": "壁量計算の重さ 72.9 kN ÷ 床面積 49.69 m2"}]}}),
        call("add_bearing_walls", {"walls": w, "preview": True, "brief": True}, save="bw"),
        call("add_bearing_walls", {"walls": w, "preview": False, "expected_revision": "$bw.revision", "brief": True}, save="bw2"),
        call("make_earth_floor", {"room": "$s1.rooms.1.id", "floor_offset": -180}),
        call("fit_walls_to_sill", {}),
        call("make_ceilings", {"rooms": [f"$s1.rooms.{i}.id" for i in range(8)]}),
        call("make_ceilings", {"rooms": [f"$s2.rooms.{i}.id" for i in range(6)]}, save="ceil"),
    ]


def equipment():
    F1, F2, G = FL1, FL2, "深形フード・防虫網"
    und = "アンダーカット 10mm"
    d = [device("exhaust_fan", p(9.9), p(3.2), F1 + 2200, [1, 0], "壁付け 100φ（24時間換気）", flow_m3h=60, flow_source=SRC, outside_guard=G),
         device("exhaust_fan", p(7.5), p(5.9), F1 + 2200, [0, 1], "壁付け 100φ（24時間換気）", flow_m3h=60, flow_source=SRC, outside_guard=G),
         device("exhaust_fan", p(6.2), p(5.9), F2 + 2200, [0, 1], "壁付け 100φ（24時間換気）", flow_m3h=60, flow_source=SRC, outside_guard=G),
         device("exhaust_fan", p(9.9), p(5.3), F1 + 2000, [1, 0], "浴室 壁付け 100φ（局所）", flow_m3h=100, flow_source=SRC, outside_guard=G),
         device("range_hood", p(1.2), p(5.8), F1 + 1800, [0, 1], "150φ", hood="none", flow_m3h=300, flow_source=SRC, outside_guard=G),
         device("cooking_appliance", p(1.2), p(5.6), F1 + 850, None, "IHクッキングヒーター 5.8kW", fuel="electric", heat=5.8),
         device("floor_hatch", p(3.2), p(4.5), F1, None, "600×600"),
         device("water_heater", p(5), p(6) + 500, 100, None, "エコキュート 370L（架空の型番）"),
         device("service_point", 9100, 600, 3400, None, "引込み"), device("power_meter", 9200, 900, 1700, None, ""),
         device("distribution_board", p(7.8), p(4.1), F1 + 1900, None, "主幹 60A"),
         device("water_meter", 1000, -4500, -1200, None, "20mm"), device("stop_valve", 1000, -4100, -1150, None, ""),
         device("outdoor_tap", 3200, -300, -500, None, ""), device("drain_stack", p(6.85), p(5.85), F1, None, "75φ")]
    for x, y, z, ax in [(0.1, 4.2, F1, [1, 0]), (9.9, 0.5, F1, [-1, 0]), (0.1, 0.5, F2, [1, 0]), (9.9, 0.5, F2, [-1, 0]), (9.9, 5.5, F2, [-1, 0])]:
        d.append(device("supply_vent", p(x), p(y), z + 2000, ax, "100φ 自然給気", outside_guard=G))
    for x, y, z, ax in [(4, 2.5, F1, [1, 0]), (6, 2.5, F1, [-1, 0]), (8, 3.5, F1, [1, 0]), (7.5, 4, F1, [0, 1]), (8, 4.5, F1, [-1, 0]),
                        (4, 2.5, F2, [1, 0]), (6, 2.5, F2, [-1, 0]), (7, 3.5, F2, [-1, 0]), (6.5, 4, F2, [0, 1]), (2.5, 4, F2, [0, -1])]:
        d.append(device("undercut", p(x), p(y), z, ax, und))
    for x, y, z in [(2, 3.2, F2), (8, 1.5, F2), (8.5, 4.5, F2), (5, 3, F2), (8, 1, F1), (2, 3, F1)]:
        d.append(device("smoke_detector", p(x), p(y), z + 2400, None, "煙式 天井付け", mount="ceiling"))
    fx = [{"product": "sierra-wall-2550", "position": [p(1.6), p(5.6), F1]}, {"product": "lidea-1616", "position": [p(9), p(5), F1]},
          {"product": "amage-tank-handwash", "position": [p(9.6), p(3.5), F1]}, {"product": "piara-750", "position": [p(6.2), p(5.3), F1]},
          {"product": "pf-6464", "position": [p(6.4), p(4.4), F1]}, {"product": "amage-tank-handwash", "position": [p(6.5), p(5.6), F2]}]
    ac = "エネルギー消費効率区分（い）"
    items = [{"kind": "heating_cooling", "name": "ルームエアコン", "value": ac, "count": 5, "location": "LDK・和室・2階の各居室 壁付け", "control": "リモコン", "source": SRC},
             {"kind": "ventilation", "name": "壁付け換気扇（24時間換気）", "model": "（架空）KF-100", "value": "比消費電力 0.2 W/(m3/h)", "count": 4, "location": "トイレ1・洗面脱衣室・トイレ2・浴室", "control": "24時間連続運転", "source": SRC},
             {"kind": "hot_water", "name": "電気ヒートポンプ給湯機", "value": "年間給湯保温効率（JIS）3.3", "count": 1, "location": "屋外 北側", "control": "リモコン", "source": SRC},
             {"kind": "lighting", "name": "LED 照明", "value": "全室 LED", "count": 14, "location": "各室", "control": "スイッチ", "source": SRC}]
    c = [call("place_device", {"devices": d}, save="dev"), call("place_fixture", {"fixtures": fx}, save="fx"), call("set_equipment", {"items": items}),
         call("set_site_drainage", {
             "points": [{"kind": "sewage_basin", "at": [1500, 6300], "name": "汚水桝1"}, {"kind": "sewage_basin", "at": [5900, 6300], "name": "汚水桝2"},
                        {"kind": "sewage_basin", "at": [10500, 6300], "name": "汚水桝3"}, {"kind": "sewage_basin", "at": [10500, 1200], "name": "汚水桝4"},
                        {"kind": "public_basin", "at": [10500, -4500], "name": "公共ます"},
                        {"kind": "downspout", "at": [-150, -600], "name": "竪樋1"}, {"kind": "downspout", "at": [9250, -600], "name": "竪樋2"},
                        {"kind": "downspout", "at": [-150, 6060], "name": "竪樋3"}, {"kind": "downspout", "at": [9250, 6060], "name": "竪樋4"},
                        {"kind": "rain_basin", "at": [-900, 7000], "name": "雨水桝1"}, {"kind": "rain_basin", "at": [-900, -1000], "name": "雨水桝2"},
                        {"kind": "rain_basin", "at": [11300, 7000], "name": "雨水桝3"}, {"kind": "rain_basin", "at": [11300, 900], "name": "雨水桝4"}],
             "rain_outlet": "道路側溝", "disposal": "public_sewer",
             "routes": [{"kind": "sewage", "points": [[1500, 6300], [5900, 6300], [10500, 6300], [10500, 1200], [10500, -4500]], "pipe": "VUφ100", "slope": "1/100"},
                        {"kind": "rain", "points": [[-150, 6060], [-900, 7000], [-900, -1000], [-900, -5000]], "pipe": "VUφ100", "slope": "1/100"},
                        {"kind": "rain", "points": [[-150, -600], [-900, -1000]], "pipe": "VUφ75", "slope": "1/100"},
                        {"kind": "rain", "points": [[9250, 6060], [11300, 7000], [11300, 900], [11300, -5000]], "pipe": "VUφ100", "slope": "1/100"},
                        {"kind": "rain", "points": [[9250, -600], [11300, 900]], "pipe": "VUφ75", "slope": "1/100"}],
             "sewers": [{"points": [[-2000, -7000], [12000, -7000]], "label": "公共下水道（汚水）VUφ200（架空）"}],
             "retaining_walls": [{"points": [[9400, -4900], [9400, 100], [12000, 100]], "height_mm": 500, "structure": "鉄筋コンクリート造 L型", "existing": False,
                                  "note": "駐車の土間（道路の高さ）の奥と西の縁"}],
             "source": SRC})]
    c += pipe_materials(SRC)
    return c


def specs():
    src = SRC
    return [
        call("set_energy_route", {"route": "spec", "region": 6, "source": src}),
        call("set_insulation", {"ids": "$s1.walls.0.ids", "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": src}),
        call("set_insulation", {"ids": "$s2.walls.0.ids", "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": src}),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 95, "conductivity": 0.028, "placement": "fill", "exposure": "other", "source": src}),
        call("set_insulation", {"ids": "$ceil.ids", "material": "高性能グラスウール 16K", "thickness_mm": 155, "conductivity": 0.038, "position": "ceiling",
                                "placement": "fill", "source": src}),
        *earth_floor_insulation(src),
        interior_materials(src),
        call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-12-01", "soil": "ローム（架空）", "allowable_kn_m2": 30,
                                       "basis": "架空の調査の値", "improvement": "なし", "frost_depth_mm": 0, "source": "架空の地盤調査報告書"}),
        call("set_structural_specs", {"roofing": "化粧スレート（くぎ留め）", "frame_method": "令第46条・告示1100号", "joints": "告示1460号・N値計算",
                                      "wall_base": "防水紙（透湿防水シート）", "decay": "土台 K3・地面から1m以内の柱等に防腐防蟻薬剤", "underfloor_vent": "packing",
                                      "packing_cm2_per_m": 75, "rodent_guard": True, "rafter_tie": "ひねり金物 ST-12", "water_heater": "基礎にアンカーボルト固定",
                                      "supply_pipe": "架橋ポリエチレン管", "drain_pipe": "VP・VU 1/50〜1/100", "floor_nailing": "N75 @150", "source": src}),
        call("set_floor_post_products", {"products": [{"name": "（架空）鋼製束 L", "adjust_min_mm": 1050, "adjust_max_mm": 1400, "load_kn": 20, "source": "架空の資料"}],
                                         "use": "（架空）鋼製束 L"}),
        call("set_height_study", {"ground_z": "$ground.reference_average_mm", "road": {"edge_z": -1200 + 5000 * 1.25, "slope": 1.25, "width_m": 5.0, "distance_m": 20, "setback_m": 0},
                                  "north_rise_m": 5, "district": True, "boundaries": [[[*SITE[i], 0], [*SITE[(i + 1) % 4], 0]] for i in (1, 2, 3)]}),
        call("height_study", {}),
        call("set_fire_spread_conditions", {"boundaries": [
            {"start": [*SITE[i], 0], "end": [*SITE[(i + 1) % 4], 0]} for i in (1, 2, 3)],
                                            "parallel_road_confirmed": True, "source": src}),
        call("set_fire_envelope", {"wall": "w_ho_siding", "roof": "r_noncomb", "source": src}),
        call("apply_daylight_factors", {}),
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "source": src}),
        call("set_district_plan", {"status": "outside", "source": {"title": "架空の確認", "checked_on": "2026-12-25"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の確認", "checked_on": "2026-12-25"}}),
        call("set_site_fences", {"none": True}),
        call("set_project_outline", {"items": {"wall_setback": "none", "height_limit": "10", "form_building_toilet": "flush", "form_building_article21_27": "not_applicable",
                                               "form_building_special_ceiling": "no", "form_slant_exception": "no", "structural_method": "specification", **FORM}}),
        other_laws(src),
        call("set_exterior_works", {"works": [
            {"kind": "parking", "points": [[9500, -5000], [12000, -5000], [12000, 0], [9500, 0]], "finish": "コンクリート金ごて", "cars": 1, "slope": "2%", "fall": [[10700, 0], [10700, -5000]]},
            {"kind": "approach", "points": [[3900, -5000], [5200, -5000], [5200, -3500], [3900, -3500]], "finish": "洗い出し"}],
            "heights": [{"at": [4550, -4900], "height_mm": -1190}, {"at": [10700, -4900], "height_mm": -1200}, {"at": [4550, 8000], "height_mm": 0},
                        {"at": [-1500, -4800], "height_mm": -1190, "existing": True}, {"at": [11800, 9300], "height_mm": 0, "existing": True}], "source": src}),
        # 付近見取図の位置は入れない：図面一式を書き出す時に、位置が国土地理院へ送られる（この作業では外へ送らない）。
        call("pin_to_grid", {}, stop=False),
        call("set_detail_drawings", {"items": []}, stop=False),
    ]


WHO = {"name": "架空 花子", "grade": "second", "authority": "架空県知事", "number": "架空-0001", "office": "架空設計事務所", "office_grade": "second",
       "office_prefecture": "架空県", "office_number": "架空-0002", "postcode": "000-0000", "address": "架空県架空市架空町1-1", "phone": "000-0000-0000"}
FORM = {**{f"form_{who}_{k}": v for who in ("designer", "supervisor") for k, v in WHO.items()},
        "form_designer_documents": "設計図書一式", "form_supervisor_documents": "設計図書一式", "form_client_kana": "カクウ タロウ",
        "form_client_postcode": "000-0000", "form_client_address": "架空県架空市架空町2-2", "form_client_phone": "000-0000-0000",
        "form_application_to": "架空確認検査機関", "form_building_other": "0", "use_code": "08010", "form_building_above": "2", "form_building_below": "0",
        "review_exception": "no", "form_building_article6_4": "no", "form_periodic_survey": "not_required", "form_periodic_fire_equipment": "no",
        "form_building_main_structure": "other", "form_building_article61": "not_applicable",
        "supply_water": "公共水道（直結）", "supply_hot_water": "電気ヒートポンプ給湯機", "supply_drainage": "公共下水道（分流）", "supply_gas": "なし"}


STAGES = {"site": site, "plan": plan, "frame": frame, "base": base, "bearing": bearing, "equipment": equipment, "specs": specs}


def main():
    names = sys.argv[1].split(",") if len(sys.argv) > 1 else list(STAGES)
    calls = [c for n in names for c in STAGES[n]()] + [call("save", {"path": "{house_d}", "replace": True})]
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).with_name("house_d_calls.json")
    out.write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(out, len(calls))


if __name__ == "__main__":
    main()
