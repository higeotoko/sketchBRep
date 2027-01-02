"""レーン storey3plan1 の調べ用：架空の木造 3 階建て（準防火地域・延べ 200 ㎡以下）。**すべて架空**。

    python docs/lanes/storey3plan1/house_3f.py <出す先 calls.json> [--frame walls|two|none]
    python tools/examples/houses3/run_cli.py <sbr_cli> <calls.json> --keep-going --out <出す所> --var house_3f=<保存先 .sbr>
    python docs/lanes/storey3plan1/check_3f.py <sbr_cli> <保存した .sbr> <出す所>

家 F（tools/examples/houses7/house_f.py）の総 2 階の上に、3 階と、2 階から 3 階への階段を足した物。
どの答えも今のアプリの範囲外の使い方なので、数は「アプリがどう答えるか」を見るためだけ。設計の例ではない。

--frame walls：壁ぜんぶから架構（今のアプリは断る。断りの言葉を見る）
--frame two  ：3 階の壁を外して 1・2 階だけの架構を作る（3 階の床から上の骨組みは無い。黙って抜ける所を見る。既定）
--frame none ：架構なし
--calc       ：計画概要の「構造の確かめ方」を構造計算にする（既定は家 F と同じ仕様規定）
"""
import copy
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools/examples/houses7"))
import house_f as h  # noqa: E402
from common import call, p  # noqa: E402
from house_kit import DOOR, OPEN, SLIDE1, op, room  # noqa: E402

mode = sys.argv[sys.argv.index("--frame") + 1] if "--frame" in sys.argv else "two"
calc = "--calc" in sys.argv
FL3 = h.FL2 + 2800
PLATE3 = FL3 + 2400
F3 = "架空の前提（storey3plan1 の調べ用の 3 階建て）"
ROOMS3 = [
    room("3階寝室", (0, 0, 6, 4), "寝室", ventilation=h.FAN2, **h.HAB, openings=[
        op("3階寝室 南", "south", at=2, sill=900, fit=h.mado("mado-16511")), op("3階寝室 西", "west", at=2.5, sill=900, fit=h.mado("mado-07411")),
        op("3階寝室 入口", to="3階ホール", at=5, fit=DOOR)]),
    room("3階ホール", (3, 4, 6, 6), "廊下", openings=[op("3階ホール 東", "east", at=5, sill=1100, fit=h.mado("mado-07409"))]),
    room("吹抜け", (0, 4, 3, 6), "吹抜け", "void", openings=[]),
    room("納戸", (0, 6, 4, 8), "納戸", openings=[op("納戸 北", "north", at=2, sill=900, fit=h.mado("mado-07407")),
                                             op("納戸 入口", to="3階ホール", at=3.5, size=(650, 2000), fit=SLIDE1)]),
    room("3階階段", (4, 6, 6, 8), "階段", openings=[op("3階階段 下り口", to="3階ホール", at=5.5, size=(740, 2200), fit=OPEN)]),
]

R3 = {r["name"]: f"$s3.rooms.{i}.id" for i, r in enumerate(ROOMS3)}


def build():
    calls, later = [], []
    for c in h.build():
        c = copy.deepcopy(c)
        a, t = c["args"], c["tool"]
        if t == "set_project_outline" and "items" in a and "form_building_above" in a["items"]:
            a["items"].update({"project_name": "架空の木造3階建て 新築工事", "form_building_above": "3", "designated_far": "200",
                               "designated_coverage": "60", "height_limit": "", "other_zones": "準防火地域、第2種高度地区"})
            if calc:
                a["items"]["structural_method"] = "calculation"
        if t == "set_levels":
            a["levels"][-1] = {"name": "3FL", "elevation": FL3}
            a["levels"].append({"name": "桁天端", "elevation": PLATE3})
        if t == "set_site_height_conditions":
            a.update({"zone": "residential_1", "district": ""})
        if t == "create_roof":
            a["height"] = PLATE3
            calls += [call("create_slab", {"outline": h.OUT, "top": FL3, "thickness": 36}, save="slab3"),
                      call("set_type_name", {"ids": ["$slab3.id"], "name": "2階床"}),
                      call("create_stair", {"path": h.STAIR, "base": h.FL2, "top": FL3, "width": 800, "turns": 3, "risers": 15, "handrail": "left"}, save="stair2"),
                      call("open_floor_for_stair", {"stair": "$stair2.id", "slabs": ["$slab3.id"]})]
        if t == "generate_frame":
            if mode == "none":
                continue
            if mode == "two":  # 3 階の壁を描く前に、1・2 階だけの架構を作る（小屋は今のアプリでは外せないので片流れのまま。3 階と重なる）
                later.append(c)
                continue
        if t == "set_height_study":
            a.pop("north_rise_m")  # 第一種住居地域：北側斜線は無い
            a["district"] = False
        if t == "apply_room_devices":
            a["rooms"] += [{"room": v} for v in R3.values()]
        calls.append(c)
        if t == "make_ceilings" and c.get("save") == "ceil1":
            calls.append(call("make_ceilings", {"rooms": [v for n, v in R3.items() if n != "吹抜け"]}, save="ceil3"))
        if t == "set_insulation" and a["ids"] == "$s2.walls.0.ids":
            calls.append(call(t, {**a, "ids": "$s3.walls.0.ids"}))
        if t == "set_insulation" and a["ids"] == "$ceil.ids":
            calls.append(call(t, {**a, "ids": "$ceil3.ids"}))
        if t == "layout_storey" and a["level"] == "2FL":
            if mode == "two":
                calls.append("FRAME")
            calls.append(call("layout_storey", {"level": "3FL", "rooms": ROOMS3, "exterior_type": "exterior_siding", "interior_type": "interior_board",
                                                "core": 105}, save="s3"))
    if "FRAME" in calls:
        i = calls.index("FRAME")
        calls[i:i + 1] = later
    return calls + [call("save", {"path": "{house_3f}", "replace": True})]


if __name__ == "__main__":
    Path(sys.argv[1]).write_text(json.dumps(build(), ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(sys.argv[1], mode)
