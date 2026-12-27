"""レーン comparefix1（docs/lanes/comparefix1.md）：例題 H の「床面積に乗ずる数値」Lw を、表計算ツールの答えから、当たる早見表の値にする命令の列を書き出す。

    python tools/examples/comparefix1.py

書き出し先は tools/examples/example_h_comparefix1_calls.json。流し方：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_h_comparefix1_calls.json --full --var example_h=<.sbr>

- 流すかどうかは決めてから。今の 35・23 は間違いではない：例題 H は熊本県の作成例の建物そのもので、35・23 はその建物の表計算ツールの答え。
  早見表の 36・23 は、階高・床面積の比・仕上げの幅でまとめた値で、公開の表だけで確かめられる。流すと熊本の図 0-10（35）とは違う数になる。
- 壁量の入力は examples/example_h.sbr に入っている物のまま。替えるのは Lw・その出典・下屋の値の出典・入力の根拠の文だけ。
- もう 1 度流しても同じ家になる。ほかの家は触らない。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent
TABLE = (
    "日本住宅・木材技術センター「壁量等の基準（令和7年施行）設計支援ツール」の早見表 No.32（ver1.1、https://www.howtec.or.jp/publics/index/411/）"
)
ROW = "スレート屋根・サイディング外壁"
LW = {"1": 36, "2": 23}
LEAN_TO = 17


def main():
    attributes = json.loads((HERE.parents[1] / "examples" / "example_h.sbr").read_text(encoding="utf-8"))
    inputs = stored(attributes)
    inputs.pop("schema_version", None)
    for floor in inputs["floors"]:
        n = floor["id"]
        floor["lw_cm_m2"] = LW[n]
        floor["lw_source"] = (
            f"{TABLE}：2階階高 2.9m 以下・1階階高 3.0m 以下、2階/1階の床面積比 60/100 以上 80/100 未満（この家は 52.99/69.14＝77/100）、"
            f"太陽光発電設備等なし、{ROW}、2階建ての {n}階 {LW[n]}"
        )
        if "lean_to_cm_m2" in floor:
            assert floor["lean_to_cm_m2"] == LEAN_TO
            floor["lean_to_source"] = f"{TABLE}：{ROW}、平屋 {LEAN_TO}"
    inputs["input_basis"] = "見付面積は見付面積算定図の区画の和。床面積に乗ずる数値は早見表 No.32（日本住宅・木材技術センター ver1.1）の 36・23（入力の値）"
    path = "{example_h}"
    calls = [
        call("ui_windows", stop=False),
        call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False),
        call("open", {"path": path}),
        call("set_wall_calculation", {"inputs": inputs}, note="Lw 35・23（作成例の表計算ツールの答え）→ 36・23（公開の早見表 No.32）"),
        call("check_wall_quantity", stop=False),
        call("column_n_values", stop=False),
        call("permit_checks", {"stage": 7}, stop=False),
        call("render_drawing_set", stop=False),
        call("check_drawing_set", {"limit": 80}, stop=False),
        call("save", {"path": path}),
        call("ui_trigger", {"action": "ファイル/終了"}, stop=False),
    ]
    out = HERE / "example_h_comparefix1_calls.json"
    out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in calls) + "\n]\n", encoding="utf-8", newline="\n")
    print(out.name, len(calls))


def stored(document):
    """.sbr に入っている壁量の入力（set_wall_calculation の inputs の形）。"""
    found = []

    def walk(value):
        if isinstance(value, str) and '"floors"' in value and '"wind_coefficient_cm_m2"' in value:
            value = json.loads(value)
        if isinstance(value, dict):
            if "floors" in value and "walls" in value and "wind_coefficient_cm_m2" in value:
                found.append(value)
                return
            for v in value.values():
                walk(v)
        elif isinstance(value, list):
            for v in value:
                walk(v)

    walk(document)
    assert len(found) == 1, len(found)
    return found[0]


if __name__ == "__main__":
    main()
