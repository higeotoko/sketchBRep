"""家 C（レーン houses3）：角地に建つ L 字の木造 2 階建て、下屋付き（架空）の台本を、MCP のコマンドの列として書き出す。

    python tools/examples/houses3/house_c.py [--save-to <保存先 .sbr>] [--out calls.json]
    python tools/examples/houses3/run_cli.py <sbr_cli.exe> tools/examples/houses3/house_c_calls.json --out <dir> --var house_c=<保存先 .sbr>

設計の考え（すべて架空。人・地番・登録番号・資料は実在しない）：
- 敷地 12.0×11.0 m（132.0 m²）の南東の角地。南の道路 6 m、東の道路 4 m。幅員が違うので、道路斜線の「2 以上の前面道路」と角地の
  建蔽率の緩和（指定 40 % に +10 %）、条例の隅切りが掛かる所を選んだ（大阪府三島郡島本町。地番は架空）。
- 1 階：9×8 間（910）から北西の 3×2 間を欠いた L 字、54.65 m²。2 階：同じ北西を 4×4 間欠いた L 字、46.37 m²。延べ 101.02 m²。
- 1 階が 2 階より出た所は、2 階の入隅を囲む L 字の下屋（幅 2 間と 1 間）。谷が 1 本あり、2 つの面で 2 階の壁に付く。
- 2 階の屋根は寄棟（4 寸）。奥行 4 間の棟と 5 間の棟で高さが違い、入隅に谷が出る。
- 2 階の外壁 Y5 は LDK の上（1 階に壁が無い）。3,640 の梁で 2 階の壁と 2 つの屋根を受ける。
- 階段は 1 坪の回り階段。水まわりは北東、2 階のトイレは東。
単位は間（910）で書き、p() で mm にする。
"""
import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from house_kit import (BACK_DOOR, CEILING, CLOSET, DOOR, ENTRANCE, FOLD, M, OPEN, PASSAGE, SLIDE, SLIDE1, WC_DOOR, area_m2, call,  # noqa: E402,F401
                       device, earth_floor_insulation, fan, first_floor_slab, inner_studs, inner_walls, interior_materials, mado, op,
                       other_laws, p, pipe_materials, room, swing_to, wc_marks)

F = "架空（家C）"
W, D = p(9), p(8)
FL1 = 561                       # 基礎天端 400＋パッキン 20＋土台 105＋合板 24＋仕上げ 12
FL2 = FL1 + 2950
PLATE = FL2 + 2700
LEAN_Z = FL2                    # 下屋の桁の天端。架構は 2FL の高さに置く（答えの warnings で分かった）
G1 = [(0, 0), (9, 0), (9, 8), (3, 8), (3, 6), (0, 6)]
G2 = [(0, 0), (9, 0), (9, 8), (4, 8), (4, 4), (0, 4)]
LEAN = [(0, 4), (4, 4), (4, 8), (3, 8), (3, 6), (0, 6)]
mm = lambda g: [[p(a), p(b)] for a, b in g]                     # noqa: E731
OUT1, OUT2 = mm(G1), mm(G2)
SITE = [[-1200, -2000], [10800, -2000], [10800, 9000], [-1200, 9000]]
FAN1 = fan("1階 第3種換気（洗面脱衣室の排気機 150 m³/h）", 150, "壁付けの換気扇でダクトがほぼ無い（製品の静圧－風量から。" + F + "）")
FAN2 = fan("2階 第3種換気（トイレの排気機 100 m³/h）", 100, "壁付けの換気扇でダクトがほぼ無い（製品の静圧－風量から。" + F + "）")

