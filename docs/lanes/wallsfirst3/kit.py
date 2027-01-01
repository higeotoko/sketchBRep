"""レーン wallsfirst2 の台本の共通部分：`sbr_cli --mcp` だけで、壁から申請図一式まで（docs/lanes/wallsfirst2.md）。

    python3 docs/lanes/wallsfirst2/house_b.py <sbr_cli> <作業フォルダ> [--until 5]

値はすべて架空（敷地・人・製品の選択）。法令の値は書かない（アプリの表が持つ）。答えに出た id だけを次へ渡し、座標は間取りの間（910）から出す。
"""
from __future__ import annotations
import json, subprocess, sys, time
from pathlib import Path

P = 910
SRC = "架空の設計者の値（wallsfirst2）"


class Mcp:
    """h('command', arg=...) -> the answer; every call is counted, timed and logged."""

    def __init__(self, exe, folder, name, open_file=None):
        self.dir = Path(folder); self.dir.mkdir(parents=True, exist_ok=True)
        self.name, self.n, self.fails, self.bytes, self.t0 = name, 0, [], 0, time.time()
        self.p = subprocess.Popen([exe, "--mcp"] + (["--open", str(open_file)] if open_file else []), stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=open(self.dir / f"{name}.err", "w"))
        self.log = open(self.dir / f"{name}.jsonl", "w", encoding="utf-8")
        self._id = 0
        self._rpc("initialize", {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "wallsfirst2", "version": "1"}})

    def _rpc(self, method, params):
        self._id += 1
        self.p.stdin.write((json.dumps({"jsonrpc": "2.0", "id": self._id, "method": method, "params": params}) + "\n").encode()); self.p.stdin.flush()
        while True:
            line = self.p.stdout.readline()
            if not line: raise RuntimeError("the server ended")
            r = json.loads(line)
            if r.get("id") == self._id: return r

    def __call__(self, tool, _may_fail=False, **a):
        t = time.time()
        r = self._rpc("tools/call", {"name": tool, "arguments": a}).get("result", {})
        texts = [c["text"] for c in r.get("content", []) if c["type"] == "text"]
        ok, size = not r.get("isError"), sum(len(x.encode()) for x in texts)
        self.n += 1; self.bytes += size
        self.log.write(json.dumps({"n": self.n, "tool": tool, "args": a, "ok": ok, "bytes": size, "s": round(time.time() - t, 2),
                                   "answer": texts[0] if texts else "", "notes": texts[1:]}, ensure_ascii=False) + "\n"); self.log.flush()
        print(f"{self.n:3} {tool} {'ok' if ok else 'FAIL'} {size}B {time.time() - t:.1f}s" + ("" if ok else "  " + texts[0][:600]))
        for note in texts[1:]:
            if ok and note.startswith("note:"): print("     ", note[:300])
        if not ok:
            self.fails.append((self.n, tool, texts[0][:300]))
            if not _may_fail: raise SystemExit(f"stopped at {tool}")
            return None
        try: return json.loads(texts[0])
        except (ValueError, IndexError): return {}

    def twice(self, tool, **a):
        """preview, then the same call with the answer's apply."""
        r = self(tool, **a)
        if "apply" not in r: return r
        return self(tool, **a, **r["apply"])

    def report(self):
        print(f"== {self.name}: {self.n} calls, {time.time() - self.t0:.0f} s, {self.bytes / 1000:.0f} KB, failed {self.fails}")


