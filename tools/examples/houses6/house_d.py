"""家 D（レーン houses6b）：寄棟の大きめの平屋に、下屋・玄関ポーチ・建物の中の車庫。敷地は南北に高低差。**すべて架空**（人・地番・調査の値も）。

    python tools/examples/houses6/house_d.py [--out calls.json]
    python tools/examples/houses3/run_cli.py <sbr_cli> tools/examples/houses6/house_d_calls.json --out <dir> --var house_d=<保存先 .sbr>

設計の考え
- 市は宮崎県宮崎市（地域のデータを引くためだけ。地番は架空）。
- 母屋 16,380×9,100（149.05 m2）の寄棟 4 寸。南東の 3,640×5,460 が車庫（建物の中、土間、シャッター）。
- 北に 3,640×1,820 の下屋（食品庫・勝手口、6.62 m2）。桁は母屋より 700 低い。
- 敷地は南（道路）が ±0、北が −1,200。建物の接する地面は南 ±0、北 −600。べた基礎の立上りを高くする。
- 車庫の土間は GL+100、1FL は GL+561。
単位は間（910）で書き、p() で mm にする。
"""
import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from house_kit import (BACK_DOOR, DOOR, ENTRANCE, FOLD, OPEN, SLIDE1, call, device, earth_floor_insulation, fan,  # noqa: E402
                       first_floor_slab, interior_materials, mado, op, other_laws, p, pipe_materials, room)
from house_c import FORM  # noqa: E402  （架空の建築士・建築主の欄は家 C と同じ）

F = "架空の例題（家 D・houses6b）の前提"
W, D = p(18), p(10)
TOP = 400
FL1 = TOP + 20 + 105 + 24 + 12
PLATE, LEAN_Z = FL1 + 3000, FL1 + 2200
HEIGHT = PLATE + D // 2 * 4 // 10
GARAGE_Z = 100
SITE = [[-3500, -6000], [20500, -6000], [20500, 16000], [-3500, 16000]]
MAIN = [[0, 0], [W, 0], [W, D], [0, D]]
LEAN = [[p(4), D], [p(8), D], [p(8), p(12)], [p(4), p(12)]]
OUT = [[0, 0], [W, 0], [W, D], [p(8), D], [p(8), p(12)], [p(4), p(12)], [p(4), D], [0, D]]
FAN = fan("第3種換気（トイレ・洗面脱衣室の排気機 計 300 m³/h）", 300, "壁付けの換気扇でダクトがほぼ無い（" + F + "）")
SWING = {"type": "swing_single", "hinge": "left", "swing": "in"}