ROOMS1 = [
    room("LDK", (0, 0, 4, 6), "居間・食事室・台所", daylight="dwelling", vent="window", ventilation=FAN1, openings=[
        op("LDK 南", "south", at=2, fit=mado("terrace-16520")),
        op("LDK 西1", "west", at=2.5, sill=900, fit=mado("mado-07411")), op("LDK 西2", "west", at=4.5, sill=1100, fit=mado("mado-07409")),
        op("LDK 北", "north", at=1.5, sill=1100, fit=mado("mado-07409")),
        op("LDK 入口", to="ホール", at=3.5, fit=DOOR)]),
    room("玄関", (4, 0, 6, 2), "玄関", openings=[
        op("玄関", "south", at=5, fit=ENTRANCE),
        op("上がり口", to="ホール", at=5, size=(1650, 2200), fit=OPEN)]),
    room("ホール", [(4, 2), (6, 2), (6, 4), (5, 4), (5, 8), (4, 8)], "廊下", at=(5, 3), openings=[
        op("ホール 北", "north", at=4.5, sill=1100, fit=mado("mado-07409"))]),
    room("和室", (6, 0, 9, 4), "和室", "tatami", daylight="dwelling", vent="window", ventilation=FAN1, openings=[
        op("和室 南", "south", at=8, sill=900, fit=mado("mado-16511")), op("和室 東", "east", at=1.5, sill=900, fit=mado("mado-07411")),
        op("和室 入口", to="ホール", at=3.5, size=(780, 2000), fit=SLIDE1)]),
    room("納戸", (7, 4, 9, 6), "収納", "closet", openings=[
        op("納戸", to="和室", at=8, fit=CLOSET), op("納戸 東", "east", at=4.5, sill=1500, fit=mado("mado-06905"))]),
    room("階段室", (5, 4, 7, 6), "階段", openings=[op("階段 上り口", "south", to="ホール", at=5.5, size=(780, 2200), fit=OPEN)]),
    room("洗面脱衣室", (5, 6, 7, 8), "洗面脱衣室", "wet", openings=[
        op("洗面 北", "north", at=6.5, sill=1200, fit=mado("mado-07407")), op("洗面 入口", to="ホール", at=7.5, fit=DOOR)]),
    room("浴室", (7, 6, 9, 8), "浴室", "bath", ch=2150, openings=[
        op("浴室 北", "north", at=8.5, sill=1000, fit=mado("mado-07407")), op("浴室 入口", to="洗面脱衣室", at=6.5, size=(750, 1900), fit=FOLD)]),
    room("トイレ", (3, 6, 4, 8), "便所", "wet", openings=[
        op("トイレ 西", "west", at=6.5, sill=1200, fit=mado("mado-06907")), op("トイレ 入口", to="ホール", at=7.5, fit=WC_DOOR)]),
]
ROOMS2 = [
    room("主寝室", (0, 0, 4, 4), "寝室", daylight="dwelling", vent="window", ventilation=FAN2, openings=[
        op("主寝室 南", "south", at=2, sill=900, fit=mado("mado-16511")),
        op("主寝室 西", "west", at=2.5, sill=900, fit=mado("mado-07411")),
        op("主寝室 北", "north", at=1.5, sill=900, fit=mado("mado-07411")),
        op("主寝室 入口", to="2階ホール", at=3.5, fit=DOOR)]),
    room("子供室", (4, 0, 9, 3), "寝室", daylight="dwelling", vent="window", ventilation=FAN2, openings=[
        op("子供室 南1", "south", at=5, sill=900, fit=mado("mado-16511")), op("子供室 南2", "south", at=8, sill=900, fit=mado("mado-16511")),
        op("子供室 東", "east", at=1.5, sill=900, fit=mado("mado-07411")),
        op("子供室 入口", to="2階ホール", at=5.5, fit=DOOR)]),
    room("2階ホール", [(4, 3), (7, 3), (7, 4), (5, 4), (5, 8), (4, 8)], "廊下", at=(4.5, 5), openings=[
        op("2階ホール 西", "west", at=5.5, sill=900, fit=mado("mado-07411")),
        op("2階ホール 北", "north", at=4.5, sill=900, fit=mado("mado-07411"))]),
    room("2階トイレ", (7, 3, 9, 4), "便所", "wet", openings=[
        op("2階トイレ 東", "east", at=3.5, sill=1200, fit=mado("mado-06907")), op("2階トイレ 入口", to="2階ホール", at=3.5, fit=WC_DOOR)]),
    room("2階納戸", (7, 4, 9, 6), "収納", "closet", openings=[
        op("2階納戸 東", "east", at=4.5, sill=1500, fit=mado("mado-06905")), op("2階納戸 入口", to="書斎", at=8, fit=CLOSET)]),
    room("2階階段", (5, 4, 7, 6), "階段", openings=[op("階段 下り口", to="2階ホール", at=6.5, size=(780, 2200), fit=OPEN)]),
    room("書斎", (5, 6, 9, 8), "書斎", daylight="dwelling", vent="window", ventilation=FAN2, openings=[
        op("書斎 北", "north", at=7, sill=900, fit=mado("mado-16511")), op("書斎 東", "east", at=7.5, sill=900, fit=mado("mado-07411")),
        op("書斎 入口", to="2階ホール", at=7.5, fit=DOOR)]),
]


CH = 2400
R1 = {r["name"]: f"$s1.rooms.{i}.id" for i, r in enumerate(ROOMS1)}
R2 = {r["name"]: f"$s2.rooms.{i}.id" for i, r in enumerate(ROOMS2)}
EXT1, EXT2 = ([f"$s{n}.walls.0.ids.{i}" for i in range(k)] for n, k in ((1, 8), (2, 6)))

