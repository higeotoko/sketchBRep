"""The runtime folder of the Windows ZIP, made from CI's conda environment (docs/lanes/winci1.md).

tools/package_windows_local.py takes a "runtime": every DLL that goes beside the programs, its licence and its SHA-256.
On the owner's PC that is a folder kept from an older delivery; here it is made afresh, so a ZIP needs no such PC.

    python tools/ci/windows_runtime.py --env <conda env> --build build --out runtime --dumpbin dumpbin

Only what the programs need: the DLLs they name, and the ones those name, looked up in the environment. Stops when a DLL
has no licence file or is found nowhere. Nothing of the SketchUp SDK is here (its DLLs are not ours to put on a server).
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import urllib.request

PROGRAMS = ["src/app/SketchBRep.exe", "tools/cli/sbr_cli.exe", "tools/mcp/sbr_mcp.exe", "tools/phase0/sbr_phase0.exe"]
# Qt's plugins are loaded by name while running: no program names them. tls: 国土地理院's map tiles (https, docs/233).
PLUGINS = ["platforms/qwindows.dll", "styles/*.dll", "imageformats/*.dll", "tls/qschannelbackend.dll"]
# Loaded by name while running, when there.
ALSO = ["tbbmalloc.dll", "tbbmalloc_proxy.dll"]
# In a name: the C++ runtime. Windows may have it, but not every PC does: it goes into the ZIP.
RUNTIME = ("msvcp", "vcruntime", "concrt", "vcomp")
WINDOWS = ("api-ms-win-", "ext-ms-")


def needs(dumpbin, file):
    text = subprocess.check_output([str(dumpbin), "/nologo", "/dependents", str(file)], text=True,
                                   encoding="utf-8", errors="replace")
    return [m[1] for m in (re.fullmatch(r"\s+(\S+\.dll)\s*", line, re.IGNORECASE) for line in text.splitlines()) if m]


def in_windows(name):
    windir = os.environ.get("WINDIR")
    return windir is None or (Path(windir) / "System32" / name).is_file()


def collect_dlls(env, build, out, dumpbin):
    """Copies the plugins and every DLL needed; returns {the DLL's place in the runtime: where it came from}."""
    folders = [env / "Library" / "bin", env]
    here = {f.name.lower(): f for folder in reversed(folders) for f in folder.glob("*.dll")}
    plugins = env / "Library" / "lib" / "qt6" / "plugins"
    taken, queue, missing = {}, [build / p for p in PROGRAMS], []
    for pattern in PLUGINS:
        found = sorted(plugins.glob(pattern))
        if not found:
            raise SystemExit(f"Qt plugin not found: {plugins / pattern}")
        for f in found:
            taken[f.relative_to(plugins).as_posix()] = f
            queue.append(f)
    for name in ALSO:
        if name in here:
            taken[here[name].name] = here[name]
            queue.append(here[name])
    seen = {name.lower() for name in taken}
    while queue:
        file = queue.pop()
        for name in needs(dumpbin, file):
            key = name.lower()
            if key in seen or key.startswith(WINDOWS):
                continue
            seen.add(key)
            if key in here:
                taken[here[key].name] = here[key]
                queue.append(here[key])
            elif key.startswith(RUNTIME) or not in_windows(name):
                missing.append(f"{file.name} -> {name}")
    if missing:
        raise SystemExit("DLLs found nowhere: " + ", ".join(missing))
    for place, source in taken.items():
        target = out / place
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, target)
    return taken


def licence_folder(meta, mamba, scratch):
    """A package's info/licenses: in the package cache, else from the package itself (its URL is in conda-meta)."""
    cached = Path(meta.get("extracted_package_dir") or "") / "info" / "licenses"
    if meta.get("extracted_package_dir") and cached.is_dir():
        return cached
    if not mamba or not meta.get("url"):
        return None
    unpacked = scratch / meta["name"]
    if not unpacked.exists():
        package = scratch / meta["url"].rsplit("/", 1)[1]
        with urllib.request.urlopen(meta["url"], timeout=120) as answer, package.open("wb") as file:
            shutil.copyfileobj(answer, file)
        subprocess.run([str(mamba), "package", "extract", str(package), str(unpacked)], check=True,
                       stdout=subprocess.DEVNULL)
    return unpacked / "info" / "licenses" if (unpacked / "info" / "licenses").is_dir() else None


