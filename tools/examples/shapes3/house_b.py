"""家 b：T 形の 1 階に小さい 2 階（10,920×9,100、2 階 3,640×7,280）。居間の床を 300 下げ、2 階の書斎の床も 300 下げる（スキップ）。"""
import sys
from kit3 import *

one = [
    room("居間", (0, 0, 4, 4), "居間", DRY, LIVE, [win("south", 2, 1650, 2000, 0), win("west", 2, 1650, 900, 1100), gap("食堂・台所", 2)]),
    room("食堂・台所", (4, 0, 8, 4), "食堂・台所", DRY, LIVE, [win("south", 6, 1650, 2000, 0), door("ホール", 5.5)]),
    room("洋室", (8, 0, 12, 4), "個室", DRY, LIVE, [win("south", 10, 1650, 1100, 900), win("east", 2, 1200, 900, 1000), door("食堂・台所", 3.2)]),
    room("階段", (4, 4, 5, 8), "階段", DRY, NONE, [gap("ホール", 7.5, 750, side="east")]),
    room("ホール", (5, 4, 6, 8), "廊下"),
    room("玄関", (6, 4, 8, 6), "玄関", TILE, NONE, [entrance("east", 5), gap("ホール", 5, 1500, h=2200)]),
    room("便所", (6, 6, 8, 7), "便所", WET, NONE, [win("east", 6.5, 400, 700, 1300, TATE), door("ホール", 6.5, 650, HIKIDO)]),
    room("洗面脱衣室", (6, 7, 8, 8), "洗面脱衣室", WET, NONE, [win("east", 7.5, 400, 700, 1300, TATE), door("ホール", 7.5, 650, HIKIDO)]),
    room("浴室", (6, 8, 8, 10), "浴室", BATH, NONE, [win("east", 9, 600, 700, 1100, YOKO), door("洗面脱衣室", 7, 700)]),
    room("納戸", (4, 8, 6, 10), "納戸", DRY, NONE, [win("north", 5, 600, 700, 1300, YOKO), door("ホール", 5.5, 700)]),
]
two = [
    room("主寝室", (4, 0, 8, 3), "寝室", DRY, LIVE, [win("south", 6, 1650, 1100, 900), door("2階ホール", 5.5)]),
    room("2階ホール", [(4, 3, 8, 4), (4, 4, 6, 5), (5, 5, 6, 8)], "廊下", DRY, NONE, [win("north", 5.5, 600, 700, 1300, YOKO)]),
    room("2階階段", (4, 5, 5, 8), "階段", DRY, NONE, [gap("2階ホール", 4.5, 750, side="south")]),
    room("書斎", (6, 4, 8, 8), "個室", DRY, LIVE, [win("east", 6, 1650, 1100, 900), dict(door("2階ホール", 7, 700), side="west")]),
]


def skip(h, c):
    ids = {r["name"]: r["id"] for r in h("list_rooms", brief=True)["rooms"]}
    h("lower_floor", room=ids["居間"], drop=300, dig=True, keep_ceiling=True)
    r = h("lower_floor", _may_fail=True, room=ids["書斎"], drop=300, method="beams", keep_ceiling=True)
    if r: print("      ", r.get("text"), r.get("misfits"), r.get("problems"))


T = [(0, 0), (12, 0), (12, 4), (8, 4), (8, 10), (4, 10), (4, 4), (0, 4)]
HOUSE = dict(
    title="架空b邸 新築工事", address="埼玉県さいたま市（架空の敷地）", region="jp-11100", former={"wind_v0": "大宮市"}, zone="low_1", coverage=50, far=100, height_limit="10",
    site=[(-2500, -4500), (13000, -4500), (13000, 11000), (-2500, 11000)], roads=[dict(edge=0, w=5)],
    levels=[("GL", 0), ("1FL", 600), ("2FL", 3450), ("桁天端", 6150)],
    storeys=[("1FL", one, dict(split_at=[[4 * P, 0], [8 * P, 0], [4 * P, 8 * P], [8 * P, 8 * P]])), ("2FL", two, {})], footprint=[T, [(4, 0), (8, 0), (8, 8), (4, 8)]],
    stair=dict(path=[[4.5 * P, 7.9 * P], [4.5 * P, 5.0 * P]], width=750),
    roofs=[dict(outline=[[4 * P, 0], [8 * P, 0], [8 * P, 8 * P], [4 * P, 8 * P]], kind="gable", gable_sides=[0, 2], height=6150, pitch=4, eave=450, gable_eave=450),
           dict(outline=[[0, 0], [4 * P, 0], [4 * P, 4 * P], [0, 4 * P]], kind="gable", gable_sides=[3], height=3450, pitch=3, eave=450, gable_eave=300, wall_sides=[1]),
           dict(outline=[[8 * P, 0], [12 * P, 0], [12 * P, 4 * P], [8 * P, 4 * P]], kind="gable", gable_sides=[1], height=3450, pitch=3, eave=450, gable_eave=300, wall_sides=[3]),
           dict(outline=[[4 * P, 8 * P], [8 * P, 8 * P], [8 * P, 10 * P], [4 * P, 10 * P]], kind="shed", fall=[0, 1], height=3450, pitch=2, eave=450, gable_eave=300, wall_sides="auto")],
    frame=dict(roof="gable", roof_pitch=4), after_frame=[skip],
    equip=dict(cook=(7.4, 0.4, [0, -1]), hatch=(5.5, 9.4), heater=(3.2, 9), joined=("居間", "食堂・台所"),
               meters=[("service_point", 11.3, -0.1, 2700), ("power_meter", 11.6, -0.1, 1800), ("distribution_board", 5.5, 7.8, 2400), ("water_meter", 9, -4, 0), ("stop_valve", 9, -3.4, 0), ("outdoor_tap", 3, -0.6, 0)],
               drain=dict(sewage=[[8000, 9000], [8000, 5500], [11800, 5000], [11800, -2000]], rain=[[-900, 3600], [-900, -900]], public=[11800, -4100], outlet=[-900, -4500], down=[[-450, 3600], [-450, 0], [3300, 8600]]))
)
if __name__ == "__main__": main(HOUSE, "b", sys.argv[1:])
