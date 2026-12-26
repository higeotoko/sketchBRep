"""レーン sheeteyes1（docs/lanes/sheeteyes1.md）：紙を全部目で見て分かった、例題の入力の直し（換気の穴の位置・見付面積）と、
敷地の境界標の種類（架空）を、配布の .sbr に入れる命令の列を書き出す。

    python tools/examples/sheeteyes1.py

書き出し先は tools/examples/example_<家>_sheeteyes1_calls.json。流し方はほかの calls と同じ：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_f_sheeteyes1_calls.json --full --var example_f=<.sbr>

- 部品の id は、配布の .sbr（exinput1 の後の版）の物。台本（example_<家>.py）には同じ値を入れてある。
- I は実在の家なので、境界標は入れない（種類は測量図に書いてある物を人が入れる）。
"""
from __future__ import annotations

import json
from pathlib import Path

import example_f as f
import example_g as g
import example_h as h
import example_j as j
import example_k as k
import example_n as n
from exinput1 import call, from_build

HERE = Path(__file__).parent
FL1, FL2 = 600, 3500
Z1, Z2 = FL1 + 2100, FL2 + 2100


def wrap(letter, calls):
    path = "{example_%s}" % letter
    head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False),
            call("open", {"path": path})]
    tail = [call("check_wall_quantity", stop=False), call("permit_checks", {"stage": 9}, stop=False),
            call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False),
            call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    out = HERE / f"example_{letter}_sheeteyes1_calls.json"
    lines = ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail)
    out.write_text("[\n" + lines + "\n]\n", encoding="utf-8", newline="\n")
    print(out.name, len(calls))


def markers(module):
    return call("set_site_markers", from_build(module, "set_site_markers"), note="境界標の種類（架空）：求積図の境界標の表が未入力だった")


def moved(id, position, why, airflow=None):
    return call("change_device", {"id": id, "position": position, **({"airflow": airflow} if airflow else {})}, note=why)


def wall_calculation(args):
    return call("set_wall_calculation", args, note="1 階 Y 方向の見付面積：窓が前後に並ぶ所が抜けていたのを、直した算定図の区画の和に")


def house_e():
    given = json.loads((HERE / "example_e_exinput1_calls.json").read_text(encoding="utf-8"))
    args = next(c["args"] for c in given if c["tool"] == "set_wall_calculation")
    args["inputs"]["floors"][0]["wind_y_m2"] = 56.06
    wrap("e", [
        call("set_site_markers", {"points": [{"point": p, "marker": "metal" if p in (1, 2) else "concrete"} for p in (1, 2, 3, 4)],
                                  "source": "架空の地積測量図（例題E）"}, note="境界標の種類（架空）：求積図の境界標の表が未入力だった"),
        moved("e7686b78-03fd-4fed-b224-0fad14e5ed58", [4095, 150, Z1], "LDK の給気口：X6 の柱に掛かっていた"),
        moved("4b94523e-ac61-4178-b2d7-6503dac8d444", [8700, 150, Z1], "和室の給気口：Y2 の柱と出窓のまぐさに掛かっていた", [0, 1]),
        moved("2a7ba1c3-440a-470d-a399-6a22808fbeb2", [150, 3185, Z2], "主寝室の給気口：Y5 の柱の真ん中だった"),
        moved("c07aab34-637e-4fe4-a4bd-dcb7cef75d98", [8950, 3185, Z2], "子供室の給気口：Y5 の柱の真ん中だった"),
        moved("1e05885d-ae09-43b9-89e4-fa1e5244934f", [1190, 7150, Z2], "2 階の 24 時間換気の排気機：X2 の柱に掛かっていた"),
        wall_calculation(args),
    ])