# 架構：描いた壁から（from_walls）。壁の芯が 105 なので柱・梁の幅も 105。
FRAME = {
    "roof": "gable", "roof_pitch": 4, "foundation_top": FL1 - 161, "first_floor_board": 24, "finish_thickness": 12,
    "first_floor_system": "joistless", "second_floor_system": "joistless", "roof_sway": {"members": "nuki", "when": "over600"},
    "sections": {"sill": "TIMBER-105x105", "floor_sheathing": "PLYWOOD-24", "column": "TIMBER-105x105", "through_column": "TIMBER-105x105",
                 "floor_beam": "TIMBER-105x300", "rim_beam": "TIMBER-105x300", "eave_beam": "TIMBER-105x240", "roof_beam": "TIMBER-105x240"},
    # LDK の上で 2 階の外壁・2 階の屋根・下屋を受ける胴差（支えの間 3,640）
    "member_sections": {"floor2/rim/0,4-4,4": "TIMBER-105x360"},
}

X, S = "brace_cross_45x90", "brace_45x90"
BEARING1 = [
    (X, (0, 0), (1, 0)), (X, (3, 0), (4, 0)), (X, (6, 0), (7, 0)),                     # 南
    (X, (3, 8), (4, 8)), (X, (7, 8), (8, 8)), (S, (0, 6), (1, 6)), (S, (3, 6), (2, 6)),  # 北
    (S, (7, 4), (6, 4)),                                                                 # 内部
    (X, (0, 0), (0, 1)), (X, (0, 3), (0, 4)), (X, (0, 5), (0, 6)),                     # 西
    (X, (9, 0), (9, 1)), (X, (9, 2), (9, 3)), (X, (9, 5), (9, 6)),                     # 東
    (S, (4, 0), (4, 1)), (S, (4, 3), (4, 2)), (S, (4, 4), (4, 5)),                     # X5 通り
]
BEARING2 = [
    (S, (0, 0), (1, 0)), (S, (4, 0), (3, 0)), (S, (6, 0), (7, 0)),
    (S, (5, 8), (6, 8)), (S, (9, 8), (8, 8)), (S, (5, 6), (6, 6)), (S, (9, 3), (8, 3)),
    (S, (0, 0), (0, 1)), (S, (0, 4), (0, 3)), (S, (4, 0), (4, 1)),
    (S, (9, 0), (9, 1)), (S, (9, 5), (9, 6)), (S, (9, 7), (9, 6)), (S, (4, 4), (4, 5)),
]
# 見付面積（X 方向の風が当たる面、Y 方向の面）：玄関ポーチの庇まで作った後の structure_assist の suggested_wall_floors から
WIND1, WIND2 = (39.66, 42.6), (16.24, 17.72)

# 側端部分（両端 1/4）の床面積。L 字なので箱の面積では出ない（X：南・北の端、Y：西・東の端）
SIDE1 = {"X": [W * p(2) / 1e6, p(6) * p(2) / 1e6], "Y": [p(2.25) * p(6) / 1e6, p(2.25) * D / 1e6]}
SIDE2 = {"X": [W * p(2) / 1e6, p(5) * p(2) / 1e6], "Y": [p(2.25) * p(4) / 1e6, p(2.25) * D / 1e6]}


def bearing_calls():
    walls = [{"kind": k, "storey": n, "from": [p(a[0]), p(a[1])], "to": [p(b[0]), p(b[1])], "verified": True}
             for n, rows in ((1, BEARING1), (2, BEARING2)) for k, a, b in rows]
    return [call("add_bearing_walls", {"walls": walls, "preview": True}, save="bw"),
            call("add_bearing_walls", {"walls": walls, "preview": False, "expected_revision": "$bw.revision"}, save="bwA")]


OUTLINE = {
    "project_name": "架空の家C 新築工事", "client": "架空 建築主C", "designer": "架空設計事務所C", "supervisor": "架空設計事務所C", "contractor": "未定",
    "structural_review": "not_required", "review_exception": "no", "energy_plan": "not_required",
    "address": "大阪府三島郡島本町架空台9999番（架空）", "residence": "未定（架空）", "city_planning": "urbanization", "fire_zone": "article22",
    "other_zones": "法第22条区域", "main_use": "一戸建ての住宅", "use_code": "08010", "work_kind": "new", "structure": "木造",
    "structural_method": "specification", "start_date": "2027-06-01", "finish_date": "2027-12-20", "form_building_above": "2",
    "form_building_below": "0", "form_building_other": "0", "source": "架空の都市計画図（家C）", "power_frequency": "60",
    "form_supervisor_name": "架空 監理者C", "form_supervisor_grade": "second", "form_supervisor_authority": "架空の知事", "form_supervisor_number": "架空-00006",
    "form_designer_name": "架空 設計者C", "form_designer_grade": "second", "form_designer_authority": "架空の知事", "form_designer_number": "架空-00005",
    "ext_foundation": "鉄筋コンクリート造べた基礎", "ext_soffit": "ケイ酸カルシウム板 厚12mm", "ext_fascia": "窯業系 破風板 厚18mm",
    "ext_gutter": "軒樋 塩ビ製 半丸105、縦樋 塩ビ製 φ60", "ext_shutter": "なし", "ext_porch": "300角タイル貼り", "ext_balcony": "なし",
    "use_district": "low_1", "designated_coverage": "40", "designated_far": "80", "form_coverage_special": "50", "height_limit": "10", "wall_setback": "none",
    "scenic_district": "指定なし", "supply_water": "給水本管より", "supply_hot_water": "電気ヒートポンプ給湯機（エコキュート）より",
    "supply_drainage": "汚水雑排水〜下水道本管", "supply_gas": "なし（オール電化）"}

