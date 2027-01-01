#!/usr/bin/env python3
"""例題を他の形式で書き出し、公開の道具で読み直して、モデルと照らす（docs/lanes/exchange1.md）。

  python3 -m venv venv && venv/bin/pip install ifcopenshell rhino3dm pygltflib pycollada numpy
  venv/bin/python tools/exchange/check_exchange.py --cli build/tools/cli/sbr_cli --out /tmp/exchange examples/example_e.sbr ...

家ごとに別のプロセスで並べて動く。答えは <out>/<家>/report.json と標準出力の表。書き出したファイルは repo に入れない。
"""
import argparse, collections, concurrent.futures, json, math, os, pathlib, re, subprocess, sys, time

FORMATS = {"ifc": "export_ifc", "glb": "export_gltf", "step": "export_step", "3dm": "export_3dm", "dae": "export_dae", "stl": "export_stl"}


def cli(exe, requests, open_path=None):
    """sbr_cli で命令を順に動かし、答えを並べて返す。"""
    command = [exe] + (["--open", str(open_path)] if open_path else [])
    run = subprocess.run(command, input="\n".join(json.dumps(r, ensure_ascii=False) for r in requests) + "\n",
                         capture_output=True, text=True, encoding="utf-8")
    answers = [json.loads(line) for line in run.stdout.splitlines() if line.startswith("{")]
    if len(answers) != len(requests):
        raise RuntimeError(f"sbr_cli: {len(requests)} 個の命令に答えが {len(answers)} 個（終了コード {run.returncode}）\n{run.stderr[-2000:]}")
    return answers


def ask(command, **args):
    return {"command": command, "args": args}


def signed_volume(points, triangles):
    import numpy as np
    p = np.asarray(points, dtype=float).reshape(-1, 3)
    if not len(p) or not len(triangles):
        return 0.0
    t = np.asarray(triangles).reshape(-1, 3)
    q = p - p.mean(axis=0)  # 原点から遠いと桁が落ちる
    a, b, c = q[t[:, 0]], q[t[:, 1]], q[t[:, 2]]
    return float(np.einsum("ij,ij->i", a, np.cross(b, c)).sum() / 6)


def bounds(points):
    import numpy as np
    p = np.asarray(points, dtype=float).reshape(-1, 3)
    return p.min(axis=0).tolist() + p.max(axis=0).tolist()


def differs(a, b, relative=0.005, absolute=1e3):
    return abs(a - b) > max(absolute, relative * abs(a))


def box_differs(a, b, tolerance=2.0):
    return max(abs(x - y) for x, y in zip(a, b)) > tolerance


def flat(box):
    return list(box["min"]) + list(box["max"]) if isinstance(box, dict) else [v for side in box for v in side]


def compare(truth, read, name):
    """名前が同じ物を多重集合で突き合わせる（部材は同じ名前がいくつもある）。"""
    out = {"モデル": len(truth), "ファイル": len(read)}
    groups = collections.defaultdict(list)
    for r in read:
        groups[r["name"]].append(r)
    missing, volume, place = [], [], []
    for t in truth:
        found = groups.get(t["name"], [])
        if not found:
            missing.append(t["name"])
            continue
        best = min(found, key=lambda r: sum(abs(x - y) for x, y in zip(r["box"], t["box"])) if r.get("box") else 0)
        found.remove(best)
        if t["volume"] is not None and best.get("volume") is not None and differs(t["volume"], best["volume"]):
            volume.append([t["name"], round(t["volume"]), round(best["volume"])])
        if best.get("box") and box_differs(t["box"], best["box"]):
            place.append([t["name"], [round(v) for v in t["box"]], [round(v) for v in best["box"]]])
    rest = [r["name"] or "" for rs in groups.values() for r in rs]
    extra = [n for n in rest if not n.endswith((" 枠", " ガラス", " 扉", " 障子", " 取っ手"))]  # 建具はモデルの物ではなく、開口に付く形
    out.update({"名前が無い": len(missing), "建具の形": len(rest) - len(extra), "余分": len(extra), "体積が違う": len(volume), "位置が違う": len(place),
                "例": {"名前が無い": missing[:5], "余分": extra[:5], "体積": volume[:5], "位置": place[:5]}})
    return out


