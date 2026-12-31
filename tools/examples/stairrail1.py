"""レーン stairrail1（docs/lanes/stairrail1.md）：例題 E の階段の、壁の無い側の手すりを受ける命令の列を書き出す。

    python tools/examples/stairrail1.py

書き出し先は tools/examples/example_e_stairrail1_calls.json。流し方：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_e_stairrail1_calls.json --full --var example_e=<.sbr>

- 幅 780 は壁と壁の間いっぱい。側板を外に付けると床梁・柱・壁に当たり、幅の内の両側に付けると有効な幅が 750 を切る。段板の下に入る
  ささら桁なら、どちらも起きない（有効な幅 780）。
- 壁の無い所（上がって左の 1〜10 段目）だけに親柱と手すり子。その上は 2 階の壁に受けが付く。
- もう 1 度流しても同じ家になる。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent
STAIR = "b5ca9de7-b4a8-49c2-9738-a91e593b6ba7"


def main():
    path = "{example_e}"
    head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
    calls = [call("change_stair", {"id": STAIR, "style": "boards", "thickness": 30, "riser_boards": True, "riser_thickness": 15,
                                   "stringer": "both", "stringer_style": "cut", "stringer_thickness": 30, "newel_size": 90, "balusters": "open"},
                  note="踏板・蹴込み板・ささら桁（段板の下、両側）の階段にし、壁の無い所だけに 90 角の親柱と手すり子を立てる。幅・段数・踏面は変えない")]
    tail = [call("stair_info", {"id": STAIR}, stop=False), call("check_interference", stop=False), call("check_wall_quantity", stop=False), call("render_drawing_set", stop=False),
            call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    out = HERE / "example_e_stairrail1_calls.json"
    out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
    print(out.name, len(calls))


if __name__ == "__main__":
    main()
