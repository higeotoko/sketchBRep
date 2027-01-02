"""点検用の小さい家（総 2 階 7,280×5,460、架空）を作り、手計算と並べる。使い方: SBR_CLI=... python3 house.py out.sbr"""
import json, os, sys
from mcp import Mcp

OUT = sys.argv[1]
W, D = 7280, 5460
m = Mcp()
site = m.must("create_polygon", points=[[-1500, -3000, 0], [9000, -3000, 0], [9000, 6960, 0], [-1500, 6960, 0]], name="敷地")["id"]
S = "fatalcheck1 の架空の値"
m.must("set_site_boundary", outline=site, source=S)
m.must("set_site_north", angle=0, source=S, checked_on="2026-12-31")
m.must("set_site_road", start=[-1500, -3000, 0], end=[9000, -3000, 0], kind="法42条1項1号", width_m=4.0, frontage_m=10.5, source=S)
m.must("set_site_zone", zone="residential", source=S)
m.must("create_grid", origin=[0, 0, 0], x_spacings=[910] * 8, y_spacings=[910] * 6)
m.must("set_levels", levels=[{"name": "GL", "elevation": 0}, {"name": "1FL", "elevation": 600},
                             {"name": "2FL", "elevation": 3500}, {"name": "軒高", "elevation": 6300}])
win = lambda side, w, h, s: {"side": side, "kind": "window", "width": w, "height": h, "sill": s, "fitting": {"type": "sliding_double"}}
day, none = {"kind": "dwelling", "ventilation": "window"}, {"kind": "none", "ventilation": ""}
f1 = m.must("layout_storey", level="1FL", exterior_type="exterior_siding", interior_type="interior_board", rooms=[
    {"name": "LDK", "rect": ["X1", "Y1", "X6", "Y7"], "use": "居間", "daylight": day,
     "openings": [win("south", 1690, 2000, 0), win("north", 1690, 1100, 900), {"to": "ホール", "kind": "door", "width": 780}]},
    {"name": "ホール", "rect": ["X6", "Y1", "X9", "Y7"], "use": "玄関・廊下・階段", "daylight": none,
     "openings": [{"side": "south", "kind": "door", "width": 900, "height": 2200}]}])
f2 = m.must("layout_storey", level="2FL", height=2800, exterior_type="exterior_siding", interior_type="interior_board", rooms=[
    {"name": "寝室", "rect": ["X1", "Y1", "X6", "Y7"], "use": "寝室", "daylight": day,
     "openings": [win("south", 1690, 1100, 900), {"to": "ホール2", "kind": "door", "width": 780}]},
    {"name": "ホール2", "rect": ["X6", "Y1", "X9", "Y7"], "use": "廊下・階段", "daylight": none, "openings": []}])
roof = m.must("create_roof", outline=[[0, 0], [W, 0], [W, D], [0, D]], kind="gable", height=6300, pitch=4, eave=600)["id"]
m.must("fit_walls_to_roof", roof=roof)
m.must("set_roof_type", ids=[roof], type="slate")
print("factors", json.dumps(m.must("daylight_factor_estimates"), ensure_ascii=False)[:3500])
m.must("apply_daylight_factors")
pv = m.must("generate_frame", system="timber", recipe="post_beam_2storey", from_walls=True)
fr = m.must("generate_frame", system="timber", recipe="post_beam_2storey", from_walls=True, preview=False, expected_revision=pv["revision"])
parts = {k: {"n_m2": v, "source": S} for k, v in {"roof:slate": 350, "wall_out:exterior_siding": 200, "wall_in:exterior_siding": 120,
                                                    "wall_out:interior_board": 120, "wall_in:interior_board": 120}.items()}
parts.update(ceiling={"row": "ceiling_board"}, floor={"row": "floor_board"}, floor_upper={"row": "floor_board"})
print("loads", m.must("set_load_inputs", parts=parts))
floors = [{"id": str(i), "name": f"{i}階", "wind_x_m2": a, "wind_y_m2": b, "plan": {"x": [0, W], "y": [0, D]}, "walls_complete": True}
          for i, a, b in ((1, 30.0, 40.0), (2, 14.0, 20.0))]
m.must("set_wall_calculation", inputs={"height_m": 7.5, "co_designated": False, "wind_coefficient_cm_m2": 50, "input_basis": S, "floors": floors, "walls": []})
bw = lambda s, a, b: {"storey": s, "from": a, "to": b, "kind": os.environ.get("KIND", "brace_45x90"), "verified": True}
walls = [bw(s, a, b) for s in (1, 2) for a, b in (("X1/Y1", "X2/Y1"), ("X8/Y1", "X9/Y1"), ("X1/Y7", "X2/Y7"), ("X8/Y7", "X9/Y7"),
                                                    ("X1/Y1", "X1/Y2"), ("X1/Y6", "X1/Y7"), ("X9/Y1", "X9/Y2"), ("X9/Y6", "X9/Y7"))]
pr = m.must("add_bearing_walls", walls=walls)
print("bw", json.dumps(pr, ensure_ascii=False)[:800])
rev = pr.get("revision")
ok, r = m.call("add_bearing_walls", walls=walls, preview=False, **({"expected_revision": rev} if rev is not None else {}))
print("bw applied", ok, json.dumps(r, ensure_ascii=False)[:500])
m.must("save", path=OUT)
json.dump(m.must("check_wall_quantity"), open(OUT + ".wall.json", "w"), ensure_ascii=False, indent=1)
json.dump({k: m.call(k)[1] for k in ("interior_area_table", "room_opening_inputs", "check_structure")}, open(OUT + ".tables.json", "w"), ensure_ascii=False, indent=1)
m.close()
