"""レーン stairfix2（docs/lanes/stairfix2.md）：例題 H の階段と、下の物入の納まりを直す命令の列を書き出す。

    python tools/examples/stairfix2.py

書き出し先は tools/examples/example_h_stairfix2_calls.json。流し方（stairfix2 が入った版で。前の版では折り返しに踏面 135 の段が出る）：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_h_stairfix2_calls.json --full --var example_h=<.sbr>

- 配布の .sbr（base496w の版）へ流す。もう 1 度流しても同じ家になる：階段と天井は決まった値にし、壁の開口は 2 度目は断られる。
- 部品の id は配布の .sbr の物。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent
STAIR, WALL, STORE = "91909dad-18f4-4eea-a6c2-dc4b54454bed", "cab7381e-752f-4064-909e-d029bac8a0e6", "5aa14120-acf8-489b-bafa-07858a53eb1d"


def house_h():
    return [
        # 物入の北の壁（Y8 通り、厚さ 130、y 6305〜6435）の南の面と、Y7 通りの壁の北の面（y 5525）の間が、階段の幅 780 と同じ。
        call("change_stair", {"id": STAIR, "path": [[2210, 6830], [455, 6830], [455, 5915], [2210, 5915]]},
             note="階段の後半を 135 mm 南へ。2 本の間に壁 17 が立つ。折り返しは壁の分だけ長い 1 つの踊り場（踏面 227.5 のまま）"),
        # 踊り場の裏は床から 1,230 mm。そこから上、踊り場の幅（x 65〜845）だけ壁を開ける。
        call("place_openings", {"host": WALL, "at": [455, 6435, 2700], "face_normal": [0, 1, 0], "width": 780, "height": 1710, "sill": 1230}, stop=False,
             note="踊り場の所だけ、壁 17 を踊り場の裏で止める。2 度目はもう開いている（断りが出てよい）"),
        call("set_opening_no_fitting", {"host": WALL, "no_fitting": True}, note="建具の無い開口（踊り場が通る所）"),
        # 平らな天井を段の裏（1,230 mm）より下げると入口の戸（高さ 2,000）に当たるので、天井なしにする。
        call("set_room_finish", {"id": STORE, "ceiling_height": 0, "no_ceiling": True, "ceiling": "天井なし（階段下）", "ceiling_base": "なし", "cornice": "なし"},
             note="1 階の階段下の物入：平らな天井（CH 2,400）をやめ、段の裏のままにする"),
    ]


def main():
    path, calls = "{example_h}", house_h()
    head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
    tail = [call("stair_info", stop=False), call("check_frame", stop=False), call("check_beams", stop=False), call("check_wall_quantity", stop=False),
            call("permit_checks", {"stage": 9}, stop=False), call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False),
            call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    out = HERE / "example_h_stairfix2_calls.json"
    out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
    print(out.name, len(calls))


if __name__ == "__main__":
    main()
