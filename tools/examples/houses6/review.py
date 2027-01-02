"""docs/lanes/houses6b.md：台本で作った家の点検。作ったアプリと、保存を開き直した別のアプリで、同じ問いの答えを比べる。

    python tools/examples/houses6/review.py <sbr_cli> <calls.json> <家の名前> <出力先> [--no-sheets]

1. 台本を流して保存し、続けて同じアプリに点検を聞く（live.jsonl）。
2. 別の sbr_cli を何本か同時に開き、保存した .sbr に同じ点検を聞く（reopened.jsonl）。違う答えの場所を differs.txt に書く。
3. 提出用（submit）と実施図（construction）の DXF を書き出し、sheets_png.py で絵にする。
"""
import argparse
import json
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "houses3"))
sys.path.insert(0, str(HERE.parents[1] / "handson"))
from run_cli import CliMcp, fill  # noqa: E402
from run_handson import substitute  # noqa: E402

CHECKS = [
    [("check_wall_quantity", {}), ("column_n_values", {}), ("area_table", {}), ("foundation_ground_table", {}), ("check_foundation_supports", {}),
     ("room_schedule", {}), ("list_devices", {}), ("roof_parts", {}), ("earth_floors", {}), ("porches", {}), ("member_checks", {}),
     ("check_beams", {}), ("column_table", {}), ("ground_level_table", {}), ("envelope_performance", {}), ("room_opening_inputs", {}), ("other_laws", {}), ("site_ordinance", {}), ("site_region", {})],
    [("check_frame", {}), ("check_structure", {}), ("check_foundation", {})],
    [("permit_checks", {"stages": list(range(1, 13))}), ("height_study", {})],
    [("check_drawing_set", {"purpose": "submit", "limit": 30})],
    [("check_drawing_set", {"purpose": "construction", "limit": 30})],
    [("check_interference", {})],
]


def ask(mcp, rows):
    out = {}
    for tool, args in rows:
        t = time.time()
        r = mcp.call(tool, args)
        out[tool + json.dumps(args, ensure_ascii=False)] = r["result"] if r["ok"] else {"断り": r["text"][:400]}
        print(f"  {tool} {args if args else ''} ok={r['ok']} {time.time() - t:.0f}s", flush=True)
    return out


def differences(a, b, at=""):
    if isinstance(a, dict) and isinstance(b, dict):
        for k in sorted(set(a) | set(b)):
            if k not in ("revision", "expected_revision", "elapsed_ms", "time_limit", "sequence"):
                yield from differences(a.get(k, "（無い）"), b.get(k, "（無い）"), f"{at}/{k}")
    elif isinstance(a, list) and isinstance(b, list) and len(a) == len(b):
        for i, (x, y) in enumerate(zip(a, b)):
            yield from differences(x, y, f"{at}/{i}")
    elif isinstance(a, float) and isinstance(b, float) and abs(a - b) <= 1e-6 * max(1.0, abs(a)):
        return
    elif a != b:
        yield f"{at}: {json.dumps(a, ensure_ascii=False)[:200]} ≠ {json.dumps(b, ensure_ascii=False)[:200]}"


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="backslashreplace")
    ap = argparse.ArgumentParser()
    ap.add_argument("cli")
    ap.add_argument("calls")
    ap.add_argument("name")
    ap.add_argument("out")
    ap.add_argument("--no-sheets", action="store_true")
    a = ap.parse_args()
    out = Path(a.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    sbr = out / f"{a.name}.sbr"
    saved, failed = {}, 0
    live = CliMcp(a.cli)
    with (out / "answers.jsonl").open("w", encoding="utf-8") as log:
        for n, c in enumerate(json.loads(Path(a.calls).read_text(encoding="utf-8"))):
            try:
                r = live.call(c["tool"], substitute(fill(c.get("args", {}), {a.name: str(sbr)}), saved))
            except (KeyError, IndexError, TypeError) as e:
                r = {"ok": False, "result": None, "text": f"台本：前の答えに {e!r} が無い"}
            if c.get("save"):
                saved[c["save"]] = r["result"]
            log.write(json.dumps({"n": n, "tool": c["tool"], "ok": r["ok"], "notes": r.get("notes", []), "answer": r["result"]}, ensure_ascii=False) + "\n")
            if not r["ok"] or r.get("notes"):
                print(n, c["tool"], "ok" if r["ok"] else "断り", r.get("notes") or "", r["text"][:700] if not r["ok"] else "", flush=True)
            if not r["ok"]:
                failed += 1
                if c.get("stop_on_error", True):
                    live.close()
                    return 1
    print("作る手の断り", failed, flush=True)

    def reopened(rows):
        mcp = CliMcp(a.cli, str(sbr))
        try:
            return ask(mcp, rows)
        finally:
            mcp.close()

    def sheets(purpose):
        folder = out / purpose
        folder.mkdir(exist_ok=True)
        for f in folder.glob("*.dxf"):
            f.unlink()
        got = reopened([("export_drawing_set", {"folder": str(folder), "purpose": purpose})])
        (out / f"{purpose}.json").write_text(json.dumps(got, ensure_ascii=False, indent=1), encoding="utf-8")
        subprocess.run([sys.executable, str(HERE.parent / "houses3" / "sheets_png.py"), str(folder), str(folder / "png"), "--width", "2000"], check=False)

    with ThreadPoolExecutor(4) as pool:
        first = pool.submit(ask, live, [r for rows in CHECKS[:3] for r in rows])
        parts = [pool.submit(reopened, rows) for rows in CHECKS]
        drawn = [] if a.no_sheets else [pool.submit(sheets, q) for q in ("submit", "construction")]
        before, after = first.result(), {}
        for q in parts:
            after.update(q.result())
        for q in drawn:
            q.result()
    live.close()
    (out / "checks.json").write_text(json.dumps(after, ensure_ascii=False, indent=1), encoding="utf-8")
    rows = [d for k, v in before.items() for d in differences(v, after[k], k)]
    (out / "differs.txt").write_text("\n".join(rows) + "\n", encoding="utf-8")
    print("開き直しで違う答え", len(rows))
    return 0


if __name__ == "__main__":
    sys.exit(main())
