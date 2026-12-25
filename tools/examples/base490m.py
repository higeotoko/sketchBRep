"""base490 の合流（docs/lanes/base490m.md）：例題の直しの sheeteyes2 と examplefix1 を、流す順に 1 本の台本にする（E F G H J K N）。

    python tools/examples/base490m.py

書き出し先は tools/examples/example_<家>_base490m_calls.json。流し方（家ごとに 1 回。前の 2 つの台本は流さない）：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_f_base490m_calls.json --full --var example_f=<.sbr>

- 流す先は配布の .sbr（base487 の版。sheeteyes1 まで流し済み）。2 回流さない（窓の移動などが重なる）。
- 値と部品の id は sheeteyes2.py・examplefix1.py の物。ここで変えるのは、2 つがぶつかる所と、例題 H の基礎の深さ・見付面積だけ。
- I は実在の家なので触らない。
"""
from __future__ import annotations

import json
from pathlib import Path

import examplefix1
import sheeteyes2
from exinput1 import call

HERE = Path(__file__).parent

# 例題 H：地盤の低い所（GL−400）で根入れが 50 mm だった。告示1347号 第1 第3項四号の 120 mm を満たすよう、外周の根入れ部を 150 → 200 に。
examplefix1.H_FOUNDATION["edge_depth"] = 200


def wind_h():
    """例題 H の見付面積：架構を作り直すと軒の先が少し動き、図の値が 0.01〜0.07 m² 変わる。入力を図の値にそろえる（ほかは配布の .sbr の値のまま）。"""
    c = examplefix1.wall_height("h", 8.005)  # 建物の高さは今の値と同じ
    for floor, x, y in zip(c["args"]["inputs"]["floors"], (52.34, 18.64), (41.53, 18.59)):
        floor["wind_x_m2"], floor["wind_y_m2"] = x, y
    c["note"] = "見付面積を、作り直した架構の図の値に（1 階 52.34・41.53、2 階 18.64・18.59 m²）"
    return c


def merged():
    first, out = {}, {}
    sheeteyes2.wrap = lambda letter, calls: first.__setitem__(letter, calls)
    sheeteyes2.main()
    for letter, calls in examplefix1.houses():
        # 壁量計算の入力は丸ごと入れ替わる：両方にある J・K は sheeteyes2 の物（建物の高さも同じ値、見付面積と Wd も入る）だけを流す。
        given = [c for c in first[letter] if c["tool"] == "set_wall_calculation"]
        own = [c for c in calls if c["tool"] == "set_wall_calculation"]
        if given and own:
            assert given[0]["args"]["inputs"]["height_m"] == own[0]["args"]["inputs"]["height_m"], letter
            calls = [c for c in calls if c["tool"] != "set_wall_calculation"]
        out[letter] = first[letter] + calls + ([wind_h()] if letter == "h" else [])
    return out


def main():
    for letter, calls in merged().items():
        path = "{example_%s}" % letter
        head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        tail = [call("check_beams", stop=False), call("check_wall_quantity", stop=False), call("column_n_values", stop=False),
                call("check_frame", stop=False), call("permit_checks", {"stage": 9}, stop=False), call("render_drawing_set", stop=False),
                call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}),
                call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{letter}_base490m_calls.json"
        lines = ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail)
        out.write_text("[\n" + lines + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
