"""家 A・B（レーン houses6、docs/lanes/houses6.md）の台本が共に使う部品。値はすべて架空の家の物。

命令の列（JSON）を作るだけで、アプリには触らない。流すのは tools/examples/houses3/run_cli.py。
"""
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from house_kit import (CEILING, call, device, earth_floor_insulation, fan, interior_materials, other_laws, p, pipe_materials)  # noqa: E402,F401

FL1 = 576                       # 基礎天端 400＋パッキン 20＋土台 120＋合板 24＋仕上げ 12


def mm(points):
    return [[p(a), p(b)] for a, b in points]


def plate(name, src):
    """部材・設備・紙の、どちらの家も同じ入力。"""
    who = {"grade": "second", "authority": "架空の知事"}
    form = {f"form_{w}_{k}": v for w, n in (("designer", "05"), ("supervisor", "06"))
            for k, v in {**who, "name": f"架空 {'設計' if w == 'designer' else '監理'}者{name}", "number": f"架空-000{n}"}.items()}
    return {
        "project_name": f"架空の家 6{name} 新築工事", "client": f"架空 建築主{name}", "designer": f"架空設計事務所{name}",
        "supervisor": f"架空設計事務所{name}", "contractor": "未定", "structural_review": "not_required", "review_exception": "no",
        "energy_plan": "not_required", "residence": "未定（架空）", "city_planning": "urbanization", "fire_zone": "article22",
        "other_zones": "法第22条区域", "main_use": "一戸建ての住宅", "use_code": "08010", "work_kind": "new", "structure": "木造",
        "structural_method": "specification", "start_date": "2027-06-01", "finish_date": "2027-12-20", "form_building_above": "2",
        "form_building_below": "0", "form_building_other": "0", "source": src, **form,
        "ext_foundation": "鉄筋コンクリート造べた基礎", "ext_soffit": "ケイ酸カルシウム板 厚12mm", "ext_fascia": "窯業系 破風板 厚18mm",
        "ext_gutter": "軒樋 塩ビ製 半丸105、縦樋 塩ビ製 φ60", "ext_shutter": "なし", "ext_porch": "300角タイル貼り", "ext_balcony": "なし",
        "wall_setback": "none", "scenic_district": "指定なし", "supply_water": "給水本管より",
        "supply_hot_water": "電気ヒートポンプ給湯機（エコキュート）より", "supply_drainage": "汚水雑排水〜下水道本管", "supply_gas": "なし（オール電化）"}


def outside_districts(src):
    s = {"title": f"架空の地番のため照合していない（{src}）"}
    return [call("set_district_plan", {"status": "outside", "source": s}), call("set_building_agreement", {"status": "outside", "source": s})]


def mat(src, **more):
    return {"type": "mat", "frame": "$frame.frame", "stem_width": 150, "stem_height": 550, "slab_thickness": 150, **more,
            "rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1}, "vertical": {"bar": "D10", "pitch": 200, "hook": True},
                      "web": {"bar": "D10", "count": 1}, "slab": {"bar": "D13", "pitch": 200, "both_ways": True, "layers": 1}, "grade": "SD295",
                      "concrete_fc": 24, "slump": 18, "cover_stem": 40, "cover_base": 60, "source": src}}


