"""家 C（レーン houses6b）：多雪区域に建つ、10 寸勾配の切妻の総 2 階。**すべて架空**（人・地番・調査の値も）。

    python tools/examples/houses6/house_c.py [--out calls.json]
    python tools/examples/houses3/run_cli.py <sbr_cli> tools/examples/houses6/house_c_calls.json --out <dir> --var house_c=<保存先 .sbr>

設計の考え
- 市は山形県新庄市（地域のデータを引くためだけ。地番は架空）。垂直積雪量はアプリの地域のデータの値を確定して使う。
- 9,100×6,370 の総 2 階（延べ 115.94 m2）。切妻 10 寸、棟は X 方向で、通りの半分（Y=3,185）に乗る。軒の出 600・けらば 450。
- 布基礎。凍結深度 700 mm は、人の入力（架空の値と架空の出典）。底盤の下端を GL-750 まで下げる。
- 断熱：壁 120 充填、天井 300、床 大引間 100、開口部は熱貫流率を製品の値（架空）で入れる。
- 屋根の雪止めを軒の全部に付ける。道路（南）へ雪を落とさない。
単位は間（910）で書き、p() で mm にする。
"""
import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from house_kit import (DOOR, ENTRANCE, FOLD, OPEN, SLIDE1, WC_DOOR, call, device, earth_floor_insulation, fan,  # noqa: E402
                       first_floor_slab, interior_materials, mado, op, other_laws, p, pipe_materials, room, wc_marks)

F = "架空の例題（家 C・houses6b）の前提"
W, D = p(10), p(7)
TOP = 500                          # 基礎天端（GL から）
FL1 = TOP + 20 + 120 + 24 + 12     # パッキン 20＋土台 120＋合板 24＋仕上げ 12
FL2 = FL1 + 2900
PLATE = FL2 + 2700
PITCH = 10
HEIGHT = PLATE + D // 2 * PITCH // 10
FROST = 700
SITE = [[-3000, -5000], [14000, -5000], [14000, 10500], [-3000, 10500]]
OUT = [[0, 0], [W, 0], [W, D], [0, D]]
FAN1 = fan("1階 第3種換気（洗面脱衣室の排気機 150 m³/h）", 150, "壁付けの換気扇でダクトがほぼ無い（" + F + "）")
FAN2 = fan("2階 第3種換気（トイレの排気機 120 m³/h）", 120, "壁付けの換気扇でダクトがほぼ無い（" + F + "）")

