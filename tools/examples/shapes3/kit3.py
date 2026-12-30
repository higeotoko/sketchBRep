"""レーン shapes3 の台本の共通部分（docs/lanes/shapes3.md）：例題に無い形の家を、`sbr_cli --mcp` の命令だけで組み立てる。

    python3 tools/examples/shapes3/house_a.py <sbr_cli> <作業フォルダ> [--until 5] [--record]

値はすべて架空（敷地・人・製品・荷重）。法令の値は書かない（アプリの表が持つ）。wallsfirst2 の kit.py・late.py の続きで、
敷地は多角形・道路は何本でも、設備の位置は間取りから出す。`--record` は、流した命令を house_x_calls.json に書く
（答えに出た id は `$n.道` に置き換える）。それを tests/test_shapes3.cpp が、画面も python も無しで組み立て直す。
"""
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "docs" / "lanes" / "wallsfirst2"))
import kit  # noqa: E402
import late  # noqa: E402
from kit import *  # noqa: E402,F401,F403

SRC = kit.SRC = late.SRC = "架空の設計者の値（shapes3）"
SIDES = ("south", "east", "north", "west")
OUTWARD = {"south": [0, -1], "east": [1, 0], "north": [0, 1], "west": [-1, 0]}
UUID = re.compile(r"^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$")
READS = ("check_", "list_", "query_", "permit_", "get_", "export_", "save")


def set_module(mm):
    """家ごとの 1 間の半分（910・1000…）。kit と late の P も同じ値にする。"""
    kit.P = late.P = mm


class Recorder(kit.Mcp):
    """流した命令を覚える。答えの id は、後の命令の中で `$n.道` に置き換える。"""

    def __init__(self, *a, **k):
        super().__init__(*a, **k)
        self.calls, self.seen = [], {}

    def _learn(self, v, at):
        if isinstance(v, dict):
            for k, x in v.items():
                if "." not in k: self._learn(x, f"{at}.{k}")
        elif isinstance(v, list):
            for i, x in enumerate(v): self._learn(x, f"{at}.{i}")
        elif isinstance(v, str) and UUID.match(v):
            self.seen.setdefault(v, at)

    def _swap(self, v):
        if isinstance(v, dict): return {k: self._swap(x) for k, x in v.items()}
        if isinstance(v, list): return [self._swap(x) for x in v]
        return "$" + self.seen[v] if isinstance(v, str) and v in self.seen else v

    def __call__(self, tool, _may_fail=False, **a):
        made = self._swap(a)
        if "expected_revision" in made: made["expected_revision"] = "$revision"
        r = super().__call__(tool, _may_fail, **a)
        if r is not None and not tool.startswith(READS[-2:]):
            n = len(self.calls)
            self.calls.append({"tool": tool, "args": made})
            self._learn(r, str(n))
        return r

    def write(self, path):
        used = set(int(m) for m in re.findall(r'"\$(\d+)\.', json.dumps(self.calls)))
        keep = [i for i, c in enumerate(self.calls) if i in used or not (c["tool"].startswith(READS) or self._preview(i))]
        new = {i: n for n, i in enumerate(keep)}
        text = json.dumps([self.calls[i] for i in keep], ensure_ascii=False)
        text = re.sub(r'"\$(\d+)\.', lambda m: f'"${new[int(m[1])]}.', text)
        rows = json.loads(text)
        Path(path).write_text("[\n" + ",\n".join(json.dumps(r, ensure_ascii=False) for r in rows) + "\n]\n", encoding="utf-8")
        print("recorded", len(rows), path)

    def _preview(self, i):
        return i + 1 < len(self.calls) and "expected_revision" in self.calls[i + 1]["args"] and self.calls[i]["tool"] == self.calls[i + 1]["tool"]


