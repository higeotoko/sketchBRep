"""家 Z（レーン permitread3）：2 つの用途地域にまたがる敷地に建つ、東に下屋のある 2 階建て。**すべて架空**（人・地番・調査の値も）。

    python3 docs/lanes/permitread3/house_z.py calls.json
    python3 tools/examples/houses6/review.py <sbr_cli> calls.json house_z <出す所>

- 敷地 13.5 × 12.0 m。南の道路（6 m）から 8 m までが第一種住居（60/200）、その北が第一種低層（50/100、10 m）。境の線は建物の 2 階を横切る。
- 母屋 8 × 6 間（910）の総 2 階、切妻 4 寸。東に 2 × 4 間の下屋（浴室・洗面、片流れ 2 寸）。
単位は間（910）で書き、p() で mm にする。部品は tools/examples/houses6/common.py・houses7/kit.py。
"""
import json
import sys
from pathlib import Path

T = Path(__file__).resolve().parents[3] / "tools" / "examples"
sys.path[:0] = [str(T), str(T / "houses7"), str(T / "houses6")]
from common import (CEILING, FL1, bearing, call, device, earth_floor_insulation, fan, foundation, mat, mm, other_laws, outside_districts, p, papers,  # noqa: E402
                    pipe_materials, plate)
from house_kit import DOOR, ENTRANCE, FOLD, OPEN, SLIDE1, WC_DOOR, first_floor_slab, mado, op, room, wc_marks  # noqa: E402
from kit import FORM  # noqa: E402

F = "架空（permitread3 家Z）"
FL2, PLATE = FL1 + 2950, FL1 + 2950 + 2700
OUT, UP, LEAN = mm([(0, 0), (8, 0), (8, 2), (10, 2), (10, 6), (0, 6)]), mm([(0, 0), (8, 0), (8, 6), (0, 6)]), mm([(8, 2), (10, 2), (10, 6), (8, 6)])
SITE = [[-2000, -4000], [11500, -4000], [11500, 8000], [-2000, 8000]]
FAN1 = fan("1階 第3種換気（便所の排気機 120 m³/h）", 120, f"壁付けの換気扇でダクトがほぼ無い（{F}）")
FAN2 = fan("2階 第3種換気（2階納戸の排気機 100 m³/h）", 100, f"壁付けの換気扇でダクトがほぼ無い（{F}）")
HAB = {"daylight": "dwelling", "vent": "window"}

