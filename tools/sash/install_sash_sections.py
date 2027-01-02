"""docs/lanes/sashshape1.md: サッシの断面の形を、この PC のアプリが読む場所に置く。

    python tools/sash/install_sash_sections.py <wood-sash-library のフォルダ> [--to <置き場所>]

wood-sash-library の catalog/sections（メーカーの CAD から起こした多角形）を、SashSection.cpp が読む形
（開口の端からの位置と、枠の室内側の面からの深さ、mm）に直して、既定では
%LOCALAPPDATA%\\SketchBRep\\sash-sections に書く。この形は repo・CI・配布の zip に入れない。
"""
import argparse
import json
import os
from pathlib import Path


def transform(face):
    """図の座標 → (a, d)。面の `local` は外形だけなので、穴も同じ変換で移す。"""
    ext, loc = face["exterior"], face["local"]
    for a_axis in (0, 1):
        d_axis = 1 - a_axis
        out = []
        for axis, k in ((a_axis, 0), (d_axis, 1)):
            i = min(range(len(ext)), key=lambda n: ext[n][axis])
            j = max(range(len(ext)), key=lambda n: ext[n][axis])
            if ext[j][axis] - ext[i][axis] < 0.05:
                break
            sign = 1.0 if loc[j][k] > loc[i][k] else -1.0
            out.append((axis, sign, loc[i][k] - sign * ext[i][axis]))
        if len(out) < 2:
            continue
        def f(p, out=out):
            return [round(s * p[ax] + b, 3) for ax, s, b in out]
        if all(abs(f(e)[0] - l[0]) < 0.02 and abs(f(e)[1] - l[1]) < 0.02 for e, l in zip(ext, loc)):
            return f
    raise ValueError("local は図の座標の平行移動になっていない")


def section(data, drawing):
    chain = data.get("depth_chain")
    if not chain or not data.get("glass"):
        return None
    datum = data["datum"]
    low, high = datum["from"], datum["to"]
    middle = (low + high) / 2
    insets = datum.get("insets") or {}
    inner = insets.get("h'" if datum["key"] == "H" else "w'") or insets.get("h" if datum["key"] == "H" else "w") or {}
    # どちらの端の框に入るガラスか：その端の障子の部品がいちばん深く届く所まで（勝手口の上框は 150 近い）。少なくとも 95。
    reach = {side: max([95.0] + [max(p[0] for p in f["local"]) + 2.0 for f in data["faces"]
                                 if f.get("local") and not f.get("detail") and f.get("side") == side and f["role"] in ("sash", "bead")])
             for side in ("low", "high")}
    glasses = []
    outs = sorted({round(max(g["local_d"]), 1) for g in data["glass"]}, reverse=True)
    for g in data["glass"]:
        def end(value, near_low):
            for side, a in (("low", value - low), ("high", high - value)):
                if abs(a) < reach[side] and (side == "low") == near_low:
                    return {"side": side, "a": round(a, 3)}
            return {"side": "middle", "a": round(value - middle, 3)}
        # 板の並びは図の from → to。d は室内側の面から外へ。室外側から並べ直す。
        rising = g["local_d"][0] < g["local_d"][1]
        interior_at_from = abs(g["from"] - chain["interior"]) < abs(g["to"] - chain["interior"])
        panes, gaps = list(g["panes"]), list(g["gaps"])
        if interior_at_from:
            panes.reverse(), gaps.reverse()
        assert rising
        glasses.append({"leaf": outs.index(round(max(g["local_d"]), 1)), "outside": max(g["local_d"]), "panes": panes, "gaps": gaps,
                        "from": end(g["along"][0], True), "to": end(g["along"][1], False)})
    profiles = []
    for face in data["faces"]:
        if face.get("detail") or not face.get("local"):
            continue
        move = transform(face)
        d = [p[1] for p in face["local"]]
        mid = (min(d) + max(d)) / 2
        leaf = None
        if face["role"] in ("sash", "bead") and glasses:
            leaf = min(glasses, key=lambda g: abs(g["outside"] - 11 - mid))["leaf"]
        entry = {"side": face["side"], "role": face["role"], "outline": [[round(a, 3), round(b, 3)] for a, b in face["local"]],
                 "holes": [[move(p) for p in h] for h in face.get("holes", [])]}
        if leaf is not None:
            entry["leaf"] = leaf
        profiles.append(entry)
    return {"schema": "sbr-sash-section/1", "drawing": drawing, "axis": datum["key"], "depth": chain["total"], "fin": float(chain["labels"][0]),
            "inset_low": round(inner.get("low", 0.0), 3), "inset_high": round(inner.get("high", 0.0), 3), "profiles": profiles, "glass": glasses}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("library", type=Path)
    parser.add_argument("--to", type=Path, default=None)
    args = parser.parse_args()
    to = args.to or Path(os.environ["LOCALAPPDATA"]) / "SketchBRep" / "sash-sections"
    to.mkdir(parents=True, exist_ok=True)
    index, left, done = {}, [], set()
    for catalog in sorted((args.library / "catalog" / "lixil").glob("*.json")):
        for shape in json.loads(catalog.read_text(encoding="utf-8")).get("section_shapes", []):
            source = args.library / shape["file"]
            if not source.exists():
                left.append((shape["drawing"], "ファイルが無い"))
                continue
            data = json.loads(source.read_text(encoding="utf-8"))
            try:
                made = section(data, shape["drawing"])
            except (ValueError, KeyError, AssertionError) as e:
                left.append((shape["drawing"], repr(e)))
                continue
            if made is None:
                left.append((shape["drawing"], "見込みの寸法かガラスが図に無い"))
                continue
            name = shape["drawing"] + ".json"
            if name not in done:
                (to / name).write_text(json.dumps(made, ensure_ascii=False, separators=(",", ":")), encoding="utf-8", newline="\n")
                done.add(name)
            index.setdefault(catalog.stem, []).append({"file": name, "axis": made["axis"], "note": shape.get("note", ""), "spec": shape.get("spec", "")})
    (to / "index.json").write_text(json.dumps({"schema": "sbr-sash-sections/1", "families": index}, ensure_ascii=False, indent=1), encoding="utf-8", newline="\n")
    print(f"{to}: {len(done)} 枚、{len(index)} 家族。入れなかった物 {len(left)}")
    for drawing, why in left:
        print(" ", drawing, why)


if __name__ == "__main__":
    main()