def papers(src, fans, coolers, fan_rooms):
    """設備・材料・地盤・仕様の入力（形に関わらない物）。"""
    return [
        call("set_equipment", {"items": [
            {"kind": "ventilation", "name": "壁付け換気扇（架空）", "model": "架空の品番", "value": "比消費電力 0.3 W/(m3/h)", "count": fans,
             "location": fan_rooms + " 壁付け", "control": "24時間連続運転（一部壁スイッチ）", "source": src},
            {"kind": "hot_water", "name": "電気ヒートポンプ給湯機（エコキュート）", "value": "JIS 効率 3.8", "count": 1, "location": "屋外", "control": "リモコン", "source": src},
            {"kind": "heating_cooling", "name": "ルームエアコン", "value": "エネルギー消費効率の区分（い）", "count": coolers, "location": "各居室 壁掛け",
             "control": "リモコン", "source": src},
            {"kind": "lighting", "name": "LED 照明", "value": "非居室すべて LED", "location": "各室 天井", "control": "壁スイッチ（入切）", "source": src}]}),
        call("set_structural_materials", {"items": [
            {"role": "default", "material": "すぎ", "grade": "無等級", "source": src}, {"role": "sill", "material": "ひのき", "grade": "無等級", "source": src},
            *[{"role": q, "material": "すぎ", "grade": "JAS 機械等級区分 E70", "source": src} for q in ("eave_beam", "roof_beam")],
            *[{"role": q, "material": "オウシュウアカマツ（対称異等級構成集成材）", "grade": "JAS E135-F375", "source": src} for q in ("rim_beam", "floor_beam")],
            {"role": "floor_sheathing", "material": "構造用合板", "grade": "特類 2級", "source": src}]}),
        interior_materials(src),
        call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-11-20", "soil": "砂質土（架空）", "allowable_kn_m2": 30,
                                       "basis": "SWS試験の結果から（架空）", "improvement": "なし", "frost_depth_mm": 0, "source": src}),
        call("set_structural_specs", {
            "roofing": "ガルバリウム鋼板 立平葺き", "frame_method": "在来軸組構法（令46条）", "joints": "告示1460号による金物",
            "wall_base": "透湿防水シート・通気胴縁 18", "decay": "土台ひのき・地面から1m以内の柱・筋かいに防腐防蟻剤", "source": src,
            "underfloor_vent": "packing", "packing_cm2_per_m": 75, "rodent_guard": True, "rafter_tie": "ひねり金物（たるき−軒桁）",
            "water_heater": "平12建告第1388号の構造方法に従い設置（貯湯タンクをアンカーボルトで固定）",
            "supply_pipe": "引込 水道用ポリエチレン二層管、住戸内 架橋ポリエチレン管", "drain_pipe": "硬質塩化ビニル管 勾配 1/50 以上、塩ビ製桝",
            "floor_nailing": "N75 @150", "beam_notch": "中央部の下側に欠き込みなし", "brace_notch": "欠き込みなし",
            "floor_bracing": "火打梁・床下地合板", "column_notch": "所要断面積の 1/3 以上の欠き取りなし"}),
        call("set_fire_envelope", {"wall": "w_ho_siding", "eave": "e_shielded", "roof": "r_noncomb", "source": src}),
        call("set_load_inputs", {"parts": {
            "wall_out:exterior_siding": {"n_m2": 200, "source": src}, "wall_in:exterior_siding": {"n_m2": 150, "source": src},
            "wall_out:interior_board": {"n_m2": 100, "source": src}, "wall_in:interior_board": {"n_m2": 100, "source": src},
            "ceiling": {"n_m2": 100, "source": src}, "floor": {"row": "floor_board"}, "floor_upper": {"row": "floor_board"}}}),
        call("set_beam_timber", {"roles": {"default": {"row": "machine/sugi/E70"},
                                          **{q: {"row": "glulam/sym/E135-F375", "lamina": "spruce"} for q in ("rim_beam", "floor_beam")}}}),
    ]


def bearing(rows, src):
    walls = [{"kind": k, "storey": n, "from": [p(a[0]), p(a[1])], "to": [p(b[0]), p(b[1])], "verified": True, **(more[0] if more else {})}
             for n, k, a, b, *more in rows]
    return [call("add_bearing_walls", {"walls": walls, "preview": True}, save="bw"),
            call("add_bearing_walls", {"walls": walls, "preview": False, "expected_revision": "$bw.revision"}, save="bwA")]


def foundation(inputs):
    return [call("generate_foundation", {"inputs": inputs, "preview": True}, save="fd"),
            call("generate_foundation", {"inputs": inputs, "preview": False, "expected_revision": "$fd.revision"}, save="fdA")]


def write(name, calls):
    """[--checks]：保存の後に、開き直した後と比べる点検も流す。"""
    calls = calls + [call("save", {"path": "{" + name + "}", "replace": True})]
    given = [a for a in sys.argv[1:] if a != "--checks"]
    if "--checks" in sys.argv:
        from check_house import CHECKS
        calls += [call(t, a, stop=False) for n, (t, a) in CHECKS.items() if not n.startswith("sheets_")]
    out = Path(given[0]) if given else Path(__file__).with_name(name + "_calls.json")
    out.write_text(json.dumps(calls, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(out, len(calls))
