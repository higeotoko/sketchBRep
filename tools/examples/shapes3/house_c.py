"""家 c：1 m の割付の総 2 階（8,000×7,000）。南北の片流れが棟でくい違う段違いの屋根。"""
import sys
from kit3 import *
set_module(1000)
P = 1000

one = [
    room("居間・食堂・台所", (0, 0, 5, 5), "居間・食堂・台所", DRY, LIVE, [win("south", 1.5, 1650, 2000, 0), win("south", 3.5, 1650, 2000, 0), win("west", 2.5, 1650, 900, 1100), door("ホール", 3.5)]),
    room("玄関", (5, 0, 8, 2), "玄関", TILE, NONE, [entrance("south", 6.5), gap("ホール", 5.5, 800, h=2200)]),
    room("ホール", (5, 2, 6, 7), "廊下"),
    room("階段", (6, 2, 7, 6), "階段", DRY, NONE, [gap("ホール", 2.5, 750, side="west")]),
    room("納戸", [(7, 2, 8, 6), (6, 6, 8, 7)], "納戸", DRY, NONE, [win("east", 4.5, 600, 700, 1300, YOKO), door("ホール", 6.5, 700)]),
    room("浴室", (0, 5, 2, 7), "浴室", BATH, NONE, [win("north", 1.5, 600, 700, 1100, YOKO), door("洗面脱衣室", 6, 700)]),
    room("洗面脱衣室", (2, 5, 4, 7), "洗面脱衣室", WET, NONE, [win("north", 3.5, 600, 700, 1300, YOKO), door("居間・食堂・台所", 3.5, 700, HIKIDO)]),
    room("便所", (4, 5, 5, 7), "便所", WET, NONE, [win("north", 4.5, 400, 700, 1300, TATE), door("ホール", 5.5, 700)]),
]
two = [
    room("主寝室", (0, 0, 5, 4), "寝室", DRY, LIVE, [win("south", 2.5, 1650, 1100, 900), win("west", 1.5, 1200, 900, 1000), door("2階ホール", 3.5)]),
    room("洋室1", (0, 4, 5, 7), "個室", DRY, LIVE, [win("north", 2.5, 1650, 900, 1000), win("west", 5.5, 1200, 900, 1000), door("2階ホール", 5.5)]),
    room("洋室2", (5, 0, 8, 2), "個室", DRY, LIVE, [win("south", 6.5, 1650, 1100, 900), door("2階ホール", 5.5)]),
    room("2階ホール", [(5, 2, 6, 6), (5, 6, 8, 7)], "廊下", DRY, NONE, [win("north", 6.5, 600, 700, 1300, YOKO)]),
    room("2階階段", (6, 2, 7, 6), "階段", DRY, NONE, [gap("2階ホール", 6.5, 750, side="north")]),
    room("納戸2", (7, 2, 8, 6), "納戸", DRY, NONE, [door("2階ホール", 7.5, 700)]),
]
R = [(0, 0), (8, 0), (8, 7), (0, 7)]
HOUSE = dict(
    title="架空c邸 新築工事", address="千葉県千葉市（架空の敷地）", region="jp-12100", zone="mid_high_1", coverage=60, far=200,
    site=[(-1500, -5000), (10000, -5000), (10000, 9000), (-1500, 9000)], roads=[dict(edge=0, w=4)],
    levels=[("GL", 0), ("1FL", 600), ("2FL", 3450), ("桁天端", 6050)],
    storeys=[("1FL", one, {}), ("2FL", two, {})], footprint=[R, R],
    stair=dict(path=[[6.5 * P, 2.9 * P], [6.5 * P, 5.7 * P]], width=800),
    roofs=[dict(outline=[[0, 0], [8 * P, 0], [8 * P, 4 * P], [0, 4 * P]], kind="shed", fall=[0, -1], height=6050, pitch=3, eave=600, gable_eave=300),
           dict(outline=[[0, 4 * P], [8 * P, 4 * P], [8 * P, 7 * P], [0, 7 * P]], kind="shed", fall=[0, 1], height=6050, pitch=2, eave=600, gable_eave=300, wall_sides=[0])],
    frame=dict(roof="shed", roof_pitch=3),
    equip=dict(cook=(0.4, 4.3, [-1, 0]), hatch=(3.4, 6.2), heater=(-0.7, 6),
               meters=[("service_point", 7.3, -0.1, 3200), ("power_meter", 7.6, -0.1, 1800), ("distribution_board", 7.2, 6.3, 2400), ("water_meter", 7, -4.5, 0), ("stop_valve", 7, -3.9, 0), ("outdoor_tap", 5, -0.6, 0)],
               drain=dict(sewage=[[4500, 7700], [1000, 7700], [-1000, 7700], [-1000, -2000]], rain=[[8800, 6800], [8800, -2000]], public=[-1000, -4600], outlet=[8800, -5000], down=[[8450, 7300], [-450, 7300], [8450, -400]]))
)
if __name__ == "__main__": main(HOUSE, "c", sys.argv[1:])