ROOMS1 = [
    room("LDK", (0, 0, 6, 4), "居間・食事室・台所", daylight="dwelling", vent="window", ventilation=FAN1, openings=[
        op("LDK 南1", "south", at=2, sill=900, fit=mado("mado-16511")), op("LDK 南2", "south", at=4.5, sill=900, fit=mado("mado-07411")),
        op("LDK 西", "west", at=2.5, sill=1100, fit=mado("mado-07409")),
        op("LDK 入口", to="ホール", at=4.5, fit=DOOR), op("食品庫 入口", to="食品庫", at=1, size=(780, 2000), fit=SLIDE1)]),
    room("玄関", (6, 0, 8, 2), "玄関", openings=[
        op("玄関", "south", at=7, fit=ENTRANCE), op("上がり口", to="ホール", at=7, size=(1500, 2200), fit=OPEN)]),
    room("ホール", [(6, 2), (8, 2), (8, 5), (2, 5), (2, 4), (6, 4)], "廊下", at=(7, 3)),
    room("食品庫", (0, 4, 2, 5), "収納", "closet"),
    room("和室", (8, 0, 10, 4), "居室", "tatami", daylight="dwelling", vent="window", ventilation=FAN1, openings=[
        op("和室 南", "south", at=8.5, sill=900, fit=mado("mado-07411")), op("和室 東", "east", at=2.5, sill=900, fit=mado("mado-07411")),
        op("和室 入口", to="ホール", at=3.5, size=(700, 2000), fit=SLIDE1), op("押入", to="押入", at=9, size=(1500, 2000), fit={"type": "sliding_double"})]),
    room("押入", (8, 4, 10, 5), "収納", "closet"),
    room("浴室", (0, 5, 2, 7), "浴室", "bath", ch=2150, openings=[
        op("浴室 北", "north", at=0.7, sill=1100, fit=mado("mado-07407")), op("浴室 入口", to="洗面脱衣室", at=6, size=(700, 1900), fit=FOLD)]),
    room("洗面脱衣室", (2, 5, 4, 7), "洗面脱衣室", "wet", openings=[
        op("洗面 北", "north", at=2.5, sill=1200, fit=mado("mado-07407")), op("洗面 入口", to="ホール", at=3.5, size=(700, 2000), fit=SLIDE1)]),
    room("トイレ", (4, 5, 5, 7), "便所", "wet", openings=[
        op("トイレ 北", "north", at=4.5, sill=1300, fit=mado("mado-06907")), op("トイレ 入口", to="ホール", at=4.5, size=(650, 2000), fit={"type": "swing_single", "hinge": "left", "swing": "out"})]),
    room("階段室", (5, 5, 7, 7), "階段", openings=[op("階段 上り口", to="ホール", at=5.5, size=(750, 2200), fit=OPEN)]),
    room("納戸", (7, 5, 10, 7), "収納", "closet", openings=[
        op("納戸 東", "east", at=6.5, sill=1500, fit=mado("mado-06905")), op("納戸 入口", to="ホール", at=7.5, size=(700, 2000), fit=SLIDE1)]),
]
ROOMS2 = [
    room("主寝室", (0, 0, 4, 4), "寝室", daylight="dwelling", vent="window", ventilation=FAN2, openings=[
        op("主寝室 南", "south", at=2, sill=900, fit=mado("mado-16511")), op("主寝室 西", "west", at=2.5, sill=900, fit=mado("mado-07411")),
        op("主寝室 入口", to="2階ホール", at=3, fit=DOOR), op("WIC 入口", to="WIC", at=1, fit=DOOR)]),
    room("子供室1", (4, 0, 7, 4), "寝室", daylight="dwelling", vent="window", ventilation=FAN2, openings=[
        op("子供室1 南", "south", at=6, sill=900, fit=mado("mado-16511")), op("子供室1 入口", to="2階ホール", at=5, fit=DOOR)]),
    room("子供室2", (7, 0, 10, 4), "寝室", daylight="dwelling", vent="window", ventilation=FAN2, openings=[
        op("子供室2 南", "south", at=9, sill=900, fit=mado("mado-16511")), op("子供室2 東", "east", at=2.5, sill=900, fit=mado("mado-07411")),
        op("子供室2 入口", to="2階ホール", at=7.5, size=(700, 2000), fit={"type": "swing_single", "hinge": "left", "swing": "in"})]),
    room("2階ホール", (2, 4, 8, 5), "廊下"),
    room("WIC", (0, 4, 2, 7), "収納", "closet", openings=[op("WIC 西", "west", at=5.5, sill=1500, fit=mado("mado-06905"))]),
    room("2階納戸", (2, 5, 4, 7), "収納", "closet", openings=[
        op("2階納戸 北", "north", at=2.5, sill=1500, fit=mado("mado-06905")), op("2階納戸 入口", to="2階ホール", at=3.5, size=(700, 2000), fit=SLIDE1)]),
    room("2階トイレ", (4, 5, 5, 7), "便所", "wet", openings=[
        op("2階トイレ 北", "north", at=4.5, sill=1200, fit=mado("mado-06907")),
        op("2階トイレ 入口", to="2階ホール", at=4.5, size=(650, 2000), fit={"type": "swing_single", "hinge": "left", "swing": "out"})]),
    room("2階階段", (5, 5, 7, 7), "階段", openings=[op("階段 下り口", to="2階ホール", at=6.5, size=(750, 2200), fit=OPEN)]),
    room("書庫", [(8, 4), (10, 4), (10, 7), (7, 7), (7, 5), (8, 5)], "収納", "closet", at=(9, 6), openings=[
        op("書庫 東", "east", at=5.5, sill=1200, fit=mado("mado-07407")), op("書庫 入口", to="2階ホール", at=7.5, size=(700, 2000), fit=SLIDE1)]),
]
R1 = {r["name"]: f"$s1.rooms.{i}.id" for i, r in enumerate(ROOMS1)}
R2 = {r["name"]: f"$s2.rooms.{i}.id" for i, r in enumerate(ROOMS2)}

