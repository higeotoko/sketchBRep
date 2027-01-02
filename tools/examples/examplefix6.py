"""レーン examplefix6（docs/lanes/examplefix6.md）：例題 E・H の架構を作り直し、跳ね出し梁を受ける 1 階の柱を梁の下端まで届かせる命令の列を書き出す。

    python tools/examples/examplefix6.py

書き出し先は tools/examples/example_<e,h>_examplefix6_calls.json。流し方は examplefix5.py と同じ（base518 より後の、この直しの入った版で）。
同じ入力で作り直すだけで、部品を足す命令は無い。もう 1 度流しても同じ家になる。F・G・J・K・N は、作り直しても柱の頭が変わらないので作っていない。
"""
from __future__ import annotations

import json
from pathlib import Path

import examplefix5  # noqa: F401  （例題の架構・基礎の id の表をそろえる）
from examplefix1 import foundation, frame
from exinput1 import call

HERE = Path(__file__).parent


def main():
    for letter in "eh":
        path = "{example_%s}" % letter
        head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        calls = [*frame(letter, note="架構を今の作り方で作り直す（跳ね出し梁を受ける 1 階の柱の頭を、胴差の下端から跳ね出し梁の下端まで延ばす）"),
                 *foundation(letter), call("fit_walls_to_sill")]
        tail = [call("check_beams", stop=False), call("check_wall_quantity", stop=False), call("column_n_values", stop=False), call("check_frame", stop=False),
                call("check_interference", stop=False), call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False),
                call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{letter}_examplefix6_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
