"""レーン exinput1（docs/lanes/exinput1.md）：配布の例題 6 軒（E・F・G・H・I・N）の .sbr を、家として成り立つ入力に直す命令の列を書き出す。

    python tools/examples/exinput1.py [--vicinity-i <緯度>,<経度>]

書き出し先は tools/examples/example_<家>_exinput1_calls.json。流し方はほかの calls と同じ：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_f_exinput1_calls.json --full --var example_f=<.sbr>

- 部品の id は、配布の .sbr（例題_最新、2026-12 の版）の物。台本（example_<家>.py）から作り直した .sbr には使わない
  （台本の側にも同じ入力を入れてある）。
- 値（筋かいの位置・雨水・見付面積など）は台本から読む。E は台本が無いので、ここに書く。
- I の付近見取図の位置は原図に数値が無い。人が確かめた位置を --vicinity-i で渡した時だけ入れる。
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

import example_f as f
import example_g as g
import example_h as h
import example_i as i
import example_n as n

HERE = Path(__file__).parent


def call(tool, args=None, save=None, note=None, stop=True):
    c = {"tool": tool, "args": args or {}}
    if save:
        c["save"] = save
    if note:
        c["note"] = note
    if not stop:
        c["stop_on_error"] = False
    return c


def from_build(module, tool, **match):
    """台本の列から、その命令（引数に match の値を持つ物）を 1 つ取る。"""
    found = [c for c in module.build("-") if c["tool"] == tool and all(c["args"].get(k) == v for k, v in match.items())]
    assert len(found) == 1, (module.__name__, tool, match, len(found))
    return found[0]["args"]


def wrap(letter, calls):
    path = "{example_%s}" % letter
    head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False),
            call("open", {"path": path})]
    tail = [call("check_wall_quantity", stop=False), call("column_n_values", stop=False), call("room_opening_inputs", stop=False),
            *[call("permit_checks", {"stage": s}, stop=False) for s in (1, 4, 7, 8)],
            call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False),
            call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    out = HERE / f"example_{letter}_exinput1_calls.json"
    lines = ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail)
    out.write_text("[\n" + lines + "\n]\n", encoding="utf-8", newline="\n")
    print(out.name, len(calls))


def remake(frame, foundation, frame_inputs, note, foundation_inputs=None):
    fd = {"replace": foundation, **({"inputs": foundation_inputs} if foundation_inputs else {})}
    return [
        call("generate_frame", {"replace": frame, "on_modified": "preserve", "inputs": frame_inputs, "preview": True}, "pf", note),
        call("generate_frame", {"replace": frame, "on_modified": "preserve", "inputs": frame_inputs, "preview": False,
                                "expected_revision": "$pf.apply.expected_revision"}, "frame"),
        call("generate_foundation", dict(fd, preview=True), "fd", "架構に合わせて布基礎を作り直す"),
        call("generate_foundation", dict(fd, preview=False, expected_revision="$fd.revision")),
    ]


OUTLINE_KEYS = ("designated_coverage", "designated_far", "form_client_kana", "form_client_address", "use_district")


def outline(module):
    items = from_build(module, "set_project_outline")["items"]
    return call("set_project_outline", {"items": {k: items[k] for k in OUTLINE_KEYS}},
                note="審査 A-14・A-9：指定建蔽率・指定容積率・建築主の住所（架空）")


def ventilation(rooms, m3h, fan, note, fan_position, fan_airflow, fan_note):
    return ([call("set_room_ventilation", {"id": r, "fan_m3h": m3h},
                  note="審査 A-2：2 階の有効換気量。必要量は換気の経路の室も入れた値" if k == 0 else None) for k, r in enumerate(rooms)] +
            ([call("change_device", {"id": fan, "note": note})] if fan else []) +
            [call("place_device", {"kind": "exhaust_fan", "position": fan_position, "airflow": fan_airflow, "note": fan_note}, "fan24",
                  "審査 B-13：1 階の 24 時間換気の排気機（前はレンジフードと浴室の換気扇だけ）"),
             call("change_device", {"id": "$fan24.id", "flow_m3h": 120, "flow_source": "架空の換気扇の製品資料（静圧－風量）"})])


def hood(device):
    return call("change_device", {"id": device, "flow_m3h": 450},
                note="火気使用室の換気（令20条の3）：必要 401.0 m³/h に対し前は 400（1.0 足りなかった）。450 は架空")


def equipment(module):
    return call("set_equipment", from_build(module, "set_equipment"), note="排気機 3 台（図の台数に合わせる）")


def fan_of(module, m3h_text, storey_fl):
    """台本の排気機（note に m3h_text）を読む：(位置, 向き, 注)。"""
    for c in module.build("-"):
        a = c["args"]
        if c["tool"] == "place_device" and a.get("kind") == "exhaust_fan" and m3h_text in a.get("note", ""):
            return a["position"], a["airflow"], a["note"]
    raise AssertionError((module.__name__, m3h_text))


def earth_floor(module, room, note="玄関の土間を今の決まりで合わせ直す（扉の下端・土台・立上り）"):
    return call("make_earth_floor", {**from_build(module, "make_earth_floor"), "room": room}, note=note)


def two_storey(module, letter, frame_calls, rooms2, fan2, m3h2, hood_id):
    note2 = fan_of(module, f"{m3h2} m³/h", 2)[2]
    pos, air, note1 = fan_of(module, "120 m³/h", 1)
    wrap(letter, frame_calls + [
        call("set_wall_calculation", from_build(module, "set_wall_calculation"),
             note="審査 A-1：風の見付面積を、見付面積算定図の区画の和に"),
        *ventilation(rooms2, m3h2, fan2, note2, pos, air, note1),
        hood(hood_id),
        equipment(module),
        call("set_site_drainage", module.DRAINAGE, note="竪樋・雨水管・雨水浸透桝・雨水の放流先（規則第1条の3 表一（い）配置図）"),
        outline(module),
    ])


# ---- E（台本が無い）-------------------------------------------------------------------------------------------------
EF = "架空（通し確認用の例題E）"
E_FRAME, E_FD = "659ae9c3-a0c8-4a7a-86ab-e331a933e52d", "d9f174a3-b9d2-4333-9ce3-a8b59417aee4"
E_LDK, E_MAS, E_KID = ("e4a8b7e0-85bc-4604-a3eb-c1a1a0af213e", "a7dda308-8778-4c97-9d7a-9fa870185ce2",
                       "0f197f0f-440c-40d8-8e26-0e41196150b9")
E_W, E_D = 9100, 7280
# 通りの番号（910 刻み）。1 階はたすき掛け（倍率 4.0）、2 階の X 方向は片筋かい（2.0）、Y 方向はたすき掛け。前から有る物。
E_BAYS_1 = [((0, 0), (1, 0)), ((4, 0), (5, 0)), ((5, 0), (6, 0)), ((3, 8), (4, 8)), ((9, 8), (10, 8)),
            ((0, 0), (0, 1)), ((0, 1), (0, 2)), ((0, 7), (0, 8)), ((10, 4), (10, 5)), ((10, 5), (10, 6)), ((10, 7), (10, 8))]
# 足す 4 か所（審査 A-1）：窓も扉も無い外壁の柱間。北の壁 X5〜X7、西の壁 Y7〜Y8、東の壁 Y1〜Y2。
E_BAYS_ADD = [((4, 8), (5, 8)), ((5, 8), (6, 8)), ((0, 6), (0, 7)), ((10, 0), (10, 1))]
# 7,280 の床梁（X2・X4・X6〜X10）を半分で受ける柱と、その下の土台・基礎。X7 から東は和室と洗面の境の壁の中、X2・X4・X6 は LDK の中の独立柱。
E_COLUMNS = [[k, 4] for k in (1, 3, 5, 6, 7, 9)]
E_SILLS = [{"from": [0, 4], "to": [10, 4]}, {"from": [6, 0], "to": [6, 8]}]
N_PORCH = "dfc6ddf1-ef93-45e8-9b87-59b54686c4d7"
E_PORCH = "297c6484-80e5-44f3-9517-b4b592b57e1f"
E_BAYS_2X = [((0, 0), (1, 0)), ((4, 0), (5, 0)), ((9, 0), (10, 0)), ((0, 8), (1, 8)), ((4, 8), (5, 8)), ((9, 8), (10, 8))]
E_BAYS_2Y = [((0, 0), (0, 1)), ((0, 7), (0, 8)), ((10, 0), (10, 1)), ((10, 7), (10, 8))]


def e_walls():
    rows = []
    for storey, bays, spec, height in ((1, E_BAYS_1, "brace_cross_45x90", 2700), (2, E_BAYS_2X, "brace_45x90", 2550),
                                       (2, E_BAYS_2Y, "brace_cross_45x90", 2550), (1, E_BAYS_ADD, "brace_cross_45x90", 2700)):
        for a, b in bays:
            rows.append({"id": f"w{len(rows) + 1}", "floor": str(storey), "direction": "X" if a[1] == b[1] else "Y", "spec": spec,
                         "start": [a[0] * 910, a[1] * 910], "end": [b[0] * 910, b[1] * 910], "height_mm": height, "verified": True})
    return rows


E_DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [-1500, 3640], "name": "No.1"}, {"kind": "sewage_basin", "at": [-1500, 8800], "name": "No.2"},
        {"kind": "sewage_basin", "at": [4550, 8800], "name": "No.3"}, {"kind": "sewage_basin", "at": [10500, 8800], "name": "No.4"},
        {"kind": "sewage_basin", "at": [10500, -1500], "name": "No.5"},
        {"kind": "public_basin", "at": [10500, -3500], "note": "φ200（架空）"},
        {"kind": "rain_basin", "at": [-1500, -1500], "name": "雨水浸透桝1"},
        {"kind": "downspout", "at": [-100, -100], "name": "1"}, {"kind": "downspout", "at": [-100, E_D + 100], "name": "2"},
    ],
    "routes": [
        {"kind": "sewage", "points": [[-1500, 3640], [-1500, 8800], [4550, 8800], [10500, 8800], [10500, -1500], [10500, -3500]],
         "pipe": "VUφ100", "slope": "1/100"},
        {"kind": "rain", "points": [[-100, E_D + 100], [-700, E_D + 100], [-700, -1500], [-1500, -1500]], "pipe": "VUφ100",
         "slope": "1/100"},
        {"kind": "rain", "points": [[-100, -100], [-700, -100]], "pipe": "VUφ100", "slope": "1/100"},
    ],
    "sewers": [{"points": [[-3000, -5500], [12000, -5500]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True,
    "rain_outlet": "敷地内浸透（雨水浸透桝 1 か所）（架空）",
    "source": "架空の下水道台帳・現況測量図（例題E）",
}


def house_e(braces_of):
    floors = [{"id": "1", "name": "1階", "area_m2": 66.25, "weight_kn": 170, "wind_x_m2": 42.28, "wind_y_m2": 54.91,
               "walls_complete": True, "plan": {"x": [0, E_W], "y": [0, E_D]}},
              {"id": "2", "name": "2階", "area_m2": 66.25, "weight_kn": 80, "wind_x_m2": 17.27, "wind_y_m2": 28.75,
               "walls_complete": True, "plan": {"x": [0, E_W], "y": [0, E_D]}}]
    wrap("e", [
        *remake(E_FRAME, E_FD, {"braces": braces_of, "interior_sills": E_SILLS, "columns": E_COLUMNS},
                "審査 A-1・B-7：1 階に耐力壁 4 か所（たすき掛け）、7,280 の床梁の真ん中（Y5 の通り）に柱と土台を足し、"
                "今の決まりで作り直す（小屋の火打も入る）",
                {"stem_height": 650}),
        call("make_earth_floor", {"room": E_LDK, "outline": [[910, 5460], [2730, 5460], [2730, 7280], [910, 7280]],
                                  "floor_offset": -180, "thickness": 150}, note="玄関の土間を合わせ直す（扉の下端・土台）"),
        # 扉の下端を下げると庇も作り直されて id が変わり、ポーチが「指定した庇がありません」になる（今の版の動き、記録 §5）。
        call("change_porch", {"id": E_PORCH, "canopy": ""}, note="ポーチを、扉に合わせて作り直された庇につなぎ直す"),
        call("set_wall_calculation", {"inputs": {"height_m": 7.764, "co_designated": False, "wind_coefficient_cm_m2": 50,
                                                 "input_basis": "荷重は 架空（通し確認用の例題）、見付面積は見付面積算定図の区画の和",
                                                 "floors": floors, "walls": e_walls()}},
             note="審査 A-1：風の見付面積を、見付面積算定図の区画の和に"),
        *ventilation((E_MAS, E_KID), 90, "1e05885d-ae09-43b9-89e4-fa1e5244934f", "24h 100φ 90 m³/h・防火覆い付 FL+2100",
                     [1180, 150, 2700], [0, -1], "24h 100φ 120 m³/h・防火覆い付 FL+2100"),
        hood("2e701f4f-6058-4540-925d-6d16526edb6d"),
        call("move", {"ids": ["1bf2f7f8-7e35-4244-896f-80f367d0a87e"], "vector": [-910, 0, 0]},
             note="LDK の熱感知器：足した柱（X4・Y5）の真上に来るので 910 西へ（X3）"),
        call("set_equipment", {"items": [
            {"kind": "ventilation", "name": "第3種換気（架空）", "count": 3, "model": "架空の品番（例題）", "value": "比消費電力 0.3 W/(m3/h)",
             "source": "架空のカタログ（品番も架空の品番（例題））"},
            {"kind": "hot_water", "name": "潜熱回収型給湯器（架空）", "value": "モード熱効率 83.7%", "source": "架空のカタログ"},
            {"kind": "heating_cooling", "name": "ルームエアコン（架空）", "count": 3, "value": "エネルギー消費効率の区分（い）",
             "source": "架空のカタログ"},
            {"kind": "lighting", "name": "LED 照明（架空）", "value": "全てLED", "source": "架空のカタログ"}]},
             note="排気機 3 台（図の台数に合わせる）"),
        call("set_site_drainage", E_DRAINAGE, note="竪樋・雨水管・雨水浸透桝・雨水の放流先（規則第1条の3 表一（い）配置図）"),
        call("set_project_outline", {"items": {"designated_coverage": "50", "designated_far": "100", "height_limit": "10",
                                                "form_client_kana": "ヨコハマ カクウ", "form_client_address": "横浜市中区架空町1番2",
                                                "use_district": "low_1"}},
             note="審査 A-14・A-9：指定建蔽率・指定容積率・高さの限度・建築主の住所（架空）"),
    ])


I_WEST = "ce19777d-ccc1-41c6-864a-9bdfee5af927"


def house_i(vicinity):
    i_wall = from_build(i, "set_wall_calculation")["inputs"]
    fan = "V-12PD8"
    calls = [call("set_room_ventilation", {"id": r, "fan_unit": "第3種換気（トイレの排気機 42 m³/h）", "fan_m3h": 42},
                  note="審査 A-2：必要 41.72 m³/h に対し原図の 40 では足りない。42 は例題の作り" if k == 0 else None)
             for k, r in enumerate(("47c616b9-b72a-4f98-8241-3a66a0a85371", "2bfe7457-2317-401c-a512-0f631c79e42c",
                                    "e066537e-af55-4356-a5ac-b57064aa839a"))]
    calls += [
        earth_floor(i, "f0b657f6-a202-4ac9-9310-fc0477de875e"),
        call("change_device", {"id": "f6700036-d142-46fd-aa01-8fa1e037428c", "note": f"24h 100φ 42 m³/h {fan}"}),
        call("set_equipment", from_build(i, "set_equipment")),
        call("set_load_inputs", from_build(i, "set_load_inputs"), note="仕上げの重さ（例題の作り）。壁量・四分割を評価するため"),
        call("set_wall_calculation", {"inputs": {**i_wall, "floors": [{**i_wall["floors"][0], "side_areas_m2": {"X": [12.32, 7.02],
                                                                                                                "Y": [10.37, 12.32]}}]}},
             note="風の見付面積（見付面積算定図の区画の和）。side_areas_m2 は前の値のまま"),
        call("set_opening_daylight", {"host": I_WEST, "openings": [1], **{k: v for k, v in from_build(
            i, "set_opening_daylight", host=i.WA, openings=[1], factor=3.0).items() if k in ("factor", "basis")}},
             note="洋室5.5 の西の窓の採光補正係数（原図の式が読めない。モデルの形から）"),
        call("set_project_outline", {"items": {"work_extent": "whole"}}, note="審査 A-9：改築・移転の範囲＝建築物の全部"),
        call("set_site_drainage", i.DRAINAGE, note="竪樋は庄原 A-14。桝・管・放流先は例題の作り"),
    ]
    if vicinity:
        calls.append(call("set_vicinity_map", {"lat": vicinity[0], "lon": vicinity[1], "zoom": 16, "layer": "pale"}, note="審査 A-8"))
    wrap("i", calls)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--vicinity-i", help="例題I の付近見取図の位置「緯度,経度」（WGS84。人が確かめた値）")
    a = ap.parse_args()
    cross = lambda storey, bays: [b for p, q in bays for b in f.cross(storey, p, q)]
    single = lambda storey, bays: [f.cross(storey, p, q)[0] for p, q in bays]
    house_e(cross(1, E_BAYS_1 + E_BAYS_ADD) + single(2, E_BAYS_2X) + cross(2, E_BAYS_2Y))
    two_storey(f, "f", [], ("436a3ba0-c123-4941-a6e1-070616c8837c", "e874673a-30f5-4483-a656-b355c368d11a"),
               "b283dd16-a2eb-485f-8aac-20579362f3e8", 80, "39200947-1b81-4afb-a611-4ab763b883b3")
    two_storey(g, "g", remake("b0923305-1bc7-41b5-b04b-67ac7e388d15", "3ddd10b7-0787-433d-b2dc-01792daead2f",
                              {"braces": g.braces()}, "審査 A-4：玄関の扉 AD1 の中を通る筋かい（東の壁 Y4〜Y5）を外す"),
               (), "6d6d775d-78f6-4fc5-9ab3-009776ead2a1", 60, "a843a57c-12b7-4512-a18c-54d9d8477494")
    two_storey(n, "n", remake("7314b561-48ad-48b8-a02a-5506e41e61fe", "55ff56aa-8d7f-4a24-a474-ef26158227ce",
                              {"noboribari": n.NOBORI, "member_sections": n.POST_SECTIONS},
                              "審査 A-12・A-13：登り梁の端の金物、棟木まで伸びる X4 の柱を 120 角") +
               [earth_floor(n, "51511c3b-7b15-4920-bc13-dc010edd5dca"),
                call("change_porch", {"id": N_PORCH, "canopy": ""}, note="ポーチを、扉に合わせて作り直された庇につなぎ直す")],
               ("fd8f010e-46c2-4fd6-864d-20472c553c41", "0b3a2c16-cb73-4659-899b-568bc65ea5ab"),
               "371c1580-178a-454d-a2cf-e9d8bba10cfb", 80, "29374089-7346-4db2-b4ab-09e3d859bd3b")
    wrap("h", [call("set_site_drainage", h.DRAINAGE, note="竪樋 3 か所と雨水の放流先（台本にはレーン rule13b で入っている）"),
               call("set_site_fences", h.FENCES, note="北のフェンスは玄関の段の東だけ（熊本 0-4 のとおり。前は玄関から道へ出られなかった）"),
               call("set_site_passage", h.PASSAGE, note="敷地内の通路と主な出入口（令第128条。排煙の無窓の居室があるので当たる）"),
               call("set_exterior_works", h.EXTERIOR, note="駐車場スペースと玄関の段（熊本 0-4 の位置）")])
    house_i(tuple(map(float, a.vicinity_i.split(","))) if a.vicinity_i else None)


if __name__ == "__main__":
    main()