WHO = {"name": "架空 花子", "grade": "second", "authority": "架空県知事", "number": "架空-0001", "office": "架空設計事務所", "office_grade": "second",
       "office_prefecture": "架空県", "office_number": "架空-0002", "postcode": "000-0000", "address": "架空県架空市架空町1-1", "phone": "000-0000-0000"}
FORM = {**{f"form_{who}_{k}": v for who in ("designer", "supervisor") for k, v in WHO.items()},
        "form_designer_documents": "設計図書一式", "form_supervisor_documents": "設計図書一式", "form_client_kana": "カクウ タロウ",
        "form_client_postcode": "000-0000", "form_client_address": "架空県架空市架空町2-2", "form_client_phone": "000-0000-0000",
        "form_application_to": "架空確認検査機関", "form_building_other": "0", "use_code": "08010", "form_building_below": "0",
        "review_exception": "no", "form_building_article6_4": "no", "form_periodic_survey": "not_required", "form_periodic_fire_equipment": "no",
        "form_building_main_structure": "other", "form_building_article61": "not_applicable", "form_building_toilet": "flush",
        "form_building_article21_27": "not_applicable", "form_building_special_ceiling": "no", "form_slant_exception": "no", "wall_setback": "none",
        "structural_method": "specification", "supply_water": "公共水道（直結）", "supply_hot_water": "電気ヒートポンプ給湯機",
        "supply_drainage": "公共下水道（分流）", "supply_gas": "なし"}


