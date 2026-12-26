"""レーン examplefix2（docs/lanes/examplefix2.md）：図面の見直し（drawreview6 §3）で見つかった例題の側の間違いを直す命令の列を書き出す（E G H N）。

    python tools/examples/examplefix2.py

書き出し先は tools/examples/example_<家>_examplefix2_calls.json。流し方（家ごとに 1 回。同じレーンのアプリの直しが入った版で）：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_e_examplefix2_calls.json --full --var example_e=<.sbr>

- 流す先は配布の .sbr（base491 の版）。間取りは変えない。仕上げ・ダクト・人の名前は架空。
- I は実在の家なので触らない。
"""
from __future__ import annotations

import json
from pathlib import Path

from examplefix1 import FOUNDATION, frame
from exinput1 import call

HERE = Path(__file__).parent


def foundation(letter, save, note=None):
    args = {"replace": FOUNDATION[letter], "inputs": {}}
    return [call("generate_foundation", {**args, "preview": True}, save=save),
            call("generate_foundation", {**args, "preview": False, "expected_revision": f"${save}.apply.expected_revision"}, note=note)]


def house_e():
    # 汚水管 y=8800 は、ポーチの床と段（y 8886 まで）の下だった。
    y = 9200
    drainage = {
        "no_retaining_wall": True,
        "points": [{"kind": "sewage_basin", "at": [-1500, 3640], "name": "No.1"}, {"kind": "sewage_basin", "at": [-1500, y], "name": "No.2"},
                   {"kind": "sewage_basin", "at": [4550, y], "name": "No.3"}, {"kind": "sewage_basin", "at": [10500, y], "name": "No.4"},
                   {"kind": "sewage_basin", "at": [10500, -1500], "name": "No.5"}, {"kind": "public_basin", "at": [10500, -3500], "note": "φ200（架空）"},
                   {"kind": "rain_basin", "at": [-1500, -1500], "name": "雨水浸透桝1"}, {"kind": "downspout", "at": [-100, -100], "name": "1"},
                   {"kind": "downspout", "at": [-100, 7380], "name": "2"}],
        "rain_outlet": "敷地内浸透（雨水浸透桝 1 か所）（架空）",
        "routes": [{"kind": "sewage", "pipe": "VUφ100", "slope": "1/100",
                    "points": [[-1500, 3640], [-1500, y], [4550, y], [10500, y], [10500, -1500], [10500, -3500]]},
                   {"kind": "rain", "pipe": "VUφ100", "slope": "1/100", "points": [[-100, 7380], [-700, 7380], [-700, -1500], [-1500, -1500]]},
                   {"kind": "rain", "pipe": "VUφ100", "slope": "1/100", "points": [[-100, -100], [-700, -100]]}],
        "sewers": [{"label": "公共下水道（分流式・汚水）φ200（架空）", "points": [[-3000, -5500], [12000, -5500]]}],
        "source": "架空の下水道台帳・現況測量図（例題E）"}
    return [
        # レーン examplefix4：x 65〜715・y 65〜2615。流し・こんろの前に独立柱 X2・Y5（910, 3640）が来ない所。流しは北寄り（窓 AW1 の前）、こんろは南寄り。
        call("change_fixture", {"id": "dec6fe54-2105-420b-9c45-25718779d134", "position": [390, 1340, 600], "front": [1, 0], "mirrored": False},
             note="キッチン：北の戸 AD1 の前（玄関の土間の上）から、西の壁の南の端へ。窓台 FL+900 は、キッチンの高さ 850 より上"),
        call("change_device", {"id": "ffefbf60-ca0e-4e0e-b67c-90fa9276d9c0", "position": [480, 640, 1450]}, note="こんろ：キッチンと一緒に（南寄り。窓の前ではない）"),
        call("change_device", {"id": "2e701f4f-6058-4540-925d-6d16526edb6d", "position": [230, 640, 2940], "airflow": [-1, 0]},
             note="レンジフード：こんろの上。排気の穴は、間柱（Y 455）と筋かい（この高さで Y 760 から）の間"),
        call("set_site_drainage", drainage, note="汚水ます No.2・No.3・No.4 と汚水管を、ポーチの段の外（Y 9200）へ"),
    ]


def house_g():
    import example_g
    args = next(c["args"] for c in example_g.build("") if c["tool"] == "set_height_study")
    return [call("set_height_study", args, note="道路斜線の後退 3.575 m（庇の先）→ 3.564 m（ポーチの先。敷地の図の値と同じ、小さい方＝安全側）")]


def house_h():
    return (foundation("h", "x1", "人通口をふさいでいる土台の継手を書き留める")
            + frame("h", note="土台の継手を人通口の場所から、2 階の床の胴差の継手を上の柱の足元から外す")
            + foundation("h", "x2", "人通口を、空いた所（X6〜X7・Y9 通り）へ")
            + [call("change_device", {"id": "a89751d9-e520-45d5-aa00-684b6ad76995", "duct": "φ150 亜鉛鉄板（東の外壁へ。架空）"},
                    note="レンジフードから東の壁までのダクト")])


def house_n():
    return [
        call("change_device", {"id": "d9a925e9-9724-450b-b375-6d5c8e3c839e", "position": [5460, 4205, 600]}, note="床下点検口：大引・床束の間へ 345 mm"),
        call("set_project_outline", {"items": {"form_supervisor_name": "架空 監理者N"}}, note="工事監理者の名前が例題 F の物だった"),
        call("make_earth_floor", {"room": "51511c3b-7b15-4920-bc13-dc010edd5dca", "finish": "300角タイル（架空）"}, note="玄関の土間の仕上げ（ポーチと同じ）"),
    ]


def main():
    for letter, calls in (("e", house_e()), ("g", house_g()), ("h", house_h()), ("n", house_n())):
        path = "{example_%s}" % letter
        head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        tail = [call("check_beams", stop=False), call("check_wall_quantity", stop=False), call("column_n_values", stop=False), call("check_frame", stop=False),
                call("permit_checks", {"stage": 9}, stop=False), call("render_drawing_set", stop=False),
                call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{letter}_examplefix2_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