ROOMS = [
    room("主寝室", (0, 0, 4, 5), "寝室", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("主寝室 南", "south", at=2, sill=900, fit=mado("mado-16511")), op("主寝室 西", "west", at=2.5, sill=900, fit=mado("mado-07411")),
        op("主寝室 入口", to="ホール", at=3, fit=DOOR), op("WIC 入口", to="WIC", at=1, fit=DOOR)]),
    room("LDK", (4, 0, 11, 5), "居間・食事室・台所", ch=2600, daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("LDK 南1", "south", at=6, fit=mado("terrace-16520")), op("LDK 南2", "south", at=9, fit=mado("terrace-16520")),
        op("LDK 入口", to="ホール", at=9.5, fit=DOOR)]),
    room("玄関", (11, 0, 14, 2), "玄関", openings=[
        op("玄関", "south", at=12.5, fit=ENTRANCE), op("上がり口", to="ホール", at=12.5, size=(1650, 2200), fit=OPEN)]),
    room("車庫", (14, 0, 18, 6), "自動車車庫", "closet", ch=2600, openings=[
        op("シャッター", "south", at=16, size=(2700, 2200), fit=OPEN),
        op("車庫 東", "east", at=3.5, sill=1500, fit=mado("mado-06905")),
        op("車庫 勝手口", to="ホール", at=3.5, size=(780, 2000), fit=SWING)]),
    room("ホール", [(2, 5), (11, 5), (11, 2), (14, 2), (14, 7), (11, 7), (11, 6), (2, 6)], "廊下", at=(12.5, 4)),
    room("WIC", (0, 5, 2, 8), "収納", "closet", openings=[op("WIC 西", "west", at=6.5, sill=1500, fit=mado("mado-06905"))]),
    room("浴室", (0, 8, 2, 10), "浴室", "bath", ch=2150, openings=[
        op("浴室 西", "west", at=9, sill=1100, fit=mado("mado-07407")), op("浴室 入口", to="洗面脱衣室", at=9, size=(700, 1900), fit=FOLD)]),
    room("洗面脱衣室", (2, 6, 4, 10), "洗面脱衣室", "wet", openings=[
        op("洗面 北", "north", at=3, sill=1200, fit=mado("mado-07407")), op("洗面 入口", to="ホール", at=3, fit=DOOR)]),
    room("トイレ", (4, 6, 5, 8), "便所", "wet", openings=[
        op("トイレ 入口", to="ホール", at=4.5, size=(650, 2000), fit={"type": "swing_single", "hinge": "left", "swing": "out"})]),
    room("家事室", [(5, 6), (7, 6), (7, 10), (4, 10), (4, 8), (5, 8)], "作業室", "wet", at=(6, 9), openings=[
        op("家事室 入口", to="ホール", at=6, fit=DOOR), op("食品庫 入口", to="食品庫", at=5.5, size=(780, 2000), fit=SLIDE1)]),
    room("和室", (7, 6, 10, 10), "居室", "tatami", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("和室 北", "north", at=9, sill=900, fit=mado("mado-11909")), op("和室 入口", to="ホール", at=8, size=(780, 2000), fit=SLIDE1),
        op("押入", to="押入", at=8, size=(1500, 2000), fit={"type": "sliding_double"})]),
    room("押入", (10, 6, 11, 10), "収納", "closet"),
    room("洋室1", (11, 7, 14, 10), "寝室", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("洋室1 北", "north", at=12.5, sill=900, fit=mado("mado-16511")), op("洋室1 入口", to="ホール", at=12, fit=DOOR)]),
    room("洋室2", (14, 6, 18, 10), "寝室", daylight="dwelling", vent="window", ventilation=FAN, openings=[
        op("洋室2 北", "north", at=16, sill=900, fit=mado("mado-16511")), op("洋室2 東", "east", at=8, sill=900, fit=mado("mado-07411")),
        op("洋室2 入口", to="ホール", at=6.5, size=(700, 2000), fit=SWING)]),
    room("食品庫", (4, 10, 8, 12), "収納", "closet", ch=2100, openings=[
        op("勝手口", "west", at=11, fit=BACK_DOOR), op("食品庫 北", "north", at=6, sill=1200, fit=mado("mado-06905"))]),
]
R = {r["name"]: f"$s1.rooms.{i}.id" for i, r in enumerate(ROOMS)}


