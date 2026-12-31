"""レーン examplefix5（docs/lanes/examplefix5.md）：例題 E・H の納まり（バルコニーの防水の立上り・玄関の土間・床の構成・戸の位置）と入力を直し、架構を作り直す命令の列を書き出す。F・G・J・K・N は架構と基礎の作り直しだけ。

    python tools/examples/examplefix5.py

書き出し先は tools/examples/example_<家>_examplefix5_calls.json。流し方（家ごとに。base517 より後の版で）：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_e_examplefix5_calls.json --full --var example_e=<.sbr>

- 配布の .sbr へ流す。もう 1 度流しても同じ家になる（部品を足す命令は使わない。2 度目の move_opening は「動かない」と返るので、そこでは止めない）。
- 値は、モデルから出る物か「架空（例題H）」と紙に出る物だけ。構造の合否を決める断面・留め方は変えない。
- 部品の id は配布の .sbr の物。I は実在の家なので触らない。
"""
from __future__ import annotations

import json
from pathlib import Path

import examplefix1
from examplefix1 import foundation, frame
from exinput1 import call

HERE = Path(__file__).parent
examplefix1.FRAME["j"] = "c8811b53-fa5b-4999-928f-50d5b8ef96aa"
examplefix1.FOUNDATION["j"] = "d5413ec4-da7b-4809-aa2b-15134b0249e7"
TILE_AND_BED = 40  # 土間の仕上げ：タイル 10＋下地モルタル 30（図の標準の厚さ、StepDetails.cpp）
UPSTAND = 120  # 掃き出し窓の下の防水の立上り（住宅瑕疵担保責任保険 設計施工基準 第8条の参考の値）


def stored(letter):
    return json.loads((HERE.parents[1] / "examples" / f"example_{letter}.sbr").read_text(encoding="utf-8"))


def raise_sash(host, opening):
    return call("move_opening", {"host": host, "opening": opening, "sill_height": UPSTAND, "frame_follows": False}, stop=False,
                note=f"バルコニーへ出る掃き出し窓を床から {UPSTAND} mm 上げ、防水の立上りを取る（窓の大きさは同じ）")


def entrance(room, x0, y0, x1, y1):
    """(土間を下げる命令, 基礎の入力 earth_floors の 1 件（top_z なし）)"""
    outline = [[x0, y0], [x1, y0], [x1, y1], [x0, y1]]
    lower = call("make_earth_floor", {"room": room, "outline": outline, "floor_offset": -180 - TILE_AND_BED, "doors": False, "frame": False, "foundation": False},
                 note="玄関の土間コンクリートを、タイルと下地モルタルの分（40 mm）下げる。戸の下端は仕上げの上（FL−180）のまま")
    return lower, {"room": room, "outline": outline, "fill": True, "thickness": 150}


# ---- E ----
E_LEVELS = (("603ba211-e786-4086-9a1c-a7e89d7a8d33", "GL", 0), ("89eca2b3-f58a-4985-88fb-9584acd9edc0", "基礎天端", 376),
            ("2ff9302c-d0a1-4d04-9c76-83ba5cf86af0", "土台天端", 516), ("401f9b2e-8ea7-43ea-a377-87fdd3faf8bb", "1FL", 600),
            ("66fa188c-f45e-4f8a-9686-6df1e4e94642", "2FL", 3500), ("b983e588-83b7-4860-a040-8c8a53d3763f", "桁天端", 6200))


def e_materials():
    items = stored("e")["structuralMaterials"]
    items = json.loads(items) if isinstance(items, str) else items
    return [{**i, "grade": i["grade"].replace(" t28", "")} if i["role"] == "floor_sheathing" else i for i in items]


def house_e():
    lower, earth = entrance("e4a8b7e0-85bc-4604-a3eb-c1a1a0af213e", 910, 5460, 2730, 7280)
    return [
        call("set_levels", {"levels": [{"id": i, "name": n, "elevation": z} for i, n, z in E_LEVELS]},
             note="1 階の床：根太 60＋下地合板 12＋仕上げ 12 が土台天端の上に入るよう、基礎天端 400→376・土台天端 540→516。1FL・2FL は同じ（階段と戸は動かない）"),
        call("move_opening", {"host": "2083ca74-ecb2-4653-8b65-50e82d153866", "opening": "opening-c9d4455b-65b7-45c5-a498-18f35523b4ba", "offset": 1993.5, "frame_follows": False}, stop=False,
             note="LDK の AD2（幅 1,650）を X に +50：枠が X3 の柱に 24.5 mm 掛かっていた"),
        raise_sash("050a7a4c-c62f-41f1-ab5c-7d1ba257fa4a", "opening-6dd053d2-29fe-407e-811a-6d651d59d6d9"),
        lower,
        call("set_structural_materials", {"items": e_materials()}, note="床下地合板の等級の字から t28 を外す（1 階は 12、2 階は 28。厚さは表の寸法の欄に出る）"),
        # 北の外壁（壁 2）は、玄関の戸の下で土台が切れて「土台が一部だけ」（長さの 9 割弱）と見られ、外側の層が下りない。土間なしの架構で先に下ろす。
        *frame("e", {"earth_floors": []}, note="途中の形：玄関の土間の無い架構（北の外壁の外側の層を下ろすため）"),
        call("fit_walls_to_sill", note="外壁の外側の層を、下がった基礎天端まで下ろす（4 面）"),
        call("change_porch", {"id": "2698cad6-21b8-4b11-9da2-250cf3ecc156", "top": 396}, note="ポーチの上端を外壁の下端（GL+396）に合わせる（420 のままだと、下りた外壁の層がポーチにめり込む）。玄関の戸の下端 420 より 24 下がり、段は 132 mm × 3"),
        *frame("e", {"earth_floors": [{"room": earth["room"], "x": [1, 3], "y": [6, 8]}]}, note="架構を今の作り方で作り直す（窓まわりのまぐさ・窓台、土台とアンカーボルトの座彫り）。2 階の床は合板 28＋仕上げ 12 になる"),
        *foundation("e", {"top_z": 376, "stem_height": 626, "earth_floors": [{**earth, "top_z": 600 - 180 - TILE_AND_BED}]},
                    note="基礎を新しい基礎天端と土間に合わせて作り直す（根入れ 250 mm は同じ）"),
    ]


