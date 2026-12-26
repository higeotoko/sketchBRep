"""docs/lanes/sash.md: make SketchBRep's sash catalog (assets/sash/*.json) from the wood-sash-library's SketchBRep
export (export/sketchbrep/*.json). Read only on the library's side.

    python -I tools/sash/import_wood_sash_library.py <wood-sash-library folder> [--out assets/sash]

What is kept, per family (one export file): the product line (maker, series, kind, construction, mounting), each size
(id, label, nominal, W×H frame outline, w×h 内法基準寸法, the fitting kind, the 品番), the glass rows per performance
frame (glass, gas, Low-E, U by accessory column, η, η with a lattice, the RWG document), the fire certification per
glass grade for each size (spec, 認定番号, the list and the certificate as cited, the glass the certificate lists) and
the ventilation area per size (m², the ratio, its basis and sources). Each document text is written once per file
and referred to by number. Left out: the section geometry (catalog/sections, drawings), the source files themselves
(LIXIL's PDF / DXF).

docs/lanes/sash.md (3): a door's design group row keeps its "fire_grade" (the certificate it goes with). The interior
fittings (室内建具, interior-rashissa: no glass, U or 防火設備) become one family per kind ("interior": true), with the
hands each is sold in; their L / R are checked against SketchBRep's hinge / slide from the catalog's drawings
("hand_confirmed": true, see sbr::doc::sashHandFitting).

smallfix5: an outside door (ジエスタ2, 勝手口ドア, 採風勝手口ドア) whose L / R the library checked carries its "hands"
and "hand_source" (LIXIL's 右吊元・左吊元 are seen from outside: the side an outward door opens to).
"""
import argparse
import json
import subprocess
import sys
from pathlib import Path


def text(v):
    return v if isinstance(v, str) else ""


