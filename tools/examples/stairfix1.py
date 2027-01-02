"""レーン stairfix1（docs/lanes/stairfix1.md）：例題 K・E の階段まわりの食い違いを直す命令の列を書き出す。

    python tools/examples/stairfix1.py

書き出し先は tools/examples/example_{k,e}_stairfix1_calls.json。流し方（stairfix1 が入った版で）：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_k_stairfix1_calls.json --full --var example_k=<.sbr>

- 配布の .sbr（base496w の a88da3bd の版）へ流す。もう 1 度流しても同じ家になる：階段は決まった位置へ、腰壁は元の位置にある時だけ動かす。
- 部品の id は配布の .sbr の物。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent
K_STAIR, K_WALLS = "847e1806-2397-4c41-b7ad-7e1af7a52701", ["c9cbf41c-5d7e-4a59-a97c-98774b55a7b1", "82c1efec-ae3f-42e3-9b04-fca363ac7780"]
E_STAIR = "b5ca9de7-b4a8-49c2-9738-a91e593b6ba7"


def house_k():
    # 1 階の壁 22 と 2 階の床梁（X1〜X3・Y7）の北の面が y 5525。段は北の壁まで余りが無いので、踏面 269 → 260 で縮める。
    return [call("change_stair", {"id": K_STAIR, "path": [[1300, 5525], [1300, 7735], [520, 7735], [520, 5525]]},
                 note="階段の両方の端を、床梁と壁の面（Y7 通りの 65 mm 北）で止める。床の板の穴は、架構の開口（X1〜X3・Y7〜Y10）と同じになる"),
            call("stretch", {"region": {"min": [800, 6350, 3400], "max": [1950, 6600, 4700]}, "vector": [0, -1012, 0], "ids": K_WALLS}, stop=False,
                 note="2 階の開口の縁の腰壁を、開口の縁の梁（Y7 通り）の上へ。2 度目は動かす物が無い（断りが出てよい）"),
            call("change_device", {"id": "05bf9c4c-0132-4978-86e5-1d7159093c84", "position": [910, 4800, 5811]},
                 note="2 階ホールの煙感知器を階段の側へ 250 mm。階段の上端が 65 mm 北へ動き、階段のまわり 0.9 m の範囲から外れたため")]


def house_e():
    return [call("change_stair", {"id": E_STAIR, "path": [[5005, 3370], [5005, 6310]]},
                 note="階段を 60 mm 南へ寄せ、最後の段を Y8 の床梁の面で止める（踏面 210 のまま）")]


def main():
    for letter, calls in (("k", house_k()), ("e", house_e())):
        path = "{example_%s}" % letter
        head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        tail = [call("stair_info", stop=False), call("check_frame", stop=False), call("check_beams", stop=False), call("check_wall_quantity", stop=False),
                call("permit_checks", {"stage": 9}, stop=False), call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False),
                call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{letter}_stairfix1_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
