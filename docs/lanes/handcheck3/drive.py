"""3 つの家を命令（sbr_cli）で作り、表を読み出す。使い方: drive.py <sbr_cli> <出力フォルダ> [家]"""
import json, subprocess, sys, os
from spec import H, M, CH, BASE, RATE, walls
F = "架空（handcheck3）"
class Cli:
    def __init__(s, exe): s.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8", bufsize=1)
    def __call__(s, c, must=True, **a):
        s.p.stdin.write(json.dumps({"command": c, "args": a}, ensure_ascii=False)+"\n"); s.p.stdin.flush()
        r = json.loads(s.p.stdout.readline())
        if must and not r.get("ok"): raise SystemExit(f"{c}: {json.dumps(r, ensure_ascii=False)[:1500]}")
        return r.get("result", r)
def build(ok, h, key):
    l = h["lv"]; nx, ny = max(p[0] for p in h["f1"]+h["f2"]), max(p[1] for p in h["f1"]+h["f2"])
    ok("create_grid", origin=[0, 0, 0], x_spacings=[M]*nx, y_spacings=[M]*ny)
    ok("set_levels", levels=[dict(name="GL", elevation=0), dict(name="1FL", elevation=l[0]), dict(name="2FL", elevation=l[1]), dict(name="軒高", elevation=l[2])])
    for st in (1, 2):
        rooms = []
        for s, name, r in h["rooms"]:
            if s != st: continue
            ops = []
            for o in h["op"]:
                if o["st"] != st or o["room"] != name: continue
                q = dict(kind=o["kind"], width=o["w"], height=o["h"], sill=o["sill"], fitting=dict(type="sliding_double" if o["kind"] == "window" else "swing_single"))
                if "side" in o: q.update(side=o["side"], at=o["at"])
                else: q["to"] = o["to"]; q.pop("sill")
                ops.append(q)
            use = "吹抜け" if name == "吹抜け" else "居間" if name == "LDK" else "寝室" if name in ("和室", "寝室", "洋室") else "玄関・廊下・階段"
            rooms.append(dict(name=name, rect=[v*M for v in r], use=use, openings=ops, finish=dict(ceiling_height=CH, floor="フローリング", wall="ビニルクロス", ceiling="ビニルクロス", baseboard="木製巾木 H60")))
        # 下屋の妻の壁は、本体の壁と 1 枚のままだと屋根まで立ち上がらない（命令の説明のとおり split_at で分ける）
        cut = dict(split_at=[[v*M for v in p] for p in h["split"]]) if st == 1 and "split" in h else {}
        ok("layout_storey", level=f"{st}FL", height=l[st]-l[st-1], exterior_type="exterior_siding", interior_type="interior_board", rooms=rooms, **cut)
    roofs = []
    for r in h["roofs"]:
        x0, y0, x1, y1 = [v*M for v in r["r"]]
        a = dict(outline=[[x0, y0], [x1, y0], [x1, y1], [x0, y1]], kind=r["kind"], height=r["h"], pitch=r["p"], eave=r["e"], thickness=100)
        if r["kind"] != "hip": a["gable_eave"] = r["v"]
        if r["kind"] == "gable": a["gable_sides"] = [1, 3]
        if r["kind"] == "shed": a["fall"] = r["fall"]
        if r.get("wall"): a["wall_sides"] = [3]
        roofs.append(ok("create_roof", **a)["id"])
    for i in roofs: ok("fit_walls_to_roof", roof=i)
    ok("set_roof_type", ids=roofs, type="slate")
    ok("create_stair", path=h["stair"], width=780, base=l[0], rise=l[1]-l[0], risers=14, turns=3, handrail="left")
    inputs = dict(first_floor_system=h["floor"][0], second_floor_system=h["floor"][1], interior_sills=None, roof_parts=dict(sheathing=dict(thickness=12, material="構造用合板")))
    inputs.pop("interior_sills")
    a = dict(system="timber", recipe="post_beam_2storey", from_walls=True, inputs=inputs)
    pv = ok("generate_frame", **a); fr = ok("generate_frame", **a, preview=False, expected_revision=pv["revision"])
    own = lambda v: dict(n_m2=v, source=F)
    ok("set_load_inputs", parts={"roof:slate": own(340), "wall_out:exterior_siding": own(150), "wall_in:exterior_siding": own(100), "wall_out:interior_board": own(100), "wall_in:interior_board": own(100),
                                 "ceiling": dict(row="ceiling_board"), "floor": dict(row="floor_board"), "floor_upper": dict(row="floor_board")})
    ok("set_wall_calculation", from_model=True, inputs=dict(co_designated=False, wind_coefficient_cm_m2=50, input_basis=F, walls=[],
       floors=[dict(id="1F", name="1F階", walls_complete=True), dict(id="2F", name="2F階", walls_complete=True)]))
    at = lambda d, c, t: f"X{t+1}/Y{c+1}" if d == "X" else f"X{c+1}/Y{t+1}"
    ws = [dict(storey=w[0], to=at(w[1], w[2], w[4]), kind=RATE[key], verified=True, **{"from": at(w[1], w[2], w[3])}) for w in walls(h)]
    pv = ok("add_bearing_walls", walls=ws); ok("add_bearing_walls", walls=ws, preview=False, expected_revision=pv["revision"])
    for k in ("f1", "f2"):
        ok("create_slab", outline=[[x*M, y*M] for x, y in h[k]], top=l[0 if k == "f1" else 1], thickness=40)
    fd = ok("generate_foundation", inputs=dict(BASE[h["base"]], frame=fr["frame"]))
    fd = ok("generate_foundation", inputs=dict(BASE[h["base"]], frame=fr["frame"]), preview=False, expected_revision=fd["revision"])
    ok("make_ceilings")
    for i in roofs: ok("add_roof_part", kind="roof_gutter", roof=i, all=True)
    return fr, fd, roofs
if __name__ == "__main__":
    exe, out = sys.argv[1:3]; os.makedirs(out, exist_ok=True)
    for k in sys.argv[3:] or H:
        ok = Cli(exe); fr, fd, roofs = build(ok, H[k], k); d = f"{out}/{k}"; os.makedirs(d, exist_ok=True)
        ok("save", path=os.path.abspath(f"{d}/{k}.sbr"))
        res = dict(frame=fr, foundation=fd)
        for c, a in dict(take_off={}, layer_quantities={}, opening_schedule={}, room_schedule={}, joint_hardware_table={}, used_hardware_table={}, specification_table={}, structural_material_table={},
                         sheet_note_tables={}, foundation_ground_table={}, area_table={}, check_foundation={}, finish_materials={}, floor_post_products={}, list_objects={}).items():
            res[c] = ok(c, must=False, **a)
        os.makedirs(f"{d}/dxf", exist_ok=True)
        for x in os.listdir(f"{d}/dxf"): os.remove(f"{d}/dxf/{x}")
        res["sheets"] = ok("export_drawing_set", folder=os.path.abspath(f"{d}/dxf"), purpose="construction", must=False)
        json.dump(res, open(f"{d}/out.json", "w", encoding="utf-8"), ensure_ascii=False, indent=1)
        print(k, {c: len(json.dumps(v)) for c, v in res.items()})