def site():
    s = SITE
    return [
        call("set_project_outline", {"items": {
            "project_name": "（架空）車庫のある平屋 D 新築工事", "client": "架空 太郎", "designer": "架空 花子", "supervisor": "架空 花子",
            "address": "宮崎県宮崎市架空町1番1（架空）", "city_planning": "urbanization", "fire_zone": "article22",
            "main_use": "一戸建ての住宅", "work_kind": "new", "structure": "木造（在来軸組）", "designated_coverage": "50", "designated_far": "80",
            "building_class": "2", "architect_designed": "yes", "power_frequency": "60", "source": F, "height_limit": "10",
            "structural_review": "not_required", "energy_plan": "not_required", "start_date": "2027-04-01", "finish_date": "2027-10-31",
            "ext_foundation": "モルタル刷毛引き", "ext_soffit": "けい酸カルシウム板", "ext_fascia": "窯業系破風板", "ext_gutter": "硬質塩化ビニル 角樋",
            "form_building_above": "1", **FORM}}),
        call("set_site_boundary", {"points": s, "source": F}, save="site"),
        call("set_site_region", {"accept": ["seismic_z", "wind_v0", "energy_zone"]}, save="region"),
        call("set_site_markers", {"points": [{"point": k, "marker": "concrete"} for k in (1, 2, 3, 4)], "source": F}),
        call("set_site_road", {"start": s[0], "end": s[1], "kind": "法42条1項1号（市道・架空）", "width_m": 6.0, "frontage_m": 24.0, "surface_z": 0, "source": F}),
        call("set_site_north", {"angle": 0, "source": F, "checked_on": "2026-12-26"}),
        call("set_site_zone", {"zone": "residential", "source": F}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "none", "source": F}),
        call("set_levels", {"levels": [{"name": "GL", "elevation": 0}, {"name": "1FL", "elevation": FL1}, {"name": "桁天端", "elevation": PLATE}]}),
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "source": F}),
        call("set_district_plan", {"status": "outside", "source": {"title": "架空の確認", "checked_on": "2026-12-26"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の確認", "checked_on": "2026-12-26"}}),
    ]


FRAME = {
    "storeys": 1, "roof": "gable", "roof_pitch": 4, "foundation_top": TOP, "finish_thickness": 12, "first_floor_system": "joistless",
    "roof_sway": {"members": "nuki", "when": "over600"}, "omit_columns_in_openings": True,
    "sections": {"sill": "TIMBER-105x105", "floor_sheathing": "PLYWOOD-24", "column": "TIMBER-105x105", "through_column": "TIMBER-105x105", "eave_beam": "TIMBER-105x300",
                 "roof_beam": "TIMBER-105x300"},
}


def shape():
    return [
        call("layout_storey", {"level": "1FL", "rooms": ROOMS, "split_at": [[p(4), D], [p(8), D]], "exterior_type": "exterior_siding",
                               "interior_type": "interior_board"}, save="s1"),
        call("mitre_wall_corners", {}),
        *first_floor_slab(OUT, FL1),
        call("create_roof", {"outline": MAIN, "kind": "hip", "height": PLATE, "pitch": 4, "eave": 600}, save="roof"),
        call("create_roof", {"outline": LEAN, "kind": "shed", "fall": [0, 1], "wall_sides": [0], "height": LEAN_Z, "pitch": 1.5, "eave": 450, "gable_eave": 200}, save="lean"),
        call("set_roof_type", {"ids": ["$roof.id"], "type": "slate"}),
        call("set_roof_type", {"ids": ["$lean.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}),
        call("fit_walls_to_roof", {"roof": "$lean.id"}),
        call("flash_roof", {"id": "$lean.id"}, stop=False),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv"),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": False, "expected_revision": "$pv.revision"}, save="frame"),
        call("add_roof_part", {"roof": "$roof.id", "kind": "roof_gutter", "shape": "box", "all": True}),
        call("add_roof_part", {"roof": "$lean.id", "kind": "roof_gutter", "shape": "box", "all": True}),
        call("pin_to_grid", {}),
    ]


SAMPLES = [[-60, -60, 0], [W + 60, -60, 0], [W + 60, D + 60, -600], [p(8) + 60, D + 60, -600], [p(8) + 60, p(12) + 60, -700], [p(4) - 60, p(12) + 60, -700],
           [p(4) - 60, D + 60, -600], [-60, D + 60, -600]]


def site2():
    s = SITE
    z = [0, 0, -1200, -1200]
    return [
        call("set_site_ground", {"samples": SAMPLES, "datum": "設計GL ±0（道路の側）", "datum_z": 0, "source": "架空の現況測量図（家D）"}, save="ground"),
        call("set_site_drainage", {
            "points": [{"kind": "sewage_basin", "at": [900, 10000], "name": "汚水桝1"}, {"kind": "sewage_basin", "at": [-1200, 10000], "name": "汚水桝2"},
                       {"kind": "sewage_basin", "at": [-1200, -5000], "name": "汚水桝3"}, {"kind": "public_basin", "at": [-1200, -6400], "name": "公共ます"},
                       {"kind": "sewage_basin", "at": [3600, 10000], "name": "汚水桝4"},
                       *[{"kind": "downspout", "at": a, "name": f"竪樋{i + 1}"} for i, a in enumerate(([-150, -150], [W + 150, -150], [W + 150, D + 150], [-150, D + 150], [p(4) - 150, p(12) + 150]))],
                       {"kind": "rain_basin", "at": [-800, 11500], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [18000, 11500], "name": "雨水浸透桝2"},
                       {"kind": "rain_basin", "at": [18000, -1200], "name": "雨水浸透桝3"}, {"kind": "rain_basin", "at": [-600, -1500], "name": "雨水浸透桝4"}],
            "routes": [{"kind": "sewage", "points": [[3600, 10000], [900, 10000], [-1200, 10000], [-1200, -5000], [-1200, -6400]], "pipe": "VUφ100", "slope": "1/100"},
                       *[{"kind": "rain", "points": [a, b], "pipe": "VUφ75", "slope": "1/100"} for a, b in (
                           ([-150, D + 150], [-800, 11500]), ([p(4) - 150, p(12) + 150], [-800, 11500]), ([W + 150, D + 150], [18000, 11500]),
                           ([W + 150, -150], [18000, -1200]), ([-150, -150], [-600, -1500]))]],
            "sewers": [{"points": [[-3500, -9000], [20500, -9000]], "label": "公共下水道（汚水）VUφ200（架空）"}],
            "retaining_walls": [{"points": [s[3], s[2]], "height_mm": 600, "structure": "鉄筋コンクリート造 L型", "existing": True, "note": "北の隣地との境の内側"}],
            "rain_outlet": "敷地内浸透（雨水浸透桝 4 か所）", "disposal": "public_sewer", "source": F}),
        call("set_fire_spread_conditions", {"boundaries": [{"start": s[i], "end": s[(i + 1) % 4]} for i in (1, 2, 3)],
                                            "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": "$ground.reference_average_mm", "road": {"edge_z": 6000 * 1.25, "slope": 1.25, "width_m": 6.0, "distance_m": 20, "setback_m": 0},
                                  "north_rise_m": 5, "district": False,
                                  "boundaries": [[[*s[i], z[i]], [*s[(i + 1) % 4], z[(i + 1) % 4]]] for i in (1, 2, 3)]}),
        call("set_exterior_works", {"works": [
            {"kind": "parking", "points": [[p(14) + 200, -6000], [p(18) - 200, -6000], [p(18) - 200, -200], [p(14) + 200, -200]], "finish": "コンクリート金ごて", "cars": 1,
             "slope": "2%", "fall": [[14560, -200], [14560, -6000]]},
            {"kind": "approach", "points": [[10600, -6000], [12200, -6000], [12200, -1400], [10600, -1400]], "finish": "洗い出し"}],
            "heights": [{"at": [8000, -5500], "height_mm": 0}, {"at": [-3000, 15500], "height_mm": -1200, "existing": True},
                        {"at": [20000, 15500], "height_mm": -1200, "existing": True}], "source": F}),
        call("set_site_fences", {"none": True, "source": F}),
    ]


S, PLY = "brace_45x90", "plywood_n50_150"
BEARING = [(PLY, (i, 0), (i + 1, 0)) for i in (0, 3, 4, 7, 10)] + [(PLY, (i, 10), (i + 1, 10)) for i in (0, 1, 10, 14, 17)] \
    + [(PLY, (0, k), (0, k + 1)) for k in (0, 1, 3, 4, 7)] + [(PLY, (18, k), (18, k + 1)) for k in (0, 1, 4, 5, 6, 9)] \
    + [(PLY, (4, 12), (5, 12)), (PLY, (7, 12), (8, 12)), (PLY, (8, 10), (8, 11)), (PLY, (8, 11), (8, 12))] \
    + [(S, (4, 0), (4, 1)), (S, (4, 5), (4, 4)), (S, (11, 0), (11, 1)), (S, (14, 0), (14, 1)), (S, (14, 6), (14, 5)), (S, (11, 10), (11, 9)), (S, (7, 7), (7, 8)),
       (S, (5, 5), (6, 5)), (S, (8, 5), (7, 5)), (S, (15, 6), (16, 6)), (S, (18, 6), (17, 6))]


def structure():
    maker = "メーカーの資料の値（架空の例題）"
    parts = {"roof:slate": {"row": "roof_thick_slate"}, "wall_out:exterior_siding": {"n_m2": 200, "source": maker}, "wall_in:exterior_siding": {"n_m2": 100, "source": maker},
             "wall_out:interior_board": {"n_m2": 100, "source": maker}, "wall_in:interior_board": {"n_m2": 100, "source": maker},
             "ceiling": {"row": "ceiling_board"}, "floor": {"row": "floor_board"}}
    pine = {"row": "glulam/sym/E135-F375", "lamina": "spruce"}
    walls = [{"kind": k, "storey": 1, "from": [p(a[0]), p(a[1])], "to": [p(b[0]), p(b[1])], "verified": True} for k, a, b in BEARING]
    return [
        call("set_load_inputs", {"parts": parts}),
        call("set_structural_materials", {"items": [
            {"role": "default", "material": "すぎ", "grade": "E70 機械等級区分 JAS", "moisture": "D20", "source": F},
            {"role": "sill", "material": "ひのき", "grade": "無等級材", "moisture": "D20", "treatment": "加圧注入 K3", "source": F},
            *[{"role": q, "material": "オウシュウアカマツ集成材", "grade": "対称異等級 E135-F375", "source": F} for q in ("roof_beam", "eave_beam")]]}),
        call("set_beam_timber", {"roles": {"default": {"row": "machine/sugi/E70"}, "roof_beam": pine, "eave_beam": pine}}),
        # 庇は見付面積に入るので、壁量計算の入力より前に作る。
        call("make_porch", {"at": [p(12.5), 0], "width": 2730, "depth": 1500, "canopy": {"depth": 950, "extra": 200}, "finish": "300角タイル"}, save="porch"),
        call("structure_assist", {"brief": True}, save="sa"),
        call("set_wall_calculation", {"inputs": {
            "height_m": round((HEIGHT + 150) / 1000, 2), "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": F,
            "floors": [{"id": "1F", "name": "1階", "wind_x_m2": "$sa.suggested_wall_floors.0.wind_x_m2", "wind_y_m2": "$sa.suggested_wall_floors.0.wind_y_m2",
                        "plan": "$sa.suggested_wall_floors.0.plan", "walls_complete": True}]}}, save="wq"),
        call("add_bearing_walls", {"walls": walls, "preview": True, "brief": True}, save="bw"),
        call("add_bearing_walls", {"walls": walls, "preview": False, "expected_revision": "$bw.revision", "brief": True}, save="bwA"),
    ]


MAT = {"type": "mat", "frame": "$frame.frame", "stem_width": 150, "stem_height": 1050, "slab_thickness": 150, "edge_depth": 150,
       "rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1}, "vertical": {"bar": "D10", "pitch": 200, "hook": True},
                 "web": {"bar": "D10", "count": 4}, "slab": {"bar": "D13", "pitch": 200, "both_ways": True, "layers": 1}, "grade": "SD295", "concrete_fc": 24,
                 "slump": 18, "cover_stem": 40, "cover_base": 60, "source": F}}


def ground_works():
    return [
        call("generate_foundation", {"inputs": MAT, "preview": True}, save="fd"),
        call("generate_foundation", {"inputs": MAT, "preview": False, "expected_revision": "$fd.revision"}, save="fdA"),
        call("make_earth_floor", {"room": R["玄関"], "floor_offset": -180, "thickness": 150}, save="doma"),
        call("make_earth_floor", {"room": R["車庫"], "floor_offset": GARAGE_Z - FL1, "thickness": 150}, save="doma2"),
        call("fit_walls_to_sill", {}),
        call("set_room_finish", {"id": R["車庫"], "ratio_part": "garage", "floor": "コンクリート金ごて", "floor_base": "土間コンクリート 150"}),
        call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-11-20", "soil": "ローム（架空）", "allowable_kn_m2": 30,
                                       "basis": "架空の調査の値", "improvement": "なし", "frost_depth_mm": 0, "source": "架空の地盤調査報告書（家D）"}),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 800, "adjust_max_mm": 1200, "load_kn": 9.0, "source": F}],
                                         "use": "鋼製束（架空）"}),
        call("set_structural_specs", {
            "roofing": "化粧スレート（くぎ留め）", "frame_method": "令第46条・告示1100号", "joints": "告示1460号・N値計算",
            "wall_base": "透湿防水シート・通気胴縁 18", "decay": "土台 K3・地面から1m以内の柱等に防腐防蟻薬剤", "underfloor_vent": "packing", "packing_cm2_per_m": 75,
            "rodent_guard": True, "rafter_tie": "ひねり金物 ST-12", "water_heater": "基礎にアンカーボルト固定", "supply_pipe": "架橋ポリエチレン管",
            "drain_pipe": "VP・VU 1/50〜1/100", "floor_nailing": "N75 @150", "source": F}),
    ]