# 汚水：北西の入隅（台所・1 階トイレ）と北東（浴室・洗面・2 階トイレ）から南の道路の公共下水道へ。雨水は敷地内浸透。
DRAINAGE = {
    "points": [
        {"kind": "sewage_basin", "at": [2300, 6200], "name": "No.1"}, {"kind": "sewage_basin", "at": [-700, 6200], "name": "No.2"},
        {"kind": "sewage_basin", "at": [-700, -1000], "name": "No.3"}, {"kind": "sewage_basin", "at": [6000, 8100], "name": "No.4"},
        {"kind": "sewage_basin", "at": [9000, 8100], "name": "No.5"}, {"kind": "sewage_basin", "at": [9000, 3500], "name": "No.6"},
        {"kind": "sewage_basin", "at": [9000, -1000], "name": "No.7"}, {"kind": "sewage_basin", "at": [7000, -1000], "name": "最終汚水桝"},
        {"kind": "public_basin", "at": [7000, -2600], "note": "公共汚水桝（架空）"},
        {"kind": "rain_basin", "at": [500, -1500], "name": "雨水浸透桝1"}, {"kind": "rain_basin", "at": [9900, -500], "name": "雨水浸透桝2"},
        {"kind": "rain_basin", "at": [9900, 7300], "name": "雨水浸透桝3"}, {"kind": "rain_basin", "at": [1000, 8300], "name": "雨水浸透桝4"},
        {"kind": "downspout", "at": [-150, -150], "name": "1"}, {"kind": "downspout", "at": [W + 150, -150], "name": "2"},
        {"kind": "downspout", "at": [W + 150, D + 150], "name": "3"}, {"kind": "downspout", "at": [150, p(6) + 150], "name": "4"}],
    "routes": [
        {"kind": "sewage", "points": [[2300, 6200], [-700, 6200], [-700, -1000], [7000, -1000], [7000, -2600]], "pipe": "VUφ100", "slope": "1/50"},
        {"kind": "sewage", "points": [[6000, 8100], [9000, 8100], [9000, 3500], [9000, -1000], [7000, -1000]], "pipe": "VUφ100", "slope": "1/50"},
        *[{"kind": "rain", "points": [a, b], "pipe": "VUφ100", "slope": "1/100"} for a, b in (
            ([-150, -150], [500, -1500]), ([W + 150, -150], [9900, -500]), ([W + 150, D + 150], [9900, 7300]), ([150, p(6) + 150], [1000, 8300]))]],
    "sewers": [{"points": [[-2200, -5000], [11800, -5000]], "label": "公共下水道（分流式・汚水）φ200（架空）"}],
    "no_retaining_wall": True, "rain_outlet": "敷地内浸透（雨水浸透桝 4 か所）", "source": "架空の下水道台帳・現況測量図（家C）"}

FIXTURES = [
    ("lidea-1616", (p(8), p(7), FL1)), ("piara-750", (p(5.3), p(6.6), FL1)), ("pf-6464", (p(6.4), p(6.4), FL1)),
    ("satis-s", (p(3.5), p(6.3), FL1)), ("satis-s", (p(8.7), p(3.5), FL2)), ("sierra-wall-2250", (1500, p(6) - 300, FL1))]


