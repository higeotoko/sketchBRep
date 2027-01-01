"""レーン outerdefault1（docs/lanes/outerdefault1.md）：例題 E・F・G・H・J・K・N の外周の横架材を「柱の外面」にする命令の列を書き出す。

    python tools/examples/outerdefault1.py

書き出し先は tools/examples/example_<家>_outerdefault1_calls.json。流し方：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_f_outerdefault1_calls.json --full --var example_f=<.sbr>

- 架構を outer_beams: column_face で作り直し（手で直した材は残す）、基礎も同じ入力で作り直す。J・K は横架材が柱と同じ幅なので、何も動かない
  （値だけが入る）。例題 I は実在の家なので入れない。
- F・N：120 角の通し柱が室内と窓の側へ 7.5 mm 寄る。その隣の 1 階の窓 2 つを、柱から離れる向きへ 8 mm 動かす。N の幅 780 の窓 2 つ（壁 2）は
  もとから柱の間に入らないので、F と同じ品の幅 740（07409）に替えてから動かす。
- 1 度だけ流す（窓は「今の所から 8 mm」動く）。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent
# 架構・基礎
HOUSES = {
    "e": ("659ae9c3-a0c8-4a7a-86ab-e331a933e52d", "d9f174a3-b9d2-4333-9ce3-a8b59417aee4"),
    "f": ("84020fd6-8ab4-4cb0-8fb4-816350de0d32", "83f6a28b-6dec-4417-94a9-2e99adb1f188"),
    "g": ("b0923305-1bc7-41b5-b04b-67ac7e388d15", "3ddd10b7-0787-433d-b2dc-01792daead2f"),
    "h": ("c44d2e08-8f40-43f9-a97d-0364d95c326d", "6958f4c1-8621-4265-9d2d-59329b8588e9"),
    "j": ("c8811b53-fa5b-4999-928f-50d5b8ef96aa", "d5413ec4-da7b-4809-aa2b-15134b0249e7"),
    "k": ("ccdda57f-cf64-42af-845d-27bf6d1b333b", "07ae86ae-9710-4eb0-9c07-c14d478278bc"),
    "n": ("7314b561-48ad-48b8-a02a-5506e41e61fe", "55ff56aa-8d7f-4a24-a474-ef26158227ce"),
}
# (壁, 窓)：動かす窓と、幅を替える窓
WINDOWS = {
    "f": [("89c8047d-4e9f-4cd5-b510-ce8ea9514b88", "opening-3b603f71-bd53-4dc2-836b-d8c979c1e254"),
          ("0e43daa9-4c1b-4d27-8151-765383245092", "opening-f1b74c62-4136-481f-bfd0-cd4e6736ee70")],
    "n": [("34c19f01-cc4a-4168-b148-9ce2937741bf", "opening-c0c26720-471a-4077-ac0d-6966291512fe"),
          ("18917a40-8ec6-4c9b-a510-f0d1d2b487b9", "opening-361e10ab-cac2-49d9-b2e4-c94c28f6d1e0")],
}
NARROWER = {"n": [("34c19f01-cc4a-4168-b148-9ce2937741bf", "opening-bb1fdf68-6c91-4351-b15c-30bb45549a90"),
                  ("34c19f01-cc4a-4168-b148-9ce2937741bf", "opening-c0c26720-471a-4077-ac0d-6966291512fe")]}


def main():
    for house, (frame, foundation) in HOUSES.items():
        path = "{example_" + house + "}"
        calls = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        for wall, opening in NARROWER.get(house, []):
            calls.append(call("set_opening_sash", {"host": wall, "opening_id": opening, "size": "inner", "product": "lixil-fgh-sliding-zairai-mado-07409", "frame": "ブリッジ枠",
                                                   "glass": 0, "grade": "網入り", "accessory": "付属部材無し"},
                              note="幅 780（07809）→ 740（07409）：枠とすき間が両脇の柱の間に入る規格の幅"))
        for wall, opening in WINDOWS.get(house, []):
            calls.append(call("move_opening", {"host": wall, "opening": opening, "by": [-8, 0, 0], "frame_follows": False},
                              note="通し柱が外の面をそろえて 7.5 mm 寄るので、枠のすき間の分だけ離す（架構は次で作り直す）"))
        for tool, group, inputs, save, note in (("generate_frame", frame, {"outer_beams": "column_face"}, "xf", "外周の土台・胴差・桁と太い通し柱の外の面を、柱の外の面にそろえる"),
                                                ("generate_foundation", foundation, {}, "xb", "架構を作り直したので、基礎も同じ入力で作り直す")):
            args = {"replace": group, "inputs": inputs, **({"on_modified": "preserve"} if tool == "generate_frame" else {})}
            calls.append(call(tool, {**args, "preview": True}, save=save))
            calls.append(call(tool, {**args, "preview": False, "expected_revision": f"${save}.apply.expected_revision"}, note=note))
        calls += [call("fit_walls_to_sill"), *(call(t, stop=False) for t in ("check_wall_quantity", "column_n_values", "check_beams", "check_frame", "check_interference", "render_drawing_set")),
                  call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{house}_outerdefault1_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in calls) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