ROOMS1 = [
    room("LDK", (0, 0, 5, 6), "居間・食堂・台所", ventilation=FAN1, **HAB, openings=[
        op("LDK 南", "south", at=2.5, fit=mado("terrace-16520")),
        op("LDK 西", "west", at=3, sill=900, fit=mado("mado-16511")), op("台所 北", "north", at=3, sill=1100, fit=mado("mado-07407")),
        op("LDK 入口", to="ホール", at=3.5, fit=DOOR)]),
    room("玄関", (5, 0, 7, 2), "玄関", openings=[
        op("玄関", "south", at=6, fit=ENTRANCE), op("上がり口", to="ホール", at=5.5, size=(700, 2200), fit=OPEN)]),
    room("玄関収納", (7, 0, 8, 2), "収納", "closet", openings=[op("玄関収納 入口", to="玄関", at=1, size=(720, 2000), fit=SLIDE1)]),
    room("ホール", [(5, 2), (6, 2), (6, 4), (8, 4), (8, 5), (5, 5)], "廊下", at=(6.5, 4.5), openings=[]),
    room("階段室", (6, 2, 8, 4), "階段", openings=[op("階段 上り口", to="ホール", at=2.5, size=(740, 2200), fit=OPEN)]),
    room("便所", (5, 5, 7, 6), "便所", "wet", openings=[
        op("便所 北", "north", at=6.5, sill=1200, fit=mado("mado-06907")), op("便所 入口", to="ホール", at=6, fit=WC_DOOR)]),
    room("物入", (7, 5, 8, 6), "収納", "closet", openings=[op("物入 入口", to="ホール", at=7.5, size=(650, 2000), fit=SLIDE1)]),
    room("洗面脱衣室", (8, 4, 10, 6), "洗面脱衣室", "wet", openings=[
        op("洗面 北", "north", at=9, sill=1200, fit=mado("mado-07407")), op("洗面 入口", to="ホール", at=4.5, size=(720, 2000), fit=SLIDE1)]),
    room("浴室", (8, 2, 10, 4), "浴室", "bath", ch=2150, openings=[
        op("浴室 東", "east", at=3, sill=1000, fit=mado("mado-07407")), op("浴室 入口", to="洗面脱衣室", at=9, size=(750, 1900), fit=FOLD)]),
]
ROOMS2 = [
    room("主寝室", (0, 0, 5, 3), "寝室", ventilation=FAN2, **HAB, openings=[
        op("主寝室 南", "south", at=2.5, sill=900, fit=mado("mado-16511")), op("主寝室 西", "west", at=1.5, sill=900, fit=mado("mado-07411")),
        op("主寝室 入口", to="2階ホール", at=2.5, fit=DOOR)]),
    room("洋室1", (0, 3, 5, 6), "寝室", ventilation=FAN2, **HAB, openings=[
        op("洋室1 北", "north", at=2.5, sill=900, fit=mado("mado-16511")), op("洋室1 西", "west", at=4, sill=900, fit=mado("mado-16511")),
        op("洋室1 入口", to="2階ホール", at=3.5, fit=DOOR)]),
    room("洋室2", (5, 0, 8, 2), "寝室", ventilation=FAN2, **HAB, openings=[
        op("洋室2 南", "south", at=6, sill=900, fit=mado("mado-16511")), op("洋室2 東", "east", at=1, sill=900, fit=mado("mado-07411")),
        op("洋室2 入口", to="2階ホール", at=5.5, size=(650, 2000), fit=SLIDE1)]),
    room("2階ホール", (5, 2, 6, 4), "廊下", openings=[]),
    room("2階階段", (6, 2, 8, 4), "階段", openings=[op("階段 下り口", to="2階ホール", at=3.5, size=(740, 2200), fit=OPEN)]),
    room("納戸", (5, 4, 8, 6), "収納", "closet", openings=[
        op("納戸 北", "north", at=6.5, sill=1300, fit=mado("mado-07407")), op("納戸 入口", to="2階ホール", at=5.5, size=(650, 2000), fit=SLIDE1)]),
]
R1 = {r["name"]: f"$s1.rooms.{i}.id" for i, r in enumerate(ROOMS1)}

FRAME = {
    "roof": "gable", "roof_pitch": 4, "foundation_top": 400, "first_floor_board": 24, "finish_thickness": 12,
    "first_floor_system": "joistless", "second_floor_system": "joistless", "omit_columns_in_openings": True,
    "sections": {"sill": "TIMBER-120x120", "floor_sheathing": "PLYWOOD-24", "column": "TIMBER-120x120", "through_column": "TIMBER-120x120",
                 "floor_beam": "TIMBER-120x300", "rim_beam": "TIMBER-120x300", "eave_beam": "TIMBER-120x240", "roof_beam": "TIMBER-120x240"},
}
P, S = "plywood_n50_150", "brace_45x90"
BEARING = [
    *[(1, P, (i, 0), (i + 1, 0)) for i in (0, 4, 7)], *[(1, P, (i, 6), (i + 1, 6)) for i in (0, 1, 4, 7)],
    *[(1, P, (0, k), (0, k + 1)) for k in (0, 1, 4, 5)], *[(1, P, (8, k), (8, k + 1)) for k in (0, 1)], *[(1, P, (10, k), (10, k + 1)) for k in (4, 5)],
    (1, S, (5, 0), (5, 1)), (1, S, (5, 6), (5, 5)), (1, S, (8, 6), (8, 5)), (1, S, (6, 4), (7, 4)), (1, S, (8, 4), (7, 4)),
    *[(2, P, (i, 0), (i + 1, 0)) for i in (0, 4, 7)], *[(2, P, (i, 6), (i + 1, 6)) for i in (0, 4, 7)],
    *[(2, P, (0, k), (0, k + 1)) for k in (0, 2, 5)], (2, S, (5, 0), (5, 1)), (2, S, (5, 6), (5, 5)), (2, S, (8, 4), (8, 5)), (2, S, (8, 3), (8, 2)),
]


