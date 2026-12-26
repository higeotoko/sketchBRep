#!/usr/bin/env python3
"""Writes occt_headers.json.gz for portable_cpp.py: which OCCT header includes which, in each OCCT we build with.

    python3 tools/lint/make_occt_graph.py /usr/include/opencascade <OCCT 8 for Windows>/include/opencascade

The first is the Linux CI's (apt, 7.6), the second the Windows build's (conda-forge "occt" for win-64: the .conda file
is a zip, its pkg-*.tar.zst holds Library/include/opencascade). Run again when one of the two moves to a new version.
Only names and include lines are kept, nothing of OCCT's own text.
"""
import gzip
import json
import re
import sys
from pathlib import Path

INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*[<"]([^>"]+)[>"]', re.M)
# The thousands of STEP / IGES entity classes and the like: kept only where another header needs them.
ENTITIES = re.compile(r"(Step(?!Data)|RWStep|IGES(?!Control|CAFControl)|RWIges|QA|Draw|Express|Vrml|IVtk|D3DHost|OpenGl_)")
# Where windows.h itself comes in (unconditionally on Windows; the other mentions are comments or for other compilers).
WINDOWS_ROOTS = {"Standard_Mutex.hxx", "OSD_WNT.hxx", "OSD_PThread.hxx", "WNT_Dword.hxx"}


def read(folder: str) -> dict:
    return {p.name: [Path(x).name for x in INCLUDE.findall(p.read_text(errors="replace"))]
            for p in Path(folder).iterdir() if p.suffix in (".hxx", ".lxx", ".gxx", ".pxx", ".h")}


def reached(graph: dict, start) -> set:
    seen, todo = set(), list(start)
    while todo:
        x = todo.pop()
        if x not in seen and x in graph:
            seen.add(x)
            todo += graph[x]
    return seen


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    graphs = [read(a) for a in sys.argv[1:]]
    if any(len(g) < 1000 for g in graphs):
        print("not an OCCT include folder?", [len(g) for g in graphs])
        return 1
    names = sorted(set().union(*(reached(g, [n for n in g if not ENTITIES.match(n)]) for g in graphs)))
    index = {n: i for i, n in enumerate(names)}
    windows = [n for n in names if n in graphs[1] and reached(graphs[1], [n]) & WINDOWS_ROOTS]
    data = {"names": names, "windows": [index[n] for n in windows],
            "graphs": [[sorted({index[x] for x in g[n] if x in index}) if n in g else None for n in names] for g in graphs]}
    out = Path(__file__).with_name("occt_headers.json.gz")
    out.write_bytes(gzip.compress(json.dumps(data, separators=(",", ":")).encode(), 9, mtime=0))
    print(f"{out}: {len(names)} headers, {len(windows)} reach windows.h, {out.stat().st_size} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
