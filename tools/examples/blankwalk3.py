"""レーン blankwalk3（docs/lanes/blankwalk3.md）：例題 F の窓 2 つ・G の窓 6 つを、両脇の柱の間に入る規格の幅へ替える命令の列を書き出す。

幅 780 の引違い窓（07809）は、枠とすき間を入れると柱の間 805（F の 1 つは 797.5）に入らない。同じ品の幅 740（07409）にする。
ガラス・枠・等級・高さ・窓台・中心の位置は同じ。架構（まぐさ・窓台・間柱）と基礎は、同じ入力で作り直す。
流す先は配布の .sbr。もう 1 度流しても同じ家になる（部品を足す命令は使わない）。
"""
import json
from pathlib import Path

from examplefix1 import foundation, frame
from exinput1 import call

HERE = Path(__file__).parent
F_SASH = {"product": "lixil-fgh-sliding-zairai-mado-07409", "frame": "ブリッジ枠", "glass": 0, "grade": "網入り", "accessory": "付属部材無し"}
G_SASH = {"product": "lixil-thermos2h-sliding-zairai-mado-07409", "frame": "ブリッジ枠", "glass": 0, "accessory": "付属部材無し"}
WINDOWS = {
    "f": (F_SASH, [("89c8047d-4e9f-4cd5-b510-ce8ea9514b88", "opening-41b533ca-5ca2-4185-8f12-0f961ee815c8"),
                   ("89c8047d-4e9f-4cd5-b510-ce8ea9514b88", "opening-3b603f71-bd53-4dc2-836b-d8c979c1e254")]),
    "g": (G_SASH, [("c5724b3a-0d31-4b63-bcb9-606e75668b6d", "opening-a4ff15ed-9f08-49cf-9ac9-0f8902b29dd2"),
                   ("c5724b3a-0d31-4b63-bcb9-606e75668b6d", "opening-f56918ef-af85-4090-ac3a-7a929ee8ff13"),
                   ("96b51f29-0a80-4316-8ddb-7c44834f8850", "opening-642930b9-c878-4c46-b1c5-9a8c3ad0a652"),
                   ("da52a704-643a-427e-a378-9303ca57dd1e", "opening-d8d6f726-ae17-48c4-bf5d-6507e9d72716"),
                   ("ec4ef2e3-fb2a-4b1c-80eb-ec4b74e35a8e", "opening-e5f31057-787c-4d5f-9612-163bda6bdd57"),
                   ("ec4ef2e3-fb2a-4b1c-80eb-ec4b74e35a8e", "opening-798a6b34-291b-4579-a429-e70acba33b52")]),
}


def house(letter):
    sash, windows = WINDOWS[letter]
    return [
        *(call("set_opening_sash", {"host": host, "opening_id": opening, "size": "inner", **sash},
               note="幅 780（07809）→ 740（07409）：枠とすき間が両脇の柱の間に入る規格の幅") for host, opening in windows),
        *frame(letter, note="架構を作り直す（まぐさ・窓台・間柱を窓の幅に合わせる）"),
        *foundation(letter),
        call("fit_walls_to_sill"),
    ]


def main():
    for letter in WINDOWS:
        path = "{example_%s}" % letter
        head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        tail = [call("check_beams", stop=False), call("check_wall_quantity", stop=False), call("column_n_values", stop=False), call("check_frame", stop=False),
                call("check_interference", stop=False), call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False),
                call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        calls = house(letter)
        out = HERE / f"example_{letter}_blankwalk3_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
