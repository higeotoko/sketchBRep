"""家 F（レーン houses7、docs/lanes/houses7.md）：準防火地域・角地・斜めの五角形の敷地に建つ片流れの 2 階建て。
**すべて架空**（人・地番・調査の値も。区は地域のデータを引くためだけ）。

    python tools/examples/houses7/house_f.py [出す先 calls.json]
    python tools/examples/houses6/review.py <sbr_cli> tools/examples/houses7/house_f_calls.json house_f <出す所>

設計の考え
- 5,460×7,280 の総 2 階（延べ 79.49 m2）。片流れ 3 寸。南（6 m の道路の側）が高く、北が低い。
- 南は 6 m の道路から約 1.1 m、道路斜線の下。北は 5 m＋0.6 の高度地区の斜線の下。どちらも余りは少ない。
- 東は幅員 3.2 m の 2 項道路（中心から 2 m まで敷地を後退）。真北はモデルの上から 14 度。
- 外壁・軒裏は防火構造、窓は防火設備（FG-H）、玄関は防火戸。
単位は間（910）で書き、p() で mm にする。
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "houses6"))
from kit import FORM, write  # noqa: E402
from common import (CEILING, call, device, earth_floor_insulation, fan, foundation, mat, other_laws, outside_districts, p, papers,  # noqa: E402
                    pipe_materials, plate)
from house_kit import DOOR, FOLD, OPEN, SLIDE1, first_floor_slab, op, room, wc_marks  # noqa: E402

F = "架空の前提（家F・houses7）"
W, D = p(6), p(8)
FL1 = 561
FL2 = FL1 + 2800
PLATE = FL2 + 2400
PITCH = 3
OUT = [[0, 0], [W, 0], [W, D], [0, D]]
SITE = [[-1500, -1000], [8500, -1500], [9100, 8000], [4200, 10700], [-1300, 9500]]
FAN1 = fan("1階 第3種換気（洗面脱衣室の排気機 120 m³/h）", 120, f"壁付けの換気扇でダクトがほぼ無い（{F}）")
FAN2 = fan("2階 第3種換気（2階便所の排気機 120 m³/h）", 120, f"壁付けの換気扇でダクトがほぼ無い（{F}）")
HAB = {"daylight": "dwelling", "vent": "window"}
SL = (720, 2000)


def mado(code):
    return {"product": "lixil-fgh-sliding-zairai-" + code, "frame": "ブリッジ枠", "glass": 1, "grade": "網入り"}


ENTRANCE = {"product": "lixil-giesta2-fire-k2-katabiraki-9242330", "glass": 0}
ROOMS1 = [
    room("LDK", [(0, 0), (6, 0), (6, 2), (4, 2), (4, 5), (0, 5)], "居間・食事室・台所", ventilation=FAN1, at=(2, 2), **HAB, openings=[
        op("LDK 南1", "south", at=2, fit=mado("terrace-16520")), op("LDK 南2", "south", at=4.5, sill=900, fit=mado("mado-07411")),
        op("LDK 西", "west", at=1.5, sill=900, fit=mado("mado-07411")), op("台所 西", "west", at=4.5, sill=1300, fit=mado("mado-07405")),
        op("LDK 入口", to="ホール", at=3.5, fit=DOOR)]),
    room("玄関", (4, 2, 6, 4), "玄関", openings=[
        op("玄関", "east", at=3, fit=ENTRANCE), op("上がり口", to="ホール", at=5, size=(1500, 2200), fit=OPEN)]),
    room("ホール", [(4, 4), (6, 4), (6, 6), (2, 6), (2, 5), (4, 5)], "廊下", at=(5, 5), openings=[]),
    room("階段室", (4, 6, 6, 8), "階段", openings=[op("階段 上り口", to="ホール", at=4.5, size=(740, 2200), fit=OPEN)]),
    room("便所", (0, 5, 2, 6), "便所", "wet", openings=[
        op("便所 西", "west", at=5.5, sill=1300, fit=mado("mado-06007")), op("便所 入口", to="ホール", at=5.5, size=(650, 2000), fit=SLIDE1)]),
    room("浴室", (0, 6, 2, 8), "浴室", "bath", ch=2150, openings=[
        op("浴室 西", "west", at=7.5, sill=1200, fit=mado("mado-07407")), op("浴室 入口", to="洗面脱衣室", at=6.5, size=(700, 1900), fit=FOLD)]),
    room("洗面脱衣室", (2, 6, 4, 8), "洗面脱衣室", "wet", openings=[
        op("洗面 北", "north", at=3.5, sill=1300, fit=mado("mado-07407")), op("洗面 入口", to="ホール", at=3.5, size=SL, fit=SLIDE1)]),
]
ROOMS2 = [
    room("主寝室", (0, 0, 4, 4), "寝室", ventilation=FAN2, **HAB, openings=[
        op("主寝室 南", "south", at=2, sill=900, fit=mado("mado-16511")), op("主寝室 西", "west", at=2.5, sill=900, fit=mado("mado-07411")),
        op("主寝室 入口", to="2階ホール", at=3.5, size=(650, 2000), fit=SLIDE1)]),
    room("洋室", (4, 0, 6, 4), "寝室", ventilation=FAN2, **HAB, openings=[
        op("洋室 南", "south", at=4.5, sill=900, fit=mado("mado-07411")), op("洋室 東", "east", at=2.5, sill=900, fit=mado("mado-07411")),
        op("洋室 入口", to="2階ホール", at=5, fit=DOOR)]),
    room("2階ホール", (3, 4, 6, 6), "廊下", openings=[op("2階ホール 東", "east", at=5, sill=1100, fit=mado("mado-07409"))]),
    room("子供室", (0, 4, 3, 8), "寝室", ventilation=FAN2, **HAB, openings=[
        op("子供室 北", "north", at=2, sill=900, fit=mado("mado-16509")), op("子供室 西", "west", at=5.5, sill=900, fit=mado("mado-16511")),
        op("子供室 入口", to="2階ホール", at=5.4, size=SL, fit=SLIDE1)]),
    room("2階便所", (3, 6, 4, 8), "便所", "wet", openings=[
        op("2階便所 北", "north", at=3.5, sill=1300, fit=mado("mado-06005")),
        op("2階便所 入口", to="2階ホール", at=3.5, size=(650, 2000), fit={"type": "swing_single", "hinge": "left", "swing": "out"})]),
    room("2階階段", (4, 6, 6, 8), "階段", openings=[op("階段 下り口", to="2階ホール", at=5.5, size=(740, 2200), fit=OPEN)]),
]
R1 = {r["name"]: f"$s1.rooms.{i}.id" for i, r in enumerate(ROOMS1)}
R2 = {r["name"]: f"$s2.rooms.{i}.id" for i, r in enumerate(ROOMS2)}

FRAME = {
    "roof": "shed", "roof_pitch": PITCH, "ridge_axis": "x", "foundation_top": 400, "first_floor_board": 24, "finish_thickness": 12,
    "first_floor_system": "joistless", "second_floor_system": "joistless", "omit_columns_in_openings": True, "stock_length": 6000,
    "roof_sway": {"members": "nuki", "when": "over600"},
    "sections": {"sill": "TIMBER-105x105", "floor_sheathing": "PLYWOOD-24", "column": "TIMBER-105x105", "through_column": "TIMBER-105x105",
                 "floor_beam": "TIMBER-105x300", "rim_beam": "TIMBER-105x300", "eave_beam": "TIMBER-105x240", "roof_beam": "TIMBER-105x240"},
}
P, S, X = "plywood_cn50_75_9", "brace_45x90", "brace_cross_45x90"
BEARING = [
    *[(1, P, (i, 0), (i + 1, 0)) for i in (0, 3, 5)], *[(1, P, (i, 8), (i + 1, 8)) for i in (0, 1, 4, 5)],
    *[(1, P, (0, k), (0, k + 1)) for k in (0, 3, 6)], *[(1, P, (6, k), (6, k + 1)) for k in (0, 4, 5, 7)],
    *[(2, P, (i, 0), (i + 1, 0)) for i in (0, 3, 5)], *[(2, P, (i, 8), (i + 1, 8)) for i in (0, 4, 5)],
    *[(2, P, (0, k), (0, k + 1)) for k in (0, 3, 7)], *[(2, P, (6, k), (6, k + 1)) for k in (0, 3, 7)],
]


def site():
    s = SITE
    return [
        call("set_project_outline", {"items": {
            **plate("F", F), **FORM, "project_name": "架空の家 7F 新築工事", "address": "東京都世田谷区架空町一丁目2番3（架空）", "power_frequency": "50", "fire_zone": "quasi_fire",
            "other_zones": "準防火地域、第1種高度地区", "designated_coverage": "50", "designated_far": "100", "height_limit": "10",
            "form_building_article61": "other", "form_building_main_structure": "other", "form_building_article21_27": "not_applicable"}}),
        call("set_site_boundary", {"points": s, "source": F}, save="site"),
        call("set_site_region", {"accept": ["seismic_z", "energy_zone", "wind_v0", "snow"]}),
        call("set_site_markers", {"points": [{"point": k, "marker": "metal" if k in (1, 2, 3) else "concrete"} for k in range(1, 6)], "source": F}),
        call("set_site_road", {"start": s[0], "end": s[1], "width_m": 6, "frontage_m": 10.01, "kind": "法42条1項1号道路（区道、架空）", "surface_z": -50, "source": F}),
        call("set_site_road", {"start": s[1], "end": s[2], "width_m": 3.2, "frontage_m": 9.52, "kind": "法42条2項道路（区道、架空）", "surface_z": -50, "source": F,
                               "another": True}),
        call("set_site_north", {"angle": 14, "source": F, "checked_on": "2026-12-26"}),
        call("set_levels", {"levels": [{"name": "GL", "elevation": 0}, {"name": "1FL", "elevation": FL1}, {"name": "2FL", "elevation": FL2},
                                       {"name": "桁天端", "elevation": PLATE}]}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "setagaya_1", "source": F}),
        call("set_site_zone", {"zone": "residential", "source": F}),
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "corner": {"cut": "no"}, "height": {"minimum_area": "no"}, "source": F}),
        *outside_districts(F),
    ]


STAIR = [[p(5) - 400, p(6)], [p(5) - 400, p(7) + 450], [p(5) + 400, p(7) + 450], [p(5) + 400, p(6)]]


def shape():
    types = {"exterior_type": "exterior_siding", "interior_type": "interior_board", "core": 105}
    return [
        call("layout_storey", {"level": "1FL", "rooms": ROOMS1, **types}, save="s1"), call("layout_storey", {"level": "2FL", "rooms": ROOMS2, **types}, save="s2"),
        *wc_marks("s1", ROOMS1), *wc_marks("s2", ROOMS2), call("mitre_wall_corners", {}),
        *first_floor_slab(OUT, FL1),
        call("define_type", {"name": "2階床", "part": "floor", "thickness": 36, "layers": [
            {"name": "フローリング", "thickness": 12}, {"name": "構造用合板", "thickness": 24}]}),
        call("create_slab", {"outline": OUT, "top": FL2, "thickness": 36}, save="slab2"), call("set_type_name", {"ids": ["$slab2.id"], "name": "2階床"}),
        call("create_stair", {"path": STAIR, "base": FL1, "top": FL2, "width": 800, "turns": 3, "risers": 15, "handrail": "left"}, save="stair"),
        call("open_floor_for_stair", {"stair": "$stair.id", "slabs": ["$slab2.id"]}),
        call("create_roof", {"outline": OUT, "kind": "shed", "height": PLATE, "pitch": PITCH, "eave": 300, "gable_eave": 300, "fall": [0, 1]}, save="roof"),
        call("set_roof_type", {"ids": ["$roof.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv"),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": False, "expected_revision": "$pv.revision"}, save="frame"),
        call("pin_to_grid", {}),
    ]


DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [-600, 6900], "name": "No.1"}, {"kind": "sewage_basin", "at": [-600, 5000], "name": "No.2"},
        {"kind": "sewage_basin", "at": [-600, -500], "name": "最終汚水桝"}, {"kind": "public_basin", "at": [-600, -1500], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [6100, -400], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [6200, 7800], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [-700, 8200], "name": "雨水浸透桝3"},
        {"kind": "downspout", "at": [W + 120, D + 120], "name": "1"}, {"kind": "downspout", "at": [-120, D + 120], "name": "2"}],
    "routes": [
        {"kind": "sewage", "points": [[-600, 6900], [-600, 5000], [-600, -500], [-600, -1500]], "pipe": "VUφ100", "slope": "1/50"},
        *[{"kind": "rain", "points": [a, b], "pipe": "VUφ100", "slope": "1/100"} for a, b in (
            ([W + 120, D + 120], [6200, 7800]), ([-120, D + 120], [-700, 8200]))]],
    "sewers": [{"points": [[-3000, -4300], [10000, -4900]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True, "rain_outlet": "敷地内浸透（雨水浸透桝 3 か所）", "source": F}


def outside():
    z = [q + [0] for q in SITE]
    return [
        call("set_site_ground", {"datum": "KBM（架空）", "source": F, "samples": [q + [0] for q in OUT], "datum_z": 0, "building": "$frame.frame",
                                 "confirm_building_placement": True}, save="ground"),
        call("set_site_drainage", DRAINAGE),
        call("set_fire_spread_conditions", {"boundaries": [{"start": z[i], "end": z[(i + 1) % 5]} for i in (2, 3, 4)], "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": -50 + 6000 * 1.25, "slope": 1.25, "width_m": 6, "distance_m": 20, "setback_m": 0},
                                  "roads": [{"road": 2, "road_z": -50}], "north_rise_m": 5, "district": True, "single_north_road": False,
                                  "boundaries": [[z[i], z[(i + 1) % 5]] for i in (2, 3, 4)]}),
        call("set_exterior_works", {"works": [
            {"kind": "parking", "points": [[5900, -1200], [8200, -1200], [8200, 1500], [5900, 1500]], "finish": "コンクリート金ごて", "cars": 1},
            {"kind": "approach", "points": [[6700, 2200], [8300, 2200], [8300, 3300], [6700, 3300]], "finish": "洗い出し", "name": "アプローチ"}],
            "none": ["gate", "gate_post"], "source": F}),
        call("set_site_fences", {"none": True, "source": F}),
    ]


FIXTURES = [("lidea-1616", (p(1), p(7), FL1)), ("piara-750", (p(2.4), p(7.4), FL1)), ("pf-6464", (p(3.5), p(7.5), FL1)),
            ("satis-s", (p(0.5), p(5.5), FL1)), ("satis-s", (p(3.5), p(7.4), FL2)), ("sierra-wall-2250", (350, p(3.6), FL1))]


def devices():
    c1, c2, h1, h2, s = FL1 + 2350, FL2 + 2350, FL1 + 2100, FL2 + 2100, "100φ FL+2100 防火ダンパー付（架空）"
    more = {"flow_source": F}
    d = [device("smoke_detector", *q, mount="ceiling") for q in ((p(2), p(2.5), c2), (p(5), p(1.5), c2), (p(1.5), p(6.5), c2), (p(4.5), p(5), c2))]
    d += [device("heat_detector", p(1.8), p(3.6), c1, mount="ceiling"),
          device("cooking_appliance", 400, p(3.6), FL1 + 850, note="IHクッキングヒーター 3口（架空）", fuel="electric"),
          device("range_hood", 300, p(3.6), h1, [-1, 0], "150φ FL+2100 防火ダンパー付（架空）", flow_m3h=400, **more),
          device("exhaust_fan", p(2.6), D - 150, h1, [0, 1], "24h 100φ 120 m³/h 防火ダンパー付（架空）", flow_m3h=120, **more),
          device("exhaust_fan", 150, p(6.4), FL1 + 2000, [-1, 0], "浴室 100φ 100 m³/h 防火ダンパー付（架空）", flow_m3h=100, **more),
          device("exhaust_fan", 150, p(5.2), h1, [-1, 0], "便所 100φ 60 m³/h 防火ダンパー付（架空）", flow_m3h=60, **more),
          device("exhaust_fan", p(3.2), D - 150, h2, [0, 1], "24h 100φ 120 m³/h 防火ダンパー付（架空）", flow_m3h=120, **more),
          device("floor_hatch", p(3), p(6.6), FL1, note="600×600"), device("ceiling_hatch", p(5.4), p(4.6), FL2 + 2400, note="450×450"),
          device("ceiling_hatch", p(3), p(6.6), FL1 + 2400, note="450×450"),
          device("water_heater", 1500, D + 500, 0, note="エコキュート（架空）"), device("water_meter", 200, -700, 0, note="20φ（架空）"),
          device("stop_valve", 500, -700, 0, note="20φ（架空）"), device("service_point", W + 200, p(5), FL2 + 2200, note="架空引込み"),
          device("power_meter", W + 150, p(4.6), FL1 + 1200), device("distribution_board", p(4) + 100, p(4.8), FL1 + 1900, note="主幹 60A（架空）")]
    d += [device("supply_vent", x, y, z, a, s) for x, y, z, a in (
        (p(3.5), 150, h1, [0, 1]), (p(0.5), 150, h2, [0, 1]), (W - 150, p(0.6), h2, [-1, 0]), (150, p(7.4), h2, [1, 0]))]
    d += [device("undercut", x, y, z, a, "アンダーカット 10mm") for x, y, z, a in (
        (p(3.5), p(5), FL1, [0, 1]), (p(2), p(5.5), FL1, [-1, 0]), (p(3.5), p(6), FL1, [0, 1]), (p(3.5), p(4), FL2, [0, 1]), (p(5), p(4), FL2, [0, 1]),
        (p(3), p(5.4), FL2, [1, 0]), (p(3.5), p(6), FL2, [0, 1]))]
    return d


def services():
    return [*papers(F, 4, 4, "浴室・便所・洗面脱衣室・2階便所"), call("place_device", {"devices": devices()}, save="dev"),
            call("place_fixture", {"fixtures": [{"product": a, "position": list(q)} for a, q in FIXTURES]}),
            *pipe_materials(F), call("apply_daylight_factors", {})]


def ground_floor():
    return [
        *foundation(mat(F)),
        call("make_earth_floor", {"room": R1["玄関"], "floor_offset": -180, "thickness": 150}, save="doma"),
        call("fit_walls_to_sill", {}),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700, "load_kn": 9.0, "source": F}],
                                         "use": "鋼製束（架空）"}),
        call("make_porch", {"at": [W, p(3)], "width": 1500, "depth": 1000, "canopy": {"depth": 700, "extra": 200}, "finish": "300角タイル"}, save="porch"),
        # LDK の南の掃き出し窓には外の段を付けない（段 3 つの出 1.2 m が、南の道路境界線を越える）
    ]


def strength():
    def f(i, k):
        return f"$sa.suggested_wall_floors.{i}.{k}"
    floors = [{"id": f"{i + 1}F", "name": f"{i + 1}階", "wind_x_m2": f(i, "wind_x_m2"), "wind_y_m2": f(i, "wind_y_m2"), "plan": f(i, "plan"), "walls_complete": True}
              for i in (0, 1)]
    walls = [{"kind": k, "storey": n, "from": [p(a[0]), p(a[1])], "to": [p(b[0]), p(b[1])], "verified": True} for n, k, a, b in BEARING]
    return [
        call("structure_assist", {"brief": True}, save="sa"),
        call("set_wall_calculation", {"inputs": {"height_m": 8.2, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": F, "floors": floors}}),
        call("add_bearing_walls", {"walls": walls, "preview": True, "brief": True}, save="bw"),
        call("add_bearing_walls", {"walls": walls, "preview": False, "expected_revision": "$bw.revision", "brief": True}, save="bwA"),
    ]


def comfort():
    return [
        call("set_energy_route", {"route": "spec", "region": 6, "source": F}),
        call("make_ceilings", {"rooms": list(R1.values())}, save="ceil1"), call("make_ceilings", {"rooms": list(R2.values())}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028, "placement": "fill", "source": F}),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}, {"id": "$slab2.id", "adjacent": "none"}]}),
        *[call("set_insulation", {"ids": f"${s}.walls.0.ids", "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": F})
          for s in ("s1", "s2")],
        call("set_insulation", {"ids": "$ceil.ids", **CEILING, "source": F}),
        *earth_floor_insulation(F), other_laws(F),
        call("apply_room_devices", {"rooms": [{"room": v} for d in (R1, R2) for v in d.values()]}, stop=False),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        call("set_section", {"origin": [p(2.4), 0, 0], "normal": [1, 0, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [0, p(5.4), 0], "normal": [0, -1, 0], "name": "B-B", "drawing": True}),
    ]


def build():
    return site() + shape() + outside() + services() + ground_floor() + strength() + comfort()


if __name__ == "__main__":
    write("house_f", build())
