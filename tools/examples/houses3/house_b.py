"""houses3 の家 B（架空）：準防火地域の旗竿敷地に建つ、間口 2 間（3,640）・奥行 6 間（10,920）の総 2 階。MCP の呼びの列（JSON）を書き出す。

    python tools/examples/houses3/house_b.py [--upto 段] [--out calls.json]
    python tools/examples/houses3/run_cli.py <sbr_cli.exe> house_b_calls.json --out <dir> --var house_b=<保存先 .sbr>

設計の考え（人・地番・資料・登録番号・製品の数はすべて架空。市だけ実在＝東京都世田谷区の決まりを引くため）：
- 夫婦と子 1 人。1 階 39.74 m²・2 階 39.74 m²（延べ 79.49 m²）。隣の家が東西北の 1.0〜1.5 m 先に建つ前提。
- 1 階は隣地が近く採光が取りにくいので、居室は南の庭（奥行 3.5 m）に面する主寝室だけ。北の室は納戸（居室にしない）。
  LDK と子供室は 2 階。
- 敷地：道路（南、幅員 4 m）から幅 2.3 m・長さ 10 m の路地状部分で入る。本体は 6.14 m × 15.5 m。
- 西の空き 1.5 m が玄関への通路。車は置かない（路地は自転車と人）。
- 防火：外壁・軒裏は防火構造、開口は LIXIL の防火戸（FG-H・ジエスタ2防火戸）、屋根は不燃材料。
- 熱源は都市ガス（こんろ・給湯器）。調理室は最上階。
- 架構は描いた壁から作る（generate_frame {from_walls}）。
単位は間（910）で書き、p() で mm にする。
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from house_kit import (CEILING, CLOSET, DOOR, FOLD, PASSAGE, SLIDE1, area_m2, call, device, earth_floor_insulation, fan,  # noqa: E402
                       first_floor_slab, op, p, room)

F = "架空（家B）"
W, D = p(4), p(12)
FL1, FL2, PLATE, CH = 561, 3411, 6111, 2400      # 桁天端は、2 階の天井（9.5）の上に小屋ばり 210 が納まる高さ
OUT = [[0, 0], [W, 0], [W, D], [0, D]]


def mado(code):
    return {"product": "lixil-fgh-sliding-zairai-" + code, "frame": "ブリッジ枠", "glass": 1, "grade": "網入り"}


ENTRANCE = {"product": "lixil-giesta2-fire-k2-katabiraki-9242330", "glass": 0}
FAN1 = fan("1階 第3種換気（洗面脱衣室の排気機 100 m³/h）", 100, "壁付けの換気扇でダクトがほぼ無い（" + F + "）")
FAN2 = fan("2階 第3種換気（トイレの排気機 100 m³/h）", 100, "壁付けの換気扇でダクトがほぼ無い（" + F + "）")
HALL1 = [(0, 5), (2, 5), (2, 4), (4, 4), (4, 9), (2, 9), (2, 7), (0, 7)]
HALL2 = [(3, 5), (4, 5), (4, 10), (2, 10), (2, 7), (3, 7)]
LDK = [(0, 0), (4, 0), (4, 5), (3, 5), (3, 7), (0, 7)]
CHILD = [(0, 9), (2, 9), (2, 10), (4, 10), (4, 12), (0, 12)]
SL = (780, 2000)

ROOMS1 = [
    room("主寝室", (0, 0, 4, 4), "寝室", daylight="dwelling", vent="window", ventilation=FAN1, openings=[
        # バルコニーの跳ね出し梁を受ける柱（X3）を残すので、窓は 2 枚に分ける
        op("主寝室 南1", "south", at=1.5, sill=900, fit=mado("mado-07411")), op("主寝室 南2", "south", at=2.5, sill=900, fit=mado("mado-07411")),
        op("主寝室 東", "east", at=2.5, sill=1100, fit=mado("mado-07409")),
        op("主寝室 入口", to="玄関・ホール", at=2.5, fit=DOOR)]),
    room("クローゼット", (0, 4, 2, 5), "収納", "closet", openings=[op("CL 入口", to="主寝室", at=1, fit=CLOSET)]),
    room("玄関・ホール", HALL1, "玄関・廊下・階段", at=(2.5, 6), openings=[
        op("玄関", "west", at=6, fit=ENTRANCE), op("ホール 東", "east", at=4.5, sill=1300, fit=mado("mado-07407"))]),
    room("トイレ", (0, 7, 2, 8), "便所", "wet", vent="equipment", openings=[
        op("トイレ 西", "west", at=7.5, sill=1300, fit=mado("mado-06007")), op("トイレ 入口", to="玄関・ホール", at=7.5, size=SL, fit=SLIDE1)]),
    room("洗面脱衣室", (0, 8, 2, 10), "洗面所", "wet", vent="equipment", openings=[
        op("洗面 西", "west", at=8.5, sill=1300, fit=mado("mado-07407")), op("洗面 入口", to="玄関・ホール", at=8.5, size=SL, fit=SLIDE1)]),
    room("浴室", (0, 10, 2, 12), "浴室", "bath", ch=2200, vent="equipment", ventilation={"fan_m3h": 100, "fan_unit": "浴室換気扇（架空）"},
         openings=[op("浴室 西", "west", at=11.5, sill=1300, fit=mado("mado-07407")),
                   op("浴室 入口", to="洗面脱衣室", at=1.5, size=(700, 2000), fit=FOLD)]),
    room("納戸", (2, 9, 4, 12), "収納", "closet", openings=[
        op("納戸 北", "north", at=3.5, sill=1100, fit=mado("mado-07409")), op("納戸 入口", to="玄関・ホール", at=2.5, fit=DOOR)]),
]
ROOMS2 = [
    room("LDK", LDK, "居間・食事室・台所", daylight="dwelling", vent="window", ventilation=FAN2, at=(1.5, 3), openings=[
        op("LDK 南", "south", at=2, fit=mado("terrace-16520")), op("LDK 東", "east", at=2, sill=900, fit=mado("mado-16511")),
        op("LDK 西", "west", at=1.5, sill=900, fit=mado("mado-07411")), op("キッチン 西", "west", at=6.5, sill=1300, fit=mado("mado-07405")),
        op("LDK 入口", to="階段・廊下", at=2.5, fit=DOOR)]),
    room("階段・廊下", HALL2, "廊下・階段", at=(2.5, 9), openings=[op("廊下 東", "east", at=9.5, sill=1100, fit=mado("mado-07409"))]),
    room("トイレ", (0, 7, 2, 8), "便所", "wet", vent="equipment", openings=[
        op("トイレ 西", "west", at=7.5, sill=1300, fit=mado("mado-06007")), op("トイレ 入口", to="階段・廊下", at=7.5, size=SL, fit=SLIDE1)]),
    room("クローゼット", (0, 8, 2, 9), "収納", "closet", openings=[op("CL 入口", to="子供室", at=1, fit=CLOSET)]),
    room("子供室", CHILD, "寝室", daylight="dwelling", vent="window", ventilation=FAN2, at=(1.5, 11), openings=[
        op("子供室 北", "north", at=2, sill=900, fit=mado("mado-16511")), op("子供室 西", "west", at=10.5, sill=900, fit=mado("mado-07411")),
        op("子供室 入口", to="階段・廊下", at=2.5, fit=DOOR)]),
]
R1 = {r["name"]: f"$l1.rooms.{i}.id" for i, r in enumerate(ROOMS1)}
R2 = {r["name"]: f"$l2.rooms.{i}.id" for i, r in enumerate(ROOMS2)}
EXT1, EXT2 = ([f"$l{n}.walls.0.ids.{i}" for i in range(4)] for n in (1, 2))   # 西・北・東・南（答えの順）

# 旗竿の敷地：路地 2.3 m × 10 m、本体 6.14 m × 15.5 m
X0, X1, XP, Y0, YP, Y1 = -1500, W + 1000, 800, -13500, -3500, D + 1080
SITE = [[X0, Y0, 0], [XP, Y0, 0], [XP, YP, 0], [X1, YP, 0], [X1, Y1, 0], [X0, Y1, 0]]
NEIGHBORS = [(1, 2), (2, 3), (3, 4), (4, 5), (5, 0)]
ROAD_Z = -100


def s1_outline():
    return [call("set_project_outline", {"items": {
        "project_name": "架空住宅B新築工事", "client": "架空 建築主B", "form_client_kana": "カクウ ケンチクヌシビー","form_client_address": "東京都世田谷区架空町二丁目4番5号", "designer": "架空設計事務所", "supervisor": "架空設計事務所",
        "contractor": "未定", "structural_review": "not_required", "review_exception": "no", "energy_plan": "not_required",
        "address": "東京都世田谷区架空町一丁目2番3", "residence": "東京都世田谷区架空町一丁目2番3号", "city_planning": "urbanization",
        "fire_zone": "quasi_fire", "other_zones": "準防火地域、第3種高度地区", "main_use": "一戸建ての住宅", "use_code": "08010",
        "work_kind": "new", "structure": "木造", "structural_method": "specification", "start_date": "2027-06-01", "finish_date": "2027-12-20",
        "form_building_above": "2", "form_building_below": "0", "form_building_other": "0", "source": "架空の都市計画図（家B）",
        "form_supervisor_name": "架空 監理者B", "form_supervisor_grade": "second", "form_supervisor_authority": "東京都知事（架空）",
        "form_supervisor_number": "00003", "form_designer_name": "架空 設計者B", "form_designer_grade": "second",
        "form_designer_authority": "東京都知事（架空）", "form_designer_number": "00004", "form_building_article21_27": "not_applicable", "form_building_article61": "other",
        "form_building_main_structure": "other", "form_building_article6_4": "no", "form_slant_exception": "no", "form_building_floor_height": "561",
        "form_building_toilet": "flush", "form_building_special_ceiling": "no", "form_periodic_survey": "not_required",
        "form_periodic_fire_equipment": "no", "form_energy_plan_detail": "建築物省エネ法施行規則第2条第1項第1号イ（仕様基準）",
        "form_designer_documents": "図面リスト（提出用）に掲げる図書（意匠図・構造図・設備図）",
        "form_supervisor_documents": "図面リスト（提出用）に掲げる図書（意匠図・構造図・設備図）", "power_frequency": "50",
        "ext_foundation": "鉄筋コンクリート造べた基礎", "ext_soffit": "ケイ酸カルシウム板 厚12mm", "ext_fascia": "窯業系 破風板 厚18mm",
        "ext_gutter": "軒樋 塩ビ製、縦樋 塩ビ製 φ60", "ext_shutter": "なし", "ext_porch": "300角タイル貼り",
        "ext_balcony": "床 FRP防水、手すり アルミ製 H1,100", "designated_coverage": "60", "designated_far": "200",
        "scenic_district": "指定なし", "supply_water": "給水本管より", "supply_hot_water": "ガス給湯器より",
        "supply_drainage": "汚水雑排水〜公共下水道", "supply_gas": "都市ガス13A"}}),
        call("set_site_boundary", {"points": [q[:2] for q in SITE], "source": "架空の地積測量図（家B）"}, save="site"),
        call("set_site_markers", {"points": [{"point": k, "marker": "metal" if k in (1, 2) else "concrete"} for k in range(1, 7)],
                                  "source": "架空の地積測量図（家B）"}),
        call("set_site_north", {"angle": 0, "source": "架空の地積測量図（家B）", "checked_on": "2026-12-25"}),
        call("set_site_road", {"start": SITE[0], "end": SITE[1], "kind": "法42条1項1号道路（区道、架空）", "width_m": 4.0, "surface_z": ROAD_Z,
                               "frontage_m": 2.3, "source": "架空の道路台帳（家B）"}),
        call("set_site_height_conditions", {"zone": "mid_high_1", "district": "setagaya_3", "source": "架空の都市計画図（家B）"}),
        call("set_site_zone", {"zone": "residential", "source": "架空の都市計画図（家B）"}),
        call("set_district_plan", {"status": "outside", "source": {"title": "架空の地番のため照合していない"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の地番のため照合していない"}}),
        call("set_site_region", {"accept": ["seismic_z", "energy_zone", "wind_v0", "snow"]}),
        call("set_site_ordinance", {"flag_lot": {"is": "yes", "length_mm": 10000, "width_mm": 2300}, "cliff": {"is": "no"}, "height": {"minimum_area": "no"},
                                    "source": "架空の現況測量図（家B）"}, save="ord"),
        # 架空の敷地なので、家の建っていない所（公園の中）を指す
        call("set_vicinity_map", {"lat": 35.6300, "lon": 139.6620, "zoom": 16, "layer": "pale"})]


def s2_plan():
    return [call("set_levels", {"levels": [{"name": n, "elevation": z} for n, z in (("GL", 0), ("1FL", FL1), ("2FL", FL2), ("桁天端", PLATE))]}),
            call("layout_storey", {"level": "1FL", "exterior_type": "exterior_siding", "interior_type": "interior_board", "rooms": ROOMS1}, save="l1"),
            call("layout_storey", {"level": "2FL", "exterior_type": "exterior_siding", "interior_type": "interior_board", "rooms": ROOMS2}, save="l2"),
            call("create_stair", {"path": [[p(3.5), p(5)], [p(3.5), p(9) - 70]], "base": FL1, "top": FL2, "width": 780, "risers": 15,
                                  "handrail": "left"}, save="stair"),
            call("create_slab", {"outline": OUT, "top": FL2, "thickness": 24}, save="slab2"),
            call("define_type", {"name": "2階床", "part": "floor", "thickness": 24, "layers": [{"name": "構造用合板", "thickness": 24}]}),
            call("set_type_name", {"ids": ["$slab2.id"], "name": "2階床"}),
            call("open_floor_for_stair", {"stair": "$stair.id", "slabs": ["$slab2.id"]}),
            call("create_roof", {"outline": OUT, "kind": "gable", "height": PLATE, "pitch": 4, "eave": 300, "gable_eave": 300}, save="roof"),
            call("set_roof_type", {"ids": ["$roof.id"], "type": "metal_standing_seam"}),
            call("fit_walls_to_roof", {"roof": "$roof.id"}),
            call("create_balcony", {"host": EXT2[3], "at": [p(2), -455], "width": 1820, "depth": 910, "top": FL2 - 100, "rail": "bars",
                                    "rail_height": 1100, "waterproof": "FRP防水", "drain": "排水口 1 か所・オーバーフロー管（架空）"}, save="balcony"),
            ]


FRAME = {"roof": "gable", "ridge_axis": "y", "roof_pitch": 4, "finish_thickness": 12, "first_floor_system": "joistless",
         "second_floor_system": "joistless", "roof_sway": {"members": "nuki", "when": "over600"}, "stock_length": 6000,
         "member_sections": {"floor/2/beam/1": "TIMBER-105x300", "floor/2/beam/3": "TIMBER-105x300"},   # 2 階の床の上に間仕切りが載る、支えの間 4,550 の梁
         "sections": {"sill": "TIMBER-105x105", "floor_sheathing": "PLYWOOD-24", "column": "TIMBER-105x105", "through_column": "TIMBER-105x105"}}


def s3_frame():
    return [
            call("set_structural_materials", {"items": [
                {"role": "default", "material": "すぎ", "grade": "無等級", "source": F}, {"role": "sill", "material": "ひのき", "grade": "無等級", "source": F},
                *[{"role": q, "material": "すぎ", "grade": "JAS 機械等級区分 E70", "source": F} for q in ("eave_beam", "roof_beam")],
                *[{"role": q, "material": "オウシュウアカマツ（対称異等級構成集成材）", "grade": "JAS E135-F375", "source": F} for q in ("rim_beam", "floor_beam")],
                {"role": "floor_sheathing", "material": "構造用合板", "grade": "特類 2級", "source": F}]}),
            call("set_beam_timber", {"roles": {"default": {"row": "machine/sugi/E70"},
                                               **{q: {"row": "glulam/sym/E135-F375", "lamina": "spruce"} for q in ("rim_beam", "floor_beam")}}}),
            call("set_load_inputs", {"parts": {
                "wall_out:exterior_siding": {"n_m2": 200, "source": F}, "wall_in:exterior_siding": {"n_m2": 150, "source": F},
                "wall_out:interior_board": {"n_m2": 100, "source": F}, "wall_in:interior_board": {"n_m2": 100, "source": F},
                "ceiling": {"n_m2": 100, "source": F}, "floor": {"row": "floor_board"}, "floor_upper": {"row": "floor_board"}}}, save="loads"),call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv"),
            call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": False, "expected_revision": "$pv.revision"}, save="frame"),
            call("pin_to_grid", {}),
            *foundation_calls()]


REBAR = {"bar": "D13", "extend": 550, "diagonal": "D10", "anchorage": 400}
MAT = {"type": "mat", "frame": "$frame.frame", "stem_width": 150, "stem_height": 550, "slab_thickness": 150,
       # アンカーボルト（910 ごと）の間に納まるよう、幅 500 の人通口を 2 か所だけ自分で決める（ほかはアプリが足す）
       "passages": [{"at": [2345, p(9)], "width": 500, "height": 330, "reinforcement": REBAR}, {"at": [1320, p(10)], "width": 500, "height": 330, "reinforcement": REBAR}],
       "rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1},
                 "vertical": {"bar": "D10", "pitch": 200, "hook": True}, "web": {"bar": "D10", "count": 1},
                 "slab": {"bar": "D13", "pitch": 200, "both_ways": True, "layers": 1}, "grade": "SD295", "concrete_fc": 24, "slump": 18,
                 "cover_stem": 40, "cover_base": 60, "source": F}}


def foundation_calls():
    return [call("generate_foundation", {"inputs": MAT, "preview": True}, save="fd"),
            call("generate_foundation", {"inputs": MAT, "preview": False, "expected_revision": "$fd.revision"}, save="fdA")]


X, S = "brace_cross_45x90", "brace_45x90"
BEARING1 = [
    # X 方向（間口の方向。1 間の壁が短いので、間仕切りの線も使う）
    (X, (0, 0), (1, 0)), (X, (3, 0), (4, 0)), (X, (3, 4), (4, 4)), (X, (0, 5), (1, 5)), (X, (1, 5), (2, 5)), (X, (0, 7), (1, 7)),
    (X, (3, 9), (4, 9)), (X, (0, 10), (1, 10)), (X, (0, 12), (1, 12)), (X, (2, 12), (3, 12)),
    # Y 方向（奥行の方向）
    (S, (0, 0), (0, 1)), (S, (0, 3), (0, 2)), (S, (0, 4), (0, 5)), (S, (0, 1), (0, 2)),
    (S, (4, 0), (4, 1)), (S, (4, 4), (4, 3)), (S, (4, 6), (4, 7)), (S, (4, 9), (4, 8)), (S, (4, 12), (4, 11)),
]
BEARING2 = [
    (S, (0, 0), (1, 0)), (S, (4, 0), (3, 0)), (S, (0, 7), (1, 7)), (S, (2, 7), (1, 7)), (S, (0, 8), (1, 8)), (S, (4, 10), (3, 10)),
    (S, (0, 12), (1, 12)), (S, (4, 12), (3, 12)),
    (S, (0, 0), (0, 1)), (S, (0, 4), (0, 3)), (S, (0, 9), (0, 10)), (S, (0, 12), (0, 11)),
    (S, (4, 0), (4, 1)), (S, (4, 5), (4, 4)), (S, (4, 7), (4, 8)), (S, (4, 12), (4, 11)),
]


# 柱の小径の Wd：壁量計算表の Σwi（1 階 144.3 kN・2 階 45.3 kN）から。1 階は積載を 600 → 1,300 N/m²（令85条（ろ））に直した
WD = ((1, 4330, "（壁量計算表の Σw 144.3 kN ＋ 積載の差 0.7 kN/m²×39.75 m²）÷ 39.75 m²（" + F + "）"),
      (2, 1140, "壁量計算表の Σw 45.3 kN ÷ 39.75 m²（" + F + "）"))


def s4_walls():
    walls = [{"kind": k, "storey": n, "from": [p(a[0]), p(a[1])], "to": [p(b[0]), p(b[1])], "verified": True}
             for n, rows in ((1, BEARING1), (2, BEARING2)) for k, a, b in rows]
    plan = {"x": [0, W], "y": [0, D]}
    return [call("structure_assist", {"brief": True}, save="sa"),
            call("set_wall_calculation", {"inputs": {
                "height_m": 6.918, "co_designated": False, "wind_coefficient_cm_m2": 50,
                "input_basis": "見付面積は見付面積算定図の区画の和（" + F + "）",
                # 告示の略算（第一第1項）では 1 階に 107.5 mm が要り 105 角が足りない（間口が狭く、床面積の割に壁が多い）。
                # 荷重の実況（第一第2項、座屈の式）で照らす。Ae は一番広く受ける柱（X4・Y5）を大きめに見た値
                "column_size": {"route": "actual_load", "ae_m2": 5.0, "ae_source": "X4・Y5 の柱が受ける範囲 1.82×2.73 m を切り上げ（" + F + "）", "fc_row": "ungraded/sugi"},
                "floors": [{"id": str(i), "name": f"{i}階", "wind_x_m2": f"$sa.suggested_wall_floors.{i - 1}.wind_x_m2",
                            "wind_y_m2": f"$sa.suggested_wall_floors.{i - 1}.wind_y_m2", "wd_n_m2": wd, "wd_source": note, "walls_complete": True, "plan": plan}
                           for i, wd, note in WD], "walls": []}}),
            call("add_bearing_walls", {"walls": walls, "preview": True}, save="bw"),
            call("add_bearing_walls", {"walls": walls, "preview": False, "expected_revision": "$bw.revision"}, save="bwA"),
            call("check_wall_quantity", {}, stop=False), call("column_n_values", {}, stop=False), call("column_table", {}, stop=False)]


def s5_floor():
    return [*first_floor_slab(OUT, FL1),
            call("make_earth_floor", {"room": R1["玄関・ホール"], "outline": [[0, p(5)], [p(1), p(5)], [p(1), p(7)], [0, p(7)]],
                                      "floor_offset": -180, "thickness": 150}, save="doma"),
            call("fit_walls_to_sill", {}),
            call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700, "load_kn": 9.0,
                                                           "source": F}], "use": "鋼製束（架空）"}),
            call("make_porch", {"at": [0, p(6)], "width": 1500, "depth": 750, "tread": 240, "canopy": {"depth": 600, "extra": 300}, "finish": "300角タイル"},
                 save="porch")]


DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [-500, 9600], "name": "No.1"}, {"kind": "sewage_basin", "at": [-500, 6800], "name": "No.2"},
        {"kind": "sewage_basin", "at": [-1250, 6800], "name": "No.3"}, {"kind": "sewage_basin", "at": [-1250, -3000], "name": "No.4"},
        {"kind": "sewage_basin", "at": [-1250, -12900], "name": "最終汚水桝"}, {"kind": "public_basin", "at": [-1250, -13900], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [-900, -1500], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [4100, -900], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [4100, 11500], "name": "雨水浸透桝3"}, {"kind": "rain_basin", "at": [-900, 11500], "name": "雨水浸透桝4"},
        {"kind": "downspout", "at": [-150, -150], "name": "1"}, {"kind": "downspout", "at": [W + 150, -150], "name": "2"},
        {"kind": "downspout", "at": [W + 150, D + 150], "name": "3"}, {"kind": "downspout", "at": [-150, D + 150], "name": "4"}],
    "routes": [
        {"kind": "sewage", "points": [[-500, 9600], [-500, 6800], [-1250, 6800], [-1250, -3000], [-1250, -12900], [-1250, -13900]], "pipe": "VUφ100",
         "slope": "1/50"},
        *[{"kind": "rain", "points": [a, b], "pipe": "VUφ100", "slope": "1/100"} for a, b in (
            ([-150, -150], [-900, -1500]), ([W + 150, -150], [4100, -900]), ([W + 150, D + 150], [4100, 11500]), ([-150, D + 150], [-900, 11500]))]],
    "sewers": [{"points": [[X0 - 3000, -15500], [X1 + 1000, -15500]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True, "rain_outlet": "敷地内浸透（雨水浸透桝 4 か所）", "source": "架空の下水道台帳・現況測量図（家B）", "disposal": "public_sewer"}


def s6_site():
    b = [{"start": SITE[i], "end": SITE[k]} for i, k in NEIGHBORS]
    return [call("create_polygon", {"points": [q + [0] for q in OUT], "name": "接地外周"}, save="contact"),
            call("set_site_ground", {"outline": "$contact.id", "datum": "KBM（架空）", "source": "架空の高低測量（家B）", "samples": [q + [0] for q in OUT],
                                     "datum_z": 0, "building": "$frame.frame", "confirm_building_placement": True}),
            call("set_site_drainage", DRAINAGE),
            call("set_fire_spread_conditions", {"boundaries": b, "parallel_road_confirmed": True, "source": F}),
            call("set_height_study", {"ground_z": 0, "road": {"edge_z": ROAD_Z + 4000 * 1.25, "slope": 1.25, "width_m": 4, "distance_m": 20, "setback_m": 0},
                                      "north_rise_m": 10, "district": True, "single_north_road": False,
                                      "boundaries": [[SITE[i], SITE[k]] for i, k in NEIGHBORS]}),
            call("set_exterior_works", {"works": [
                {"kind": "approach", "points": [[-900, -13500], [700, -13500], [700, -3600], [-100, -2500], [-100, 4500], [-900, 4500]],
                 "finish": "洗い出しコンクリート", "thickness_mm": 100, "name": "アプローチ"},
                {"kind": "tree", "points": [[2800, -2300]], "finish": "アオダモ", "height_mm": 3000, "spread_mm": 1500}],
                "heights": [{"at": [-300, -13500], "height_mm": -80, "name": "道路境界"}, {"at": [1800, -2200], "height_mm": 0, "name": "庭"}],
                "none": ["gate", "gate_post", "parking"], "source": F}),
            call("set_site_fences", {"none": True, "source": F}),
            call("set_fire_envelope", {"wall": "w_ho_siding", "eave": "e_shielded", "roof": "r_noncomb", "source": F}),
            call("apply_daylight_factors", {}, stop=False), call("fire_spread_review", {}, stop=False), call("fire_envelope", {}, stop=False),
            call("height_study", {}, stop=False)]


FIXTURES = [("lidea-1616", (p(1), p(11), FL1)), ("piara-750", (p(0.25), p(9.4), FL1)), ("pf-6464", (p(0.5), p(8.3), FL1)),
            ("satis-s", (p(0.3), p(7.5), FL1)), ("satis-s", (p(0.3), p(7.5), FL2)), ("sierra-wall-2250", (300, p(5.65), FL2))]


def devices():
    c1, c2, h1, h2 = FL1 + CH - 50, FL2 + CH - 50, FL1 + 2100, FL2 + 2100
    s = "100φ FL+2100 防火ダンパー付（架空）"
    return [
        device("smoke_detector", p(2), p(2), c1, mount="ceiling"), device("smoke_detector", p(2), p(2), c2, mount="ceiling"),
        device("heat_detector", p(1.5), p(5), c2, mount="ceiling"), device("smoke_detector", p(2), p(11), c2, mount="ceiling"),
        device("smoke_detector", p(3), p(9.2), c2, mount="ceiling"),
        device("cooking_appliance", 300, p(4.8), FL2 + 850, note="ガスこんろ 都市ガス13A 9.3kW（架空）", fuel="city_gas", heat=9.3),
        device("range_hood", 250, p(4.8), h2, [-1, 0], "150φ FL+2100 防火ダンパー付（架空）", hood="i", flow_m3h=400, flow_source="架空の製品資料（家B）"),
        device("supply_vent", W - 150, p(1.6), h1, [-1, 0], s), device("supply_vent", 150, p(2.5), h2, [1, 0], s),
        device("supply_vent", W - 150, p(10.5), h2, [-1, 0], s),
        device("exhaust_fan", 150, p(9.4), h1, [-1, 0], "24h 100φ 100 m³/h FL+2100 防火ダンパー付（架空）"),
        device("exhaust_fan", 150, p(10.6), h1, [-1, 0], "浴室 100φ 100 m³/h 防火ダンパー付（架空）"),
        device("exhaust_fan", 150, p(7.2), h1, [-1, 0], "便所 100φ 防火ダンパー付（架空）"),
        device("exhaust_fan", 150, p(7.2), h2, [-1, 0], "24h 100φ 100 m³/h FL+2100 防火ダンパー付（架空）"),
        device("undercut", p(2.5), p(4), FL1 + 100, [0, 1]), device("undercut", p(2), p(8.5), FL1 + 100, [-1, 0]),
        device("undercut", p(2.5), p(7), FL2 + 100, [0, 1]), device("undercut", p(2.5), p(10), FL2 + 100, [0, -1]),
        device("undercut", p(2), p(7.5), FL2 + 100, [-1, 0]),
        device("floor_hatch", p(1.2), p(9), FL1), device("ceiling_hatch", p(1), p(8.5), FL2 + CH, note="450×450"),
        device("ceiling_hatch", p(3.4), p(10), FL1 + CH, note="450×450"),
        device("water_heater", p(1.2), D + 200, 1500, note="ガス給湯器 24号 屋外壁掛形（架空）"),
        device("gas_meter", -200, p(4.6), 1000, note="都市ガス13A（架空）"), device("gas_cock", 200, p(4.4), FL2 + 300),
        device("water_meter", 300, -12800, 0, note="20φ（架空）"), device("stop_valve", 300, -12400, 0, note="20φ（架空）"),
        device("service_point", -150, 300, FL2 + 2200, note="架空引込み（架空）"), device("power_meter", -150, 600, FL1 + 1500),
        device("distribution_board", p(2.2), p(4), FL1 + 1900, note="主幹 50A（架空）"),
        device("drain_stack", p(0.2), p(7.85), FL1, note="PS（トイレの隅、架空）"), device("vent_pipe", p(0.2), p(7.85), FL2, note="伸頂通気 VP50（架空）")]


def s7_equipment():
    pvc, pex = "硬質ポリ塩化ビニル管", "架橋ポリエチレン管"
    items = devices()
    for d in items:
        if d["kind"] in ("supply_vent", "exhaust_fan", "range_hood"):
            d["outside_guard"] = "深形フード・防虫網付（架空）"
    return [call("place_device", {"devices": items}),
            call("place_fixture", {"fixtures": [{"product": a, "position": list(q)} for a, q in FIXTURES]}),
            call("set_equipment", {"items": [
                {"kind": "ventilation", "name": "壁付け第3種換気（架空）", "model": "架空の品番", "value": "比消費電力 0.3 W/(m3/h)", "count": 2,
                 "location": "洗面脱衣室・2階トイレ 壁付け", "control": "24時間連続運転", "source": F},
                {"kind": "ventilation", "name": "局所換気扇（架空）", "model": "架空の品番", "value": "比消費電力 0.3 W/(m3/h)", "count": 2,
                 "location": "浴室・1階トイレ 壁付け", "control": "壁スイッチ", "source": F},
                {"kind": "hot_water", "name": "ガス潜熱回収型給湯機（架空）", "value": "モード熱効率 0.92", "count": 1, "location": "屋外 北側 壁掛け",
                 "control": "リモコン（湯温・時間）", "source": F},
                {"kind": "heating_cooling", "name": "ルームエアコン", "value": "エネルギー消費効率の区分（い）", "count": 3, "location": "各居室 壁掛け",
                 "control": "リモコン（温度・運転モード）", "source": F},
                {"kind": "lighting", "name": "LED 照明", "value": "非居室すべて LED", "location": "各室 天井", "control": "壁スイッチ（入切）", "source": F}]}),
            call("set_pipe_materials", {"rows": [
                {"system": "service", "place": "屋外埋設", "material": "水道用ポリエチレン二層管", "diameter": "20φ", "source": F},
                {"system": "water", "place": "床下・壁内", "material": pex, "diameter": "13・16φ", "measure": "保温材付き（防露）", "source": F},
                {"system": "hot_water", "place": "床下・壁内", "material": pex, "diameter": "13・16φ", "measure": "保温材付き", "source": F},
                {"system": "drain", "place": "屋外埋設", "material": pvc + "（VU）", "diameter": "100φ", "source": F},
                {"system": "drain", "place": "床下・PS", "material": pvc + "（VP）", "diameter": "40・50・75φ", "source": F},
                {"system": "vent", "place": "PS・壁内", "material": pvc + "（VP）", "diameter": "50φ", "source": F}]}),
            call("set_plumbing_spec", {"items": {
                "corrosion": "地中埋設の金属管なし（樹脂管）", "safety_device": "給湯機の過圧防止安全装置（製品の標準）", "backflow": "水栓は有効な吐水口空間を確保する",
                "freeze": "屋外露出部の給水管に保温材を巻く", "tank_rust": "該当なし（給水タンクを設けない直結給水のため）", "water_hammer": "給水管に水撃防止器を設ける",
                "trap": "器具トラップの封水深 50〜100 mm（製品）", "gas_joint": "ねじ接合の金属可とう管・ガスコンセント（架空）",
                "gas_overflow": "ヒューズガス栓（架空）"}}),
            call("set_electrical_service", {"supply": "単相3線式 100V/200V", "service": "架空引込み", "source": F}),
            call("apply_pipe_routes", {"drain_slope": "1/50"}, stop=False),
            call("set_drain_basis", {"name": "仮の基準（架空。実際は申請先の排水設備の指針による）", "source": F,
                                     "slopes": [{"max_diameter": 75, "min_slope": "1/50"}, {"max_diameter": 150, "min_slope": "1/100"}]}),
            call("apply_room_devices", {"rooms": [{"room": v} for d in (R1, R2) for k, v in d.items() if k != "クローゼット"]}, stop=False)]


def s8_spec():
    rows = [("フローリング", "F☆☆☆☆"), ("ビニルクロス", "F☆☆☆☆"), ("クッションフロア", "F☆☆☆☆"), ("合板", "F☆☆☆☆"), ("システムバス", "対象外"), ("木製建具", "F☆☆☆☆")]
    apps = {k: {"status": "needed", "note": f"{v}（{F}）"} for k, v in (("water", "給水装置工事の申込み"), ("sewer", "排水設備の計画の確認"))}
    apps.update({k: {"status": "none", "note": F} for k in ("septic", "fill", "development", "river_basin", "farmland", "felling")})
    return [call("set_interior_materials", {"items": [{"name": n, "class": "exempt", "mark": m, "source": F,
                                                       **({"fire": "quasi_noncombustible"} if n == "ビニルクロス" else {})} for n, m in rows]}),
            call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-11-20", "soil": "関東ローム（架空）",
                                           "allowable_kn_m2": 30, "basis": "SWS試験の結果から（架空）", "improvement": "なし", "frost_depth_mm": 0, "source": F}),
            call("set_structural_specs", {
                "roofing": "ガルバリウム鋼板 立平葺き", "frame_method": "在来軸組構法（令46条）", "joints": "告示1460号による金物",
                "wall_base": "透湿防水シート・通気胴縁 18", "decay": "土台ひのき・地面から1m以内の柱・筋かいに防腐防蟻剤", "source": F,
                "underfloor_vent": "packing", "packing_cm2_per_m": 75, "rodent_guard": True, "rafter_tie": "ひねり金物 ST-15（たるき−軒桁）",
                "water_heater": "平12建告第1388号の構造方法に従い設置（壁掛け）", "supply_pipe": "引込 水道用ポリエチレン二層管、住戸内 架橋ポリエチレン管",
                "drain_pipe": "硬質塩化ビニル管 勾配 1/50 以上、塩ビ製桝", "floor_nailing": "N75 @150", "beam_notch": "中央部の下側に欠き込みなし",
                "brace_notch": "欠き込みなし（たすき掛けは間柱を欠く）", "floor_bracing": "火打梁・床下地合板、小屋組に振れ止め",
                "column_notch": "所要断面積の 1/3 以上の欠き取りなし"}),
            call("set_energy_route", {"route": "spec", "region": 6, "source": F}),
            call("make_ceilings", {"rooms": list(R1.values())}, save="ceil1"), call("make_ceilings", {"rooms": list(R2.values())}, save="ceil"),
            call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028,
                                    "placement": "fill", "exposure": "other", "source": F}),
            call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}, {"id": "$slab2.id", "adjacent": "none"}]}),
            call("set_insulation", {"ids": EXT1 + EXT2, "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038,
                                    "placement": "fill", "source": F}),
            call("set_insulation", {"ids": "$ceil.ids", **CEILING, "source": F}),
            *earth_floor_insulation(F),
            call("other_laws", {"set": {"apps": apps, "scope": {"method": "timber_frame", "farmland": "no", "hazard": "none"}}}),
            call("set_drawing_choices", {"electrical_plans": "on"}),
            call("set_section", {"origin": [0, p(5.5), 0], "normal": [0, -1, 0], "name": "A-A", "drawing": True}),
            call("set_section", {"origin": [p(3.5), 0, 0], "normal": [1, 0, 0], "name": "B-B", "drawing": True})]


STAGES = [s1_outline, s2_plan, s3_frame, s5_floor, s4_walls, s6_site, s7_equipment, s8_spec]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--upto", type=int, default=len(STAGES))
    ap.add_argument("--save-to", default="{house_b}")
    ap.add_argument("--out", default=str(Path(__file__).with_name("house_b_calls.json")))
    a = ap.parse_args()
    calls = [c for s in STAGES[:a.upto] for c in s()] + [call("save", {"path": a.save_to, "replace": True})]
    Path(a.out).write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(a.out, len(calls))


if __name__ == "__main__":
    main()