def site():
    s = SITE
    return [
        call("set_project_outline", {"items": {
            **plate("Z", F), **FORM, "form_building_main_structure": "other", "form_building_article61": "not_applicable", "form_building_article21_27": "not_applicable",
            "address": "神奈川県茅ヶ崎市架空町9999番（架空）", "power_frequency": "50", "use_district": "residential_1", "designated_coverage": "60",
            "designated_far": "200", "zone_straddle": "two", "zone2_district": "low_1", "zone2_area": "54.00", "zone2_coverage": "50", "zone2_far": "100",
            "zone2_height_limit": "10", "zone2_height_district": "none", "zone_line_from": "road", "zone_line_distance": "8", "zone_line_side": "main",
            "fire_zone2": "same", "bath_floor": "unit_on_foundation"}}, stop=False),
        call("set_site_boundary", {"points": s, "source": F}, save="site"),
        call("set_site_region", {"accept": ["seismic_z", "wind_v0", "energy_zone", "snow"]}),
        call("set_site_markers", {"points": [{"point": k, "marker": "concrete"} for k in (1, 2, 3, 4)], "source": F}),
        call("set_site_road", {"start": s[0], "end": s[1], "width_m": 6, "frontage_m": 13.5, "kind": "法42条1項1号道路（市道、架空）", "surface_z": -50, "source": F}),
        call("set_site_north", {"angle": 0, "source": F, "checked_on": "2026-12-26"}),
        call("set_levels", {"levels": [{"name": "GL", "elevation": 0}, {"name": "1FL", "elevation": FL1}, {"name": "2FL", "elevation": FL2},
                                       {"name": "桁天端", "elevation": PLATE}]}),
        call("set_site_height_conditions", {"zone": "residential_1", "district": "none", "source": F}),
        call("set_site_zone", {"zone": "residential", "source": F}),
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "source": F}),
        *outside_districts(F),
    ]


