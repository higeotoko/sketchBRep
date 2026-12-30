"""家C：架空の狭小地の 2 階建て（間口 3 間×奥行 5 間＝5,460×9,100、寄棟、2 階に居間）。"""
import sys
from kit import *
from late import late

one = [
    room("寝室", (0, 0, 4, 4), "寝室", DRY, LIVE, [win("south", 2, 1650, 1100, 900), win("west", 2, 600, 900, 1100, TATE), door("ホール", 2.5)]),
    room("玄関", (4, 0, 6, 2), "玄関", TILE, NONE, [entrance("south", 5), gap("ホール", h=2200)]),
    room("ホール", [(4, 2, 6, 3), (4, 3, 5, 7)], "廊下"),
    room("階段", (5, 3, 6, 7), "階段", DRY, NONE, [gap("ホール", 6.5, 750, side="west")]),
    room("便所", (2, 4, 4, 5), "便所", WET, NONE, [door("ホール", 4.5, 700)]),
    room("納戸", (0, 4, 2, 5), "納戸", DRY, NONE, [door("寝室", 1.5, 700)]),
    room("洗面脱衣室", (2, 5, 4, 7), "洗面脱衣室", WET, NONE, [door("ホール", 5.5, 700, HIKIDO)]),
    room("浴室", (0, 5, 2, 7), "浴室", BATH, NONE, [win("west", 5.5, 600, 700, 1100, YOKO), door("洗面脱衣室", 5.5, 700)]),
    room("洋室", (0, 7, 6, 10), "個室", DRY, LIVE, [win("north", 1.5, 1200, 1100, 900), win("north", 4.5, 1200, 1100, 900), door("ホール", 4.5)]),
]
two = [
    room("居間・食堂・台所", [(0, 3, 4, 10), (4, 7, 6, 10)], "居間・食堂・台所", DRY, LIVE, [win("north", 1.5, 1200, 1100, 900), win("north", 4.5, 1200, 1100, 900), win("west", 5, 1650, 900, 1100), win("east", 8.5, 600, 900, 1100, TATE), door("2階ホール", 5.5)]),
    room("2階洋室", (0, 0, 4, 3), "個室", DRY, LIVE, [win("south", 2, 1650, 1100, 900), door("2階ホール", 2.5)]),
    room("2階納戸", (4, 0, 5, 2), "納戸", DRY, NONE, [door("2階ホール", 4.5, 700)]),
    room("2階便所", (5, 0, 6, 2), "便所", WET, NONE, [win("south", 5.5, 400, 700, 1300, TATE), door("2階ホール", 5.5, 700)]),
    room("2階ホール", [(4, 2, 6, 3), (4, 3, 5, 7)], "廊下"),
    room("2階階段", (5, 3, 6, 7), "階段", DRY, NONE, [gap("2階ホール", 5.5, 750, side="south"), win("east", 5.5, 600, 900, 1100, TATE)]),
]
BOX = [(0, 0), (6, 0), (6, 10), (0, 10)]
HOUSE = dict(
    title="架空C邸 新築工事", address="千葉県千葉市（架空の敷地）", region="jp-12100",
    zone="residential_1", coverage=60, far=200, site=(-900, -2500, 6400, 10900), road_w=6,
    levels=[("GL", 0), ("1FL", 600), ("2FL", 3450), ("桁天端", 6150)],
    storeys=[("1FL", one, {}), ("2FL", two, {})], footprint=[BOX, BOX],
    stair=dict(path=[[5.5 * P, 6.9 * P], [5.5 * P, 3.6 * P]], width=750),
    roofs=[dict(outline=[[x * P, y * P] for x, y in BOX], kind="hip", height=6150, pitch=4, eave=450)],
    frame=dict(roof="gable", roof_pitch=4),
    equip=dict(
        smoke=[(1, 2, 2), (1, 3, 8.5), (2, 2, 1.5), (2, 5.5, 2.5)],
        vents=[(1, 0, 3.5, [1, 0]), (1, 0, 9.5, [1, 0]), (2, 0, 1, [1, 0]), (2, 0, 9.5, [1, 0])],
        fans=[(1, 0, 6.7, 2000, [-1, 0], "浴室 24時間換気", 60), (2, 5.1, 0, 2200, [0, -1], "2階便所 24時間換気", 40)],
        cook=(0.4, 7.5, [-1, 0]), cook_storey=2, hatch=(3.4, 6.4), heater=(2, 10.6), flow=100, live=["寝室", "洋室", "2階洋室", "居間・食堂・台所"],
        undercuts=[(1, 4, 2.5, [1, 0]), (1, 4, 4.5, [-1, 0]), (1, 4, 5.5, [-1, 0]), (1, 2, 5.5, [-1, 0]), (1, 4.5, 7, [0, -1]), (2, 4, 2.5, [1, 0]), (2, 4, 5.5, [1, 0]), (2, 5.5, 2, [0, -1])],
        meters=[("service_point", 3.7, -0.1, 3200), ("power_meter", 3.7, -0.1, 1800), ("distribution_board", 2.3, 5.2, 2400), ("water_meter", 4, -2.4, 0), ("stop_valve", 4, -1.9, 0), ("outdoor_tap", 1, -0.4, 0)],
        fixtures=[("sierra-wall-2550", 2, 0.4, 7.2, None), ("lidea-1616", 1, 1, 6, None), ("amage-tank", 1, 2.6, 4.5, None), ("piara-750", 1, 3, 6.6, None), ("pf-6464", 1, 2.5, 5.4, None), ("amage-tank", 2, 5.5, 0.5, None)],
        drain=dict(sewage=[[-450, 6500], [-450, 1000], [-450, -1800]], rain=[[5900, 10400], [5900, -1000]], public=[-450, -2300], outlet=[5900, -2500], down=[[5800, 9000], [5800, 100], [-300, 9000], [-300, 100]]),
    ),
)
if __name__ == "__main__": late.main(HOUSE, "c", sys.argv[1:])
