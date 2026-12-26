"""レーン examplefix4（docs/lanes/examplefix4.md）：例題の家の「架構の作り直し」「累積荷重の出典」「残った未入力」を直す命令の列を書き出す（E F G H J K N）。

    python tools/examples/examplefix4.py

書き出し先は tools/examples/example_<家>_examplefix4_calls.json。流し方（家ごとに。framefix1 が入った版で）：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_f_examplefix4_calls.json --full --var example_f=<.sbr>

- 配布の .sbr（base496w の版）へ流す。もう 1 度流しても同じ家になる（部品を足す命令は使わない）。
- 値は、出典のある物か「架空（例題X）」と紙に出る物だけ。構造の合否を決める物（柱頭・柱脚の留め方、振れ止め・床組、立上りの高さ）は入れない。
- 部品の id は配布の .sbr の物。I は実在の家なので触らない。
"""
from __future__ import annotations

import json
from pathlib import Path

from examplefix1 import frame
from exinput1 import call

HERE = Path(__file__).parent
BOARD = "せっこうボード 12.5mm"


def stored(letter):
    return json.loads((HERE.parents[1] / "examples" / f"example_{letter}.sbr").read_text(encoding="utf-8"))


def parsed(value):
    return json.loads(value) if isinstance(value, str) else (value or {})


def src(letter):
    return f"架空（例題{letter.upper()}）"


# ---- 累積荷重 ----
# 柱の小径の Wd（N/m²）。1階 =（1階の Σw + 積載の差 0.7 kN/m² × 2階の床面積）÷ 1階の床面積、2階 = 2階の Σw ÷ 2階の床面積（例題 K と同じ式）。
# Σw は流した後の check_wall_quantity の lw_model.sum_kn、床面積は area_model_m2。
WD = {"e": (3399, 931), "f": (2837, 1057), "g": (2225, 1189), "n": (2998, 1265)}
LEAN_TO = {"f": 26.5, "g": 46.37, "n": 26.5}  # 上に 2 階の無い 1 階（下屋）の床面積 = 1階 − 2階


def wall_quantity(letter):
    loads = parsed(stored(letter)["loadInputs"])["parts"]
    w = {k: v for k, v in parsed(stored(letter)["wallCalculation"]).items() if k not in ("table_snapshot", "schema_version")}
    floors = []
    for n, f in enumerate(w["floors"]):
        f = {k: v for k, v in f.items() if k not in ("weight_kn", "weight_source", "area_m2", "lean_to_weight_kn", "lean_to_area_m2")}
        if n == 0 and letter in LEAN_TO:
            f["lean_to_area_m2"] = LEAN_TO[letter]
        f["wd_n_m2"] = WD[letter][n]
        f["wd_source"] = ("壁量計算表の 1階の重さに、積載の差（令85条（ろ）1,300 − （は）600 N/m²）× 2階の床面積を足し、1階の床面積で割った" if n == 0
                          else "壁量計算表の 2階の重さを、2階の床面積で割った")
        floors.append(f)
    return [call("set_load_inputs", {"parts": {**loads, "floor_upper": {"row": "floor_board"}}}, note="2 階の床の重さ：令84条の表の行（板張り）。1 階と同じ"),
            call("set_wall_calculation", {"inputs": {**w, "floors": floors}}, note="手入力の累積荷重 Σwi をやめ、モデルの荷重（令84条・令85条・入力の実況）から出す")]


# ---- 未入力 ----
NOTCH = {"beam_notch": "中央部の下側に欠き込みなし", "brace_notch": "欠き込みなし（たすき掛けは間柱を欠く）", "column_notch": "所要断面積の 1/3 以上の欠き取りなし"}
PIPES = {"water_heater": "平12建告第1388号の構造方法に従い設置（外壁に固定）",
         "supply_pipe": "引込 水道用ポリエチレン二層管、住戸内 架橋ポリエチレン管",
         "drain_pipe": "硬質塩化ビニル管 屋内 勾配 1/50 以上・屋外 勾配 1/100 以上、塩ビ製桝"}


def specs(letter, more, source=None):
    have = parsed(stored(letter)["structuralSpecs"])
    have = {k: v for k, v in have.items() if k != "fire"}
    return call("set_structural_specs", {**have, **more, **({"source": source} if source else {})}, note="欠き込み・欠き取り、給湯設備の固定、配管の材料")


def eave(letter):
    fire = parsed(stored(letter)["structuralSpecs"])["fire"]
    return call("set_fire_envelope", {**fire, "eave": "e_gb_metal"}, note="軒裏の構造：例題 E・F・N と同じ作り")