def devices():
    c1, c2, h1, h2 = FL1 + CH - 50, FL2 + CH - 50, FL1 + 2100, FL2 + 2200
    s = "100φ FL+2100"
    return [
        device("heat_detector", p(2), p(4.8), c1, mount="ceiling"), device("smoke_detector", p(7.5), p(2), c1, mount="ceiling"),
        device("smoke_detector", p(2), p(2), c2, mount="ceiling"), device("smoke_detector", p(6.5), p(1.5), c2, mount="ceiling"),
        device("smoke_detector", p(7), p(7), c2, mount="ceiling"), device("smoke_detector", p(6.2), p(3.5), FL2 + CH - 250, mount="wall"),
        device("cooking_appliance", 750, p(6) - 350, FL1 + 850, note="IHクッキングヒーター 3口（架空）", fuel="electric"),
        device("range_hood", 750, p(6) - 250, h1, [0, 1], "150φ FL+2100", flow_m3h=400, flow_source="架空の製品資料（家C）"),
        device("supply_vent", 150, p(1.5), h1, [1, 0], s), device("supply_vent", W - 150, p(3.5), h1, [-1, 0], s),
        device("supply_vent", 150, p(1.5), FL2 + 2100, [1, 0], s), device("supply_vent", W - 150, p(2.5), FL2 + 2100, [-1, 0], s),
        device("supply_vent", W - 150, p(6.5), FL2 + 2100, [-1, 0], s),
        device("exhaust_fan", p(5.5), D - 150, h1, [0, 1], "24h 100φ 150 m³/h FL+2100"),
        device("exhaust_fan", W - 150, p(6.5), FL1 + 2000, [1, 0], "浴室 100φ 100 m³/h"),
        device("exhaust_fan", p(3) + 150, p(7.5), h1, [-1, 0], "便所 100φ"),
        device("exhaust_fan", W - 150, p(3.5), h2, [1, 0], "24h 100φ 100 m³/h FL+2200"),
        device("undercut", p(4), p(3.5), FL1 + 100, [1, 0]), device("undercut", p(6), p(3.5), FL1 + 100, [-1, 0]),
        device("undercut", p(5), p(7.5), FL1 + 100, [1, 0]), device("undercut", p(4), p(7.5), FL1 + 100, [-1, 0]),
        device("undercut", p(7), p(6.5), FL1 + 100, [1, 0]),
        device("undercut", p(4), p(3.5), FL2 + 100, [1, 0]), device("undercut", p(5.5), p(3), FL2 + 100, [0, 1]),
        device("undercut", p(5), p(7.5), FL2 + 100, [-1, 0]), device("undercut", p(7), p(3.5), FL2 + 100, [1, 0]),
        device("floor_hatch", p(6), p(7.3), FL1), device("ceiling_hatch", p(8), p(5), FL2 + CH, note="450×450"),
        device("ceiling_hatch", p(3.5), p(5.2), FL1 + CH, note="450×450"),
        device("water_heater", 1200, p(6) + 800, 0, note="エコキュート（架空）"),
        device("water_meter", 1500, -1500, 0, note="20φ（架空）"), device("stop_valve", 1500, -1100, 0, note="20φ（架空）"),
        device("service_point", W + 200, 300, FL2 + 2200, note="架空引込み（架空）"), device("power_meter", W + 150, 500, FL1 + 1200),
        device("distribution_board", p(4) + 100, p(6.5), FL1 + 1800, note="主幹 60A（架空）"),
        device("drain_stack", p(8.8), p(4.2), FL1, note="PS（1階納戸の隅、架空）"), device("vent_pipe", p(8.8), p(4.2), FL2, note="伸頂通気 VP50（架空）")]


MAT = {"type": "mat", "frame": "$frame.frame", "stem_width": 150, "stem_height": 550, "slab_thickness": 150,
       "rebar": {"top": {"bar": "D13", "count": 1}, "bottom": {"bar": "D13", "count": 1},
                 "vertical": {"bar": "D10", "pitch": 200, "hook": True}, "web": {"bar": "D10", "count": 1},
                 "slab": {"bar": "D13", "pitch": 200, "both_ways": True, "layers": 1}, "grade": "SD295", "concrete_fc": 24, "slump": 18,
                 "cover_stem": 40, "cover_base": 60, "source": F}}
NO_LIGHTS = ("納戸", "2階納戸")