# ---- 間取りの言葉（間で書く）
def rect(x0, y0, x1, y1): return [x0 * P, y0 * P, x1 * P, y1 * P]
WIN = {"type": "sliding_double"}
TATE = {"type": "projected", "pivot": "vertical", "hinge": "left"}
YOKO = {"type": "projected", "pivot": "horizontal"}
HIKIDO = {"type": "sliding_single", "slide": "left"}
def win(side, at, w, h, sill, fit=WIN): return dict(side=side, at=at * P, width=w, height=h, sill=sill, kind="window", fitting=fit)
def door(to, at, w=750, fit=None): return dict(to=to, at=at * P, width=w, height=2000, kind="door", fitting=fit or {"type": "swing_single", "hinge": "left", "swing": "in"})
def gap(to, at=None, w=1650, h=2000, **k): return dict(to=to, width=w, height=h, no_fitting=True, **({"at": at * P} if at is not None else {}), **k)
def entrance(side, at, w=900): return dict(side=side, at=at * P, width=w, height=2200, kind="door", fitting={"type": "swing_single", "hinge": "left", "swing": "out"})
DRY = dict(floor="複合フローリング t12", wall="ビニルクロス", ceiling="ビニルクロス", ceiling_height=2400, skirting="木製巾木 H60")
WET = dict(DRY, floor="クッションフロア")
TILE = dict(DRY, floor="磁器質タイル")
TATAMI = dict(DRY, floor="畳")
BATH = dict(floor="ユニットバス", wall="ユニットバス", ceiling="ユニットバス", ceiling_height=2100, skirting="なし")
LIVE, NONE = dict(kind="dwelling", ventilation="window"), dict(kind="none")
def room(name, shape, use, finish=DRY, light=NONE, openings=()):
    s = {"rects": [rect(*r) for r in shape]} if isinstance(shape[0], (tuple, list)) else {"rect": rect(*shape)}
    return dict(name=name, use=use, finish=finish, daylight=light, openings=list(openings), **s)


# ---- 1 敷地と階
def site(h, c):
    x0, y0, x1, y1 = c["site"]
    h("set_project_outline", items=dict(
        project_name=c["title"], address=c["address"], main_use="一戸建ての住宅", work_kind="new", structure="木造（在来軸組工法）",
        city_planning="urbanization", use_district=c["zone"], fire_zone="article22", designated_coverage=str(c["coverage"]), designated_far=str(c["far"]),
        height_limit=c.get("height_limit", ""), wall_setback="none" if c.get("height_limit") else "", region=c["region"],
        client="架空 太郎", form_client_address="埼玉県（架空の住所）", designer="架空 花子", form_designer_name="架空 花子", supervisor="架空 花子", form_supervisor_name="架空 花子",
        use_code="08010", form_building_above=str(len(c["storeys"])), form_building_below="0", structural_method="specification", structural_review="not_required", energy_plan="not_required",
        building_class="2", review_exception="no", architect_designed="no", start_date="2027-04-01", finish_date="2027-10-31",
        supply_water="公共上水道（直結）", supply_hot_water="電気ヒートポンプ給湯機", supply_drainage="公共下水道（分流）", supply_gas="なし（全電化）", power_frequency="50",
        ext_foundation="モルタル刷毛引き", ext_soffit="けい酸カルシウム板 t12 塗装", ext_fascia="窯業系化粧板", ext_gutter="硬質塩化ビニル製", ext_porch="磁器質タイル", ext_balcony="FRP防水", source=SRC))
    h("set_site_boundary", points=[[x0, y0], [x1, y0], [x1, y1], [x0, y1]], source=SRC)
    h("set_site_road", start=[x0, y0], end=[x1, y0], kind="法42条1項1号", width_m=c["road_w"], frontage_m=(x1 - x0) / 1000, surface_z=0, source=SRC)
    h("set_site_north", angle=0, source=SRC)
    h("set_site_zone", zone="residential", source=SRC)
    h("set_site_height_conditions", zone=c["zone"], district="none", source=SRC)
    h("set_site_region", accept=["seismic_z", "energy_zone", "wind_v0"], brief=True, **({"former": c["former"]} if c.get("former") else {}))
    h("set_district_plan", status="outside", source={"title": "架空の都市計画図", "checked_on": "2026-12-01"})
    h("set_building_agreement", status="outside", source={"title": "架空の窓口確認", "checked_on": "2026-12-01"})
    h("set_levels", levels=[dict(name=n, elevation=z) for n, z in c["levels"]])


