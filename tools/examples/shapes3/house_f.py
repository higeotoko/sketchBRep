"""家 f：平屋のコの字（12,740×8,190、南に開いた中庭 5,460×4,550）。寄棟、真北 -12 度。"""
import sys
from kit3 import *

one = [
    room("主寝室", (0, 0, 4, 4), "寝室", DRY, LIVE, [win("south", 2, 1650, 2000, 0), win("east", 2, 1650, 2000, 0), door("廊下", 3)]),
    room("洗面脱衣室", (0, 4, 2, 7), "洗面脱衣室", WET, NONE, [win("west", 5.5, 600, 700, 1300, YOKO), door("廊下", 5.5, 700, HIKIDO)]),
    room("浴室", (0, 7, 2, 9), "浴室", BATH, NONE, [win("north", 1.5, 600, 700, 1100, YOKO), door("洗面脱衣室", 1.5, 700)]),
    room("便所", (2, 7, 4, 9), "便所", WET, NONE, [win("north", 3.5, 400, 700, 1300, TATE), door("廊下", 3.5, 700)]),
    room("廊下", (2, 4, 4, 7), "廊下"),
    room("居間・食堂・台所", (4, 5, 10, 9), "居間・食堂・台所", DRY, LIVE, [win("south", 5.5, 1650, 2000, 0), win("south", 8.5, 1650, 2000, 0), win("north", 7, 1650, 900, 1100), door("廊下", 6), door("ホール", 7)]),
    room("ホール", (10, 4, 12, 9), "廊下", DRY, NONE, [win("north", 11, 600, 700, 1300, YOKO)]),
    room("玄関", (12, 6, 14, 9), "玄関", TILE, NONE, [entrance("east", 7.5), gap("ホール", 7.5, 1500, h=2200)]),
    room("納戸", (12, 4, 14, 6), "納戸", DRY, NONE, [win("east", 5, 600, 700, 1300, YOKO), door("ホール", 5, 700)]),
    room("子供室", (10, 0, 14, 4), "個室", DRY, LIVE, [win("south", 12, 1650, 1100, 900), win("west", 2, 1650, 2000, 0), door("ホール", 11)]),
]
U = [(0, 0), (4, 0), (4, 5), (10, 5), (10, 0), (14, 0), (14, 9), (0, 9)]
HOUSE = dict(
    title="架空f邸 新築工事", address="埼玉県さいたま市（架空の敷地）", region="jp-11100", former={"wind_v0": "大宮市"}, zone="low_1", coverage=50, far=100, height_limit="10",
    site=[(-2500, -4000), (15500, -4000), (15500, 10500), (-2500, 10500)], north=-12, roads=[dict(edge=1, w=5)],
    levels=[("GL", 0), ("1FL", 600), ("桁天端", 3450)],
    storeys=[("1FL", one, {})], footprint=[U],
    roofs=[dict(outline=[[x * P, y * P] for x, y in U], kind="hip", height=3450, pitch=4, eave=600)],
    frame=dict(roof="gable", roof_pitch=4),
    equip=dict(cook=(6, 8.6, [0, 1]), hatch=(1.4, 4.6), heater=(-0.8, 6),
               meters=[("service_point", 14.1, 5.7, 2700), ("power_meter", 14.1, 4.4, 1800), ("distribution_board", 12.3, 4.2, 2400), ("water_meter", 16, 2, 0), ("stop_valve", 15.5, 2, 0), ("outdoor_tap", 7, 4.4, 0)],
               drain=dict(sewage=[[3200, 8900], [900, 8900], [900, 9900], [14500, 9900]], rain=[[7000, 3900], [7000, -900], [14000, -900]], public=[15200, 9900], outlet=[15500, -900], down=[[3300, 0], [9400, 0], [-450, 8500]]))
)
if __name__ == "__main__": main(HOUSE, "f", sys.argv[1:])
