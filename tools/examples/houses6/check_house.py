"""作った家（.sbr）を別々の sbr_cli で開き直し、点検と図面の書き出しを並べて流す（docs/lanes/houses6.md）。

    python tools/examples/houses6/check_house.py <sbr_cli> <家.sbr> <出す所> [--compare <作った時の answers.jsonl>] [--only 名前,...]

点検ごとに 1 つのプロセスで開く。答えは <出す所>/<名前>.json、図面は <出す所>/submit・construction（DXF）。
--compare：作った時のアプリの中で同じ点検を流した答え（house_*.py --checks）と、開き直した後の答えを比べる。
"""
import argparse
import json
import re
import shutil
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "houses3"))
from run_cli import CliMcp  # noqa: E402

CHECKS = {
    "frame": ("check_frame", {}), "structure": ("check_structure", {}), "walls": ("check_wall_quantity", {}), "n": ("column_n_values", {}),
    "interference": ("check_interference", {}), "permit": ("permit_checks", {"stages": list(range(1, 13))}), "fits": ("site_fit_fixes", {}),
    "lowered": ("lowered_floors", {}), "area": ("area_table", {}), "rooms": ("room_opening_inputs", {}), "takeoff": ("take_off", {}),
    "foundation": ("check_foundation", {}), "sheets_submit": ("check_drawing_set", {"purpose": "submit"}),
    "sheets_construction": ("check_drawing_set", {"purpose": "construction"}),
}
EXPORTS = ("submit", "construction")


def plain(value):
    """id と版の番号は比べない。"""
    return re.sub(r'"(revision|checked_at|elapsed_ms)": ?[^,}]+', "", json.dumps(value, ensure_ascii=False, sort_keys=True))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("cli")
    ap.add_argument("house")
    ap.add_argument("out")
    ap.add_argument("--compare")
    ap.add_argument("--only", default="")
    ap.add_argument("--jobs", type=int, default=4)
    a = ap.parse_args()
    out, only = Path(a.out), {s for s in a.only.split(",") if s}
    out.mkdir(parents=True, exist_ok=True)

    def run(name):
        begun, app = time.time(), CliMcp(a.cli, a.house)
        try:
            if name in EXPORTS:
                folder = out / name
                shutil.rmtree(folder, ignore_errors=True)
                folder.mkdir()
                r = app.call("export_drawing_set", {"folder": str(folder.resolve()), "purpose": name})
            else:
                r = app.call(*CHECKS[name])
        finally:
            app.close()
        (out / f"{name}.json").write_text(json.dumps(r["result"], ensure_ascii=False, indent=1), encoding="utf-8")
        return name, r["ok"], time.time() - begun, r["result"]

    names = [n for n in ("sheets_submit", "sheets_construction", *EXPORTS, *CHECKS) if not only or n in only]
    answers = {}
    with ThreadPoolExecutor(a.jobs) as pool:
        for name, ok, seconds, answer in pool.map(run, dict.fromkeys(names)):
            answers[name] = answer
            print(f"{name} ok={ok} {seconds:.0f}s", "" if ok else str(answer)[:300], flush=True)
    if not a.compare:
        return
    made = [json.loads(line) for line in Path(a.compare).read_text(encoding="utf-8").splitlines()]
    last = {}
    for r in made:
        last[r["tool"]] = r["answer"]
    for name, (tool, _) in CHECKS.items():
        if name in answers and tool in last and not name.startswith("sheets_"):
            print(f"開き直し {name}：", "同じ" if plain(last[tool]) == plain(answers[name]) else "違う")


if __name__ == "__main__":
    main()