# ---- 2 壁・開口・室・階段・床・屋根（人が描く所。ここまでが「壁だけ」の家）
def walls(h, c):
    for level, rooms, more in c["storeys"]: h("layout_storey", level=level, rooms=rooms, **more)
    z = dict(c["levels"])
    fp = c["footprint"]
    h("create_slab", outline=[[x * P, y * P] for x, y in fp[0]], top=z["1FL"], thickness=24)
    if "stair" in c:
        h("create_slab", outline=[[x * P, y * P] for x, y in fp[1]], top=z["2FL"], thickness=24)
        s = h("create_stair", base=z["1FL"], top=z["2FL"], handrail="right", open_floor=False, **c["stair"])
        h("open_floor_for_stair", stair=s["id"])
    roofs = [h("create_roof", **r)["id"] for r in c["roofs"]]
    h("set_roof_type", ids=roofs, type="metal_standing_seam")
    if c.get("balcony"): h("create_balcony", waterproof="FRP防水 2層", drain="ドレン φ50・オーバーフロー管", **c["balcony"])
    for r in roofs: h("fit_walls_to_roof", roof=r)
    h("make_ceilings")


# ---- 3 架構・基礎・荷重・耐力壁（walls_to_frame の順）
def frame(h, c):
    f = dict(from_walls=True, inputs=dict(stock_length=c.get("stock", 6000), roof_sway={"members": "nuki"}, **c["frame"]), brief=True)
    r = h("generate_frame", **f)
    moves = r.get("opening_alignment") or []
    for m in moves: print("      ずらす：", m["text"])  # 架空の設計者が「ずらしてよい」と答えた、とする
    if moves:
        h("batch", brief=True, commands=[dict(command="move_opening", args=m["args"]) for m in moves])
        r = h("generate_frame", **f)
    for w in r.get("warnings", []): print("      !", w[:200])
    r = h("generate_frame", **f, **r["apply"])
    c["_frame"] = r["frame"]
    rebar = dict(top=dict(bar="D13", count=1), bottom=dict(bar="D13", count=1), vertical=dict(bar="D10", pitch=200, hook=True), web=dict(bar="D10", count=1),
                 slab=dict(bar="D13", pitch=200, both_ways=True, layers=1), grade="SD295", concrete_fc=24, slump=18, cover_stem=40, cover_base=60, lap=40, anchorage=40, source=SRC)
    h.twice("generate_foundation", inputs=dict(frame=r["frame"], type="mat", rebar=rebar, slab_thickness=150, edge_depth=300), brief=True)
    rooms = {x["name"]: x["id"] for x in h("list_rooms", brief=True)["rooms"]}
    h("make_earth_floor", room=rooms["玄関"], floor_offset=-210)
    h("fit_walls_to_sill")
    print("      ", json.dumps(h("set_load_inputs", suggested=True, parts={"floor": {"row": "floor_board"}, **({"floor_upper": {"row": "floor_board"}} if "stair" in c else {})}), ensure_ascii=False)[:300])
    if c.get("roof_frame"): h("set_seismic_inputs", others={"roof_frame": c["roof_frame"]})  # 人に聞いた値（架空の答え）
    w = h("set_wall_calculation", brief=True, from_model=True, inputs=dict(co_designated=False, wind_coefficient_cm_m2=50))
    if thin := w["from_model"].get("columns_too_thin"):  # 架空の設計者が「120 角にする」と答えた、とする
        print("       柱の小径：", thin["rows"])
        f["inputs"]["sections"] = {"column": "TIMBER-120x120"}
        r = h("generate_frame", **f, replace=c["_frame"])
        c["_frame"] = h("generate_frame", **f, replace=c["_frame"], **r["apply"])["frame"]
    k = dict(outer=["brace_45x90", "brace_cross_45x90"], inner=["brace_45x90", "brace_cross_45x90"], complete_when_enough=True)
    b = h("layout_bearing_walls", **k)
    print("      ", b["status"], b["text"], json.dumps(b.get("short", ""), ensure_ascii=False)[:900])
    if "apply" in b:
        done = h("layout_bearing_walls", **k, **b["apply"])
        for n in done.get("next", []): h(n["command"], brief=True, **{"expected_revision": done["revision"], **n["args"]})
    s = h("check_structure", brief=True)
    print("      ", s["verdict"]["text"], [(x["rule"], x["message"][:160]) for x in s["checks"] if x["status"] == "fail"])
