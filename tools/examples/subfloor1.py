"""レーン subfloor1（docs/lanes/subfloor1.md）：例題 7 棟の床下地合板の端を、際根太・受け材に載せる命令の列を書き出す。

    python tools/examples/subfloor1.py

書き出し先は tools/examples/example_<家>_subfloor1_calls.json。流し方：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_f_subfloor1_calls.json --full --var example_f=<.sbr>

- support_floor_edges（架構を edge_joists: beside_wall で作り直す。手で直した材は残す）と、同じ入力での基礎の作り直しだけ。何度流しても同じ。
- 動くのは 1 階が根太床の E・F・G・N。H・J・K は根太レスで、合板はもとから土台・胴差に載っているので、値だけが入る。
- 例題 I は入れない：根太レスで直す所が無く、架構を作り直すと、前の版で作った柱・桁・まぐさなど床と関係の無い材が動く。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call
from outerdefault1 import HOUSES

HERE = Path(__file__).parent
FOUNDATIONS = {house: foundation for house, (_, foundation) in HOUSES.items()}


def main():
    for house, foundation in sorted(FOUNDATIONS.items()):
        path = "{example_" + house + "}"
        calls = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        for tool, args, save, note in (("support_floor_edges", {"on_modified": "preserve"}, "xf", "壁ぎわの根太を際根太にして、床下地合板の端を載せる"),
                                       ("generate_foundation", {"replace": foundation, "inputs": {}}, "xb", "架構を作り直したので、基礎も同じ入力で作り直す")):
            calls.append(call(tool, {**args, "preview": True}, save=save))
            calls.append(call(tool, {**args, "preview": False, "expected_revision": f"${save}.apply.expected_revision"}, note=note))
        calls += [*(call(t, stop=False) for t in ("check_wall_quantity", "column_n_values", "check_beams", "check_frame", "check_interference", "render_drawing_set")),
                  call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{house}_subfloor1_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in calls) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
