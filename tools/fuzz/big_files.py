#!/usr/bin/env python3
"""Files too big, and files that are none (docs/lanes/importfuzz1.md): each read once by `sbr_fuzz one`, and what came of it.

  big_files.py <sbr_fuzz> <sbr_cli> <empty folder> [--seconds 120] [--mb 8192] [--only dxf]

Right ones as large as real work gets (they must open), and broken or strange ones (they must be refused, quickly).
"""
import argparse, json, os, struct, subprocess, zlib

a = argparse.ArgumentParser()
a.add_argument("fuzz"), a.add_argument("cli"), a.add_argument("out")
a.add_argument("--seconds", type=int, default=120), a.add_argument("--mb", type=int, default=8192), a.add_argument("--only", default="")
o = a.parse_args()
fuzz, cli = os.path.abspath(o.fuzz), os.path.abspath(o.cli)
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
env.setdefault("SBR_READ_WORKER", cli)
os.makedirs(o.out, exist_ok=True)
os.chdir(o.out)


def write(name, data):
    with open(name, "wb") as f:
        f.write(data if isinstance(data, bytes) else data.encode())
    return name


def dxf(name, lines, corners=0):
    s = ["0\nSECTION\n2\nHEADER\n9\n$INSUNITS\n70\n4\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n"]
    s += [f"0\nLINE\n8\nL{i % 20}\n10\n{i % 1000}\n20\n{i // 1000}\n11\n{i % 1000 + 0.9}\n21\n{i // 1000}.5\n" for i in range(lines)]
    if corners:
        s.append(f"0\nLWPOLYLINE\n8\nL\n90\n{corners}\n70\n0\n" + "".join(f"10\n{i}\n20\n{i % 7}\n" for i in range(corners)))
    return write(name, "".join(s) + "0\nENDSEC\n0\nEOF\n")


def dae(name, side):
    points = " ".join(f"{x * 100} {y * 100} {(x * y) % 7 * 10}" for y in range(side + 1) for x in range(side + 1))
    at = lambda x, y: y * (side + 1) + x
    faces = " ".join(f"{at(x, y)} {at(x + 1, y)} {at(x + 1, y + 1)} {at(x, y)} {at(x + 1, y + 1)} {at(x, y + 1)}" for y in range(side) for x in range(side))
    n = (side + 1) ** 2
    return write(name, f'''<?xml version="1.0"?><COLLADA><asset><unit name="millimeter" meter="0.001"/><up_axis>Z_UP</up_axis></asset><library_geometries><geometry id="g"><mesh>
<source id="p"><float_array id="a" count="{n * 3}">{points}</float_array><technique_common><accessor source="#a" count="{n}" stride="3"/></technique_common></source>
<vertices id="v"><input semantic="POSITION" source="#p"/></vertices><triangles count="{side * side * 2}"><input semantic="VERTEX" source="#v" offset="0"/><p>{faces}</p></triangles>
</mesh></geometry></library_geometries><library_visual_scenes><visual_scene id="s"><node name="land"><instance_geometry url="#g"/></node></visual_scene></library_visual_scenes>
<scene><instance_visual_scene url="#s"/></scene></COLLADA>''')