def site():
    s = SITE
    return [
        call("set_project_outline", {"items": {
            "project_name": "（架空）雪国の家 C 新築工事", "client": "架空 太郎", "designer": "架空 花子", "supervisor": "架空 花子",
            "address": "山形県新庄市架空町一丁目1番1（架空）", "city_planning": "urbanization", "fire_zone": "article22",
            "main_use": "一戸建ての住宅", "work_kind": "new", "structure": "木造（在来軸組）", "designated_coverage": "60", "designated_far": "200",
            "building_class": "2", "architect_designed": "yes", "power_frequency": "50", "source": F,
            "structural_review": "not_required", "energy_plan": "not_required", "start_date": "2027-05-01", "finish_date": "2027-11-30",
            "ext_foundation": "モルタル刷毛引き", "ext_soffit": "けい酸カルシウム板", "ext_fascia": "窯業系破風板", "ext_gutter": "なし（落雪・凍結のため）",
            "form_building_above": "2", **FORM}}),
        call("set_site_boundary", {"points": s, "source": F}, save="site"),
        call("set_site_region", {"accept": ["seismic_z", "wind_v0", "energy_zone", "snow"]}, save="region"),
        call("set_site_markers", {"points": [{"point": k, "marker": "concrete"} for k in (1, 2, 3, 4)], "source": F}),
        call("set_site_road", {"start": s[0], "end": s[1], "kind": "法42条1項1号（市道・架空）", "width_m": 6.0, "frontage_m": 17.0, "surface_z": 0, "source": F}),
        call("set_site_north", {"angle": 0, "source": F, "checked_on": "2026-12-26"}),
        call("set_site_zone", {"zone": "residential", "source": F}),
        call("set_site_height_conditions", {"zone": "residential_1", "district": "none", "source": F}),
        call("set_levels", {"levels": [{"name": "GL", "elevation": 0}, {"name": "1FL", "elevation": FL1}, {"name": "2FL", "elevation": FL2},
                                       {"name": "桁天端", "elevation": PLATE}]}),
        call("set_site_ordinance", {"flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "source": F}),
        call("set_district_plan", {"status": "outside", "source": {"title": "架空の確認", "checked_on": "2026-12-26"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の確認", "checked_on": "2026-12-26"}}),
    ]


FRAME = {
    "roof": "gable", "roof_pitch": PITCH, "ridge_axis": "x", "eave_projection": 600, "gable_projection": 450, "foundation_top": TOP,
    "finish_thickness": 12, "first_floor_system": "joistless", "second_floor_system": "joistless",
    "roof_sway": {"members": "nuki", "when": "over600"}, "omit_columns_in_openings": True,
    "sections": {"sill": "TIMBER-120x120", "floor_sheathing": "PLYWOOD-24", "column": "TIMBER-120x120", "through_column": "TIMBER-120x120", "floor_beam": "TIMBER-120x300",
                 "rim_beam": "TIMBER-120x300", "eave_beam": "TIMBER-120x300", "roof_beam": "TIMBER-120x300"},
}


def shape():
    y1, y2, x1, x2 = p(5), 5878.75, 5041.25, 5878.75
    return [
        call("layout_storey", {"level": "1FL", "rooms": ROOMS1, "exterior_type": "exterior_siding", "interior_type": "interior_board", "core": 120}, save="s1"),
        call("layout_storey", {"level": "2FL", "rooms": ROOMS2, "exterior_type": "exterior_siding", "interior_type": "interior_board", "core": 120}, save="s2"),
        *wc_marks("s1", ROOMS1), *wc_marks("s2", ROOMS2),
        *first_floor_slab(OUT, FL1),
        call("define_type", {"name": "2階床", "part": "floor", "thickness": 36, "layers": [
            {"name": "フローリング", "thickness": 12}, {"name": "構造用合板", "thickness": 24}]}),
        call("create_slab", {"outline": OUT, "top": FL2, "thickness": 36}, save="slab2"),
        call("set_type_name", {"ids": ["$slab2.id"], "name": "2階床"}),
        call("create_stair", {"path": [[x1, y1], [x1, y2], [x2, y2], [x2, y1]], "base": FL1, "top": FL2, "width": 837.5, "turns": 3, "risers": 15,
                              "handrail": "left"}, save="stair"),
        call("open_floor_for_stair", {"stair": "$stair.id", "slabs": ["$slab2.id"]}),
        call("create_roof", {"outline": OUT, "kind": "gable", "ridge": "long", "height": PLATE, "pitch": PITCH, "eave": 600, "gable_eave": 450}, save="roof"),
        call("set_roof_type", {"ids": ["$roof.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv"),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": False, "expected_revision": "$pv.revision"}, save="frame"),
        call("add_roof_part", {"roof": "$roof.id", "kind": "snow_guard", "all": True}, save="guards"),
        call("pin_to_grid", {}),
    ]


def site2():
    s = SITE
    return [
        call("set_site_ground", {"samples": [q + [0] for q in OUT], "datum": "設計GL ±0（KBM、架空）", "datum_z": 0, "source": "架空の高低測量（家C）"}, save="ground"),
        call("set_site_drainage", {
            "points": [{"kind": "sewage_basin", "at": [900, 7200], "name": "汚水桝1"}, {"kind": "sewage_basin", "at": [4100, 7200], "name": "汚水桝2"},
                       {"kind": "sewage_basin", "at": [10300, 7200], "name": "汚水桝3"}, {"kind": "sewage_basin", "at": [10300, -4300], "name": "汚水桝4"},
                       {"kind": "public_basin", "at": [10300, -5400], "name": "公共ます"},
                       {"kind": "rain_basin", "at": [-1200, -1200], "name": "雨水桝1"}, {"kind": "rain_basin", "at": [-1200, 7600], "name": "雨水桝2"}],
            "routes": [{"kind": "sewage", "points": [[900, 7200], [4100, 7200], [10300, 7200], [10300, -4300], [10300, -5400]], "pipe": "VUφ100", "slope": "1/100"},
                       {"kind": "rain", "points": [[-1200, 7600], [-1200, -1200], [-1200, -5000]], "pipe": "VUφ100", "slope": "1/100"}],
            "sewers": [{"points": [[-3000, -8000], [14000, -8000]], "label": "公共下水道（汚水）VUφ200（架空）"}],
            "rain_outlet": "道路側溝", "disposal": "public_sewer", "no_retaining_wall": True, "source": F}),
        call("set_fire_spread_conditions", {"boundaries": [{"start": s[i], "end": s[(i + 1) % 4]} for i in (1, 2, 3)],
                                            "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": 6000 * 1.25, "slope": 1.25, "width_m": 6.0, "distance_m": 20, "setback_m": 0},
                                  "district": False, "boundaries": [[[*s[i], 0], [*s[(i + 1) % 4], 0]] for i in (1, 2, 3)]}),
        call("set_exterior_works", {"works": [
            {"kind": "parking", "points": [[11000, -5000], [13600, -5000], [13600, 500], [11000, 500]], "finish": "コンクリート金ごて", "cars": 1, "slope": "2%",
             "fall": [[12300, 500], [12300, -5000]]},
            {"kind": "approach", "points": [[5700, -5000], [7000, -5000], [7000, -1300], [5700, -1300]], "finish": "洗い出し"}], "source": F}),
        call("set_site_fences", {"none": True, "source": F}),
    ]


S, PLY = "brace_45x90", "plywood_cn50_75_9"
BEARING1 = [(PLY, (i, 0), (i + 1, 0)) for i in (0, 3, 5, 9)] + [(PLY, (i, 7), (i + 1, 7)) for i in (3, 5, 6, 8, 9)] \
    + [(PLY, (0, k), (0, k + 1)) for k in (0, 1, 3, 4, 5)] + [(PLY, (10, k), (10, k + 1)) for k in (0, 1, 3, 4, 5)] \
    + [(S, (6, 0), (6, 1)), (S, (6, 2), (6, 1)), (S, (8, 0), (8, 1)), (S, (4, 7), (4, 6)), (S, (5, 5), (5, 6)), (S, (7, 7), (7, 6))]
BEARING2 = [(PLY, (i, 0), (i + 1, 0)) for i in (0, 3, 4, 7)] + [(PLY, (i, 7), (i + 1, 7)) for i in (0, 1, 3, 7, 9)] \
    + [(PLY, (0, k), (0, k + 1)) for k in (0, 1, 4, 6)] + [(PLY, (10, k), (10, k + 1)) for k in (0, 1, 3, 6)]


def bearing_calls():
    walls = [{"kind": k, "storey": n, "from": [p(a[0]), p(a[1])], "to": [p(b[0]), p(b[1])], "verified": True}
             for n, rows in ((1, BEARING1), (2, BEARING2)) for k, a, b in rows]
    return [call("add_bearing_walls", {"walls": walls, "preview": True, "brief": True}, save="bw"),
            call("add_bearing_walls", {"walls": walls, "preview": False, "expected_revision": "$bw.revision", "brief": True}, save="bwA")]


def structure():
    maker = "メーカーの資料の値（架空の例題）"
    parts = {"wall_out:exterior_siding": {"n_m2": 200, "source": maker}, "wall_in:exterior_siding": {"n_m2": 100, "source": maker},
             "wall_out:interior_board": {"n_m2": 100, "source": maker}, "wall_in:interior_board": {"n_m2": 100, "source": maker},
             "ceiling": {"row": "ceiling_board"}, "floor": {"row": "floor_board"}, "floor_upper": {"row": "floor_board"}}
    pine = {"row": "glulam/sym/E135-F375", "lamina": "spruce"}
    return [
        call("set_load_inputs", {"parts": parts}),
        call("set_structural_materials", {"items": [
            {"role": "default", "material": "すぎ", "grade": "E70 機械等級区分 JAS", "moisture": "D20", "source": F},
            {"role": "sill", "material": "ひのき", "grade": "無等級材", "moisture": "D20", "treatment": "加圧注入 K3", "source": F},
            *[{"role": q, "material": "オウシュウアカマツ集成材", "grade": "対称異等級 E135-F375", "source": F} for q in ("floor_beam", "rim_beam", "roof_beam", "eave_beam")]]}),
        call("set_beam_timber", {"roles": {"default": {"row": "machine/sugi/E70"}, **{q: pine for q in ("floor_beam", "rim_beam", "roof_beam", "eave_beam")}}}),
        # 積雪：単位荷重は山形県の公式の文書（細則 第16条の2 の案内、令和8年1月5日。2026-12-26 に読んだ）の値。垂直積雪量は同じ文書の新庄市の行。
        call("set_member_check", {"snow": {"region": "heavy", "depth_cm": 200, "unit_n_m2_cm": 30,
                                           "source": "山形県建築基準法施行細則 第16条の2（県の案内 令和8年1月5日）：新庄市 2 m、30 N/m2/cm 以上"}}),
        # 庇は見付面積に入るので、壁量計算の入力より前に作る。
        call("make_porch", {"at": [p(7), 0], "width": 1820, "depth": 1200, "canopy": {"depth": 900, "extra": 300}, "finish": "300角タイル"}, save="porch"),
        call("structure_assist", {"brief": True}, save="sa"),
        call("set_wall_calculation", {"inputs": {
            "height_m": round((HEIGHT + 150) / 1000, 2), "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": F,
            "floors": [{"id": f"{n}F", "name": f"{n}階", "wind_x_m2": f"$sa.suggested_wall_floors.{n - 1}.wind_x_m2",
                        "wind_y_m2": f"$sa.suggested_wall_floors.{n - 1}.wind_y_m2", "plan": f"$sa.suggested_wall_floors.{n - 1}.plan", "walls_complete": True}
                       for n in (1, 2)]}}, save="wq"),
        *bearing_calls(),
    ]


STRIP = {"type": "strip", "frame": "$frame.frame", "stem_width": 150, "stem_height": TOP + 750 - 150, "footing_width": 600, "footing_thickness": 150,
         "damp_proof_thickness": 60, "damp_proof_top_z": 60,
         "rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1}, "vertical": {"bar": "D10", "pitch": 200, "hook": True},
                   "web": {"bar": "D10", "count": 4}, "footing": {"bar": "D10", "pitch": 200}, "footing_edge": {"bar": "D10"}, "grade": "SD295",
                   "concrete_fc": 24, "slump": 18, "cover_stem": 40, "cover_base": 60, "source": F}}


def ground_works():
    return [
        call("generate_foundation", {"inputs": STRIP, "preview": True}, save="fd"),
        call("generate_foundation", {"inputs": STRIP, "preview": False, "expected_revision": "$fd.revision"}, save="fdA"),
        call("make_earth_floor", {"room": R1["玄関"], "floor_offset": -180, "thickness": 150}, save="doma"),
        call("fit_walls_to_sill", {}),
        call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-11-20", "soil": "砂質土（架空）", "allowable_kn_m2": 50,
                                       "basis": "架空の調査の値", "improvement": "なし", "frost_depth_mm": FROST, "source": "架空の凍結深度の資料（家C）と架空の地盤調査報告書"}),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 300, "adjust_max_mm": 1300, "load_kn": 9.0, "source": F}],
                                         "use": "鋼製束（架空）"}),
        call("set_structural_specs", {
            "roofing": "ガルバリウム鋼板 立平葺き", "frame_method": "令第46条・告示1100号", "joints": "告示1460号・N値計算",
            "wall_base": "透湿防水シート・通気胴縁 18", "decay": "土台 K3・地面から1m以内の柱等に防腐防蟻薬剤", "underfloor_vent": "packing", "packing_cm2_per_m": 75,
            "rodent_guard": True, "rafter_tie": "ひねり金物 ST-12", "water_heater": "基礎にアンカーボルト固定", "supply_pipe": "架橋ポリエチレン管",
            "drain_pipe": "VP・VU 1/50〜1/100", "floor_nailing": "N75 @150", "source": F}),
    ]