def interior(f, d, commit, out):
    """The 室内建具 of one export, one family per kind (the product id without its size)."""
    families = {}
    for p in d["products"]:
        families.setdefault(p["id"].rsplit("-", 1)[0], []).append(p)
    for fid, products in families.items():
        first = products[0]
        name = fid.removeprefix("lixil-")
        fam = {
            "schema": "sbr-sash/1", "family": name, "interior": True, "hand_confirmed": True,
            "maker": text(first.get("maker")), "series": text(first.get("series")),
            "kind": " ".join(x for x in (text(first.get("category")), text(first.get("kind")), text(first.get("use"))) if x),
            "construction": "室内建具", "mounting": "",
            "from": {"library": "wood-sash-library", "commit": commit, "export": f"export/sketchbrep/{f.name}",
                     "catalog": text(d.get("from_readings"))},
            "notes": [text(n) for n in d.get("open") or []],
            "frames": {}, "products": [], "fire_specs": [], "documents": [],
        }
        for p in products:
            size = p.get("size_mm") or {}
            schedule = (p.get("documents") or {}).get("建具表") or {}
            fam["products"].append({
                "id": p["id"], "label": text(p.get("label")), "product": text((p.get("sketchbrep") or {}).get("product")),
                "use": text(p.get("use")), "nominal": text(p.get("nominal")), "panels": p.get("panels"),
                # the wall's opening is the frame outline W×H (docs/24 of the library: the framing opening is not known)
                "W": size.get("W"), "H": size.get("H"), "w": size.get("W"), "h": size.get("H"),
                "fitting": (p.get("sketchbrep") or {}).get("fitting") or {},
                "product_no": text(schedule.get("品番")), "schedule_kind": text(schedule.get("種類")), "spec": "",
                "category": text(p.get("category")), "hands": p.get("hands") or [],
                "effective_width": (p.get("effective_mm") or {}).get("width"),
                "shown": p.get("shown", True),
                "ventilation_missing": "室内建具",
            })
        (out / f"{name}.json").write_text(json.dumps(fam, ensure_ascii=False, indent=0) + "\n", encoding="utf-8")
    return len(families)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("library")
    ap.add_argument("--out", default=str(Path(__file__).resolve().parents[2] / "assets" / "sash"))
    a = ap.parse_args()
    lib = Path(a.library)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    commit = subprocess.run(["git", "-C", str(lib), "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
    written = 0
    for f in sorted((lib / "export" / "sketchbrep").glob("*.json")):
        d = json.loads(f.read_text(encoding="utf-8"))
        products = d.get("products", [])
        if not products:
            continue
        if any(p.get("category") for p in products):
            written += interior(f, d, commit, out)
            continue
        docs = []
        fire_specs = []

        def doc(s):
            s = text(s)
            if not s:
                return -1
            if s not in docs:
                docs.append(s)
            return docs.index(s)

        frames = {}
        for frame, rows in (d.get("glass_options") or {}).items():
            frames[frame] = [{
                "glass": text(o.get("glass")), "gas": text(o.get("gas")), "low_e": text(o.get("low_e")),
                "type": text(o.get("type")), "use": text(o.get("use")), "spec": text(o.get("spec")),
                "U": o.get("U"), "U_by_accessory": o.get("U_by_accessory") or {},
                "eta": o.get("eta"), "eta_lattice": o.get("eta_lattice"), "eta_glass": o.get("eta_glass"),
                "doc": doc(o.get("document")), **({"fire_grade": o["fire_grade"]} if o.get("fire_grade") else {})}
                for o in rows]
        first = products[0]
        fam = {
            "schema": "sbr-sash/1",
            "family": f.stem,
            "maker": text(first.get("maker")), "series": text(first.get("series")), "kind": text(first.get("kind")),
            "construction": text(first.get("construction")), "mounting": text(first.get("mounting")),
            "from": {"library": "wood-sash-library", "commit": commit, "export": f"export/sketchbrep/{f.name}",
                     "catalog": text(d.get("from_catalog"))},
            "notes": [text(n) for n in d.get("open") or []],
            "frames": frames,
            "products": [],
        }
        for p in products:
            sk = p.get("sketchbrep") or {}
            docs_p = p.get("documents") or {}
            fire = sk.get("fire")
            vent = docs_p.get("換気に有効な面積")
            spec_table = docs_p.get("開口部仕様表") or {}
            schedule = docs_p.get("建具表") or {}
            size = p.get("size_mm") or {}
            q = {
                "id": p["id"], "label": text(p.get("label")), "product": text(sk.get("product")),
                "use": text(p.get("use")), "nominal": text(p.get("nominal")), "panels": p.get("panels"),
                "W": size.get("W"), "H": size.get("H"), "w": size.get("w"), "h": size.get("h"),
                "fitting": sk.get("fitting") or {},
                "product_no": text(schedule.get("品番")), "schedule_kind": text(schedule.get("種類")),
                # the performance frames this size takes (left out when it is every frame of the family)
                "frames": spec_table.get("glass_options") or list(frames),
                "spec": text(spec_table.get("仕様")),
                "shown": p.get("shown", True),
            }
            if p.get("hidden_reason"):
                q["hidden_reason"] = text(p.get("hidden_reason"))
            if p.get("hands"):  # smallfix5: a door whose L / R the library checked, with the source of how it is seen
                q["hands"] = p["hands"]
                q["hand_source"] = text(p.get("hand_source"))
            if fire:  # each certification written once per family ("fire_specs"), the sizes referring to it
                q["fire"] = {}
                for grade, e in (fire.get("by_glass") or {}).items():
                    entry = {"spec": text(e.get("spec")), "certification": text(e.get("certification")),
                             "source": doc(e.get("source")), "glass": e.get("glass") or {},
                             "name": text(e.get("certificate_name"))}
                    if entry not in fire_specs:
                        fire_specs.append(entry)
                    q["fire"][grade] = fire_specs.index(entry)
                q["not_certified"] = fire.get("not_certified") or []
            if isinstance(vent, dict) and vent.get("m2") is not None:
                q["ventilation"] = {"m2": vent.get("m2"), "ratio": vent.get("ratio"), "basis": text(vent.get("basis")),
                                    "note": doc(vent.get("note")), "source": doc(vent.get("source"))}
            elif isinstance(vent, dict):
                q["ventilation_missing"] = text(vent.get("reason") or vent.get("note"))
            if q["frames"] == list(frames):
                del q["frames"]
            fam["products"].append(q)
        fam["fire_specs"] = fire_specs
        fam["documents"] = docs
        # indent=0: a line per value, so the embedded pieces (cmake/EmbedText.cmake) end at line breaks, never inside a
        # UTF-8 character.
        (out / f.name).write_text(json.dumps(fam, ensure_ascii=False, indent=0) + "\n", encoding="utf-8")
        written += 1
    print(f"{written} families -> {out}", file=sys.stderr)


if __name__ == "__main__":
    main()