def services():
    G, a = "深形フード・防虫網", FL1 + 2200
    d = [device("exhaust_fan", p(2.4), D - 100, a, [0, 1], "壁付け 100φ（24時間換気）", flow_m3h=150, flow_source=F, outside_guard=G),
         device("exhaust_fan", 100, p(8.25), FL1 + 2000, [-1, 0], "浴室 壁付け 100φ（24時間換気）", flow_m3h=150, flow_source=F, outside_guard=G),
         device("range_hood", p(7.6), 100, FL1 + 1800, [0, -1], "150φ", hood="none", flow_m3h=300, flow_source=F, outside_guard=G),
         device("cooking_appliance", p(7.6), 400, FL1 + 850, None, "IHクッキングヒーター 5.8kW", fuel="electric", heat=5.8),
         device("exhaust_fan", p(4.5), p(7), FL1 + 2380, [0, 1], "天井扇 100φ（局所、勝手口の側の軒天へ）", flow_m3h=60, flow_source=F),
         device("floor_hatch", p(6), p(8.5), FL1, None, "600×600"), device("ceiling_hatch", p(13), p(4), FL1 + 2400, note="450×450"),
         device("water_heater", p(2.5), D + 700, -500, None, "エコキュート 370L（架空の型番）"),
         device("service_point", W + 100, 600, 3200, None, "引込み"), device("power_meter", W + 100, 900, 1700, None, ""),
         device("distribution_board", p(11.2), p(4.5), FL1 + 1900, None, "主幹 60A"),
         device("water_meter", -2800, -5500, 0, None, "20mm"), device("stop_valve", -2800, -5100, 0, None, "")]
    for x, y, ax in [(0.1, 4.25, [1, 0]), (4.4, 0.1, [0, 1]), (7.4, 9.9, [0, -1]), (11.4, 9.9, [0, -1]), (17.9, 9.3, [-1, 0])]:
        d.append(device("supply_vent", p(x), p(y), a - 200, ax, "100φ 自然給気", outside_guard=G))
    for x, y, ax in [(3, 5, [0, 1]), (9.5, 5, [0, 1]), (8, 6, [0, -1]), (12, 7, [0, -1]), (14, 6.5, [-1, 0]), (3, 6, [0, 1]), (2, 9, [-1, 0]), (4.5, 6, [0, 1])]:
        d.append(device("undercut", p(x), p(y), FL1, ax, "アンダーカット 10mm"))
    for x, y in [(2, 2.5), (8.5, 8), (12.5, 8.5), (16, 8)]:
        d.append(device("smoke_detector", p(x), p(y), FL1 + 2390, None, "煙式 天井付け", mount="ceiling"))
    d.append(device("heat_detector", p(7.6), p(2), FL1 + 2590, None, "熱式 天井付け", mount="ceiling"))
    fx = [("lidea-1616", (p(1), p(9), FL1)), ("piara-750", (p(2.4), p(7.5), FL1)), ("pf-6464", (p(3.5), p(9.5), FL1)), ("satis-s", (p(4.5), p(7.6), FL1)),
          ("sierra-wall-2250", (p(7.4), 330, FL1))]
    return [
        call("place_device", {"devices": d}, save="dev"),
        call("place_fixture", {"fixtures": [{"product": n, "position": list(q)} for n, q in fx]}, save="fx"),
        call("set_equipment", {"items": [
            {"kind": "heating_cooling", "name": "ルームエアコン", "value": "エネルギー消費効率区分（い）", "count": 5, "location": "各居室 壁付け", "control": "リモコン", "source": F},
            {"kind": "ventilation", "name": "壁付け換気扇（24時間換気）", "model": "（架空）KF-150", "value": "比消費電力 0.2 W/(m3/h)", "count": 2,
             "location": "洗面脱衣室・浴室", "control": "24時間連続運転", "source": F},
            {"kind": "hot_water", "name": "電気ヒートポンプ給湯機", "value": "年間給湯保温効率（JIS）3.3", "count": 1, "location": "屋外 北側", "control": "リモコン", "source": F},
            {"kind": "lighting", "name": "LED 照明", "value": "全室 LED", "count": 18, "location": "各室", "control": "スイッチ", "source": F}]}),
        *pipe_materials(F),
        interior_materials(F),
        call("set_fire_envelope", {"wall": "w_ho_siding", "roof": "r_noncomb", "source": F}),
        call("apply_daylight_factors", {}),
    ]