# --- 形式ごとの読み手 -------------------------------------------------------------------------
def read_glb(path):
    import numpy as np
    from pygltflib import GLTF2
    g = GLTF2().load(str(path))
    blob = g.binary_blob()
    kinds = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}

    def accessor(i, width):
        a = g.accessors[i]
        view = g.bufferViews[a.bufferView]
        start = (view.byteOffset or 0) + (a.byteOffset or 0)
        kind = np.dtype(kinds[a.componentType])
        stride = view.byteStride or kind.itemsize * width
        if stride == kind.itemsize * width:
            return np.frombuffer(blob, kind, a.count * width, start).reshape(a.count, width)
        return np.array([np.frombuffer(blob, kind, width, start + k * stride) for k in range(a.count)])

    def matrix(node):
        if node.matrix:
            return np.array(node.matrix).reshape(4, 4).T
        m = np.eye(4)
        if node.rotation:
            x, y, z, w = node.rotation
            m[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
        if node.scale:
            m[:3, :3] = m[:3, :3] * np.array(node.scale)
        if node.translation:
            m[:3, 3] = node.translation
        return m
    parts = []

    def walk(i, parent, inherited):
        node = g.nodes[i]
        m = parent @ matrix(node)
        name = node.name or inherited
        if node.mesh is not None:
            points, triangles, materials, n = [], [], set(), 0
            for primitive in g.meshes[node.mesh].primitives:
                p = accessor(primitive.attributes.POSITION, 3).astype(float)
                p = (np.c_[p, np.ones(len(p))] @ m.T)[:, :3] * 1000
                points.append(np.c_[p[:, 0], -p[:, 2], p[:, 1]])  # Y 上 m -> Z 上 mm
                triangles.append(accessor(primitive.indices, 1).reshape(-1, 3).astype(int) + n)
                n += len(p)
                if primitive.material is not None:
                    materials.add(g.materials[primitive.material].name)
            points = np.concatenate(points)
            parts.append({"name": name, "volume": signed_volume(points, np.concatenate(triangles)), "box": bounds(points), "material": sorted(map(str, materials)),
                          "extras": node.extras or {}})
        for c in node.children or []:
            walk(c, m, name)
    for root in g.scenes[g.scene or 0].nodes:
        walk(root, np.eye(4), "")
    return parts


def read_dae(path):
    import collada
    import numpy as np
    scene = collada.Collada(str(path))
    parts = []
    for node in scene.scene.nodes:
        for geometry in node.objects("geometry"):
            points, triangles, n = [], [], 0
            for primitive in geometry.primitives():
                if type(primitive).__name__ != "BoundTriangleSet":
                    points.append(np.asarray(primitive.vertex)); n += len(points[-1])
                    continue
                points.append(np.asarray(primitive.vertex))
                triangles.append(np.asarray(primitive.vertex_index) + n)
                n += len(points[-1])
            points = np.concatenate(points)
            parts.append({"name": node.xmlnode.get("name"), "volume": signed_volume(points, np.concatenate(triangles)) if triangles else None, "box": bounds(points)})
    return parts


def read_3dm(path):
    import rhino3dm
    m = rhino3dm.File3dm.Read(str(path))
    parts, lines = [], {}
    for o in m.Objects:
        b = o.Geometry.GetBoundingBox(True)
        mark = o.Attributes.GetUserString("sbr_lines")  # 線だけの物は、線ごとに分かれて 1 つの組になっている
        if mark in lines:
            box = lines[mark]["box"]
            box[:] = [min(box[0], b.Min.X), min(box[1], b.Min.Y), min(box[2], b.Min.Z), max(box[3], b.Max.X), max(box[4], b.Max.Y), max(box[5], b.Max.Z)]
            continue
        parts.append({"name": o.Attributes.Name, "volume": None, "texts": len(o.Attributes.GetUserStrings()), "layer": m.Layers[o.Attributes.LayerIndex].Name,
                      "box": [b.Min.X, b.Min.Y, b.Min.Z, b.Max.X, b.Max.Y, b.Max.Z]})
        if mark:
            lines[mark] = parts[-1]
    return parts


def read_stl(path):
    import numpy as np
    raw = np.fromfile(path, dtype=np.dtype([("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")]), offset=84)
    p = raw["v"].reshape(-1, 3).astype(float)
    # 開いた面（敷地など）が混ざるので、原点から測る。地面（z=0）の面は 0 になる
    return {"volume": float(np.einsum("ij,ij->", p[0::3], np.cross(p[1::3], p[2::3]))) / 6, "box": bounds(p), "triangles": len(raw)}


def read_ifc(path):
    import ifcopenshell, ifcopenshell.geom, ifcopenshell.util.element as ue, ifcopenshell.validate
    logger = ifcopenshell.validate.json_logger()
    ifcopenshell.validate.validate(str(path), logger, express_rules=True)
    said = collections.Counter()
    for s in logger.statements:
        said[(s.get("type") or s.get("level") or "") + ": " + str(s.get("attribute") or "") + " " + str(s.get("message"))[:160].replace("\n", " ")] += 1
    f = ifcopenshell.open(str(path))
    settings = ifcopenshell.geom.settings()
    settings.set("use-world-coords", True)
    settings.set("disable-opening-subtractions", True)
    shapes = {}
    it = ifcopenshell.geom.iterator(settings, f, 1)
    if it.initialize():
        while True:
            s = it.get()
            points = [v * 1000 for v in s.geometry.verts]
            shapes[s.id] = (signed_volume(points, s.geometry.faces), bounds(points))
            if not it.next():
                break
    parts = []
    for e in f.by_type("IfcProduct"):
        if not e.is_a("IfcElement") and not e.is_a("IfcSpace") and not e.is_a("IfcSite"):
            continue
        storey = ue.get_container(e, ifc_class="IfcBuildingStorey") if not e.is_a("IfcSpace") else ue.get_aggregate(e)
        material = ue.get_material(e)
        shape = shapes.get(e.id())
        parts.append({"name": e.Name, "class": e.is_a(), "tag": getattr(e, "Tag", None), "guid": e.GlobalId, "storey": storey.Name if storey else None,
                      "material": material.is_a() if material else None, "volume": shape[0] if shape else None, "box": shape[1] if shape else None,
                      "has_shape": bool(e.Representation), "type": (ue.get_type(e).is_a() if ue.get_type(e) else None),
                      "psets": {k: sorted(x for x in v if x != "id") for k, v in ue.get_psets(e).items()},
                      "host": e.VoidsElements[0].RelatingBuildingElement.Tag if e.is_a("IfcOpeningElement") and e.VoidsElements else None,
                      "fills": e.FillsVoids[0].RelatingOpeningElement.Tag if e.is_a("IfcElement") and e.FillsVoids else None})
    return {"書式": {"件数": sum(said.values()), "内容": dict(said.most_common(20))}, "parts": parts,
            "使った型": dict(collections.Counter(x.is_a() for x in f).most_common()), "bytes": os.path.getsize(path)}


# --- 1 軒 ---------------------------------------------------------------------------------------
READERS = {"glb": read_glb, "dae": read_dae, "3dm": read_3dm, "stl": read_stl, "ifc": read_ifc}
QUERY = ["id", "name", "kind", "tag", "bounds", "volume"]


def write(exe, path, out):
    """書き出して、モデルの物の表といっしょに置く。"""
    folder = pathlib.Path(out) / pathlib.Path(path).stem
    folder.mkdir(parents=True, exist_ok=True)
    requests = [ask("query_objects", fields=QUERY + ["attributes", "material", "visible"], limit=100000, visible=True), ask("get_levels"), ask("list_openings")]
    requests += [ask(command, path=str(folder / f"house.{ext}"), replace=True) for ext, command in FORMATS.items()]
    answers = cli(exe, requests, path)
    (folder / "model.json").write_text(json.dumps(answers, ensure_ascii=False), encoding="utf-8")


def read(exe, folder, task):
    """1 つのファイルを読む。task は形式の名前か、「step 読み戻し」のような自分での読み戻し。"""
    started = time.time()
    ext = task.split()[0]
    path = folder / f"house.{ext}"
    if not path.exists():
        return task, None, 0
    if task == ext:
        return task, READERS[ext](path), round(time.time() - started, 1)
    a = cli(exe, [ask("import_" + ext, path=str(path)), ask("query_objects", fields=QUERY, limit=100000)])
    if not a[0].get("ok"):
        return task, {"エラー": str(a[0].get("error"))[:300]}, round(time.time() - started, 1)
    # 読み込みは同じ名前に「 (2)」を付けて分ける
    return task, [{"name": re.sub(r" \(\d+\)$", "", o["name"]), "volume": o.get("volume"), "box": flat(o["bounds"])} for o in a[1]["result"]["objects"]
                  if o.get("bounds") and o["kind"].lower() != "group"], round(time.time() - started, 1)


def summarise(folder, reads, seconds):
    answers = json.loads((folder / "model.json").read_text(encoding="utf-8"))
    report = {"家": folder.name, "秒": seconds,
              "書き出し": {ext: (a.get("result") if a.get("ok") else {"エラー": a.get("error")}) for ext, a in zip(FORMATS, answers[3:])}}
    raw = answers[0]["result"]["objects"]
    truth = [{"id": o["id"], "name": o["name"], "kind": o.get("attributes", {}).get("kind", ""), "volume": o.get("volume"), "box": flat(o["bounds"]), "tag": o.get("tag"),
              "curve": o["kind"].lower() == "curve"}
             for o in raw if o.get("bounds") and o["kind"].lower() not in ("group", "annotation", "guide", "image", "empty")]
    solid = [t for t in truth if t["volume"]]
    report["モデルの物"] = {"見える物": len(truth), "体積のある物": len(solid), "体積の合計 m3": round(sum(t["volume"] for t in solid) / 1e9, 4)}
    for task, got in reads.items():
        if got is None or task in ("stl", "ifc"):
            continue
        if isinstance(got, dict):
            report[task] = got
            continue
        report[task] = compare([t for t in truth if not t["curve"]] if task == "glb" else truth, got, task)
        if task == "glb":
            report[task]["材料の名前"] = dict(collections.Counter(m for r in got for m in r["material"]).most_common(12))
        if task == "3dm":
            report[task]["レイヤ"] = len({r["layer"] for r in got})
            report[task]["種類の書き付け"] = sum(bool(r["texts"]) for r in got)
    if reads.get("stl"):
        s = reads["stl"]
        report["stl"] = {"体積の合計 m3": round(s["volume"] / 1e9, 4), "三角形": s["triangles"], "外形": [round(v) for v in s["box"]]}
    if reads.get("ifc"):
        report["ifc"] = summarise_ifc(reads["ifc"], solid, answers)
    return report


def summarise_ifc(ifc, solid, answers):
    parts = ifc.pop("parts")
    by_tag = {p["tag"]: p for p in parts if p["tag"]}
    levels = answers[1]["result"].get("levels", answers[1]["result"])
    said = {"無い": [], "体積": [], "位置": [], "種類が無い(Proxy)": collections.Counter(), "材料が無い": collections.Counter()}
    for t in solid:
        p = by_tag.get(t["id"])
        if not p:
            said["無い"].append(t["name"]); continue
        if p["class"] == "IfcBuildingElementProxy":
            said["種類が無い(Proxy)"][t["kind"] or "-"] += 1
        if not p["material"]:
            said["材料が無い"][t["kind"] or "-"] += 1
        if t["kind"] == "balcony":
            continue  # 床・手すり・柱に分けて書く
        if p["volume"] is None or differs(t["volume"], p["volume"]):
            said["体積"].append([t["name"], round(t["volume"]), p["volume"] and round(p["volume"])])
        if p["box"] and box_differs(t["box"], p["box"]):
            said["位置"].append([t["name"], [round(v) for v in t["box"]], [round(v) for v in p["box"]]])
    hosts = {}
    for h in answers[2]["result"].get("hosts", []):
        for op in h.get("openings", []):
            hosts[op["id"]] = h["host"]
    wrong = [p["tag"] for p in parts if p["class"] == "IfcOpeningElement" and hosts.get(p["tag"]) not in (None, p["host"])]
    ifc.update({"種類": dict(collections.Counter(p["class"] for p in parts).most_common()), "階": {str(k): dict(collections.Counter(p["class"] for p in parts if p["storey"] == k).most_common()) for k in {p["storey"] for p in parts}},
                "モデルの物が無い": len(said["無い"]), "体積が違う": len(said["体積"]), "位置が違う": len(said["位置"]),
                "種類が無い(Proxy)": dict(said["種類が無い(Proxy)"]), "材料が無い": dict(said["材料が無い"]),
                "開口": {"モデル": len(hosts), "ファイル": sum(p["class"] == "IfcOpeningElement" for p in parts), "壁が違う": len(wrong),
                         "建具": sum(p["fills"] is not None for p in parts)},
                "形が無い": dict(collections.Counter(p["class"] for p in parts if not p["has_shape"])),
                "型(Type)がある": dict(collections.Counter(p["class"] for p in parts if p["type"])),
                "Pset": dict(collections.Counter(p["class"] + "." + k + "." + x for p in parts for k, v in p["psets"].items() for x in v).most_common(120)),
                "例": {k: said[k][:6] for k in ("無い", "体積", "位置")}, "レベル": levels})
    return ifc


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--cli", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--jobs", type=int, default=max(1, min(4, os.cpu_count() or 2)))
    parser.add_argument("--read-only", action="store_true", help="前に書き出したファイルを読み直すだけ")
    parser.add_argument("--tasks", default="ifc,glb,dae,3dm,stl,step 読み戻し,3dm 読み戻し,dae 読み戻し")
    parser.add_argument("files", nargs="+")
    a = parser.parse_args()
    folders = [pathlib.Path(a.out) / pathlib.Path(f).stem for f in a.files]
    bad = 0
    with concurrent.futures.ProcessPoolExecutor(a.jobs) as pool:
        if not a.read_only:
            for job in [pool.submit(write, a.cli, f, a.out) for f in a.files]:
                job.result()
        jobs = {pool.submit(read, a.cli, folder, task): (folder, task) for task in a.tasks.split(",") for folder in folders}
        got = collections.defaultdict(dict)
        seconds = collections.defaultdict(dict)
        for job in concurrent.futures.as_completed(jobs):
            folder, task = jobs[job]
            try:
                _, got[folder][task], seconds[folder][task] = job.result()
            except Exception as error:  # 1 つが止まっても、ほかは見る
                bad += 1
                print(f"{folder.name} {task}: {type(error).__name__}: {error}", file=sys.stderr, flush=True)
    for folder in folders:
        report = summarise(folder, got[folder], seconds[folder])
        (folder / "report.json").write_text(json.dumps(report, ensure_ascii=False, indent=1), encoding="utf-8")
        print(json.dumps(report, ensure_ascii=False, indent=1))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
