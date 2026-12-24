"""例題J・K（レーン houses2、docs/lanes/houses2.md）の台本が共に使う部品。

値はすべて架空の家の物。実在の設計図・人・土地の値は入れない。どの関数も MCP の呼び（JSON）を作って返すだけで、
アプリには触らない。
"""
from __future__ import annotations

import argparse
import json
import math
from pathlib import Path

M = 910

SLIDE = {"type": "sliding_double"}
SLIDE1 = {"type": "sliding_single"}
FOLD = {"type": "folding"}
OPEN = {"type": "none"}
SASH = "lixil-thermos2h-sliding-zairai-"
ENTRANCE = {"product": "lixil-giesta2-k2-katabiraki-9242330", "glass": 0}
BACK_DOOR = {"product": "lixil-thermos2h-doors-zairai-back_door_mid_rail-07420", "hand": "L", "glass": 0}
DOOR = {"product": "lixil-interior-rashissa-door-standard-hata-07720"}
WC_DOOR = {"product": "lixil-interior-rashissa-door-toilet-hata-07720"}
CLOSET = {"product": "lixil-interior-rashissa-closet-sliding-double-standard-1620"}


def p(i: float) -> float:
    """間（910）→ mm。"""
    v = i * M
    return int(v) if float(v).is_integer() else v


def call(tool, args=None, save=None, stop=True):
    c = {"tool": tool, "args": args or {}}
    if save:
        c["save"] = save
    if not stop:
        c["stop_on_error"] = False
    return c


def mado(code):
    return {"product": SASH + code, "frame": "ブリッジ枠", "glass": 0}


def op(name, side=None, to=None, at=None, sill=0, size=None, fit=None):
    """室の開口 1 つ（layout_storey）。at は間（910）の位置。size があれば幅×高さと建具、無ければ製品。"""
    d = {"name": name, "sill": sill}
    if side:
        d["side"] = side
    if to:
        d["to"] = to
    d["at"] = p(at)
    if size:
        d.update({"width": size[0], "height": size[1], "fitting": fit})
        if fit is OPEN:
            d["no_fitting"] = True
    else:
        d["sash"] = fit
    return d


FINISH = {
    "living": {"floor": "フローリング", "floor_base": "構造用合板 24mm", "skirting": "木製巾木", "wall": "ビニルクロス",
               "wall_base": "せっこうボード 12.5mm", "ceiling": "ビニルクロス", "ceiling_base": "せっこうボード 9.5mm",
               "cornice": "樹脂製廻り縁"},
    "wet": {"floor": "クッションフロア", "floor_base": "構造用合板 24mm", "skirting": "ソフト巾木 H60", "wall": "ビニルクロス",
            "wall_base": "耐水せっこうボード 12.5mm", "ceiling": "ビニルクロス", "ceiling_base": "せっこうボード 9.5mm",
            "cornice": "樹脂製廻り縁"},
    "tatami": {"floor": "薄畳 12", "floor_base": "構造用合板 24mm", "skirting": "畳寄せ", "wall": "珪藻土塗り",
               "wall_base": "せっこうボード 12.5mm", "ceiling": "杉板張り", "ceiling_base": "せっこうボード 9.5mm",
               "cornice": "木製廻り縁"},
    "closet": {"floor": "合板", "floor_base": "構造用合板 24mm", "skirting": "雑巾摺り", "wall": "ビニルクロス", "wall_base": "せっこうボード 12.5mm",
               "ceiling": "ビニルクロス", "ceiling_base": "せっこうボード 9.5mm", "cornice": "なし"},
    "void": {"wall": "ビニルクロス", "wall_base": "せっこうボード 12.5mm", "ceiling": "ビニルクロス", "ceiling_base": "せっこうボード 9.5mm",
             "cornice": "樹脂製廻り縁"},
    "bath": {"floor": "システムバス", "wall": "システムバス", "ceiling": "システムバス"},
}


def room(name, shape, use, kind="living", ch=2400, daylight="none", vent="", openings=(), ventilation=None, at=None):
    """室 1 つ（layout_storey の rooms）。shape：(x0, y0, x1, y1) か点の並び（どちらも間）。"""
    r = {"name": name, "use": use, "finish": dict(FINISH[kind], ceiling_height=ch, fittings="木製建具"),
         "daylight": {"kind": daylight, "ventilation": vent}, "openings": list(openings)}
    if isinstance(shape, tuple):
        r["rect"] = [p(v) for v in shape]
    else:
        r["points"] = [[p(a), p(b)] for a, b in shape]
    if ventilation:
        r["ventilation"] = ventilation
    if at:
        r["at"] = [p(at[0]), p(at[1])]
    return r


def fan(unit, m3h, basis):
    """居室の第3種換気（令20条の8・告示274号）。"""
    return {"fan_unit": unit, "fan_m3h": m3h, "method": "type3", "air_pressure": "f3star", "capacity": "obvious",
            "capacity_basis": basis}


