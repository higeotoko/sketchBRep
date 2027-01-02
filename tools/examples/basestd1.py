"""レーン basestd1（docs/lanes/basestd1.md）：例題 E の建物の周りの地盤の高さを、整地した後の高さに直す命令の列を書き出す。

    python tools/examples/basestd1.py

書き出し先は tools/examples/example_e_basestd1_calls.json。流し方：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_e_basestd1_calls.json --full --var example_e=<.sbr>

- 平成12年建設省告示第1347号 第1 第3項三号：基礎の立上りは、地上部分で 300 mm 以上。基礎天端 GL+376 に、地盤の高い所が GL+125 だったので 251 mm だった。
- 地盤面（平均、GL）を変えずに、測点の高さの平均からの差を 0.6 倍にする：高い所 GL+75（立上り 301 mm）・低い所 GL−75。建物・高さ制限の計算は動かない。
- もう 1 度流しても同じ家になる。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent
GROUND = {"outline": "6be3c160-bab1-4813-929d-124979f1efce", "building": "659ae9c3-a0c8-4a7a-86ab-e331a933e52d", "confirm_building_placement": True,
          "datum": "KBM（架空）", "datum_z": -125, "source": "架空の高低測量（建物の周りを整地した後の高さ）",
          "samples": [[0, 0, 50], [9100, 0, 110], [9100, 7280, 200], [0, 7280, 140]]}


def main():
    path = "{example_e}"
    head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
    calls = [call("set_site_ground", GROUND, note="建物の周りの地盤の高さ 0・100・250・150 → 50・110・200・140（KBM から。平均の +125＝GL は同じ）：高い所でも立上りの地上部分が 300 mm 以上になる")]
    tail = [call("ground_level_table", stop=False), call("foundation_ground_table", stop=False), call("check_wall_quantity", stop=False), call("render_drawing_set", stop=False),
            call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    out = HERE / "example_e_basestd1_calls.json"
    out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
    print(out.name, len(calls))


if __name__ == "__main__":
    main()