def devices():
    G = "深形フード・防虫網"
    a, b = FL1 + 2200, FL2 + 2200
    v = "100φ 自然給気"
    d = [device("exhaust_fan", p(2.3), D - 100, a, [0, 1], "壁付け 100φ（24時間換気）", flow_m3h=150, flow_source=F, outside_guard=G),
         device("exhaust_fan", p(4.25), D - 100, a, [0, 1], "壁付け 100φ（局所）", flow_m3h=60, flow_source=F, outside_guard=G),
         device("exhaust_fan", p(1.25), D - 100, FL1 + 2000, [0, 1], "浴室 壁付け 100φ（局所）", flow_m3h=100, flow_source=F, outside_guard=G),
         device("exhaust_fan", p(4.8), D - 100, b, [0, 1], "壁付け 100φ（24時間換気）", flow_m3h=120, flow_source=F, outside_guard=G),
         device("range_hood", 100, p(3.4), FL1 + 1800, [-1, 0], "150φ", hood="none", flow_m3h=300, flow_source=F, outside_guard=G),
         device("cooking_appliance", 400, p(3.4), FL1 + 850, None, "IHクッキングヒーター 5.8kW", fuel="electric", heat=5.8),
         device("floor_hatch", p(3.4), p(5.5), FL1, None, "600×600"), device("ceiling_hatch", p(9), p(6), FL2 + 2400, note="450×450"),
         device("water_heater", p(8.5), D + 600, 300, None, "エコキュート 460L 寒冷地仕様（架空の型番）"),
         device("service_point", W + 100, 600, 5200, None, "引込み"), device("power_meter", W + 100, 900, 2400, None, ""),
         device("distribution_board", p(7.2), p(6.8), FL1 + 1900, None, "主幹 60A"),
         device("water_meter", 1000, -4500, 0, None, "20mm"), device("stop_valve", 1000, -4100, 0, None, ""),
         device("drain_stack", p(4.85), p(6.85), FL1, None, "75φ"), device("vent_pipe", p(4.85), p(6.85), FL2, note="伸頂通気 VP50")]
    for x, y, z, ax in [(0.1, 1.25, a, [1, 0]), (9.9, 1.25, a, [-1, 0]), (0.1, 1.25, b, [1, 0]), (4.25, 0.1, b, [0, 1]), (9.9, 1.25, b, [-1, 0])]:
        d.append(device("supply_vent", p(x), p(y), z - 200, ax, v, outside_guard=G))
    for x, y, z, ax in [(4.5, 4, FL1, [0, 1]), (8, 3.5, FL1, [-1, 0]), (3.5, 5, FL1, [0, 1]), (4.5, 5, FL1, [0, 1]), (2, 6, FL1, [-1, 0]),
                        (3, 4, FL2, [0, 1]), (5, 4, FL2, [0, 1]), (7.5, 4, FL2, [0, 1]), (4.5, 5, FL2, [0, 1])]:
        d.append(device("undercut", p(x), p(y), z, ax, "アンダーカット 10mm"))
    for x, y, z in [(2, 2, FL2), (5.5, 2, FL2), (8.5, 2, FL2), (6, 4.5, FL2), (3, 2, FL1), (9, 2.6, FL1)]:
        d.append(device("smoke_detector", p(x), p(y), z + 2390, None, "煙式 天井付け", mount="ceiling"))
    d.append(device("heat_detector", p(0.8), p(3), FL1 + 2390, None, "熱式 天井付け", mount="ceiling"))
    return d


