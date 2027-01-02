"""例題 E・F・G・N のガスと排水管、E のエアコンの入力をそろえる命令の列を書き出す（docs/lanes/base504.md）。

    python tools/examples/gasfix1.py

書き出し先は tools/examples/example_{e,f,g,n}_gasfix1_calls.json。流し方は stairfix2.py と同じ。

- 給湯器がガスなのに、ガスメーターとガス栓が無い（E・F・N）。給湯器へのガス管が無い（G）。
- 屋外のますまで続く排水管が 75φ なのに、使用材料表の屋外の行は 100φ だけ（4 棟とも）。
- E の「各居室」は 4 室で、エアコンは 3 台。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent
CITY = "都市ガス（架空）"
# the meter outside by the 給湯器, the cock by the cooker (world mm)
POINTS = {
    "e": {"gas_meter": [7300, 7800, 0], "gas_cock": [200, 640, 1150]},
    "f": {"gas_meter": [3300, 7580, 0], "gas_cock": [650, 3155, 1150]},
    "g": {},
    "n": {"gas_meter": [3300, 7580, 0], "gas_cock": [650, 3155, 1150]},
}


def materials(source: str) -> list[dict]:
    pe, vp = "架橋ポリエチレン管", "硬質ポリ塩化ビニル管（VP）"
    rows = [
        ("service", "屋外埋設", "水道用ポリエチレン二層管", "20φ", ""),
        ("water", "床下・壁内", pe, "13・16φ", "保温材付き（防露）"),
        ("hot_water", "床下・壁内", pe, "13・16φ", "保温材付き"),
        ("drain", "屋外埋設", "硬質ポリ塩化ビニル管（VU）", "75・100φ", ""),
        ("drain", "床下", vp, "40・50・75φ", ""),
        ("vent", "壁内", vp, "50φ", ""),
        ("gas", "屋外・床下", "ガス用ポリエチレン管・フレキ管（ガス事業者の指定品）", "", ""),
    ]
    out = []
    for system, place, material, diameter, measure in rows:
        row = {"system": system, "place": place, "material": material, "source": source}
        if diameter:
            row["diameter"] = diameter
        if measure:
            row["measure"] = measure
        out.append(row)
    return out


def main():
    for house, points in POINTS.items():
        path = "{example_" + house + "}"
        calls = [
            call("ui_windows", stop=False),
            call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False),
            call("open", {"path": path}),
        ]
        for kind, at in points.items():
            args = {"kind": kind, "position": at}
            if kind == "gas_meter":
                args["note"] = CITY
            calls.append(call("place_device", args))
        source = "架空（例題）" if house == "g" else f"架空（例題{house.upper()}）"
        calls.append(call("set_pipe_materials", {"rows": materials(source)}, note="屋外の排水管に、描いてある 75φ を足す"))
        calls.append(call("apply_pipe_routes", {"systems": ["gas"]}, note="ガス管：メーターからガス栓と給湯器へ"))
        if house == "e":
            calls.append(call("set_equipment", {"items": EQUIPMENT_E}, note="エアコン：居室は 4 室（LDK・和室・主寝室・子供室）"))
        calls += [
            call("check_drawing_set", {"limit": 80}, stop=False),
            call("save", {"path": path}),
            call("ui_trigger", {"action": "ファイル/終了"}, stop=False),
        ]
        out = HERE / f"example_{house}_gasfix1_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in calls) + "\n]\n", encoding="utf-8", newline="\n")


EQUIPMENT_E = [
    {"kind": "ventilation", "name": "第3種換気（架空）", "count": 3, "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)",
     "source": "架空のカタログ（品番も架空の品番（例題））", "location": "LDK・主寝室・洗面・浴室 壁付け（給気口は各居室）", "control": "24時間連続運転（洗面・浴室は壁スイッチ）"},
    {"kind": "hot_water", "name": "潜熱回収型給湯器（架空）", "count": 1, "value": "モード熱効率 83.7%", "source": "架空のカタログ", "location": "屋外 外壁", "control": "リモコン（湯温）"},
    {"kind": "heating_cooling", "name": "ルームエアコン（架空）", "count": 4, "value": "エネルギー消費効率の区分（い）", "source": "架空のカタログ", "location": "各居室 壁掛け", "control": "リモコン（温度・運転モード）"},
    {"kind": "lighting", "name": "LED 照明（架空）", "count": 1, "value": "全てLED", "source": "架空のカタログ", "location": "各室 天井", "control": "壁スイッチ（入切）"},
]

if __name__ == "__main__":
    main()
