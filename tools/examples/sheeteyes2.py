"""レーン sheeteyes2（docs/lanes/sheeteyes2.md）：紙を全部目で見て分かった、例題の入力の直しの 2 回目（sheeteyes1 の後に流す）。
換気の穴（間柱・筋かい・まぐさ）、階段の登り口・上がり口の前の空き、見付面積・建物の高さ・柱の小径の Wd、道路斜線の後退、
ポーチの下の汚水ます、機器表の台数。

    python tools/examples/sheeteyes2.py

流す台本は base490m.py が examplefix1 と 1 本にして作る（example_<家>_base490m_calls.json）。このファイルの main() は、ここの分だけを見たい時に書き出す。
部品の id は配布の .sbr の物。台本（example_<家>.py）には同じ値を入れてある。I は実在の家なので calls は無い。
"""
from __future__ import annotations

import json
from pathlib import Path

import example_f as f
import example_g as g
import example_j as j
import example_k as k
import example_n as n
from exinput1 import call, from_build

HERE = Path(__file__).parent
FL1 = 600
Z1, Z2 = FL1 + 2100, 3500 + 2100


def wrap(letter, calls):
    path = "{example_%s}" % letter
    head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False),
            call("open", {"path": path})]
    tail = [call("check_wall_quantity", stop=False), call("permit_checks", {"stage": 9}, stop=False),
            call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False),
            call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    out = HERE / f"example_{letter}_sheeteyes2_calls.json"
    lines = ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail)
    out.write_text("[\n" + lines + "\n]\n", encoding="utf-8", newline="\n")
    print(out.name, len(calls))


def moved(id, position, why, **more):
    return call("change_device", {"id": id, "position": position, **more}, note=why)