def shape():
    types = {"exterior_type": "exterior_siding", "interior_type": "interior_board", "core": 120}
    x0, y0 = p(6), p(2)
    return [
        call("layout_storey", {"level": "1FL", "rooms": ROOMS1, "split_at": [[p(8), p(6)]], **types}, save="s1"),
        call("layout_storey", {"level": "2FL", "rooms": ROOMS2, **types}, save="s2"),
        *wc_marks("s1", ROOMS1), call("mitre_wall_corners", {}),
        *first_floor_slab(OUT, FL1),
        call("define_type", {"name": "2階床", "part": "floor", "thickness": 36, "layers": [
            {"name": "フローリング", "thickness": 12}, {"name": "構造用合板", "thickness": 24}]}),
        call("create_slab", {"outline": UP, "top": FL2, "thickness": 36}, save="slab2"), call("set_type_name", {"ids": ["$slab2.id"], "name": "2階床"}),
        call("create_stair", {"path": [[x0, y0 + 487.5], [x0 + 1332.5, y0 + 487.5], [x0 + 1332.5, y0 + 1332.5], [x0, y0 + 1332.5]], "base": FL1, "top": FL2,
                              "width": 845, "turns": 3, "risers": 15, "handrail": "left"}, save="stair"),
        call("open_floor_for_stair", {"stair": "$stair.id", "slabs": ["$slab2.id"]}),
        call("create_roof", {"outline": UP, "kind": "gable", "ridge": "long", "height": PLATE, "pitch": 4, "eave": 600, "gable_eave": 450}, save="roof"),
        call("create_roof", {"outline": LEAN, "kind": "shed", "height": FL2, "pitch": 2, "eave": 450, "gable_eave": 300, "fall": [1, 0], "wall_sides": [3]}, save="lean"),
        call("set_roof_type", {"ids": ["$roof.id", "$lean.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}), call("fit_walls_to_roof", {"roof": "$lean.id"}), call("flash_roof", {"id": "$lean.id"}),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv"),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": False, "expected_revision": "$pv.revision"}, save="frame"),
        call("pin_to_grid", {}),
    ]


DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [5400, 6300], "name": "No.1"}, {"kind": "sewage_basin", "at": [10300, 6300], "name": "No.2"},
        {"kind": "sewage_basin", "at": [10300, -3000], "name": "最終汚水桝"}, {"kind": "public_basin", "at": [10300, -4400], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [-1200, -1200], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [-1200, 6600], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [11000, 1000], "name": "雨水浸透桝3"},
        {"kind": "downspout", "at": [200, -150], "name": "1"}, {"kind": "downspout", "at": [200, p(6) + 150], "name": "2"},
        {"kind": "downspout", "at": [p(10) + 150, p(2) + 200], "name": "3"}],
    "routes": [
        {"kind": "sewage", "points": [[5400, 6300], [10300, 6300], [10300, -3000], [10300, -4400]], "pipe": "VUφ100", "slope": "1/50"},
        *[{"kind": "rain", "points": [a, b], "pipe": "VUφ100", "slope": "1/100"} for a, b in (
            ([200, -150], [-1200, -1200]), ([200, p(6) + 150], [-1200, 6600]), ([p(10) + 150, p(2) + 200], [11000, 1000]))]],
    "sewers": [{"points": [[-2000, -7000], [11500, -7000]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True, "rain_outlet": "敷地内浸透（雨水浸透桝 3 か所）", "source": F}


def outside():
    z = [q + [0] for q in SITE]
    return [
        call("set_site_ground", {"datum": "KBM（架空）", "source": F, "samples": [q + [0] for q in OUT], "datum_z": 0, "building": "$frame.frame",
                                 "confirm_building_placement": True}, save="ground"),
        call("set_site_drainage", DRAINAGE),
        call("set_fire_spread_conditions", {"boundaries": [{"start": z[i], "end": z[(i + 1) % 4]} for i in (1, 2, 3)], "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": 6000 * 1.25 - 50, "slope": 1.25, "width_m": 6, "distance_m": 20, "setback_m": 0},
                                  "north_rise_m": 5, "district": False, "boundaries": [[z[i], z[(i + 1) % 4]] for i in (1, 2, 3)]}),
        call("set_exterior_works", {"works": [
            {"kind": "approach", "points": [[4900, -4000], [6000, -4000], [6000, -1300], [4900, -1300]], "finish": "洗い出し", "name": "アプローチ"},
            {"kind": "parking", "points": [[-1800, -4000], [700, -4000], [700, -200], [-1800, -200]],
             "finish": "コンクリート金ごて", "cars": 1}],
            "none": ["gate", "gate_post"], "source": F}),
        call("set_site_fences", {"none": True, "source": F}),
    ]


FIXTURES = [("lidea-1616", (p(9), p(3), FL1)), ("piara-750", (p(9.5), p(5), FL1)), ("pf-6464", (p(8.5), p(5.5), FL1)),
            ("satis-s", (p(6.4), p(5.5), FL1)), ("sierra-wall-2250", (p(3), p(5.5), FL1))]


def devices():
    c2, h1, h2, s = FL2 + 2350, FL1 + 2100, FL2 + 2100, "100φ FL+2100"
    more = {"flow_source": F}
    d = [device("smoke_detector", *q, mount="ceiling") for q in ((p(2.5), p(1.5), c2), (p(2.5), p(4.5), c2), (p(6.5), p(1), c2), (p(5.5), p(3), c2))]
    d += [device("heat_detector", p(2.5), p(4.5), FL1 + 2350, mount="ceiling"),
          device("cooking_appliance", p(3.6), p(5.5), FL1 + 850, note="IHクッキングヒーター 3口（架空）", fuel="electric"),
          device("range_hood", p(3.9), p(6) - 200, h1, [0, 1], "150φ FL+2100", flow_m3h=400, **more),
          device("exhaust_fan", p(5.6), p(6) - 150, h1, [0, 1], "24h 100φ 120 m³/h", flow_m3h=120, **more),
          device("exhaust_fan", p(5.6), p(6) - 150, h2, [0, 1], "24h 100φ 100 m³/h", flow_m3h=100, **more),
          device("exhaust_fan", p(10) - 150, p(2.3), FL1 + 2000, [1, 0], "浴室 100φ 100 m³/h", flow_m3h=100, **more),
          device("floor_hatch", p(9), p(4.5), FL1, note="600×600"), device("ceiling_hatch", p(6.5), p(5), FL2 + 2400, note="450×450"),
          device("water_heater", 8600, p(6) + 700, 0, note="エコキュート（架空）"), device("water_meter", 6500, -3500, 0, note="20φ（架空）"),
          device("stop_valve", 6500, -3100, 0, note="20φ（架空）"), device("service_point", -150, p(0.5), FL2 + 2200, note="架空引込み"),
          device("power_meter", -150, p(0.5), FL1 + 1200), device("distribution_board", p(7.5), p(6) - 150, FL1 + 1900, note="主幹 60A（架空）")]
    d += [device("supply_vent", x, y, z, a, s) for x, y, z, a in (
        (150, p(0.5), h1, [1, 0]), (150, p(0.5), h2, [1, 0]), (150, p(5.5), h2, [1, 0]), (p(8) - 150, p(0.3), h2, [-1, 0]))]
    d += [device("undercut", x, y, z, a, "アンダーカット 10mm") for x, y, z, a in (
        (p(5), p(3.5), FL1, [1, 0]), (p(5.5), p(5), FL1, [0, 1]), (p(5), p(2.5), FL2, [1, 0]), (p(5), p(3.5), FL2, [1, 0]), (p(5.5), p(2), FL2, [0, 1]), (p(5.5), p(4), FL2, [0, 1]))]
    return d


def services():
    return [*papers(F, 3, 3, "浴室・便所・2階納戸"), call("place_device", {"devices": devices()}, save="dev"),
            call("place_fixture", {"fixtures": [{"product": a, "position": list(q)} for a, q in FIXTURES]}, stop=False),
            *pipe_materials(F), call("apply_daylight_factors", {})]


def ground_floor():
    return [
        *foundation(mat(F)),
        call("make_earth_floor", {"room": R1["玄関"], "floor_offset": -180, "thickness": 150}, save="doma"),
        call("fit_walls_to_sill", {}),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700, "load_kn": 9.0, "source": F}],
                                         "use": "鋼製束（架空）"}),
        call("make_porch", {"at": [p(6), 0], "width": 1820, "depth": 1200, "canopy": {"depth": 900, "extra": 300}, "finish": "300角タイル"}, save="porch"),
    ]


