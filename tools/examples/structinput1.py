"""レーン structinput1（docs/lanes/structurecalc.md）：例題 7 軒の、構造計算に足りない入力のうち、根拠を示せる物だけを入れる命令の列を書き出す。

    python tools/examples/structinput1.py

書き出し先は tools/examples/example_<家>_structinput1_calls.json。流し方はほかの calls と同じ：

    python tools/handson/mcpcall.py <build の実行ファイルのフォルダ> tools/examples/example_f_structinput1_calls.json --full --var example_f=<.sbr>

- **examplefix1 の台本を流した後に流す。** 建築物の高さ・仕上げの重さ・梁の材・架構・基礎は examplefix1 の仕事で、ここでは触らない。
- 入れるのは、敷地の市の規則・告示から決まる物と、その家の入力に前から有る材料を章の欄に写した物だけ。決められない物は入れない（記録 §3 の一覧）。
- I は実在の家なので触らない。
"""
from __future__ import annotations

import json
from pathlib import Path

from exinput1 import call

HERE = Path(__file__).parent

ROUGH = "平成12年建設省告示第1454号 第1：規則で定めるⅠ・Ⅱ・Ⅳの区域でなく、高さ 13 m 以下（海岸線・湖岸線のⅡからも外れる）。"
YOKOHAMA = "横浜市建築基準法施行細則（令和8年5月1日最終改正）の全文に"
MITO = "水戸市建築基準法施行細則の全文に"
SAITAMA = "さいたま市例規集（内容現在 令和8年10月31日）の本文の検索で、"
CITY = {**dict.fromkeys("efghn", YOKOHAMA), "j": MITO, "k": SAITAMA}
SNOW = {**dict.fromkeys("efghn", "横浜市建築基準法施行細則 第7条の4（30 cm）。全文に多雪区域の指定が無い"), "j": "水戸市建築基準法施行細則 第23条の3（30 cm）。全文に多雪区域の指定が無い",
        "k": "さいたま市建築基準法施行細則 第11条（30 cm）。例規集の本文に多雪区域の指定が無い"}
E70, PLAIN = "machine/sugi/E70", "ungraded/sugi"
# 柱と垂木の行：その家の「構造材料」の、名前を挙げていない部材（default）の樹種と等級
DEFAULT_ROW = {"e": E70, "f": E70, "g": E70, "h": PLAIN, "j": PLAIN, "k": PLAIN, "n": E70}


def wrap(letter, calls):
    path = "{example_%s}" % letter
    head = [call("ui_windows", stop=False), call("ui_click", {"window": "作業の復旧", "widget": "#4"}, stop=False), call("open", {"path": path})]
    tail = [call("structural_checks", stop=False), call("render_drawing_set", stop=False), call("check_drawing_set", {"limit": 80}, stop=False),
            call("save", {"path": path}), call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    out = HERE / f"example_{letter}_structinput1_calls.json"
    out.write_text("[\n" + ",\n".join(" " + json.dumps(c, ensure_ascii=False) for c in head + calls + tail) + "\n]\n", encoding="utf-8", newline="\n")
    print(out.name, len(calls))


def loads(letter):
    """仕上げの重さは全部を置き換える命令なので、配布の .sbr に有る値に、2 階の床の行だけを足して渡す。"""
    stored = json.loads((HERE.parents[1] / "examples" / f"example_{letter}.sbr").read_text(encoding="utf-8"))["loadInputs"]
    parts = (json.loads(stored) if isinstance(stored, str) else stored)["parts"]
    return {**parts, "floor_upper": parts["floor"]}


def calls(x):
    out = []
    # 敷地の区域の値：アプリの表に出典つきで有る候補を確定する（J・K の Z、J の V0 は確定済み）
    accept = {"j": ["snow"], "k": ["wind_v0"]}.get(x, ["seismic_z", "wind_v0", "snow"])
    out.append(call("set_site_region", {"accept": accept}, note="敷地の市の値（地域係数 Z・基準風速・垂直積雪量）の候補を確定する"))
    out.append(call("set_seismic_inputs", {"heavy_snow": {"is": False, "source": CITY[x] + "多雪区域の指定が無い（垂直積雪量は 30 cm）"}}, note="多雪区域でない"))
    out.append(call("set_wind_load", {"roughness": "III", "source": ROUGH + CITY[x] + "粗度区分の区域の定めが無い"}, note="地表面粗度区分 Ⅲ"))
    if x in "efghn":
        out.append(call("other_laws", {"set": {"scope": {"method": "timber_frame"}}}, note="構造・工法：前から有る構法の入力「在来軸組構法（令46条）」と同じ"))
    if x in "efgn":  # H は examplefix1、J・K は前から有る
        out.append(call("set_load_inputs", {"parts": loads(x)}, note="2 階の床：1 階の床の入力と同じ板張の行を足す（ほかは配布の値のまま。J・K・H と同じ）"))
    row = {"row": DEFAULT_ROW[x]}
    snow = {"snow": {"region": "general", "depth_cm": 30, "source": SNOW[x]}}
    out.append(call("set_member_check", snow, note="柱と梁の章の積雪の区域（敷地の値と同じ）"))
    out.append(call("set_column_post_check", {**snow, "column_timber": row}, note="柱の材：構造材料の入力の、柱に当たる行"))
    out.append(call("set_eave_check", {"rafter_timber": row}, note="垂木の材：構造材料の入力の、垂木に当たる行"))
    out.append(call("set_sill_check", {"sill": {"timber": {"row": "ungraded/hinoki"}}}, note="土台の材：構造材料の入力「ひのき 無等級」。めり込みの Fcv は告示第1024号 第三の表から決まる"))
    return out


if __name__ == "__main__":
    for letter in "efghjkn":
        wrap(letter, calls(letter))