def services():
    fx = [("lidea-1616", (p(1), p(6), FL1)), ("piara-750", (p(2.3), p(6), FL1)), ("pf-6464", (p(3.6), p(6.6), FL1)),
          ("satis-s", (p(4.5), p(6.6), FL1)), ("satis-s", (p(4.5), p(6.6), FL2)), ("sierra-wall-2250", (300, p(2.6), FL1))]
    return [
        call("place_device", {"devices": devices()}, save="dev"),
        call("place_fixture", {"fixtures": [{"product": a, "position": list(q)} for a, q in fx]}, save="fx"),
        call("set_equipment", {"items": [
            {"kind": "heating_cooling", "name": "ルームエアコン 寒冷地仕様", "value": "エネルギー消費効率区分（い）", "count": 5, "location": "各居室 壁付け", "control": "リモコン", "source": F},
            {"kind": "ventilation", "name": "壁付け換気扇（24時間換気）", "model": "（架空）KF-150", "value": "比消費電力 0.2 W/(m3/h)", "count": 4,
             "location": "洗面脱衣室・浴室・1階トイレ・2階トイレ", "control": "24時間連続運転", "source": F},
            {"kind": "hot_water", "name": "電気ヒートポンプ給湯機", "value": "年間給湯保温効率（JIS）3.3", "count": 1, "location": "屋外 北側", "control": "リモコン", "source": F},
            {"kind": "lighting", "name": "LED 照明", "value": "全室 LED", "count": 18, "location": "各室", "control": "スイッチ", "source": F}]}),
        *pipe_materials(F),
        interior_materials(F),
        call("set_fire_envelope", {"wall": "w_ho_siding", "roof": "r_noncomb", "source": F}),
        call("apply_daylight_factors", {}),
    ]