def energy():
    inside = [q for n, q in R.items() if n not in ("車庫", "押入")]  # 押入は置く物が無い（1 室でも無いと全部断られる）
    return [
        call("set_energy_route", {"route": "spec", "region": 7, "source": F}),
        call("make_ceilings", {"rooms": list(R.values())}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 95, "conductivity": 0.028,
                                "placement": "fill", "exposure": "other", "source": F}),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}]}),
        call("set_insulation", {"ids": "$s1.walls.0.ids", "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": F}),
        call("set_insulation", {"ids": "$ceil.ids", "material": "高性能グラスウール 16K", "thickness_mm": 155, "conductivity": 0.038, "position": "ceiling",
                                "placement": "fill", "source": F}),
        *earth_floor_insulation(F),
        other_laws(F),
        call("apply_room_devices", {"rooms": [{"room": q} for q in inside]}, stop=False),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        call("set_section", {"origin": [0, p(3), 0], "normal": [0, -1, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [p(5.5), 0, 0], "normal": [1, 0, 0], "name": "B-B", "drawing": True}),
    ]


STAGES = {"site": site, "shape": shape, "site2": site2, "structure": structure, "ground": ground_works, "services": services, "energy": energy}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--save-to", default="{house_d}")
    ap.add_argument("--out", default=str(Path(__file__).with_name("house_d_calls.json")))
    a = ap.parse_args()
    calls = [c for f in STAGES.values() for c in f()] + [call("save", {"path": a.save_to})]
    Path(a.out).write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(a.out, len(calls))


if __name__ == "__main__":
    main()