# ---- 1 敷地（多角形・道路は何本でも）
def site(h, c):
    x = [p[0] for p in c["site"]]; y = [p[1] for p in c["site"]]
    box = (min(x), min(y), max(x), max(y))
    first = c["roads"][0]
    h_calls = dict(c, site=box, road_w=first["w"])
    s = c["site"]
    outline = {}

    def pass_through(tool, _may_fail=False, **a):  # wallsfirst2 の site() を、境界と道路と真北だけ差し替えて使う
        if tool == "set_project_outline": a["items"].update(c.get("outline", {})); outline.update(a["items"])
        if tool == "set_site_boundary": a["points"] = [list(p) for p in s]
        if tool == "set_site_north": a["angle"] = c.get("north", 0)
        if tool == "set_site_road":
            for i, r in enumerate(c["roads"]):
                p, q = s[r["edge"]], s[(r["edge"] + 1) % len(s)]
                h("set_site_road", start=list(p), end=list(q), kind=r.get("kind", "法42条1項1号"), width_m=r["w"], source=SRC, surface_z=r.get("z", 0),
                  frontage_m=round(((p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2) ** 0.5 / 1000, 3), **({"another": True} if i else {}))
            return None
        if tool == "set_levels" and "ordinance" in c: h("set_site_ordinance", source=SRC, **c["ordinance"])
        return h(tool, _may_fail, **a)
    kit.site(pass_through, h_calls)


def walls(h, c):
    kit.walls(h, c)
    for f in c.get("after_walls", []): f(h, c)


def frame(h, c):
    kit.frame(h, c)
    for f in c.get("after_frame", []): f(h, c)


# ---- 4 設備：位置は間取りから
def boxes(r): return [[v / kit.P for v in b] for b in (r["rects"] if "rects" in r else [r["rect"]])]


def outer_places(rooms, r):
    """室の外壁の、開口に掛からない所：(辺, x, y)。間で。"""
    others = [b for q in rooms for b in boxes(q)]
    for x0, y0, x1, y1 in boxes(r):
        for side in SIDES:
            flat = side in ("south", "north")
            lo, hi, at = (x0, x1, y0 if side == "south" else y1) if flat else (y0, y1, x1 if side == "east" else x0)
            taken = [(o["at"] / kit.P, o["width"] / kit.P / 2) for o in r["openings"] if o.get("side") == side and "at" in o]
            for k in range(1, 20):
                v = lo + (hi - lo) * k / 20
                if v - lo < 0.25 or hi - v < 0.25 or any(abs(v - a) < w + 0.35 for a, w in taken): continue
                px, py = (v, at) if flat else (at, v)
                qx, qy = px + OUTWARD[side][0] * 0.1, py + OUTWARD[side][1] * 0.1
                if any(b[0] < qx < b[2] and b[1] < qy < b[3] for b in others): continue
                yield side, px, py


def middle(r):
    b = max(boxes(r), key=lambda q: (q[2] - q[0]) * (q[3] - q[1]))
    return (b[0] + b[2]) / 2, (b[1] + b[3]) / 2


def equip(c):
    e = dict(smoke=[], vents=[], fans=[], undercuts=[], fixtures=[], live=[], flow=0)
    for n, (_, rooms, _more) in enumerate(c["storeys"], 1):
        for r in rooms:
            use, (mx, my) = r["use"], middle(r)
            out = list(outer_places(rooms, r))
            if r["daylight"].get("kind") == "dwelling":
                e["live"].append(r["name"])
                if use != "居間・食堂・台所": e["smoke"].append((n, mx, my))
                if out: s, x, y = out[0]; e["vents"].append((n, x, y, [-v for v in OUTWARD[s]]))
            if use == "階段" and n == len(c["storeys"]): e["smoke"].append((n, mx, my))
            if use in ("便所", "洗面脱衣室", "浴室") and out:
                s, x, y = out[len(out) // 2]
                q = 60 if use != "便所" else 40
                e["fans"].append((n, x, y, 2000 if use == "浴室" else 2200, OUTWARD[s], f"{r['name']} 24時間換気", q)); e["flow"] += q
            if use == "便所": e["fixtures"].append(("amage-tank", n, mx, my, None))
            if use == "浴室": e["fixtures"].append(("lidea-1616", n, mx, my, None))
            if use == "洗面脱衣室":
                e["fixtures"].append(("piara-750", n, mx, my, None))
    return {**e, **c["equip"]}


def equipment(h, c):
    x = [p[0] for p in c["site"]]; y = [p[1] for p in c["site"]]
    late.equipment(h, dict(c, equip=equip(c), site=(min(x), min(y), max(x), max(y))))


def inside(p, poly):
    hit = False
    for (ax, ay), (bx, by) in zip(poly, poly[1:] + poly[:1]):
        if (ay > p[1]) != (by > p[1]) and p[0] < ax + (p[1] - ay) * (bx - ax) / (by - ay): hit = not hit
    return hit


def outside(h, c):
    h("pin_to_grid")
    fp, s = c["footprint"][0], c["site"]
    h("set_site_ground", samples=[[a * kit.P, b * kit.P, c.get("ground", lambda *_: 0)(a, b)] for a, b in fp], datum="設計GL", datum_z=0, confirm_building_placement=True, source=SRC)
    low, r0 = c["zone"].startswith("low"), c["roads"][0]
    roads = {r["edge"] for r in c["roads"]}
    sides = [(s[i], s[(i + 1) % len(s)]) for i in range(len(s)) if i not in roads]
    slope = 1.5 if c["zone"] in ("neighborhood_commercial", "commercial") else 1.25
    h("set_height_study", ground_z=0, road=dict(edge_z=r0.get("z", 0) + r0["w"] * 1000 * slope, slope=slope, width_m=r0["w"], distance_m=20, setback_m=0),
      neighbor=None if low else dict(rise_m=31 if slope == 1.5 else 20, slope=2.5 if slope == 1.5 else 1.25),
      **({"north_rise_m": 5 if low else 10} if low or c["zone"].startswith("mid_high") else {}), district=False, single_north_road=False,
      **({"roads": [dict(road=i + 1, road_z=r.get("z", 0)) for i, r in enumerate(c["roads"]) if i]} if len(c["roads"]) > 1 else {}),
      boundaries=[[[*a, 0], [*b, 0]] for a, b in sides])
    h("set_fire_spread_conditions", boundaries=[dict(start=list(a), end=list(b)) for a, b in sides], parallel_road_confirmed=True, source=SRC)
    h("set_fire_envelope", wall="w_ho_siding", eave="e_shielded", roof="r_noncomb", source=SRC)
    h("apply_daylight_factors", ventilation=True)


def sheets(h, c):
    late.sheets(h, c)
    out = h.dir / f"{h.name}_work"; out.mkdir(exist_ok=True)
    h("export_drawing_set", folder=str(out.resolve()), purpose="construction", format="dxf", brief=True)


def main(house, name, argv):
    record = "--record" in argv
    steps = [site, walls, frame, equipment, late.materials, outside, late.look, sheets]
    late.Mcp = Recorder
    late.STEPS[:] = steps
    if record:  # 組み立てだけを書く（点検と図は試験が呼ぶ）
        report = Recorder.report
        Recorder.report = lambda self: (report(self), self.write(HERE / f"house_{name}_calls.json"))
    late.late.main(house, name, [a for a in argv if a != "--record"])