def energy():
    gw = "高性能グラスウール 24K"
    return [
        call("set_energy_route", {"route": "spec", "region": 4, "source": F}),
        call("make_ceilings", {"rooms": list(R1.values())}, save="ceil1"),
        call("make_ceilings", {"rooms": list(R2.values())}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 100, "conductivity": 0.028,
                                "placement": "fill", "exposure": "other", "source": F}),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}, {"id": "$slab2.id", "adjacent": "none"}]}),
        call("set_insulation", {"ids": "$s1.walls.0.ids", "material": gw, "thickness_mm": 120, "conductivity": 0.036, "placement": "fill", "source": F}),
        call("set_insulation", {"ids": "$s2.walls.0.ids", "material": gw, "thickness_mm": 120, "conductivity": 0.036, "placement": "fill", "source": F}),
        call("set_insulation", {"ids": "$ceil.ids", "material": "高性能グラスウール 16K", "thickness_mm": 300, "conductivity": 0.038, "position": "ceiling",
                                "placement": "fill", "source": F}),
        *earth_floor_insulation(F),
        other_laws(F),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        call("set_section", {"origin": [0, p(5.7), 0], "normal": [0, -1, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [p(2.4), 0, 0], "normal": [1, 0, 0], "name": "B-B", "drawing": True}),
    ]


STAGES = {"site": site, "shape": shape, "site2": site2, "structure": structure, "ground": ground_works, "services": services, "energy": energy}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--save-to", default="{house_c}")
    ap.add_argument("--out", default=str(Path(__file__).with_name("house_c_calls.json")))
    a = ap.parse_args()
    calls = [c for f in STAGES.values() for c in f()] + [call("save", {"path": a.save_to})]
    Path(a.out).write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(a.out, len(calls))


if __name__ == "__main__":
    main()