# 例題F と N は同じ平面（屋根だけ違う）：レンジフード・給気口 4・換気扇 2・給湯器。
F_DEVICES = ("39200947-1b81-4afb-a611-4ab763b883b3", "eb5a69ba-50fe-4fa3-8883-a8421a9dbabe", "7f9f205d-1adc-4de3-ad66-33c6547580ec",
             "094d6b41-8b7e-4f74-ae76-326f65945097", "9ab5c20f-a907-4e9a-a575-6c0773d56c6d", "68ed93aa-ed30-4779-83a4-be5776a8673a",
             "b283dd16-a2eb-485f-8aac-20579362f3e8", "1aa5d30f-8ea7-4df9-8eb0-0fe3124f2141")
N_DEVICES = ("29374089-7346-4db2-b4ab-09e3d859bd3b", "ff7b9d48-42f1-4e8e-9958-542fc2a31af7", "7026e249-93c8-4202-8c50-b368850522ed",
             "aa0c4db1-0707-438e-8ea2-a45c85002d02", "f29f49de-b0a2-4edd-9aab-c0f13bae7d0a", "a3f44e99-9517-4cfb-82d8-56afa2ec6d18",
             "371c1580-178a-454d-a2cf-e9d8bba10cfb", "79a66c76-ad05-40ec-852f-971831468ee6")


def house_f(letter, module, devices):
    hood, ldk, washitsu, bedroom, child, bath, fan2, heater = devices
    wrap(letter, [
        markers(module),
        moved(hood, [910, 3390, Z1], "レンジフードの排気が隣の洗面・浴室へ向いていた：外壁（X1）へ", [-1, 0]),
        moved(ldk, [4095, 150, Z1], "LDK の給気口：X5 の柱の真ん中だった"),
        moved(washitsu, [10770, 455, Z1], "和室の給気口：Y2 の柱の真ん中だった"),
        moved(bedroom, [150, 3185, Z2], "主寝室の給気口：Y4 の柱の真ん中だった"),
        moved(child, [3910, 150, Z2], "子供室の給気口：窓 AW4 のまぐさに掛かっていた"),
        moved(bath, [3185, 7130, Z1], "浴室の換気扇が浴室の外にあった：ユニットバスの外壁（Y9）へ", [0, 1]),
        moved(fan2, [4785, 7130, Z2], "2 階の 24 時間換気の排気機：窓 AW1 に掛かっていた"),
        moved(heater, [2275, 7580, 1000], "給湯器が窓 AW1 の前に掛かっていた"),
        wall_calculation(from_build(module, "set_wall_calculation")),
    ])


def house_g():
    args = from_build(g, "set_wall_calculation")
    args["inputs"]["floors"][0]["side_areas_m2"] = {"X": [26.91, 10.35], "Y": [26.91, 16.15]}  # 台本では架構の答えから取る値
    wrap("g", [
        markers(g),
        moved("8825a6ed-1279-41e2-a84c-79f71b96d716", [400, 4680, FL1 + 850], "こんろ：レンジフードと一緒にずらす"),
        moved("a843a57c-12b7-4512-a18c-54d9d8477494", [250, 4680, Z1], "レンジフードの排気：Y6 の柱の真ん中だった"),
        moved("023b8eee-4064-4c41-8fc9-79aad0ff65a9", [150, 5915, Z1], "洋室の給気口：Y8 の柱の真ん中だった"),
        moved("50bb465f-2f68-4cba-b00f-78b27f5b04de", [3185, 8950, Z1], "浴室の換気扇：X5 の柱の真ん中だった"),
        moved("6d6d775d-78f6-4fc5-9ab3-009776ead2a1", [11375, 5310, Z2], "2 階の 24 時間換気の排気機：X12 の柱の真ん中だった"),
        wall_calculation(args),
    ])


def main():
    house_e()
    house_f("f", f, F_DEVICES)
    house_f("n", n, N_DEVICES)
    house_g()
    for letter, module in (("h", h), ("j", j), ("k", k)):
        wrap(letter, [markers(module)])


if __name__ == "__main__":
    main()