def wc_marks(save, rooms, first=1):
    """便所の戸は、同じ大きさの標準ドアと品番が違うので、別の符号（WT1…）を付ける（建具表に品番ごとの行が要る）。"""
    out, n, mark = [], 0, first
    for r in rooms:
        for o in r["openings"]:
            if o.get("sash") == WC_DOOR:
                out.append(call("set_opening_mark", {"host": f"${save}.openings.{n}.host", "openings": [f"${save}.openings.{n}.number"],
                                                     "mark": f"WT{mark}"}))
            n += 1
    return out


def inner_studs(rooms, storey=1):
    """内部の壁の間柱（generate_frame の interior_studs）：ちがう室がとなり合う通り芯の区間を、続く所はまとめて。"""
    def cells(r):
        if "rect" in r:
            x0, y0, x1, y1 = (round(v / M) for v in r["rect"])
            return {(i, k) for i in range(x0, x1) for k in range(y0, y1)}
        q = [(round(a / M), round(b / M)) for a, b in r["points"]]
        out = set()
        for i in range(min(a for a, _ in q), max(a for a, _ in q)):
            for k in range(min(b for _, b in q), max(b for _, b in q)):
                cross = sum(1 for (ax, ay), (bx, by) in zip(q, q[1:] + q[:1]) if ax == bx and ax > i and min(ay, by) <= k < max(ay, by))
                if cross % 2:
                    out.add((i, k))
        return out
    at = {c: n for n, r in enumerate(rooms) for c in cells(r)}
    edges = {("y", i, k) for (i, k), n in at.items() if at.get((i + 1, k), n) != n} | {("x", k, i) for (i, k), n in at.items() if at.get((i, k + 1), n) != n}
    runs = []
    for kind in "xy":
        for line in sorted({e[1] for e in edges if e[0] == kind}):
            ks, start = sorted(e[2] for e in edges if e[0] == kind and e[1] == line), None
            for n, v in enumerate(ks):
                start = v if start is None else start
                if n + 1 == len(ks) or ks[n + 1] != v + 1:
                    a, b = ([start, line + 1], [v + 1, line + 1]) if kind == "x" else ([line + 1, start], [line + 1, v + 1])
                    runs.append({"storey": storey, "from": a, "to": b})
                    start = None
    return runs


def inner_walls(save, counts):
    """layout_storey の答えの室内の壁（walls.1 から。counts はそれぞれの枚数）：間柱を室内の戸でも切る（generate_frame の opening_hosts）。"""
    return [f"${save}.walls.{n + 1}.ids.{i}" for n, c in enumerate(counts) for i in range(c)]


def swing_to(save, rooms, name, x, y):
    """戸の開く側を、平面の点で決める（point_opening_fitting）。x・y は間。"""
    n = [o["name"] for r in rooms for o in r["openings"]].index(name)
    return call("point_opening_fitting", {"host": f"${save}.openings.{n}.host", "opening": f"${save}.openings.{n}.number",
                                          "point": [p(x), p(y)]})


PASSAGE = {"width": 600, "height": 330, "reinforcement": {"bar": "D13", "extend": 550, "diagonal": "D10", "anchorage": 400}}
CEILING = {"material": "高性能グラスウール 16K", "thickness_mm": 155, "conductivity": 0.038, "position": "ceiling", "placement": "fill"}
APPS = {"water": "給水装置工事の申込み", "sewer": "排水設備の計画の確認"}


def other_laws(src):
    """建築基準関係規定（令第9条）の申請と、照合の範囲。どれも架空の計画の前提。"""
    apps = {k: {"status": "needed", "note": f"{v}（{src}）"} for k, v in APPS.items()}
    apps.update({k: {"status": "none", "note": src} for k in ("septic", "fill", "development", "river_basin", "farmland", "felling")})
    return call("other_laws", {"set": {"apps": apps, "scope": {"method": "timber_frame", "farmland": "no", "hazard": "none"}}})


def device(kind, x, y, z, air=None, note=None, mount=None, **more):
    """設備の点 1 つ。x・y は mm。"""
    d = {"kind": kind, "position": [x, y, z], **more}
    if air:
        d["airflow"] = air
    if note:
        d["note"] = note
    if mount:
        d["mount"] = mount
    return d


def area_m2(pts):
    s = 0.0
    for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
        s += x0 * y1 - x1 * y0
    return math.floor(abs(s) / 2 / 1e4 + 1e-7) / 100


def frame_calls(inputs, more):
    """架構を通り芯から 1 回。preview → 適用。"""
    return [call("generate_frame", {**more, "inputs": inputs, "preview": True}, save="pv" if "replace" not in more else "pv2"),
            call("generate_frame", {**more, "inputs": inputs, "preview": False, "expected_revision":
                                    "$pv.revision" if "replace" not in more else "$pv2.apply.expected_revision"},
                 save="frame" if "replace" not in more else "frame2")]