def guards(letter):
    kinds = {"range_hood": "ベントキャップ（雨水の浸入を防ぐ形・ガラリ付き）", "exhaust_fan": "深形フード・防虫網", "supply_vent": "深形フード・防虫網"}
    out = []
    for o in stored(letter)["objects"]:
        kind = (o.get("attributes") or {}).get("device")
        if kind in kinds:
            out.append(call("change_device", {"id": o["id"], "outside_guard": f"{kinds[kind]}（{src(letter)}）"}, note="換気の外の口（令第129条の2の5第2項第三号）"))
    assert out, letter
    return out


def outline(letter, items):
    return call("set_project_outline", {"items": {k: v if k == "power_frequency" else f"{v}（{src(letter)}）" for k, v in items.items()}}, note="外部仕上げ・電源周波数")


CANOPY = "木下地 ガルバリウム鋼板張り"
OUTSIDE = {"power_frequency": "50", "ext_foundation": "鉄筋コンクリート造布基礎 打放し", "ext_soffit": "せっこうボード 厚12.5mm＋ガルバリウム鋼板張り", "ext_fascia": "木下地 ガルバリウム鋼板巻き",
           "ext_gutter": "軒樋 塩ビ製 120角、縦樋 塩ビ製 φ60", "ext_canopy": CANOPY}


def rooms(letter):
    """[(id, 階の番号（下から 0）, 仕上げの入力)]"""
    out = []
    for o in stored(letter)["objects"]:
        a = o.get("attributes") or {}
        if a.get("kind") == "room":
            out.append((o["id"], o["recipe"]["base"]["position"][2], parsed(a.get("room_finish"))))
    heights = sorted({z for _, z, _ in out})
    return [(i, heights.index(z), f) for i, z, f in out]


def finishes(letter, sheathing):
    """仕上げ表の下地・巾木・廻り縁・床高。sheathing：階（下から）の床下地合板の厚さ（モデルの部材。無い階は None＝入れない）。"""
    groups = {}
    for i, n, f in rooms(letter):
        japanese, sheet, wet = f.get("floor") == "畳", "クッションフロア" in f.get("floor", ""), f.get("ceiling") == "バスパネル"
        new = {"floor_offset": 0, "wall_base": "耐水せっこうボード 12.5mm" if wet else BOARD, "ceiling_base": "木下地" if wet else "せっこうボード 9.5mm",
               "skirting": "畳寄せ" if japanese else "ソフト巾木 H60" if sheet else "木製巾木", "cornice": "木製廻り縁" if japanese else "樹脂製廻り縁"}
        if not f.get("floor"):  # E のホール・階段：仕上げも空
            new.update(floor="フローリング", wall="ビニルクロス", ceiling="ビニルクロス", fittings="木製建具", use="廊下・階段")
        if sheathing[n]:
            new["floor_base"] = f"構造用合板 {sheathing[n]}mm"
        groups.setdefault(json.dumps(new, ensure_ascii=False, sort_keys=True), []).append(i)
    return [call("set_room_finish", {"ids": ids, **json.loads(new)}, note=f"仕上げ表の下地・巾木・廻り縁・床高（{src(letter)}）") for new, ids in groups.items()]


def level_floors(letter):
    ids = [i for i, _, f in rooms(letter) if "floor_offset" not in f and "床なし" not in f.get("floor", "")]
    return call("set_room_finish", {"ids": ids, "floor_offset": 0}, note="仕上げ表の床高：モデルの床は FL と同じ高さ")


def equipment(letter, **by):
    """省エネの機器表の位置・制御方法。by：名前の始まり -> (位置, 制御方法)。"""
    items = []
    for it in parsed(stored(letter)["equipment"]):
        for key, (location, control) in by.items():
            if it["name"].startswith(key):
                it = {**it, "location": location, "control": control}
        items.append(it)
    return call("set_equipment", {"items": items}, note="機器表の位置と制御方法")


COMMON = {"ルームエアコン": ("各居室 壁掛け", "リモコン（温度・運転モード）"), "LED": ("各室 天井", "壁スイッチ（入切）"),
          "潜熱回収型給湯器": ("屋外 外壁", "リモコン（湯温）")}


def laws(letter):
    s = src(letter)
    return call("other_laws", {"set": {"apps": {"water": {"status": "needed", "note": f"給水装置工事の申込み（{s}）"},
                                                "sewer": {"status": "needed", "note": f"排水設備の計画の確認（{s}）"},
                                                "septic": {"status": "none", "note": f"公共ますへ流す（{s}）"}}, "scope": {"method": "timber_frame"}}},
                note="水道・下水・浄化槽だけ。土地の法（盛土・開発・特定都市河川）は決めない")


