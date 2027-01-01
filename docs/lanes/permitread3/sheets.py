"""提出用の一式を DXF・PNG・字の一覧（sheets.txt）にする。開いた家は変えない（写しを渡す）。

    python3 docs/lanes/permitread3/sheets.py <sbr_cli> <家.sbr> <出す所> [--no-png]
"""
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools" / "examples" / "houses3"))
from run_cli import CliMcp  # noqa: E402

cli, sbr, out = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve()
(out / "dxf").mkdir(parents=True, exist_ok=True)
for old in [*(out / "dxf").glob("*.dxf"), *(out / "png").glob("*.png")]:
    old.unlink()
mcp = CliMcp(cli, sbr)
for name, tool, args in (("set", "export_drawing_set", {"folder": str(out / "dxf"), "purpose": "submit"}),
                         ("permit", "permit_checks", {"stages": [1, 10]})):
    r = mcp.call(tool, args)
    (out / f"{name}.json").write_text(json.dumps(r["result"] if r["ok"] else {"断り": r["text"]}, ensure_ascii=False, indent=1), encoding="utf-8")
    print(name, r["ok"], r["text"][:200] if not r["ok"] else "")
mcp.close()
if "--no-png" not in sys.argv:
    subprocess.run([sys.executable, str(ROOT / "tools/examples/houses3/sheets_png.py"), str(out / "dxf"), str(out / "png"), "--width", "2400"], check=True)
