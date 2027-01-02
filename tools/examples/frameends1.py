"""レーン frameends1（docs/lanes/frameends1.md）：例題 5 棟（F・G・H・K・N）の、けらばの桁を 1 本で通し、開口の上の床梁を 1 本にする命令の列を書き出す。

    python tools/examples/frameends1.py

書き出し先は tools/examples/example_<家>_frameends1_calls.json。流し方：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_n_frameends1_calls.json --full --var example_n=<.sbr>

- run_beams_to_verge（けらばの桁・継手の位置）、merge_opening_beams（開口の上の梁）、同じ入力での基礎の作り直しだけ。手で直した材は残す。何度流しても同じ。
- 例題 N だけ：別の材だったけらばの桁の端金物が、けらばの先から 20 mm 出て見付面積（Y 方向）に数えられていた。1 本になると無くなるので、
  壁量計算の見付面積の入力を、算定図の区画の和に合わせる（1 階 56.26→56.11、2 階 24.89→24.74 m²）。
- subfloor1 の命令の列を流した後に流す。
- 例題 E・J は入れない：直す所が無く、流しても何も動かない。例題 I も入れない：直す所が無く、架構を作り直すと、前の版で作った関係の無い材が動く。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call
from outerdefault1 import HOUSES

HERE = Path(__file__).parent
FOUNDATIONS = {house: foundation for house, (_, foundation) in HOUSES.items() if house in "fghkn"}


def main():
    for house, foundation in sorted(FOUNDATIONS.items()):
        path = "{example_" + house + "}"
        calls = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        for tool, args, save, note in (("run_beams_to_verge", {"on_modified": "preserve"}, "xv", "けらばの桁を 1 本で通し、継手を持ち出しの内側の柱間から離す"),
                                       ("merge_opening_beams", {"on_modified": "preserve"}, "xo", "開口の上の床梁を、床梁と同じ高さの 1 本にする"),
                                       ("generate_foundation", {"replace": foundation, "inputs": {}}, "xb", "架構を作り直したので、基礎も同じ入力で作り直す")):
            calls.append(call(tool, {**args, "preview": True}, save=save))
            calls.append(call(tool, {**args, "preview": False, "expected_revision": f"${save}.apply.expected_revision"}, note=note))
        if house == "n":
            given = json.loads((HERE / "example_n_examplefix4_calls.json").read_text(encoding="utf-8"))
            args = next(c["args"] for c in given if c["tool"] == "set_wall_calculation")
            args["inputs"]["floors"][0]["wind_y_m2"] = 56.11
            args["inputs"]["floors"][1]["wind_y_m2"] = 24.74
            calls.append(call("set_wall_calculation", args, note="Y 方向の見付面積：けらばの先に出ていた端金物が無くなった図の、区画の和に"))
        calls += [*(call(t, stop=False) for t in ("check_wall_quantity", "column_n_values", "check_beams", "check_frame", "check_interference", "render_drawing_set")),
                  call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{house}_frameends1_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in calls) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
