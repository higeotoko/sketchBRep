"""家B：架空の平屋（L 形、10,920×5,460 と 4,550×3,640、切妻。南西の角は隅棟）。"""
import sys
from kit import *
from late import late

one = [
    room("居間・食堂・台所", (0, 0, 7, 6), "居間・食堂・台所", DRY, LIVE, [win("south", 1.5, 1650, 2000, 0), win("south", 4.5, 1650, 2000, 0), win("west", 2, 1650, 900, 1100), win("north", 6.3, 800, 700, 1100), door("ホール", 2.5)]),
    room("玄関", (7, 0, 9, 2), "玄関", TILE, NONE, [entrance("south", 8), gap("ホール", h=2200)]),
    room("ホール", (7, 2, 9, 4), "廊下"),
    room("主寝室", (9, 0, 12, 4), "寝室", DRY, LIVE, [win("south", 11, 1650, 1100, 900), win("east", 2, 1200, 900, 1100), door("ホール", 2.5)]),
    room("便所", (7, 4, 8, 6), "便所", WET, NONE, [win("north", 7.5, 400, 700, 1300, TATE), door("ホール", 7.5, 700)]),
    room("洗面脱衣室", (8, 4, 10, 6), "洗面脱衣室", WET, NONE, [win("north", 9.5, 600, 700, 1300, YOKO), door("ホール", 8.5, 700, HIKIDO)]),
    room("浴室", (10, 4, 12, 6), "浴室", BATH, NONE, [win("north", 11.5, 600, 700, 1100, YOKO), door("洗面脱衣室", 4.5, 700)]),
    room("子供室", (0, 6, 5, 10), "個室", DRY, LIVE, [win("west", 8, 1650, 900, 1000), win("north", 2, 1200, 900, 1000), win("east", 8, 1650, 900, 1000), door("居間・食堂・台所", 2.5)]),
]
L = [(0, 0), (12, 0), (12, 6), (5, 6), (5, 10), (0, 10)]
HOUSE = dict(
    title="架空B邸 新築工事", address="千葉県千葉市（架空の敷地）", region="jp-12100",
    zone="mid_high_1", coverage=60, far=200, site=(-2000, -5500, 13500, 11500), road_w=6,
    levels=[("GL", 0), ("1FL", 550), ("桁天端", 3400)],
    storeys=[("1FL", one, {})], footprint=[L],
    roofs=[dict(outline=[[x * P, y * P] for x, y in L], kind="gable", gable_sides=[1, 4], height=3400, pitch=4, eave=600, gable_eave=450)],
    frame=dict(roof="gable", roof_pitch=4),
    equip=dict(
        smoke=[(1, 10.5, 2), (1, 2.5, 8)],
        vents=[(1, 0, 4.5, [1, 0]), (1, 12, 3.5, [-1, 0]), (1, 0, 9.5, [1, 0])],
        fans=[(1, 7.2, 6, 2200, [0, 1], "便所 24時間換気", 40), (1, 8.5, 6, 2200, [0, 1], "洗面脱衣室 24時間換気", 60), (1, 10.5, 6, 2000, [0, 1], "浴室 24時間換気", 60)],
        cook=(5.4, 5.6, [0, 1]), hatch=(8.6, 5.4), heater=(12.6, 5), flow=150, live=["居間・食堂・台所", "主寝室", "子供室"],
        undercuts=[(1, 7, 2.5, [1, 0]), (1, 9, 2.5, [-1, 0]), (1, 7.5, 4, [0, 1]), (1, 8.5, 4, [0, 1]), (1, 10, 4.5, [1, 0]), (1, 2.5, 6, [0, -1])],
        meters=[("service_point", 9.3, -0.1, 2900), ("power_meter", 9.6, -0.1, 1800), ("distribution_board", 9.8, 4.2, 2400), ("water_meter", 6.5, -5, 0), ("stop_valve", 6.5, -4.3, 0), ("outdoor_tap", 3, -0.6, 0)],
        fixtures=[("sierra-wall-2550", 1, 6.0, 5.6, None), ("lidea-1616", 1, 11, 5, None), ("amage-tank", 1, 7.5, 5.5, None), ("piara-750", 1, 9.5, 5.5, None), ("pf-6464", 1, 8.4, 5.5, None)],
        drain=dict(sewage=[[6000, 6300], [9000, 6300], [11800, 6300], [11800, -2000]], rain=[[-900, 9500], [-900, -900], [4000, -3000]], public=[11800, -5000], outlet=[4000, -5500], down=[[-500, 9000], [-500, 300], [11300, -450], [5000, 6000]]),
    ),
)
if __name__ == "__main__": late.main(HOUSE, "b", sys.argv[1:])
