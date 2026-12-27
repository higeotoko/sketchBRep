"""例題 F・G・N の架構を、同じ入力で作り直す命令の列を書き出す（docs/lanes/framefix3.md、base497）。

    python tools/examples/framefix3.py

書き出し先は tools/examples/example_{f,g,n}_framefix3_calls.json。流し方は stairfix2.py と同じ。
E・H・J・K は作り直しても部材が変わらないので、台本は無い。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent
FRAMES = {
    "f": "84020fd6-8ab4-4cb0-8fb4-816350de0d32",
    "g": "b0923305-1bc7-41b5-b04b-67ac7e388d15",
    "n": "7314b561-48ad-48b8-a02a-5506e41e61fe",
}


def main():
    for house, frame in FRAMES.items():
        path = "{example_" + house + "}"
        args = {"replace": frame, "on_modified": "preserve", "inputs": {}}
        preview = call("generate_frame", {**args, "preview": True})
        preview["save"] = "xf"
        calls = [
            call("ui_windows", stop=False),
            call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False),
            call("open", {"path": path}),
            preview,
            call("generate_frame", {**args, "preview": False, "expected_revision": "$xf.apply.expected_revision"},
                 note="架構の作り直し：受け梁の端を、上を渡る梁に合わせる（framefix3）"),
            call("check_frame", stop=False),
            call("check_beams", stop=False),
            call("check_wall_quantity", stop=False),
            call("render_drawing_set", stop=False),
            call("check_drawing_set", {"limit": 80}, stop=False),
            call("save", {"path": path}),
            call("ui_trigger", {"action": "ファイル/終了"}, stop=False),
        ]
        out = HERE / f"example_{house}_framefix3_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in calls) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