def earth_floor_insulation(src):
    """玄関の土間のまわりの基礎の立上りの断熱（土間床等の外周部分の基礎壁、内張り。R 1.79）。"""
    return [call("envelope_inputs", save="env"),
            call("set_insulation", {"ids": ["$env.foundation.stem"], "material": "押出法ポリスチレンフォーム 3種bA", "thickness_mm": 50,
                                    "conductivity": 0.028, "placement": "inside", "exposure": "outside_air", "source": src}),
            call("set_envelope_inputs", {"items": [{"id": "$env.foundation.stem", "foundation": "earth"}]})]


def first_floor_slab(outline, top):
    """1 階の床：仕上げ 12 ＋ 構造用合板 24（仕上げと下地の表と同じ）。土間は、この後の make_earth_floor がここを抜く。"""
    return [call("define_type", {"name": "1階床", "part": "floor", "thickness": 36, "layers": [
                {"name": "フローリング", "thickness": 12}, {"name": "構造用合板", "thickness": 24}]}),
            call("create_slab", {"outline": outline, "top": top, "thickness": 36}, save="slab"),
            call("set_type_name", {"ids": ["$slab.id"], "name": "1階床"})]


def pipe_materials(src):
    pvc, pex = "硬質ポリ塩化ビニル管", "架橋ポリエチレン管"
    return [
        call("set_pipe_materials", {"rows": [
            {"system": "service", "place": "屋外埋設", "material": "水道用ポリエチレン二層管", "diameter": "20φ", "source": src},
            {"system": "water", "place": "床下・壁内", "material": pex, "diameter": "13・16φ", "measure": "保温材付き（防露）", "source": src},
            {"system": "hot_water", "place": "床下・壁内", "material": pex, "diameter": "13・16φ", "measure": "保温材付き", "source": src},
            {"system": "drain", "place": "屋外埋設", "material": pvc + "（VU）", "diameter": "100φ", "source": src},
            {"system": "drain", "place": "床下・PS", "material": pvc + "（VP）", "diameter": "40・50・75φ", "source": src},
            {"system": "vent", "place": "PS・壁内", "material": pvc + "（VP）", "diameter": "50φ", "source": src}]}),
        call("set_plumbing_spec", {"items": {
            "corrosion": "地中埋設の金属管なし（樹脂管）", "safety_device": "給湯機の逃し弁・減圧弁（製品の標準）",
            "backflow": "水栓は有効な吐水口空間を確保する", "freeze": "屋外露出部の給水管に保温材を巻く",
            "tank_rust": "該当なし（給水タンクを設けない直結給水のため）", "water_hammer": "給水管に水撃防止器を設ける",
            "trap": "器具トラップの封水深 50〜100 mm（製品）",
            "gas_joint": "該当なし（ガスを使わない。オール電化）", "gas_overflow": "該当なし（ガスを使わない。オール電化）"}}),
        call("set_electrical_service", {"supply": "単相3線式 100V/200V", "service": "架空引込み", "source": src}),
        call("apply_pipe_routes", {"drain_slope": "1/50"}),
        call("set_drain_basis", {"name": "例題の仮の基準（架空。実際は申請先の排水設備の指針による）", "source": src,
                                 "slopes": [{"max_diameter": 75, "min_slope": "1/50"}, {"max_diameter": 150, "min_slope": "1/100"}]}),
    ]


def interior_materials(src):
    rows = [("フローリング", "F☆☆☆☆"), ("ビニルクロス", "F☆☆☆☆"), ("クッションフロア", "F☆☆☆☆"), ("薄畳 12", "F☆☆☆☆"),
            ("珪藻土塗り", "対象外"), ("杉板張り", "対象外"), ("合板", "F☆☆☆☆"), ("システムバス", "対象外"), ("木製建具", "F☆☆☆☆")]
    return call("set_interior_materials", {"items": [
        {"name": n, "class": "exempt", "mark": m, "source": src,
         **({"fire": "quasi_noncombustible"} if n == "ビニルクロス" else {})} for n, m in rows]})


def checks():
    """段階 1〜12 と図面の点検。"""
    return [call(t, a, stop=False) for t, a in (
        ("earth_floors", {}), ("area_table", {}), ("check_wall_quantity", {}), ("column_n_values", {}),
        ("check_upper_column_beams", {}), ("room_opening_inputs", {}), ("envelope_performance", {}),
        ("permit_checks", {"stages": list(range(1, 13))}), ("render_drawing_set", {}), ("check_drawing_set", {"limit": 80}))]


def write(name, build):
    ap = argparse.ArgumentParser()
    ap.add_argument("--save-to", default="{" + name + "}")
    ap.add_argument("--out", default=str(Path(__file__).with_name(name + "_calls.json")))
    ap.add_argument("--keep-going", action="store_true", help="失敗しても次へ進む（作り直しの調べ用）")
    a = ap.parse_args()
    calls = build(a.save_to) + checks() + [call("ui_trigger", {"action": "ファイル/終了"}, stop=False)]
    if a.keep_going:
        for c in calls:
            c["stop_on_error"] = False
    Path(a.out).write_text(json.dumps(calls, ensure_ascii=False, indent=1), encoding="utf-8")
    print(a.out, len(calls))