def site():
    s = SITE
    return [
        call("set_project_outline", {"items": OUTLINE}),
        call("set_site_boundary", {"points": s, "source": "架空の地積測量図（家C）"}),
        call("set_site_region", {"accept": ["seismic_z", "wind_v0", "energy_zone", "snow"]}),
        call("set_site_markers", {"points": [{"point": k, "marker": "metal" if k < 4 else "concrete"} for k in (1, 2, 3, 4)], "source": "架空の地積測量図（家C）"}),
        call("set_site_road", {"start": s[0], "end": s[1], "width_m": 6, "frontage_m": 12, "kind": "法42条1項1号道路（町道、架空）", "surface_z": 0,
                               "source": "架空の道路台帳（家C）"}),
        call("set_site_road", {"start": s[1], "end": s[2], "width_m": 4, "frontage_m": 11, "kind": "法42条1項1号道路（町道、架空）", "surface_z": 0,
                               "another": True, "source": "架空の道路台帳（家C）"}),
        call("set_site_north", {"angle": 0, "source": "架空の地積測量図（家C）", "checked_on": "2026-12-25"}),
        call("set_levels", {"levels": [{"name": "GL", "elevation": 0}, {"name": "1FL", "elevation": FL1}, {"name": "2FL", "elevation": FL2},
                                       {"name": "桁天端", "elevation": PLATE}]}),
        call("set_site_height_conditions", {"zone": "low_1", "district": "none", "source": "架空の都市計画図（家C）"}),
        call("set_site_zone", {"zone": "residential", "source": "架空の都市計画図（家C）"}),
        call("set_site_ordinance", {"corner": {"cut": "yes"}, "flag_lot": {"is": "no"}, "cliff": {"is": "no"}, "source": "架空の現況測量図（家C）"}),
        call("set_district_plan", {"status": "outside", "source": {"title": "架空の地番のため照合していない（家C の前提）"}}),
        call("set_building_agreement", {"status": "outside", "source": {"title": "架空の地番のため照合していない（家C の前提）"}}),
    ]


def shape():
    return [
        call("layout_storey", {"level": "1FL", "split_at": [[0, p(4)], [p(4), D]], "rooms": ROOMS1, "exterior_type": "exterior_siding", "interior_type": "interior_board"}, save="s1"),
        call("layout_storey", {"level": "2FL", "rooms": ROOMS2, "exterior_type": "exterior_siding", "interior_type": "interior_board"}, save="s2"),
        *wc_marks("s1", ROOMS1), *wc_marks("s2", ROOMS2),
        call("mitre_wall_corners", {}),
        *first_floor_slab(OUT1, FL1),
        call("define_type", {"name": "2階床", "part": "floor", "thickness": 36, "layers": [
            {"name": "フローリング", "thickness": 12}, {"name": "構造用合板", "thickness": 24}]}),
        call("create_slab", {"outline": OUT2, "top": FL2, "thickness": 36}, save="slab2"),
        call("set_type_name", {"ids": ["$slab2.id"], "name": "2階床"}),
        # 1 坪の回り階段：15 段、蹴上 196.7、踏面 227.5
        call("create_stair", {"path": [[5037.5, p(4)], [5037.5, 4972.5], [5882.5, 4972.5], [5882.5, p(4)]], "base": FL1, "top": FL2, "width": 845,
                              "turns": 3, "risers": 15, "handrail": "left"}, save="stair"),
        call("open_floor_for_stair", {"stair": "$stair.id", "slabs": ["$slab2.id"]}),
        call("create_roof", {"outline": OUT2, "kind": "hip", "height": PLATE, "pitch": 4, "eave": 450}, save="roof"),
        call("create_roof", {"outline": mm(LEAN), "kind": "gable", "gable_sides": [2, 5], "wall_sides": [0, 1], "height": LEAN_Z, "pitch": 2.5,
                             "eave": 450, "gable_eave": 300}, save="lean"),
        call("set_roof_type", {"ids": ["$roof.id", "$lean.id"], "type": "metal_standing_seam"}),
        call("fit_walls_to_roof", {"roof": "$roof.id"}),
        call("fit_walls_to_roof", {"roof": "$lean.id"}),
        call("flash_roof", {"id": "$lean.id"}),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": True}, save="pv"),
        call("generate_frame", {"from_walls": True, "inputs": FRAME, "preview": False, "expected_revision": "$pv.revision"}, save="frame"),
        call("pin_to_grid", {}),
    ]


def site2():
    s = SITE
    return [
        call("create_polygon", {"points": [q + [0] for q in OUT1], "name": "接地外周"}, save="contact"),
        call("set_site_ground", {"outline": "$contact.id", "datum": "KBM（架空）", "source": "架空の高低測量（家C）", "samples": [q + [0] for q in OUT1],
                                 "datum_z": 0, "building": "$frame.frame", "confirm_building_placement": True}),
        call("set_site_drainage", DRAINAGE),
        call("set_vicinity_map", {"lat": 34.8800, "lon": 135.6550, "zoom": 16, "layer": "pale"}),
        call("set_fire_spread_conditions", {"boundaries": [{"start": s[2] + [0], "end": s[3] + [0]}, {"start": s[3] + [0], "end": s[0] + [0]}],
                                            "parallel_road_confirmed": True, "source": F}),
        call("set_height_study", {"ground_z": 0, "road": {"edge_z": 6000 * 1.25, "slope": 1.25, "width_m": 6, "distance_m": 20, "setback_m": 1.0},
                                  "roads": [{"road": 2, "road_z": 0, "setback_m": 2.0}],
                                  "north_rise_m": 5, "district": False, "single_north_road": False,
                                  "boundaries": [[s[2] + [0], s[3] + [0]], [s[3] + [0], s[0] + [0]]]}),
        call("set_exterior_works", {"works": [
            {"kind": "approach", "points": [[3700, -2000], [5400, -2000], [5400, -1300], [3700, -1300]], "finish": "300角タイル", "name": "アプローチ"},
            {"kind": "tree", "points": [[9900, 5000]], "finish": "アオダモ", "height_mm": 3500, "spread_mm": 1500}],
            "none": ["gate", "gate_post"], "source": F}),
        call("set_site_fences", {"none": True, "source": F}),
    ]


