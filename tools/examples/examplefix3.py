"""レーン examplefix3（docs/lanes/examplefix3.md）：examplefix2 §4 の、ほかの例題にある同じ間違いを直す命令の列を書き出す（E F G H K N）。

    python tools/examples/examplefix3.py

書き出し先は tools/examples/example_<家>_examplefix3_calls.json。流し方（家ごとに 1 回だけ。examplefix2 のアプリの直しが入った版で）：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_f_examplefix3_calls.json --full --var example_f=<.sbr>

- E・G・H・N は example_<家>_examplefix2_calls.json を流した後の .sbr へ、F・K は配布の .sbr（base491 の版）へ流す。
- 間取りは変えない。仕上げ・ダクトは架空。I は実在の家なので触らない。
"""
from __future__ import annotations

import json
from pathlib import Path

from examplefix1 import FOUNDATION, frame
from exinput1 import call

HERE = Path(__file__).parent
BARS = {"height": 330, "width": 600, "reinforcement": {"bar": "D13", "extend": 550, "diagonal": "D10", "anchorage": 400}}
TILE = "300角タイル（架空）"
ROOM = {"e": "e4a8b7e0-85bc-4604-a3eb-c1a1a0af213e", "f": "43f56807-9cd5-4073-bc14-25b154102904", "g": "d8f35d0f-11c1-4f23-9e0f-39ba19fa5e5a", "h": "e264eac0-e3b5-461b-8308-901d38b00f73", "k": "64b1a8df-3f77-4fec-8c50-e529feefec9a"}  # 土間のある室
HATCH = {"e": "78d9ba6e-13bd-4f2a-a8b6-cbd35439ecae", "f": "55c23e85-69b3-4ec6-bdb2-4d2bfef98851",
         "g": "1c72932c-19a7-4c28-961a-4c6fde734456", "h": "62490af2-ecae-42a7-8716-c4f26b41ab89"}
HOOD = {"f": "39200947-1b81-4afb-a611-4ab763b883b3", "n": "29374089-7346-4db2-b4ab-09e3d859bd3b"}


def passages(letter, places, save, note):
    args = {"replace": FOUNDATION[letter], "inputs": {"passages": [{"at": at, **BARS} for at in places]}}
    return [call("generate_foundation", {**args, "preview": True}, save=save),
            call("generate_foundation", {**args, "preview": False, "expected_revision": f"${save}.apply.expected_revision"}, note=note)]


def hatch(letter, at):
    return call("change_device", {"id": HATCH[letter], "position": at}, note="床下点検口：大引・床束に当たらない所へ")


def finish(letter):
    return call("set_earth_floor_finish", {"room": ROOM[letter], "finish": "300角磁器タイル（例題の作り）" if letter == "h" else TILE}, note="玄関の土間の仕上げ（未入力だった）")


def duct(letter):
    return call("change_device", {"id": HOOD[letter], "duct": "φ150 亜鉛鉄板（西の外壁へ。架空）"}, note="レンジフードから西の壁までのダクト")


def drainage(house, slope=None):
    import importlib
    args = importlib.import_module(f"example_{house}").DRAINAGE
    return [call("set_site_drainage", args, note="汚水ますと汚水管を、ポーチ・勝手口の段の外へ"),
            call("apply_pipe_routes", {"systems": ["drain"], **({"drain_slope": slope} if slope else {})}, note="宅内の排水管を、動かしたますへ引き直す")]


NEW = "人通口を、柱とアンカーボルトの無い所へ"


def house_e():
    return [hatch("e", [6920, 4895, 600]), finish("e")]


def house_f():
    return [hatch("f", [5460, 4205, 600]), duct("f"), finish("f"), *passages("f", [[2730, 3640]], "p1", NEW)]


def house_g():
    return [hatch("g", [6825, 3295, 600]), finish("g"), *drainage("g"), *passages("g", [[6825, 2730]], "p1", NEW),
            *frame("g", note="胴差の継手を、2 階の柱の足元から外す"), *passages("g", [[6825, 2730]], "p2", "架構に合わせて作り直す（入力は同じ）")]


def house_h():
    return [hatch("h", [5460, 6025, 630]), finish("h")]


def house_k():
    return [finish("k"), *drainage("k", "1/50"), *passages("k", [[5460, 9460], [910, 4910], [1820, 7640]], "p1", NEW)]


def house_n():
    return [duct("n"), *passages("n", [[2730, 3640]], "p1", NEW)]


def main():
    for letter, calls in (("e", house_e()), ("f", house_f()), ("g", house_g()), ("h", house_h()), ("k", house_k()), ("n", house_n())):
        path = "{example_%s}" % letter
        head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        tail = [call("check_beams", stop=False), call("check_wall_quantity", stop=False), call("column_n_values", stop=False), call("check_frame", stop=False),
                call("permit_checks", {"stage": 9}, stop=False), call("render_drawing_set", stop=False),
                call("check_drawing_set", {"limit": 80}, stop=False), call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{letter}_examplefix3_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