def png(name, wide, high, said=None):
    part = lambda n, d: struct.pack(">I", len(d)) + n + d + struct.pack(">I", zlib.crc32(n + d))
    z = zlib.compressobj(1)
    row = b"\0" + b"\xff" * ((wide + 7) // 8)
    data = b"".join(z.compress(row) for _ in range(high)) + z.flush()
    return write(name, b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", *(said or (wide, high)), 1, 0, 0, 0, 0)) + part(b"IDAT", data) + part(b"IEND", b""))


def houses(count):
    """Boxes with a hole each, made by the program itself: as .sbr, STEP, BREP and IGES."""
    with open("make.jsonl", "w") as f:
        steps = []
        for i in range(count):
            steps.append({"command": "create_box", "args": {"origin": [i % 100 * 1000, i // 100 * 1000, 0], "width": 600, "depth": 500, "height": 2400}})
        for k in range(0, count, 500):
            f.write(json.dumps({"command": "batch", "args": {"commands": steps[k:k + 500]}}) + "\n")
        for command, name in (("save", "big.sbr"), ("export_step", "big.stp"), ("export_brep", "big.brp"), ("export_iges", "big.igs")):
            f.write(json.dumps({"command": command, "args": {"path": name}}) + "\n")
    r = subprocess.run([cli, "make.jsonl"], capture_output=True, text=True, env=env)
    for line in r.stdout.splitlines():
        if '"ok":false' in line:
            print("   (not made: " + line[:200] + ")")


def hole(name, megabytes):
    with open(name, "wb") as f:
        f.truncate(megabytes << 20)
    return name


wanted = o.only.split(",") if o.only else []
cases = []  # kind, file, should open
add = lambda kind, make, opens, what: cases.append((kind, make, opens, what)) if not wanted or kind in wanted else None
add("dxf", lambda: dxf("lines.dxf", 200000), True, "200,000 lines")
add("dxf", lambda: dxf("most.dxf", 900000), True, "900,000 lines")
add("dxf", lambda: dxf("corners.dxf", 1, 500000), True, "a polyline of 500,000 corners")
add("dae", lambda: dae("land.dae", 150), True, "45,000 triangles")
add("dae", lambda: dae("land2.dae", 500), None, "500,000 triangles")
add("image", lambda: png("a1.png", 9933, 14043), True, "A1 at 300 dpi")
add("image", lambda: png("huge.png", 40000, 40000), False, "40,000 x 40,000")
add("image", lambda: png("lies.png", 10, 10, (60000, 60000)), False, "says 60,000 x 60,000, holds 10 x 10")
if not wanted or set(wanted) & {"sbr", "stp", "brp", "igs"}:
    houses(2000)
for kind in ("sbr", "stp", "brp", "igs"):
    add(kind, lambda kind=kind: "big." + kind, True, "2,000 boxes")
for kind in ("sbr", "dxf", "jww", "stp", "igs", "brp", "3dm", "dae", "image"):
    ending = "png" if kind == "image" else kind
    add(kind, lambda e=ending: hole("holes." + e, 600), False, "600 MB of nothing")
    add(kind, lambda e=ending: hole("zeros." + e, 60), False, "60 MB of zeros")
    add(kind, lambda: "/dev/zero", False, "a device without end")
    add(kind, lambda e=ending: (os.path.exists("pipe." + e) or os.mkfifo("pipe." + e), "pipe." + e)[1], False, "a pipe nobody writes to")
    add(kind, lambda: os.getcwd(), False, "a folder")
call = lambda args: '{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"create_rectangle","arguments":' + args + "}}"
add("mcp", lambda: write("deep.mcp", call("[" * 5000000 + "]" * 5000000)), False, "5,000,000 deep")
add("mcp", lambda: write("long.mcp", call('{"origin":[0,0,0],"width":1000,"height":1000,"name":"' + "x" * (60 << 20) + '"}')), None, "a name of 60 MB")

print("| kind | file | MB | came of it | s | MB of memory |\n|---|---|---|---|---|---|")
bad = 0
for kind, make, opens, what in cases:
    path = make()
    size = os.path.getsize(path) / (1 << 20) if os.path.isfile(path) else 0
    r = subprocess.run([fuzz, "one", kind, path, str(o.seconds), str(o.mb)], capture_output=True, text=True, env=env)
    got = json.loads(r.stdout) if r.stdout.startswith("{") else {"end": "CRASH", "seconds": 0, "mb": 0, "why": r.stderr[-200:]}
    wrong = got["end"] not in ("opened", "refused") or (opens is not None and opens != (got["end"] == "opened"))
    bad += wrong
    print(f"| {kind} | {what} | {size:.0f} | {got['end']}{' **(wrong)**' if wrong else ''} {got.get('lost', '')} {got.get('why', '')[:150] if got['end'] != 'opened' else ''} | {got['seconds']} | {got['mb']:.0f} |", flush=True)
print(f"{bad} not as they should be")
raise SystemExit(1 if bad else 0)
