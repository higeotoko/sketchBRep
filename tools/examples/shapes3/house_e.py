"""家 e：間口 3,700 の狭小の総 2 階（3,700×10,500。900・1000・900・900 の、尺でない割付）。3 方の隣地境界まで 450〜500。準防火地域。"""
import sys
from kit3 import *
set_module(1000)
P = 1000
A, B, C, W = 0.9, 1.9, 2.8, 3.7

one = [
    room("玄関", (0, 0, B, 2), "玄関", TILE, NONE, [entrance("south", 1), gap("ホール", 0.45, 700, h=2200)]),
    room("納戸", (B, 0, W, 2), "納戸", DRY, NONE, [win("south", 2.8, 600, 700, 1300, YOKO), door("玄関", 1)]),
    room("ホール", (0, 2, A, 10.5), "廊下"),
    room("便所", (A, 2, W, 3), "便所", WET, NONE, [win("east", 2.5, 400, 700, 1300, TATE), door("ホール", 2.5, 650, HIKIDO)]),
    room("洗面脱衣室", (A, 3, W, 4.7), "洗面脱衣室", WET, NONE, [win("east", 3.9, 600, 700, 1300, YOKO), door("ホール", 3.9, 700, HIKIDO)]),
    room("浴室", (A, 4.7, W, 6.5), "浴室", BATH, NONE, [win("east", 5.6, 600, 700, 1100, YOKO), door("洗面脱衣室", 2.35, 700)]),
    room("階段", (A, 6.5, B, 10.5), "階段", DRY, NONE, [gap("ホール", 10, 700, side="west")]),
    room("洋室", (B, 6.5, W, 10.5), "個室", DRY, LIVE, [win("north", 2.8, 1200, 1800, 200), win("east", 8.5, 1200, 900, 1000)]),
]
one[-1]["openings"].append(door("階段", 10, 700))
two = [
    room("居間・食堂・台所", (0, 0, W, 6.5), "居間・食堂・台所", DRY, LIVE, [win("south", 1.9, 1650, 1300, 800), win("east", 3.5, 1200, 900, 1100), win("west", 2.5, 1200, 900, 1100)]),
    room("2階階段", (A, 6.5, B, 10.5), "階段", DRY, NONE, [gap("居間・食堂・台所", 1.4, 750)]),
    room("2階便所", (0, 6.5, A, 10.5), "便所", WET, NONE, [win("north", 0.45, 400, 700, 1300, TATE), door("居間・食堂・台所", 0.45, 650)]),
    room("主寝室", (B, 6.5, W, 10.5), "寝室", DRY, LIVE, [win("north", 2.8, 1200, 1100, 900), win("east", 8.5, 1200, 900, 1000), door("居間・食堂・台所", 2.8, 700)]),
]
R = [(0, 0), (W, 0), (W, 10.5), (0, 10.5)]
HOUSE = dict(
    title="架空e邸 新築工事", address="千葉県千葉市（架空の敷地）", region="jp-12100", zone="residential_1", coverage=70, far=200,
    outline=dict(fire_zone="quasi_fire", other_zones="準防火地域"),
    site=[(-450, -1200), (4200, -1200), (4200, 11000), (-450, 11000)], roads=[dict(edge=0, w=4)],
    levels=[("GL", 0), ("1FL", 600), ("2FL", 3450), ("桁天端", 6150)],
    storeys=[("1FL", one, {}), ("2FL", two, {})], footprint=[R, R],
    stair=dict(path=[[1.4 * P, 9.6 * P], [1.4 * P, 6.9 * P]], width=800),
    roofs=[dict(outline=[[0, 0], [W * P, 0], [W * P, 10.5 * P], [0, 10.5 * P]], kind="gable", gable_sides=[0, 2], height=6150, pitch=4, eave=200, gable_eave=200)],
    frame=dict(roof="gable", roof_pitch=4),
    equip=dict(cook=(0.4, 5.6, [-1, 0]), cook_storey=2, hatch=(2.6, 4.2), heater=(2.8, 10.75),
               meters=[("service_point", 3.2, -0.1, 3200), ("power_meter", 3.5, -0.1, 1800), ("distribution_board", 2.2, 1.8, 2400), ("water_meter", 0.6, -1, 0), ("stop_valve", 0.6, -0.7, 0)],
               drain=dict(sewage=[[3950, 5500], [3950, 2500], [3950, -600]], rain=[[-220, 9000], [-220, -600]], public=[3950, -1000], outlet=[-220, -1200], down=[[-150, 10200], [-150, 200], [3850, 10200]]))
)
if __name__ == "__main__": main(HOUSE, "e", sys.argv[1:])
