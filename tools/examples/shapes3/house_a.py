"""家 a：L 形の 1 階に小さい 2 階（9,100×8,190、2 階 5,460×6,370）。斜めの五角形の敷地、角地（6 m と 4 m）、下屋が 2 つ。"""
import sys
from kit3 import *

one = [
    room("居間・食堂・台所", [(0, 0, 5, 5), (5, 0, 6, 3)], "居間・食堂・台所", DRY, LIVE, [win("south", 1.5, 1650, 2000, 0), win("south", 4.5, 1650, 2000, 0), win("west", 2, 1650, 900, 1100), dict(door("ホール", 4), side="east")]),
    room("和室", [(6, 0, 10, 3), (8, 3, 10, 5)], "居室", TATAMI, LIVE, [win("south", 8, 1650, 1800, 200), win("east", 2, 1200, 900, 900), door("居間・食堂・台所", 1.5, 750, HIKIDO)]),
    room("玄関", (6, 3, 8, 5), "玄関", TILE, NONE, [entrance("north", 7), gap("ホール", 4, 1500, h=2200)]),
    room("ホール", [(5, 3, 6, 5), (4, 5, 6, 7)], "廊下"),
    room("階段", (0, 5, 4, 6), "階段", DRY, NONE, [gap("ホール", 5.5, 750)]),
    room("洗面脱衣室", [(0, 6, 4, 7), (2, 7, 4, 9)], "洗面脱衣室", WET, NONE, [win("north", 3, 600, 700, 1300, YOKO), door("ホール", 6.5, 700, HIKIDO)]),
    room("浴室", (0, 7, 2, 9), "浴室", BATH, NONE, [win("north", 0.5, 600, 700, 1100, YOKO), door("洗面脱衣室", 8, 700)]),
    room("便所", (4, 7, 5, 9), "便所", WET, NONE, [win("north", 4.5, 400, 700, 1300, TATE), door("ホール", 4.5, 700)]),
    room("物入", (5, 7, 6, 9), "収納", DRY, NONE, [door("ホール", 5.5, 700)]),
]
two = [
    room("主寝室", (0, 0, 3, 5), "寝室", DRY, LIVE, [win("south", 1.5, 1650, 1100, 900), win("west", 3, 1200, 900, 1000), door("2階ホール", 0.5, 700)]),
    room("洋室", (3, 0, 6, 5), "個室", DRY, LIVE, [win("south", 4.5, 1650, 1100, 900), door("2階ホール", 4.5, 700)]),
    room("2階階段", (1, 5, 4, 6), "階段", DRY, NONE, [gap("2階ホール", 5.5, 750, side="west")]),
    room("2階ホール", [(0, 5, 1, 6), (0, 6, 5, 7), (4, 5, 5, 6)], "廊下", DRY, NONE, [win("north", 2.5, 600, 700, 1300, YOKO)]),
    room("2階便所", (5, 5, 6, 7), "便所", WET, NONE, [win("north", 5.5, 400, 700, 1300, TATE), door("2階ホール", 6.4, 700)]),
]
L = [(0, 0), (10, 0), (10, 5), (6, 5), (6, 9), (0, 9)]
HOUSE = dict(
    title="架空a邸 新築工事", address="千葉県千葉市（架空の敷地）", region="jp-12100", zone="low_1", coverage=50, far=100, height_limit="10",
    site=[(-2500, -4500), (11500, -5500), (13000, 6000), (7000, 11000), (-3000, 10500)], north=17,
    roads=[dict(edge=0, w=6), dict(edge=1, w=4)],
    levels=[("GL", 0), ("1FL", 600), ("2FL", 3450), ("桁天端", 6150)],
    storeys=[("1FL", one, dict(split_at=[[6 * P, 0], [0, 7 * P]])), ("2FL", two, {})], footprint=[L, [(0, 0), (6, 0), (6, 7), (0, 7)]],
    stair=dict(path=[[4.0 * P, 5.5 * P], [1.0 * P, 5.5 * P]], width=750),
    roofs=[dict(outline=[[0, 0], [6 * P, 0], [6 * P, 7 * P], [0, 7 * P]], kind="gable", gable_sides=[0, 2], height=6150, pitch=4, eave=450, gable_eave=450),
           dict(outline=[[6 * P, 0], [10 * P, 0], [10 * P, 5 * P], [6 * P, 5 * P]], kind="shed", fall=[1, 0], height=3450, pitch=2, eave=450, gable_eave=300, wall_sides="auto"),
           dict(outline=[[0, 7 * P], [6 * P, 7 * P], [6 * P, 9 * P], [0, 9 * P]], kind="shed", fall=[0, 1], height=3450, pitch=2, eave=450, gable_eave=300, wall_sides="auto")],
    frame=dict(roof="gable", roof_pitch=4),
    equip=dict(cook=(0.4, 4.4, [-1, 0]), hatch=(3.2, 6.4), heater=(-0.8, 6.5),
               meters=[("service_point", 9.3, -0.1, 2700), ("power_meter", 9.6, -0.1, 1800), ("distribution_board", 5.5, 4.8, 2400), ("water_meter", 1, -4, 0), ("stop_valve", 1, -3.4, 0), ("outdoor_tap", 3, -0.6, 0)],
               drain=dict(sewage=[[4100, 8900], [-900, 8900], [-900, -1000]], rain=[[9900, 5300], [9900, -1500]], public=[-900, -4000], outlet=[9900, -5000], down=[[-450, 6000], [-450, 0], [9550, 0]]))
)
if __name__ == "__main__": main(HOUSE, "a", sys.argv[1:])
