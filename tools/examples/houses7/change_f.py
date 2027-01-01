"""家 F を後から変える（docs/lanes/houses7.md §3）：2 階の間仕切りを動かして室を広げる・窓と戸を動かす・階段の向きを変える
→ 架構と基礎を作り直す。変える前と後で、消えた物・古いまま残った物を並べる。

    python tools/examples/houses7/change_f.py <sbr_cli> <家 F の .sbr> <出す .sbr>
"""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
for q in (HERE, HERE.parent / "houses6", HERE.parent / "houses3"):
    sys.path.insert(0, str(q))
from common import p  # noqa: E402
from house_f import FL1, FL2, FRAME  # noqa: E402
from run_cli import CliMcp  # noqa: E402

cli, src, dst = sys.argv[1:4]
m = CliMcp(cli, src)


def ask(tool, args=None, stop=True):
    r = m.call(tool, args or {})
    if not r["ok"]:
        print("  断り", tool, str(r["result"])[:900])
        if stop:
            raise SystemExit(1)
    return r["result"]


def kind(o):
    return (o.get("attributes") or {}).get("kind") or o["kind"]


def state():
    objs = ask("list_objects")["objects"]
    count = {}
    for o in objs:
        count[kind(o)] = count.get(kind(o), 0) + 1
    fr = ask("check_frame")
    checks = {"check_frame": fr["counts"], "fail": [r["rule"] + " " + r["message"][:160] for r in fr["results"] if r["status"] == "fail"]}
    rooms = {r["name"]: r.get("area_centre") for r in ask("room_schedule").get("rooms", [])}
    permit = {f"{s.get('stage') or s.get('number')} {r['item']}": r["state"] + " | " + r["details"] for s in ask("permit_checks", {"stages": list(range(1, 13))})["stages"] for r in s["rows"]}
    sheets = ask("check_drawing_set", {"purpose": "submit", "limit": 60})
    said = {f"{i['kind']} {i.get('text', '')}" for i in sheets["model"] + [dict(f) for s in sheets["sheets"] for f in s["findings"]] if i.get("severity") != "info"}
    return {"objects": objs, "count": count, "checks": checks, "rooms": rooms, "permit": permit, "said": said}


def wall(objs, x=None, y=None, z=FL2):
    """その通りの上の、x か y が一定の壁。"""
    for o in objs:
        if kind(o) != "wall":
            continue
        lo, hi = o["bounds"]["min"], o["bounds"]["max"]
        k, at = (0, x) if x is not None else (1, y)
        if abs((lo[k] + hi[k]) / 2 - at) < 40 and hi[k] - lo[k] < 260 and hi[2] > z + 1000 and lo[2] < z + 1000:
            return o["id"]
    raise SystemExit(f"壁が無い {x} {y} {z}")


def opening(host, at, k):
    """壁 host の、中心が k 方向で at にいちばん近い開口。"""
    rows = ask("list_openings", {"ids": [host]})["hosts"][0]["openings"]
    return min(rows, key=lambda r: abs(r["center"][k] - at))["id"]


before = state()
objs = before["objects"]
stair = next(o["id"] for o in objs if kind(o) == "stair")
print("== 変える")
south2, hall2 = wall(objs, y=0), wall(objs, y=p(4))
print("窓：洋室 南を 910 東へ", str(ask("move_opening", {"host": south2, "opening": opening(south2, p(4.5), 0), "by": [910, 0, 0]}, stop=False))[:900])
print("戸：洋室 入口を 440 東へ", str(ask("move_opening", {"host": hall2, "opening": opening(hall2, p(5), 0), "by": [440, 0, 0]}, stop=False))[:300])
print("室：主寝室を 910 広げる", str(ask("move", {"ids": [wall(objs, x=p(4))], "vector": [910, 0, 0]}, stop=False))[:900])
path = [[p(5) + 400, p(6)], [p(5) + 400, p(7) + 450], [p(5) - 400, p(7) + 450], [p(5) - 400, p(6)]]
print("階段：上り口を東へ", str(ask("change_stair", {"id": stair, "path": path, "handrail": "right"}, stop=False))[:900])
for z, a, b in ((FL1, 4.5, 5.5), (FL2, 5.5, 4.5)):
    h = wall(objs, y=p(6), z=z)
    print("階段の口", str(ask("move_opening", {"host": h, "opening": opening(h, p(a), 0), "by": [(b - a) * 910, 0, 0]}, stop=False))[:300])
half = state()
print("== 架構・基礎を作り直す")
frame = next(o["id"] for o in objs if o["kind"] == "Group" and (o.get("attributes") or {}).get("frame_inputs") or o["name"].startswith("木造"))
pv = ask("generate_frame", {"from_walls": True, "replace": frame, "inputs": FRAME, "preview": True})
fr = ask("generate_frame", {"from_walls": True, "replace": frame, "inputs": FRAME, "preview": False, "expected_revision": pv["revision"]})
for w in fr["warnings"]:
    print("  注", w[:260])
fnd = [o for o in objs if o["kind"] == "Group" and "基礎" in o["name"]]
print("  基礎", [o["name"] for o in fnd])
args = {"replace": fnd[0]["id"]}   # 注の通り：同じ入力で作り直す
fp = ask("generate_foundation", {**args, "preview": True})
ask("generate_foundation", {**args, "preview": False, "expected_revision": fp["revision"]})
after = state()


def diff(a, b, title):
    print("==", title)
    for k in sorted(set(a["count"]) | set(b["count"])):
        if a["count"].get(k, 0) != b["count"].get(k, 0):
            print("  数", k, a["count"].get(k, 0), "→", b["count"].get(k, 0))
    print("  点検", json.dumps(a["checks"], ensure_ascii=False)[:500], "→", json.dumps(b["checks"], ensure_ascii=False)[:1500])
    for k in b["rooms"]:
        if a["rooms"].get(k) != b["rooms"][k]:
            print("  室", k, a["rooms"].get(k), "→", b["rooms"][k])
    for k in sorted(set(a["permit"]) | set(b["permit"])):
        if a["permit"].get(k) != b["permit"].get(k):
            print("  申請", k, "|", (a["permit"].get(k) or "—")[:160].replace("\n", "/"), "→", (b["permit"].get(k) or "—")[:420].replace("\n", "/"))
    for s in sorted(b["said"] - a["said"]):
        print("  新しい指摘", s[:300])
    for s in sorted(a["said"] - b["said"]):
        print("  消えた指摘", s[:120])


diff(before, half, "変えた直後（作り直す前）")
diff(before, after, "作り直した後")
ask("save", {"path": dst, "replace": True})
m.close()