# ---- H ----
SMOKE = ("架空（例題H）の設計者の決め：平成12年建設省告示第1436号 第三号イによる（階数 2 以下・延べ面積 200 m² 以下の住宅の居室で、"
         "床面積の 1/20 以上の換気上有効な開口部がある事を、モデルの面積で照らした）")


def h_wall_calculation():
    w = stored("h")["wallCalculation"]
    w = json.loads(w) if isinstance(w, str) else w
    w = {k: v for k, v in w.items() if k not in ("table_snapshot", "schema_version")}
    first, second = w["floors"]
    first = {**first, "wind_x_m2": 52.43}  # バルコニーの床を上げた後の、見付面積算定図の区画の和（前は 52.34）
    second = {**second, "wd_n_m2": 1876,
              "wd_source": "モデルの荷重（令第84条・第85条、架空（例題H）の仕様）から：2階の重さ 99.4 kN を、2階の床面積 52.99 m² で割った。熊本県の作成例の表の値は 1,627（外周柱）で、モデルの方が大きいのでモデルの値にした"}
    return call("set_wall_calculation", {"inputs": {**w, "floors": [first, second]}}, note="2 階の柱の小径の Wd 1,627 → 1,876 N/m²。1 階 X 方向の見付面積 52.34 → 52.43 m²（バルコニーの床を上げた分）")


def house_h():
    lower, earth = entrance("e264eac0-e3b5-461b-8308-901d38b00f73", 2275, 8645, 4550, 10010)
    return [
        raise_sash("f3f990bc-7b0f-4670-ab3b-782fe85b7140", "opening-3e2e97c2-2586-4e4f-ab82-6729eb95c5f3"),
        call("change_balcony", {"id": "3ee7f04d-e8eb-4288-92b2-1afffbb3b405", "top": 3570},
             note="バルコニーの床 FL−100 → FL±0：受ける梁の上端（FL−40）が床の上に 60 mm 出ていた"),
        lower,
        h_wall_calculation(),
        call("set_project_outline", {"items": {"form_supervisor_number": "00018"}}, note="設計者と監理者は別人なので、登録番号も別にする（架空の番号）"),
        call("set_height_study", {"ground_z": -65}, note="高度地区・斜線の「測る地盤面」を、GL から平均地盤面（算出表の −65 mm）へ"),
        *[call("set_room_smoke", {"id": i, "exemption": "notice1436_3i", "source": SMOKE}, note="排煙上の無窓居室（和室・食堂居間）の扱い")
          for i in ("9015391d-c33f-41cc-91a5-08ec77248b43", "0eb52566-bcb9-419b-b6bb-0f5b26754d93")],
        *frame("h", note="架構を今の作り方で作り直す（窓まわりのまぐさ・窓台、窓の中の 2 階の柱 7 本がなくなる、土台とアンカーボルトの座彫り）"),
        *foundation("h", {"earth_floors": [{**earth, "top_z": 630 - 180 - TILE_AND_BED}]}, note="基礎を下げた土間に合わせて作り直す"),
        call("fit_walls_to_sill"),
    ]


def again(letter):
    """架構と基礎を、同じ入力で今の作り方に作り直すだけ。"""
    return [*frame(letter, note="架構を今の作り方で作り直す（窓まわりのまぐさ・窓台・脇の柱、土台とアンカーボルトの座彫り）"), *foundation(letter), call("fit_walls_to_sill")]


def main():
    for letter, calls in (("e", house_e()), ("h", house_h()), *((h, again(h)) for h in "fgjkn")):
        path = "{example_%s}" % letter
        head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
        tail = [call("check_beams", stop=False), call("check_wall_quantity", stop=False), call("column_n_values", stop=False), call("check_frame", stop=False),
                call("check_interference", stop=False), call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False),
                call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
        out = HERE / f"example_{letter}_examplefix5_calls.json"
        out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
        print(out.name, len(calls))


if __name__ == "__main__":
    main()