def services():
    return [
        call("set_equipment", {"items": [
            {"kind": "ventilation", "name": "壁付け第3種換気（架空）", "model": "架空の品番（家C）", "value": "比消費電力 0.3 W/(m3/h)", "count": 2,
             "location": "洗面脱衣室・2階トイレ 壁付け", "control": "24時間連続運転", "source": F},
            {"kind": "ventilation", "name": "局所換気扇（架空）", "model": "架空の品番（家C）", "value": "比消費電力 0.3 W/(m3/h)", "count": 2, "location": "浴室・1階トイレ 壁付け",
             "control": "壁スイッチ", "source": F},
            {"kind": "hot_water", "name": "電気ヒートポンプ給湯機（エコキュート）", "value": "JIS 効率 3.8", "count": 1, "location": "屋外 北西",
             "control": "リモコン（湯温・時間）", "source": F},
            {"kind": "heating_cooling", "name": "ルームエアコン", "value": "エネルギー消費効率の区分（い）", "count": 5, "location": "各居室 壁掛け",
             "control": "リモコン（温度・運転モード）", "source": F},
            {"kind": "lighting", "name": "LED 照明", "value": "非居室すべて LED", "location": "各室 天井", "control": "壁スイッチ（入切）", "source": F}]}),
        call("set_structural_materials", {"items": [
            {"role": "default", "material": "すぎ", "grade": "無等級", "source": F}, {"role": "sill", "material": "ひのき", "grade": "無等級", "source": F},
            *[{"role": q, "material": "すぎ", "grade": "JAS 機械等級区分 E70", "source": F} for q in ("eave_beam", "roof_beam")],
            *[{"role": q, "material": "オウシュウアカマツ（対称異等級構成集成材）", "grade": "JAS E135-F375", "source": F} for q in ("rim_beam", "floor_beam")],
            {"role": "floor_sheathing", "material": "構造用合板", "grade": "特類 2級", "source": F}]}),
        interior_materials(F),
        call("set_foundation_ground", {"survey_method": "スクリューウエイト貫入試験", "survey_date": "2026-11-20", "soil": "砂質土（架空）", "allowable_kn_m2": 30,
                                       "basis": "SWS試験の結果から（架空）", "improvement": "なし", "frost_depth_mm": 0, "source": F}),
        call("set_structural_specs", {
            "roofing": "ガルバリウム鋼板 立平葺き", "frame_method": "在来軸組構法（令46条）", "joints": "告示1460号による金物",
            "wall_base": "透湿防水シート・通気胴縁 18", "decay": "土台ひのき・地面から1m以内の柱・筋かいに防腐防蟻剤", "source": F,
            "underfloor_vent": "packing", "packing_cm2_per_m": 75, "rodent_guard": True, "rafter_tie": "ひねり金物 ST-15（たるき−軒桁）",
            "water_heater": "平12建告第1388号の構造方法に従い設置（貯湯タンクをアンカーボルトで固定）",
            "supply_pipe": "引込 水道用ポリエチレン二層管、住戸内 架橋ポリエチレン管", "drain_pipe": "硬質塩化ビニル管 勾配 1/50 以上、塩ビ製桝",
            "floor_nailing": "N75 @150", "beam_notch": "中央部の下側に欠き込みなし", "brace_notch": "欠き込みなし（たすき掛けは間柱を欠く）",
            "floor_bracing": "火打梁・床下地合板、小屋組に振れ止め", "column_notch": "所要断面積の 1/3 以上の欠き取りなし"}),
        call("set_fire_envelope", {"wall": "w_ho_siding", "eave": "e_shielded", "roof": "r_noncomb", "source": F}),
        call("place_device", {"devices": devices()}),
        call("place_fixture", {"fixtures": [{"product": a, "position": list(q)} for a, q in FIXTURES]}),
        *pipe_materials(F),
        call("apply_daylight_factors", {}),
    ]