HOUSE_E = [
    # 道路の境界線からバルコニーの先まで 2,994（高さの検討の後退は「建築物から境界線までの一番小さい距離」、法56条2項）
    call("set_height_study", {"road": {"edge_z": 7500, "slope": 1.25, "width_m": 6, "distance_m": 20, "setback_m": 2.994},
                              "ground_z": 0, "north_rise_m": 5, "district": True, "single_north_road": False,
                              "boundaries": [[[-3000, 11000, 0], [12000, 11000, 0]], [[12000, -4000, 0], [12000, 11000, 0]],
                                             [[-3000, -4000, 0], [-3000, 11000, 0]]]},
         note="道路斜線の後退 4.000 m が、バルコニーの先までの 2.994 m より大きかった"),
    moved("2e701f4f-6058-4540-925d-6d16526edb6d", [1800, 7050, Z1 + 240], "レンジフードの排気の穴：窓とまぐさに掛かっていた（まぐさの上へ）", note="FL+2340（亜鉛鉄板）"),
    moved("e7686b78-03fd-4fed-b224-0fad14e5ed58", [3975, 150, Z1], "LDK の給気口：間柱の真ん中だった"),
    moved("4b94523e-ac61-4178-b2d7-6503dac8d444", [8805, 150, Z1], "和室の給気口：間柱に掛かっていた"),
    moved("2a7ba1c3-440a-470d-a399-6a22808fbeb2", [150, 3025, Z2], "主寝室の給気口：間柱の真ん中だった"),
    moved("c07aab34-637e-4fe4-a4bd-dcb7cef75d98", [8950, 3025, Z2], "子供室の給気口：間柱の真ん中だった"),
    moved("6785e138-e750-4593-87f3-44ba8a1a45af", [8950, 6705, Z1], "浴室の換気扇：筋かいに掛かっていた"),
]
HOUSE_F = [
    moved("78edade3-cea6-432d-955b-ae37c041d9ab", [910, 3155, FL1 + 850], "こんろ：レンジフードと一緒にずらす"),
    moved("39200947-1b81-4afb-a611-4ab763b883b3", [910, 3305, Z1], "レンジフードの排気の穴：筋かいに掛かっていた"),
    moved("eb5a69ba-50fe-4fa3-8883-a8421a9dbabe", [3935, 150, Z1], "LDK の給気口：間柱の真ん中だった"),
    moved("7f9f205d-1adc-4de3-ad66-33c6547580ec", [10770, 340, Z1], "和室の給気口：間柱の真ん中だった"),
    moved("094d6b41-8b7e-4f74-ae76-326f65945097", [150, 3025, Z2], "主寝室の給気口：間柱の真ん中だった"),
    moved("68ed93aa-ed30-4779-83a4-be5776a8673a", [3025, 7130, Z1], "浴室の換気扇：間柱の真ん中だった"),
]
HOUSE_N = [
    moved("1ca17ff3-5236-4242-aa72-99f256d0df04", [910, 3155, FL1 + 850], "こんろ：レンジフードと一緒にずらす"),
    moved("29374089-7346-4db2-b4ab-09e3d859bd3b", [910, 3305, Z1], "レンジフードの排気の穴：筋かいに掛かっていた"),
    moved("ff7b9d48-42f1-4e8e-9958-542fc2a31af7", [3935, 150, Z1], "LDK の給気口：間柱の真ん中だった"),
    moved("7026e249-93c8-4202-8c50-b368850522ed", [10770, 340, Z1], "和室の給気口：間柱の真ん中だった"),
    moved("aa0c4db1-0707-438e-8ea2-a45c85002d02", [150, 3025, Z2], "主寝室の給気口：間柱の真ん中だった"),
    moved("a3f44e99-9517-4cfb-82d8-56afa2ec6d18", [3025, 7130, Z1], "浴室の換気扇：間柱の真ん中だった"),
]
HOUSE_G = [
    moved("b732ca74-15ef-4bea-a0ad-a8fb92b59247", [5125, 150, Z1], "LDK の給気口：間柱の真ん中だった"),
    moved("e96b354b-3258-4a27-9e28-3a0154822e57", [8525, 150, Z1], "和室の給気口：間柱の真ん中だった"),
    moved("023b8eee-4064-4c41-8fc9-79aad0ff65a9", [150, 5800, Z1], "洋室の給気口：間柱の真ん中だった"),
    moved("6653a9c9-4785-42b9-8185-0c4354fbb565", [5775, 150, Z2], "主寝室の給気口：間柱の真ん中だった"),
    moved("ddf2a74e-cc9f-4f33-bbbc-2a9886f9968f", [11680, 2415, Z2], "子供室の給気口：筋かいに掛かっていた"),
    moved("50bb465f-2f68-4cba-b00f-78b27f5b04de", [3070, 8950, Z1], "浴室の換気扇：間柱の真ん中だった"),
    moved("6d6d775d-78f6-4fc5-9ab3-009776ead2a1", [11235, 5310, Z2], "2 階の換気扇：間柱の真ん中だった"),
    moved("7ed993b4-f9f3-4d34-b870-2278a977aec3", [150, 1525, Z1], "LDK の換気扇：間柱に掛かっていた"),
    moved("03e17479-c720-4851-bd84-09c2c4957abc", [9170, 5300, 2400], "分電盤：壁の芯に置いてあった（玄関の側の面へ）"),
    moved("7d6f9d0c-5912-4a57-a17b-56a53bdf5850", [4550, 7508, 600], "通気管：外壁の外にあった（浴室の東の壁の、筋かいの無い所へ）"),
    moved("6bef90fa-7f00-4938-b0b1-1dcd4650924f", [11830, 2503, 600], "通気管：玄関の土間の中にあった（トイレの東の壁の、筋かいの無い所へ）"),
    moved("3ff17e72-4db9-484e-bdf4-2e294bb2f8d1", [200, 4960, FL1 + 600], "ガス栓：流しの上にあった（こんろの脇の壁際へ）"),
]
FL = 561  # J・K の 1FL（H は 630）
HOUSE_H = [
    moved("8fd3bf49-ed86-4658-9ac7-fb5a524c8d05", [3300, 150, 2730], "和室の給気口：筋かいに掛かっていた"),
    moved("f31be121-85f4-4d03-88d2-5c94570335ca", [7130, 1230, 2730], "食堂・居間の給気口：筋かいに掛かっていた"),
    moved("fe8ec3c1-5eef-4cad-93e0-1777164050c7", [150, 580, 5670], "洋室②の給気口：筋かいに掛かっていた"),
    moved("34eff290-d4f4-460d-8e90-4ae0338abf91", [7130, 1495, 5670], "主寝室の給気口：間柱の真ん中だった"),
    moved("3f5cb28d-8907-4d46-9bf9-963fc7864708", [4910, 10770, 2730 + 100], "1 階トイレの換気扇：窓のまぐさに掛かっていた"),
]
HOUSE_J = [
    moved("0694c5d2-c384-4db3-a936-5f8c21f40079", [400, 685, FL + 850], "こんろ：レンジフードと一緒にずらす"),
    moved("3b8233a3-71f3-475e-9db4-47371decf651", [250, 685, FL + 2100], "レンジフード：Y2 の柱に掛かっていた"),
    moved("3c90ccd8-3a93-469d-8ca1-f6d0289f08fb", [3935, 150, FL + 2100], "LDK の給気口：間柱の真ん中だった"),
    moved("3338c288-40a9-42ef-980f-35495aa76633", [8485, 150, FL + 2100], "主寝室の給気口：間柱の真ん中だった"),
    moved("e3f7919c-3c25-43ab-aac7-e8988cb2dc37", [5755, 7130, FL + 2100], "洋室2 の給気口：間柱の真ん中だった"),
    moved("b90cea66-7140-4f2e-8723-42692a4ff5b3", [11680, 4845, FL + 2100], "洋室1 の給気口：間柱の真ん中だった"),
    moved("16adfa9e-a132-4c7c-a55e-9bef8862430e", [150, 3935, FL + 2100], "洗面脱衣室の換気扇：間柱の真ん中だった"),
    moved("0996d29c-3010-40a0-b481-e2a91f23cae0", [295, 7130, FL + 2100], "浴室の換気扇：間柱の真ん中だった"),
    moved("841ad5b3-3ab4-496e-ab55-ea9992e3b5c2", [2002, 7130, FL + 2190], "トイレの換気扇：窓のまぐさに掛かっていた"),
]
HOUSE_K = [
    moved("15f917c8-2660-49d8-918e-fdbd18336657", [8700, 9443, FL + 850], "こんろ：レンジフードと一緒にずらす"),
    moved("d81b9c40-7a2c-4d9a-b551-6fb1e12785ea", [8850, 9443, FL + 2100], "レンジフード：筋かいに掛かっていた"),
    moved("ec8a17be-e2b5-4edb-bdbe-2faf579a9ca6", [3045, 150, FL + 2100], "和室の給気口：間柱の真ん中だった"),
    moved("ca360fcc-7635-4cb7-b39b-09eafa35a51d", [3970, 3790, FL + 2100], "LDK の給気口：間柱の真ん中だった"),
    moved("b6bc6b85-caf4-4646-badb-09a5fa595163", [3345, 150, FL + 5000], "主寝室の給気口：間柱の真ん中だった"),
    moved("30b4ab43-ec3d-462c-b680-bccc82820ff8", [3935, 9860, FL + 5000], "子供室の給気口：間柱の真ん中だった"),
    moved("37086f5a-8229-45a2-947e-64ec48716230", [4880, 9860, FL + 2100], "洗面脱衣室の換気扇：間柱の真ん中だった"),
    moved("6bb50b3f-df9c-4110-80ef-fe2ceee6b152", [5790, 9860, FL + 2100], "浴室の換気扇：間柱の真ん中だった"),
    moved("1eebefb7-04f1-42fd-aa3a-0dc197413a5a", [150, 4845, FL + 2100], "1 階トイレの換気扇：間柱の真ん中だった"),
    moved("813ebc7f-a807-40a9-9c15-d149819c3966", [1205, 9860, FL + 5000], "2 階トイレの換気扇：間柱の真ん中だった"),
]


