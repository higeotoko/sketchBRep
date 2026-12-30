"""家 d：1 階天井の高い居間（天井 3,300、桁を 2FL より 750 上に）と、その横の総 2 階（10,010×6,370）。道路は 1.2 m 低い。"""
import sys
from kit3 import *

HIGH = dict(DRY, ceiling_height=3300)
one = [
    room("居間・食堂・台所", (6, 0, 11, 5), "居間・食堂・台所", HIGH, LIVE, [win("south", 7.5, 1650, 2200, 0), win("south", 9.5, 1650, 2200, 0), win("east", 2.5, 1650, 900, 1100), door("ホール", 2.5)]),
    room("洗面脱衣室", (6, 5, 8, 7), "洗面脱衣室", WET, NONE, [win("north", 7.5, 600, 700, 1300, YOKO), door("居間・食堂・台所", 7.5, 700, HIKIDO)]),
    room("浴室", (8, 5, 10, 7), "浴室", BATH, NONE, [win("north", 9.5, 600, 700, 1100, YOKO), door("洗面脱衣室", 6, 700)]),
    room("便所", (10, 5, 11, 7), "便所", WET, NONE, [win("north", 10.5, 400, 700, 1300, TATE), door("居間・食堂・台所", 10.5, 700)]),
    room("和室", (0, 0, 3, 4), "居室", TATAMI, LIVE, [win("south", 1.5, 1650, 1800, 200), win("west", 2.5, 1200, 900, 900), door("ホール", 2.5, 750, HIKIDO)]),
    room("洋室", (0, 4, 3, 7), "個室", DRY, LIVE, [win("west", 5.5, 1650, 900, 1000), door("ホール", 5.5)]),
    room("ホール", [(3, 0, 4, 7), (4, 2, 6, 3)], "廊下", DRY, NONE, [win("north", 3.5, 400, 700, 1300, TATE)]),
    room("玄関", (4, 0, 6, 2), "玄関", TILE, NONE, [entrance("south", 5), gap("ホール", 1, 1500, side="west", h=2200)]),
    room("階段", (4, 3, 5, 7), "階段", DRY, NONE, [gap("ホール", 4.5, 750, side="south")]),
    room("納戸", (5, 3, 6, 7), "納戸", DRY, NONE, [door("ホール", 5.5, 700)]),
]
two = [
    room("主寝室", (0, 0, 3, 4), "寝室", DRY, LIVE, [win("south", 1.5, 1650, 1100, 900), win("west", 2.5, 1200, 900, 1000), door("2階ホール", 3.5)]),
    room("洋室1", (0, 4, 3, 7), "個室", DRY, LIVE, [win("west", 5.5, 1650, 900, 1000), door("2階ホール", 5.5)]),
    room("洋室2", [(3, 0, 6, 2), (4, 2, 6, 3)], "個室", DRY, LIVE, [win("south", 4.5, 1650, 1100, 900), door("2階ホール", 3.5, side="south") if False else door("2階ホール", 3.5)]),
    room("2階ホール", [(3, 2, 4, 7), (4, 6, 6, 7)], "廊下", DRY, NONE, [win("north", 3.5, 400, 700, 1300, TATE)]),
    room("2階階段", (4, 3, 5, 6), "階段", DRY, NONE, [gap("2階ホール", 4.5, 750, side="north")]),
    room("2階便所", (5, 3, 6, 6), "便所", WET, NONE, [door("2階ホール", 5.5, 700)]),
]
R = [(0, 0), (11, 0), (11, 7), (0, 7)]
HOUSE = dict(
    title="架空d邸 新築工事", address="埼玉県さいたま市（架空の敷地）", region="jp-11100", former={"wind_v0": "大宮市"}, zone="low_1", coverage=50, far=100, height_limit="10",
    site=[(-2500, -3500), (12500, -3500), (12500, 9500), (-2500, 9500)], roads=[dict(edge=0, w=6, z=-1200)], ground=lambda x, y: -600 if y == 0 else 0,
    levels=[("GL", 0), ("1FL", 600), ("2FL", 3450), ("桁天端", 6150)],
    storeys=[("1FL", one, dict(split_at=[[6 * P, 0], [6 * P, 7 * P]])), ("2FL", two, {})], footprint=[R, [(0, 0), (6, 0), (6, 7), (0, 7)]],
    stair=dict(path=[[4.5 * P, 3.0 * P], [4.5 * P, 6.0 * P]], width=750),
    roofs=[dict(outline=[[0, 0], [6 * P, 0], [6 * P, 7 * P], [0, 7 * P]], kind="gable", gable_sides=[0, 2], height=6150, pitch=4, eave=450, gable_eave=450),
           dict(outline=[[6 * P, 0], [11 * P, 0], [11 * P, 7 * P], [6 * P, 7 * P]], kind="shed", fall=[1, 0], height=4200, pitch=2, eave=450, gable_eave=300, wall_sides="auto")],
    frame=dict(roof="gable", roof_pitch=4),
    equip=dict(cook=(10.6, 4.4, [1, 0]), hatch=(7.4, 6.2), heater=(11.8, 6),
               meters=[("service_point", 5.7, -0.1, 3200), ("power_meter", 6.4, -0.1, 1800), ("distribution_board", 5.5, 6.7, 2400), ("water_meter", 1, -3.4, 0), ("stop_valve", 1, -2.8, 0), ("outdoor_tap", 3, -0.6, 0)],
               drain=dict(sewage=[[9500, 7000], [11300, 7000], [11300, -1500]], rain=[[-900, 6000], [-900, -1500]], public=[11300, -3200], outlet=[-900, -3500], down=[[-450, 6300], [-450, 0], [10400, 6300]]))
)
if __name__ == "__main__": main(HOUSE, "d", sys.argv[1:])