def strength():
    def f(i, k):
        return f"$sa.suggested_wall_floors.{i}.{k}"
    floors = [{"id": str(i + 1), "name": f"{i + 1}階", "wind_x_m2": f(i, "wind_x_m2"), "wind_y_m2": f(i, "wind_y_m2"), "plan": f(i, "plan"), "walls_complete": True}
              for i in (0, 1)]
    return [
        call("structure_assist", {"brief": True}, save="sa"),
        call("set_wall_calculation", {"inputs": {"height_m": 7.5, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": F, "floors": floors}}),
        *bearing(BEARING, F),
    ]


def comfort():
    return [
        call("set_energy_route", {"route": "spec", "region": 6, "source": F}),
        call("make_ceilings", {}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028, "placement": "fill", "source": F}),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}, {"id": "$slab2.id", "adjacent": "none"}]}),
        *[call("set_insulation", {"ids": f"${s}.walls.0.ids", "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": F})
          for s in ("s1", "s2")],
        call("set_insulation", {"ids": "$ceil.ids", **CEILING, "source": F}),
        *earth_floor_insulation(F), other_laws(F),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        call("set_section", {"origin": [0, p(4.5), 0], "normal": [0, -1, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [p(2.5), 0, 0], "normal": [1, 0, 0], "name": "B-B", "drawing": True}),
    ]


if __name__ == "__main__":
    calls = site() + shape() + outside() + services() + ground_floor() + strength() + comfort() + [call("save", {"path": "{house_z}", "replace": True})]
    Path(sys.argv[1]).write_text(json.dumps(calls, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(sys.argv[1], len(calls))