def plumbing(letter):
    s = src(letter)
    rows = [("service", "屋外埋設", "水道用ポリエチレン二層管", "20φ", None), ("water", "床下・壁内", "架橋ポリエチレン管", "13・16φ", "保温材付き（防露）"),
            ("hot_water", "床下・壁内", "架橋ポリエチレン管", "13・16φ", "保温材付き"), ("drain", "屋外埋設", "硬質ポリ塩化ビニル管（VU）", "100φ", None),
            ("drain", "床下", "硬質ポリ塩化ビニル管（VP）", "40・50・75φ", None), ("vent", "壁内", "硬質ポリ塩化ビニル管（VP）", "50φ", None),
            ("gas", "屋外・床下", "ガス用ポリエチレン管・フレキ管（ガス事業者の指定品）", None, None)]
    rows = [{k: v for k, v in zip(("system", "place", "material", "diameter", "measure"), r) if v} | {"source": s} for r in rows]
    items = {"corrosion": "地中埋設の金属管なし（樹脂管）", "safety_device": "給湯器に逃し弁・過熱防止装置（製品の標準）", "backflow": "水栓は有効な吐水口空間を確保する",
             "freeze": "屋外露出部の給水管に保温材を巻く", "tank_rust": "該当なし（給水タンクを設けない直結給水のため）", "water_hammer": "給水管に水撃防止器を設ける",
             "gas_joint": "ねじ接合（ガス事業者の施工）", "gas_overflow": "マイコンメーター（ガスメーター）による", "trap": "器具トラップの封水深 50〜100 mm（製品）"}
    basis = {"name": "例題の仮の基準（架空。実際は申請先・自治体の排水設備の指針による）", "source": s,
             "slopes": [{"max_diameter": 75, "min_slope": "1/50"}, {"max_diameter": 150, "min_slope": "1/100"}]}
    return [call("set_pipe_materials", {"rows": rows}, note="例題 G と同じ配管の材料"),
            call("set_plumbing_spec", {"items": {k: f"{v}（{s}）" for k, v in items.items()}}),
            call("set_electrical_service", {"supply": "単相3線式 100V/200V", "service": "架空引込み", "source": s}),
            call("set_drain_basis", basis), *drains()]


def drains():
    return [call("apply_pipe_routes", {"systems": ["drain"], "drain_slope": "1/50"}, note="屋内の排水管を勾配 1/50 で引く")]


def old_plumbing(letter, name, location, control, sheathing, outside=OUTSIDE):
    """E・F・N（配管の入力が無かった家）と G に共通の未入力。"""
    return [specs(letter, {**NOTCH, **PIPES}), *guards(letter), outline(letter, outside), *finishes(letter, sheathing),
            equipment(letter, **COMMON, 浴室換気扇=("洗面・浴室 壁付け", "壁スイッチ"), **{name: (location, control)}), laws(letter)]


REMAKE = "架構の作り直し：階段の上の開口を階段に合わせ、土間の上の根太と床下地をやめる（framefix1）"
FAN = "第3種換気"


def house_e():
    return [*wall_quantity("e"), *old_plumbing("e", FAN, "LDK・主寝室・洗面・浴室 壁付け（給気口は各居室）", "24時間連続運転（洗面・浴室は壁スイッチ）", (None, 28),
                                               {**OUTSIDE, "ext_balcony": "床 FRP防水、手すり壁 外壁と同じ仕上げ"}), *plumbing("e")]


def house_f():
    return [*frame("f", note=REMAKE), *wall_quantity("f"), *old_plumbing("f", FAN, "LDK・2階ホール 壁付け（給気口は各居室）", "24時間連続運転", (12, 28)), *plumbing("f")]


def house_g():
    return [*frame("g", note=REMAKE), *wall_quantity("g"), *old_plumbing("g", FAN, "LDK・2階ホール 壁付け（給気口は各居室）", "24時間連続運転", (12, 28)), eave("g"), *drains()]


def house_h():
    more = "。欠き込み・欠き取りは 例題H の作り（熊本の図に値が無い所）"
    return [specs("h", NOTCH, parsed(stored("h")["structuralSpecs"])["source"] + more), *guards("h"), level_floors("h"), laws("h")]


def house_j():
    return [*guards("j"), outline("j", {"ext_canopy": CANOPY}), level_floors("j")]


def house_k():
    return [*guards("k"), outline("k", {"ext_canopy": CANOPY}), level_floors("k")]


def house_n():
    return [*frame("n", note=REMAKE), *wall_quantity("n"), *old_plumbing("n", FAN, "LDK・2階ホール 壁付け（給気口は各居室）", "24時間連続運転", (12, 28)), *plumbing("n")]


def main():
    for letter, calls in (("e", house_e()), ("f", house_f()), ("g", house_g()), ("h", house_h()), ("j", house_j()), ("k", house_k()), ("n", house_n())):
        path = "{example_%s}" % letter
        head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        tail = [call("check_beams", stop=False), call("check_wall_quantity", stop=False), call("column_n_values", stop=False), call("check_frame", stop=False),
                call("permit_checks", {"stage": 9}, stop=False), call("render_drawing_set", stop=False),
                call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{letter}_examplefix4_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