# 2 階のホールの、階段の穴の縁（東と南）の腰壁。東は納戸の角の壁（軸 X1820）の続き、南は上がり口の所まで。
RAIL_K = call("create_wall", {"points": [[1820, 8190], [1820, 6472], [910, 6472]], "type": "interior_board", "base": 3461, "height": 1100},
              note="2 階のホールの穴の縁に、壁も手すりも無かった")

def same_plan(letter, module, devices, stair):
    """例題F と N は同じ平面。"""
    calls = [*devices,
             call("change_stair", {"id": stair, "path": module.STAIR, "turns": 3},
                  note="上がり切った所から東の壁まで 375 だった：登り口を南に、角を回り段にして東へ"),
             call("set_equipment", from_build(module, "set_equipment"), note="24 時間換気 2 台と浴室換気扇 1 台を分ける"),
             call("set_site_drainage", module.DRAINAGE, note="汚水ます No.5 が玄関ポーチの段の下だった")]
    if letter == "n":
        calls.append(call("set_height_study", from_build(module, "set_height_study"), note="道路斜線の後退 3.5 m が、屋根の先までの 2.9 m より大きかった"))
    wrap(letter, calls)


# 矩計図：床の字が基礎の線を、布基礎の字が基礎天端の印を消していた
LABELS_G = [call("set_label_position", {"key": key, "offset": offset}, note="矩計図の字を線と印から離す", stop=False) for key, offset in (
    ("矩計図|member|床（木造架構 1 1FL）：押出法ポリスチレンフォーム 3種（架空） 65 mm（充填）|1165,580", [33, -12]),
    ("矩計図|member|布基礎\u3000立上り 幅 150・高さ 600\u3000底盤 幅 450・厚 150|-25,226", [-87, -12]))]


