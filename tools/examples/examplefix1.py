"""レーン examplefix1（docs/lanes/examplefix1.md）：例題の家そのものを直す命令の列を書き出す（梁・跳ね出し梁の根元・間柱・底盤・高さの入力）。

    python tools/examples/examplefix1.py

書き出し先は tools/examples/example_<家>_examplefix1_calls.json。流し方はほかの calls と同じ：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_f_examplefix1_calls.json --full --var example_f=<.sbr>

- 部品の id と架構の鍵は、配布の .sbr（base487 の版）の物。アプリの直し（ConstructionFrame.cpp、同じレーン）が入った版で流す。
- I は実在の家なので触らない。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent
FRAME = {"e": "659ae9c3-a0c8-4a7a-86ab-e331a933e52d", "f": "84020fd6-8ab4-4cb0-8fb4-816350de0d32", "g": "b0923305-1bc7-41b5-b04b-67ac7e388d15", "h": "c44d2e08-8f40-43f9-a97d-0364d95c326d",
         "k": "ccdda57f-cf64-42af-845d-27bf6d1b333b", "n": "7314b561-48ad-48b8-a02a-5506e41e61fe"}
FOUNDATION = {"e": "d9f174a3-b9d2-4333-9ce3-a8b59417aee4", "f": "83f6a28b-6dec-4417-94a9-2e99adb1f188", "g": "3ddd10b7-0787-433d-b2dc-01792daead2f",
              "h": "6958f4c1-8621-4265-9d2d-59329b8588e9", "k": "07ae86ae-9710-4eb0-9c07-c14d478278bc", "n": "55ff56aa-8d7f-4a24-a474-ef26158227ce"}


def wrap(letter, calls):
    path = "{example_%s}" % letter
    head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False),
            call("open", {"path": path})]
    tail = [call("check_beams", stop=False), call("check_wall_quantity", stop=False), call("column_n_values", stop=False), call("check_frame", stop=False),
            call("permit_checks", {"stage": 9}, stop=False), call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False),
            call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    out = HERE / f"example_{letter}_examplefix1_calls.json"
    lines = ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail)
    out.write_text("[\n" + lines + "\n]\n", encoding="utf-8", newline="\n")
    print(out.name, len(calls))


def frame(letter, inputs=None, note=None):
    args = {"replace": FRAME[letter], "on_modified": "preserve", "inputs": inputs or {}}
    return [call("generate_frame", {**args, "preview": True}, save="xf"),
            call("generate_frame", {**args, "preview": False, "expected_revision": "$xf.apply.expected_revision"}, note=note)]


def foundation(letter, inputs=None, note="架構を作り直したので、基礎も同じ入力で作り直す"):
    args = {"replace": FOUNDATION[letter], "inputs": inputs or {}}
    return [call("generate_foundation", {**args, "preview": True}, save="xb"),
            call("generate_foundation", {**args, "preview": False, "expected_revision": "$xb.apply.expected_revision"}, note=note)]


def d(**by):
    """d(_270=[...], _300=[...]) -> member_sections（鍵ごとの断面）"""
    return {key: f"TIMBER-120x{mm[1:]}" for mm, keys in by.items() for key in keys}


def wall_height(letter, metres):
    """壁量計算の入力の「建築物の高さ」だけを変える（ほかは配布の .sbr の値のまま）。"""
    stored = json.loads((HERE.parents[1] / "examples" / f"example_{letter}.sbr").read_text(encoding="utf-8"))["wallCalculation"]
    inputs = json.loads(stored) if isinstance(stored, str) else stored
    inputs = {k: v for k, v in inputs.items() if k not in ("table_snapshot", "schema_version")}
    return call("set_wall_calculation", {"inputs": {**inputs, "height_m": metres}},
                note=f"建築物の高さ {inputs['height_m']} → {metres} m（モデルの最高の高さ、地盤面から）")


F = "架空（例題の作り）"


def e_calls():
    return [
        # 和室の南の窓：X8〜X10 の間（中心 7,479.5）では、バルコニーの跳ね出し梁 X9・X10 の根元が窓の上。1 間西（X7〜X9、中心 6,370）へ。
        call("move_opening", {"host": "2083ca74-ecb2-4653-8b65-50e82d153866", "opening": 2, "by": [-1109.5, 0, 0]},
             note="和室の南の窓を X7〜X9 の間へ：跳ね出し梁 X9・X10 の根元に 1 階の柱が立つ"),
        # 定尺 6 m：跳ね出しと一体の床梁（4,586・8,226 mm）が 4 m の定尺に納まらない。6 m にすると途中の柱 X9Y5 が自動で立たないので名前で入れる。
        *frame("e", {"stock_length": 6000, "columns": [[1, 4], [3, 4], [5, 4], [6, 4], [7, 4], [9, 4], [8, 4]], "member_sections": d(_270=["floor/2/beam/1", "balcony/0cd7278c-7d82-417f-a4fe-325f02f5eccc/beam/8190"], _300=["floor/2/beam/3", "floor/2/beam/5", "floor/2/beam/8", "floor2/rim/0,0-10,0", "floor2/rim/0,8-10,8"])},
               "2 階の床梁 5 本のせい（X2・X10：270、X4・X6・X9：300）と、それを窓の上で受ける南・北の胴差 300"),
        *foundation("e"),
    ]


BEAMS_FN = d(_270=["floor/2/beam/1", "floor/2/beam/3", "floor2/rim/0,0-8,0"],
             _300=["floor/2/beam/4", "floor/2/beam/6/opening/0", "support/1/2,4-4,4", "floor2/cross/7/4", "floor2/cross/7/6"])


def f_calls():
    return [*frame("f", {"member_sections": BEAMS_FN}, "2 階の床梁（X2・X4：270、X5・X7・Y8：300）と、Y5 の戸の上の受け梁 300、X4 の床梁を窓の上で受ける南の胴差 270"), *foundation("f")]


def g_calls():
    return [*frame("g", {"member_sections": d(_270=["floor2/cross/5/6", "floor2/cross/5/7", "floor2/cross/5/9", "floor/2/beam/7/opening/0", "floor/2/beam/9/opening/0"])}, "Y6 の床梁と、そこで取り合う X8・X10 の床梁 270"), *foundation("g")]


def h_calls():
    board = {"n_m2": 100, "source": F}
    return [
        call("set_load_inputs", {"parts": {
            "roof:slate": {"row": "roof_thick_slate"}, "wall_out:exterior_siding": {"n_m2": 200, "source": F},
            "wall_in:exterior_siding": board, "wall_out:interior_board": board, "wall_in:interior_board": board, "ceiling": board,
            "floor": {"row": "floor_board"}, "floor_upper": {"row": "floor_board"}}},
             note="仕上げの重さ（梁の検討が未評価だった）。屋根は、薄い化粧スレートの行が令第84条の表に無いので、重い方の「厚形スレート」の行"),
        call("set_beam_timber", {"roles": {"default": {"row": "ungraded/sugi", "e": 7000, "e_source": F}}},
             note="梁の材（この家の構造材料の入力「すぎ 無等級」と同じ行。ヤング係数は架空の値）"),
        *frame("h", H_FRAME, "間柱の足元（アプリの直し）と、X6・X7 の 2 階床梁の途中の受け、X6・X7 と南の胴差の一部・北の胴差 300"),
        *foundation("h", H_FOUNDATION, "底盤 180 mm：D13 の 4 段（52 mm）が、かぶり 下 60・上 40 の間に入る"),
    ]


# 定尺 6 m（跳ね出しと一体の床梁 5,496・8,226 mm）。X6・X7 の床梁は、支えの間 4,550 で 300 が要る。窓の上で受ける胴差も同じせいにする。
H_FRAME = {"stock_length": 6000, "member_sections": d(_300=[
    "floor/2/beam/6", "floor/2/beam/7", "floor2/rim/0,0-10,0", "floor2/rim/0,0-10,0/balcony1", "floor2/rim/0,0-10,0/balcony2", "floor2/rim/0,9-10,9"])}
H_FOUNDATION = {"slab_thickness": 180}


def k_calls():
    return [wall_height("k", 7.514), *frame("k", {"stock_length": 6000, "member_sections": {"floor2/rim/0,11-8,11": "TIMBER-105x390"}}, "2 階の間柱の足元（アプリの直し）と、X4 の床梁（390）を窓の上で受ける北の胴差 390、定尺 6 m（跳ね出しと一体の床梁 10,963 mm の継手）"), *foundation("k")]


def n_calls():
    own = {f"column/{i}/4/2": "TIMBER-120x120" for i in (2, 3, 4, 7)}  # exinput1 の値のまま
    return [wall_height("n", 7.875), *frame("n", {"member_sections": {**own, **BEAMS_FN}}, "F と同じ床梁のせい"), *foundation("n")]


if __name__ == "__main__":
    for letter, calls in (("e", e_calls()), ("f", f_calls()), ("g", g_calls()), ("h", h_calls()), ("j", [wall_height("j", 4.933)]),
                          ("k", k_calls()), ("n", n_calls())):
        wrap(letter, calls)
