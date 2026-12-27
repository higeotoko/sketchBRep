"""レーン drawreview7（docs/lanes/drawreview7.md）：図面の紙どうしで言葉・数が食い違っていた入力を直す命令の列を書き出す（E F G H J K N）。

    python tools/examples/drawreview7.py

書き出し先は tools/examples/example_<家>_drawreview7_calls.json。流し方は examplefix4.py と同じ（家ごとに）。

- 架構・階段・天井には触らない（stairfix1・framefix3 の台本）。もう 1 度流しても同じ家になる。
- 換気扇の品番は、同じ機械が機器表に持っている架空の品番だけを写す（機器表に無い物は未入力のまま）。
- 部品の id は配布の .sbr の物。I は実在の家なので触らない。
"""
from __future__ import annotations

import json

from examplefix4 import HERE, parsed, src, stored
from exinput1 import call

# 換気扇の id の始まり -> 機器表の名前の始まり
FANS = {"e": {"6785e138": "第3種換気", "1e05885d": "第3種換気", "a39fa8a1": "第3種換気"},
        "f": {"68ed93aa": "浴室換気扇", "b283dd16": "第3種換気", "1f031d3c": "第3種換気"},
        "g": {"50bb465f": "浴室換気扇", "6d6d775d": "第3種換気", "7ed993b4": "第3種換気"},
        "h": {"3f5cb28d": "壁付式第三種換気設備", "fe9df107": "壁付式第三種換気設備"},
        "j": {"16adfa9e": "壁付け第3種換気", "0996d29c": "局所換気扇", "841ad5b3": "局所換気扇"},
        "k": {"37086f5a": "壁付け第3種換気", "813ebc7f": "壁付け第3種換気", "6bb50b3f": "局所換気扇", "1eebefb7": "局所換気扇"},
        "n": {"a3f44e99": "浴室換気扇"}}  # N の第3種換気は、機器表にも型番が無い


def fans(letter):
    models = {e["name"]: e.get("model") for e in parsed(stored(letter)["equipment"])}
    ids = [o["id"] for o in stored(letter)["objects"]]
    out = []
    for start, name in FANS[letter].items():
        (whole,) = [i for i in ids if i.startswith(start)]
        (model,) = [m for n, m in models.items() if n.startswith(name)]
        assert model, (letter, name)
        out.append(call("change_device", {"id": whole, "product": model}, note="換気扇の品番：機器表の型番と同じ"))
    return out


def supplies(letter):
    """特記仕様書・申請書の給水・給湯・排水の方法とガス。系統図・機器表・配置図に描いてある物を言葉にしただけ。"""
    words = {"supply_water": "水道本管（配水管）から引込み、直結", "supply_hot_water": "潜熱回収型給湯器（ガス）",
             "supply_drainage": "汚水・雑排水は公共下水道", "supply_gas": "都市ガス"}
    return [call("set_project_outline", {"items": {k: f"{v}（{src(letter)}）" for k, v in words.items()}}, note="給水・給湯・排水の方法、ガス")]


# J・K の柱の小径の Wd。examplefix4 と同じ式。Σw は壁量計算表の今の値（kN）、床面積は求積図（m²）。
WEIGHTS = {"j": ((138.6, 86.12),), "k": ((205.6, 71.21), (67.0, 49.68))}


def wd(letter):
    w = {k: v for k, v in parsed(stored(letter)["wallCalculation"]).items() if k not in ("table_snapshot", "schema_version")}
    sums, floors = WEIGHTS[letter], []
    for n, f in enumerate(w["floors"]):
        load = sums[n][0] * 1000 + (700 * sums[1][1] if n == 0 and len(sums) > 1 else 0)
        source = ("壁量計算表の重さを、床面積で割った（平屋なので積載は無い）" if len(sums) == 1
                  else "壁量計算表の 1階の重さに、積載の差（令85条（ろ）1,300 − （は）600 N/m²）× 2階の床面積を足し、1階の床面積で割った" if n == 0
                  else "壁量計算表の 2階の重さを、2階の床面積で割った")
        floors.append({**f, "wd_n_m2": round(load / sums[n][1]), "wd_source": f"{source}（{src(letter)}）"})
    return [call("set_wall_calculation", {"inputs": {**w, "floors": floors}}, note="柱の小径の Wd：壁量計算表の今の重さから")]


def shaft():
    (one,) = [o for o in stored("k")["objects"] if (o.get("attributes") or {}).get("device") == "drain_stack"]
    return [call("change_device", {"id": one["id"], "note": "PS（玄関収納の隅、架空）"}, note="PS の場所：平面図の室名と同じ言葉")]


def sheathing():
    rows = [{**r, "grade": "特類 2級"} if r["role"] == "floor_sheathing" else r for r in parsed(stored("n")["structuralMaterials"])]
    return [call("set_structural_materials", {"items": rows}, note="床下地合板の等級から厚さを外す（1階 12・2階 28 mm は部材の値）。例題 F と同じ")]


HOUSES = {"e": lambda: fans("e") + supplies("e"), "f": lambda: fans("f") + supplies("f"), "g": lambda: fans("g") + supplies("g"), "h": lambda: fans("h"),
          "j": lambda: fans("j") + wd("j"), "k": lambda: fans("k") + wd("k") + shaft(), "n": lambda: fans("n") + supplies("n") + sheathing()}


def main():
    for letter, made in HOUSES.items():
        path = "{example_%s}" % letter
        head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        tail = [call("check_wall_quantity", stop=False), call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}),
                call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        calls = made()
        out = HERE / f"example_{letter}_drawreview7_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