def main():
    wrap("e", HOUSE_E)
    same_plan("f", f, HOUSE_F, "3e45516f-53ed-403a-869d-b6b9f489a464")
    same_plan("n", n, HOUSE_N, "f8fc85d9-466b-46f5-aee5-c294fbb1a8e2")
    wrap("g", [*HOUSE_G,
               call("change_stair", {"id": "abfc5294-7d09-4945-861d-4ff27d9307b2", "path": from_build(g, "create_stair")["path"]},
                    note="登り口の前が 195 だった：東へ寄せて踏面 195 に"),
               call("set_equipment", from_build(g, "set_equipment"), note="24 時間換気 2 台と浴室換気扇 1 台を分ける"),
               *LABELS_G])
    wrap("h", HOUSE_H)
    # set_wall_calculation は入力を丸ごと入れ替える。台本では後から入れる耐力壁を、配布の図の物のまま渡す（空だと消える）。
    walls = json.loads((HERE / "sheeteyes2_walls.json").read_text(encoding="utf-8"))
    args = from_build(j, "set_wall_calculation")
    args["inputs"]["walls"] = walls["j"]
    wrap("j", [*HOUSE_J, call("set_wall_calculation", args, note="見付面積と建物の高さを今の図の値に")])
    args = from_build(k, "set_wall_calculation")
    args["inputs"]["floors"][0]["side_areas_m2"] = {"X": [9.11, 22.77], "Y": [22.77, 14.49]}  # 配布の図の値（軸組から）
    # 腰壁を足した分の重さ：1 階 212.4 kN・2 階 67.1 kN
    for floor, wd, old, new in zip(args["inputs"]["floors"], (3472, 1351), ("211.4", "66.6"), ("212.4", "67.1")):
        assert old in floor["wd_source"]
        floor["wd_n_m2"], floor["wd_source"] = wd, floor["wd_source"].replace(old, new)
    args["inputs"]["walls"] = walls["k"]
    wrap("k", [*HOUSE_K, RAIL_K, call("set_wall_calculation", args, note="見付面積・建物の高さ・柱の小径の Wd を今の計算の値に")])


if __name__ == "__main__":
    main()