def collect_licences(env, build, repo, out, taken, mamba):
    """licenses/<package> for every package a DLL came from, and PACKAGES.md: the packages, their versions and licences."""
    metas = {}
    for file in (env / "conda-meta").glob("*.json"):
        meta = json.loads(file.read_text(encoding="utf-8"))
        metas[meta["name"]] = meta
    owner = {(env / f).resolve(): name for name, meta in metas.items() for f in meta.get("files", [])
             if f.lower().endswith(".dll")}
    licences, rows, missing = out / "licenses", [], []
    licences.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as scratch:
        for name in sorted({owner.get(source.resolve(), f"? ({source})") for source in taken.values()}):
            if name not in metas:
                missing.append(name)
                continue
            # A split package (libfreetype6) leaves the licence to its sibling (libfreetype, freetype).
            base = re.sub(r"\d+$", "", re.sub(r"^lib", "", name))
            source = None
            for candidate in [name, "lib" + base, base]:
                if candidate in metas and source is None:
                    source = licence_folder(metas[candidate], mamba, Path(scratch))
            if source is None:
                missing.append(name)
                continue
            shutil.copytree(source, licences / name)
            rows.append(f"| {name} | {metas[name]['version']} | {metas[name].get('license', '')} | licenses/{name} |")
    # Texts the packages leave out: OCCT's exception to the LGPL, and the GPL 3 the LGPL 3 (Qt) adds to.
    texts = repo / "packaging" / "licenses"
    for package, text in [("occt", "OCCT_LGPL_EXCEPTION.txt"), ("qt6-main", "GPL-3.0.txt")]:
        if (licences / package).is_dir():
            shutil.copy2(texts / text, licences / package)
    # openNURBS is built into the programs.
    nurbs = next((f for f in sorted((build / "_deps").glob("opennurbs-src/LICENSE*")) if f.is_file()), None)
    if nurbs:
        (licences / "opennurbs").mkdir()
        shutil.copy2(nurbs, licences / "opennurbs" / "LICENSE")
        rows.append("| opennurbs (built in, with zlib and FreeType) | eb92af3 | openNURBS licence (MIT style) | licenses/opennurbs |")
    else:
        missing.append("opennurbs")
    if missing:
        raise SystemExit("No licence files for: " + ", ".join(missing))
    table = ["# Shipped libraries", "", "| Package | Version | Licence | Licence files |", "|---|---|---|---|", *sorted(rows)]
    (licences / "PACKAGES.md").write_text("\n".join(table) + "\n", encoding="utf-8")
    return len(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--env", type=Path, required=True)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--dumpbin", default="dumpbin")
    parser.add_argument("--mamba", help="micromamba, to fetch the licences of packages no longer in its cache")
    args = parser.parse_args()
    if args.out.exists():
        raise SystemExit(f"Already there: {args.out}")
    repo = Path(__file__).resolve().parents[2]
    taken = collect_dlls(args.env, args.build, args.out, args.dumpbin)
    packages = collect_licences(args.env, args.build, repo, args.out, taken, args.mamba)
    # The small files for trying the DXF reader, as in the ZIPs before.
    dxf = args.out / "examples" / "dxf"
    dxf.mkdir(parents=True)
    for file in sorted((repo / "tests" / "data" / "dxf").glob("small*.dxf")):
        shutil.copy2(file, dxf)
    shutil.copy2(repo / "docs" / "27_dxf_face_creation.md", dxf / "README.md")
    manifest = [{"file": place, "sha256": hashlib.sha256((args.out / place).read_bytes()).hexdigest()} for place in sorted(taken)]
    (args.out / "RUNTIME_MANIFEST.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    size = sum((args.out / place).stat().st_size for place in taken) / 1e6
    print(f"{len(taken)} DLLs ({size:.0f} MB) of {packages} packages -> {args.out}")


if __name__ == "__main__":
    main()
