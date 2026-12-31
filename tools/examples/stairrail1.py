"""レーン stairrail1（docs/lanes/stairrail1.md）：例題 E・F・G・H・K・N の階段の、壁の無い所の手すりを受ける命令の列を書き出す。

    python tools/examples/stairrail1.py

書き出し先は tools/examples/example_<家>_stairrail1_calls.json。流し方：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_e_stairrail1_calls.json --full --var example_e=<.sbr>

- E：幅 780 は壁と壁の間いっぱい。側板を外に付けると床梁・柱・壁に当たり、幅の内の両側に付けると有効な幅が 750 を切る。段板の下に
  入るささら桁なら、どちらも起きない（有効な幅 780）。親柱と手すり子は、壁の無い左の 1〜10 段目だけ。その上は 2 階の壁に受けが付く。
- F・G・H・K・N：階段の形（箱）は変えず、壁の無い所に 90 角の親柱と手すり子だけを立てる。90 角の出は 100 mm なので、有効な幅は 780 のまま。
- もう 1 度流しても同じ家になる。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent
RAIL = {"newel_size": 90, "balusters": "open"}
KEEP = "壁の無い所だけに 90 角の親柱と手すり子を立てる。階段の形・幅・段数・踏面は変えない"
HOUSES = {
    "e": ("b5ca9de7-b4a8-49c2-9738-a91e593b6ba7", {"style": "boards", "thickness": 30, "riser_boards": True, "riser_thickness": 15, "stringer": "both",
                                                   "stringer_style": "cut", "stringer_thickness": 30},
          "踏板・蹴込み板・ささら桁（段板の下、両側）の階段にし、壁の無い所だけに 90 角の親柱と手すり子を立てる。幅・段数・踏面は変えない"),
    "f": ("3e45516f-53ed-403a-869d-b6b9f489a464", {}, KEEP),
    "g": ("abfc5294-7d09-4945-861d-4ff27d9307b2", {}, KEEP),
    "h": ("91909dad-18f4-4eea-a6c2-dc4b54454bed", {}, KEEP),
    "k": ("847e1806-2397-4c41-b7ad-7e1af7a52701", {}, KEEP),
    "n": ("f8fc85d9-466b-46f5-aee5-c294fbb1a8e2", {}, KEEP),
}


def main():
    for house, (stair, shape, note) in HOUSES.items():
        path = "{example_" + house + "}"
        head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        calls = [call("change_stair", {"id": stair, **shape, **RAIL}, note=note)]
        tail = [call("stair_info", {"id": stair}, stop=False), call("check_interference", stop=False), call("check_wall_quantity", stop=False), call("render_drawing_set", stop=False),
                call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{house}_stairrail1_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