def structure():
    return [
        call("set_load_inputs", {"parts": {
            "wall_out:exterior_siding": {"n_m2": 200, "source": F}, "wall_in:exterior_siding": {"n_m2": 150, "source": F},
            "wall_out:interior_board": {"n_m2": 100, "source": F}, "wall_in:interior_board": {"n_m2": 100, "source": F},
            "ceiling": {"n_m2": 100, "source": F}, "floor": {"row": "floor_board"}, "floor_upper": {"row": "floor_board"}}}),
        call("set_beam_timber", {"roles": {"default": {"row": "machine/sugi/E70"},
                                          **{q: {"row": "glulam/sym/E135-F375", "lamina": "spruce"} for q in ("rim_beam", "floor_beam")}}}),
        call("structure_assist", {"brief": True}, save="sa"),
        call("set_wall_calculation", {"inputs": {
            "height_m": 7.2, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": "見付面積は見付面積算定図の区画の和（" + F + "）",
            "floors": [{"id": "1", "name": "1階", "wind_x_m2": WIND1[0], "wind_y_m2": WIND1[1], "walls_complete": True, "plan": {"x": [0, W], "y": [0, D]},
                        "side_areas_m2": SIDE1, "wd_n_m2": 3720, "wd_source": "壁量計算表の重さ 171.0 kN に積載の差（令85条（ろ）1,300 − （は）600 N/m²）× 2階 46.37 m² を足し、54.65 m² で割った（" + F + "）"},
                       {"id": "2", "name": "2階", "wind_x_m2": WIND2[0], "wind_y_m2": WIND2[1], "walls_complete": True, "plan": {"x": [0, W], "y": [0, D]},
                        "side_areas_m2": SIDE2, "wd_n_m2": 1150, "wd_source": "壁量計算表の重さ 53.1 kN ÷ 床面積 46.37 m²（" + F + "）"}],
            "walls": []}}),
        *bearing_calls(),
    ]


def ground_works():
    return [
        call("generate_foundation", {"inputs": MAT, "preview": True}, save="fd"),
        call("generate_foundation", {"inputs": MAT, "preview": False, "expected_revision": "$fd.revision"}, save="fdA"),
        call("make_earth_floor", {"room": R1["玄関"], "floor_offset": -180, "thickness": 150}, save="doma"),
        call("fit_walls_to_sill", {}),
        call("set_floor_post_products", {"products": [{"name": "鋼製束（架空）", "adjust_min_mm": 200, "adjust_max_mm": 700, "load_kn": 9.0, "source": F}],
                                         "use": "鋼製束（架空）"}),
        call("make_porch", {"at": [p(5), 0], "width": 1820, "depth": 1200, "canopy": {"depth": 900, "extra": 450}, "finish": "300角タイル"}, save="porch"),
        call("make_porch", {"at": [p(2), 0], "type": "ground"}, stop=False),
    ]


def energy():
    return [
        call("set_energy_route", {"route": "spec", "region": 6, "source": F}),
        call("make_ceilings", {"rooms": list(R1.values())}, save="ceil1"),
        call("make_ceilings", {"rooms": list(R2.values())}, save="ceil"),
        call("set_insulation", {"ids": ["$slab.id"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 65, "conductivity": 0.028,
                                "placement": "fill", "source": F}),
        call("set_envelope_inputs", {"items": [{"id": "$slab.id", "method": "rigid"}, {"id": "$slab2.id", "adjacent": "none"}]}),
        call("set_insulation", {"ids": EXT1 + EXT2, "material": "高性能グラスウール 16K", "thickness_mm": 105, "conductivity": 0.038, "placement": "fill", "source": F}),
        call("set_insulation", {"ids": "$ceil.ids", **CEILING, "source": F}),
        call("set_insulation", {"ids": ["$lean.id"], "material": "フェノールフォーム保温板 1種2号", "thickness_mm": 90, "conductivity": 0.020,
                                "placement": "outside", "source": F}),
        *earth_floor_insulation(F),
        other_laws(F),
        call("apply_room_devices", {"rooms": [{"room": r} for rows in (R1, R2) for n, r in rows.items() if n not in NO_LIGHTS]}, stop=False),
        call("set_drawing_choices", {"electrical_plans": "on"}),
        call("set_section", {"origin": [0, p(5), 0], "normal": [0, -1, 0], "name": "A-A", "drawing": True}),
        call("set_section", {"origin": [p(3.3), 0, 0], "normal": [1, 0, 0], "name": "B-B", "drawing": True}),
    ]


def build(save_to):
    return site() + shape() + site2() + services() + structure() + ground_works() + energy() + [call("save", {"path": save_to, "replace": True})]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--save-to", default="{house_c}")
    ap.add_argument("--out", default=str(Path(__file__).with_name("house_c_calls.json")))
    a = ap.parse_args()
    calls = build(a.save_to)
    Path(a.out).write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(a.out, len(calls))


if __name__ == "__main__":
    main()
