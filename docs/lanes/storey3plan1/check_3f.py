"""house_3f.py で作った 3 階建ての写しに、全部の点検と図面一式を並べて流す（レーン storey3plan1）。

    python docs/lanes/storey3plan1/check_3f.py <sbr_cli> <家.sbr> <出す所>

点検ごとに 1 つの sbr_cli。答えは <出す所>/<名前>.json。図面一式（提出用）は <出す所>/submit に DXF。
"""
import json
import shutil
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools/examples/houses3"))
from run_cli import CliMcp  # noqa: E402

GROUPS = {
    "light": [("check_wall_quantity", {}), ("column_n_values", {}), ("check_beams", {}), ("column_table", {}), ("column_stacking", {}),
              ("other_laws", {}), ("foundation_ground_table", {}), ("area_table", {}), ("room_schedule", {}), ("room_opening_inputs", {}),
              ("site_passage", {}), ("smoke_windowless_rooms", {}), ("home_fire_alarms", {}), ("fire_envelope", {}), ("check_upper_column_beams", {}), ("wind_load", {}), ("fire_compartment_review", {}), ("fire_spread_review", {}), ("structure_assist", {"brief": True}), ("lowered_floors", {}),
              ("shadow_regulation", {}), ("take_off", {}), ("seismic_load", {}), ("permit_form_transfer", {})],
    "frame": [("check_frame", {}), ("check_structure", {}), ("site_fit_fixes", {}), ("check_foundation", {})],
    "permit": [("permit_checks", {"stages": list(range(1, 13))})],
    "sheets_submit": [("check_drawing_set", {"purpose": "submit", "limit": 100000})],
    "sheets_construction": [("check_drawing_set", {"purpose": "construction", "limit": 100000})],
    "submit": [("export_drawing_set", {"purpose": "submit"})],
}


def main():
    cli, house, out = sys.argv[1], sys.argv[2], Path(sys.argv[3])
    out.mkdir(parents=True, exist_ok=True)

    def run(name):
        app, lines = CliMcp(cli, house), []
        try:
            for tool, args in GROUPS[name]:
                if tool == "export_drawing_set":
                    folder = out / name
                    shutil.rmtree(folder, ignore_errors=True)
                    folder.mkdir()
                    args = {**args, "folder": str(folder.resolve())}
                begun = time.time()
                r = app.call(tool, args)
                path = out / (f"{tool}.json" if name in ("light", "frame") else f"{name}.json")
                path.write_text(json.dumps(r["result"] if r["ok"] else {"断り": r["text"]}, ensure_ascii=False, indent=1), encoding="utf-8")
                lines.append(f"{name} {tool} ok={r['ok']} {time.time() - begun:.0f}s" + ("" if r["ok"] else " " + r["text"][:200]))
        finally:
            app.close()
        return lines

    with ThreadPoolExecutor(3) as pool:
        for lines in pool.map(run, GROUPS):
            print("\n".join(lines), flush=True)


if __name__ == "__main__":
    main()
