"""docs/369: run MCP tool calls against the stage build's sbr_mcp (which starts the app with AI access when needed).

    python mcpcall.py <stage dir> <calls.json> [--out dir] [--full] [--var NAME=VALUE ...]

calls.json: [{"tool": ..., "args": {...}, "save": "name", "stop_on_error": true}]; "$name.path" in args refers to an
earlier result; "{NAME}" in a string argument is replaced by a --var NAME=VALUE (e.g. where to save). Prints one line per call (ok, first 600 chars unless --full). Images returned are saved into --out as
<n>-<tool>-<k>.png.

When the run stops early (a failed call, or a "$name.path" that an earlier result does not have), the last call is
still made if it is the closing one (ui_trigger ファイル/終了), so the app is never left open on half-made work.
"""
import json
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_handson import DISCARD, Mcp, substitute, utf8_console  # noqa: E402

utf8_console()  # docs/lanes/smallfix3.md: no PYTHONIOENCODING needed for 「²」 and the like

stage = Path(sys.argv[1])
calls = json.loads(Path(sys.argv[2]).read_text(encoding="utf-8"))
out = Path(sys.argv[sys.argv.index("--out") + 1]) if "--out" in sys.argv else None
full = "--full" in sys.argv
variables = {}
for i, arg in enumerate(sys.argv):
    if arg == "--var" and i + 1 < len(sys.argv) and "=" in sys.argv[i + 1]:
        name, value = sys.argv[i + 1].split("=", 1)
        variables[name] = value


def fill(value):
    if isinstance(value, str):
        for name, given in variables.items():
            value = value.replace("{" + name + "}", given)
        return value
    if isinstance(value, list):
        return [fill(v) for v in value]
    if isinstance(value, dict):
        return {k: fill(v) for k, v in value.items()}
    return value


mcp = Mcp(str(stage / "sbr_mcp.exe"))
saved = {}
failed = 0


def closing(c: dict) -> bool:
    return c.get("tool") == "ui_trigger" and "終了" in str(c.get("args", {}).get("action", ""))


def discard() -> None:
    """After a run that stopped: answer the closing app's 「変更を保存しますか」 with 破棄. Left open, the app took the next run's
    calls (the same bridge name), on its half-made model. Only an app of this script's own bridge name, never the owner's."""
    if not os.environ.get("SBR_AI_BRIDGE_NAME"):
        return
    time.sleep(1.0)
    listed = mcp.call("ui_list", {"window": "modal"})["result"]
    for b in listed.get("widgets", []) if isinstance(listed, dict) else []:
        if b.get("kind") == "button" and b.get("text", "").replace("&", "") in DISCARD:
            r = mcp.call("ui_click", {"window": "modal", "widget": b["ref"]})
            print(f"closing: the half-made model was not saved ok={r['ok']}", flush=True)
            return


def run(n: int, c: dict) -> bool:
    """Make call n; False when the run should stop."""
    global failed
    try:
        args = substitute(fill(c.get("args", {})), saved)
    except (KeyError, IndexError, TypeError) as e:
        print(f"{n} {c['tool']} ok=False arguments: no {e!r} in an earlier result", flush=True)
        failed += 1
        return not c.get("stop_on_error", True)
    r = mcp.call(c["tool"], args)
    if c.get("save"):
        saved[c["save"]] = r["result"]
    text = r["text"] if full else r["text"][:600]
    notes = "".join(f"【{note}】 " for note in r.get("notes", []))  # before the text: a clipped answer hid them
    print(f"{n} {c['tool']} ok={r['ok']} {notes}{text}", flush=True)
    if out:
        out.mkdir(parents=True, exist_ok=True)
        for k, img in enumerate(r["images"]):
            (out / f"{n:02d}-{c['tool']}-{k}.png").write_bytes(img)
    if not r["ok"]:
        failed += 1
        return not c.get("stop_on_error", True)
    return True


try:
    for n, c in enumerate(calls):
        if not run(n, c):
            if calls and closing(calls[-1]) and n != len(calls) - 1:
                run(len(calls) - 1, calls[-1])
                discard()
            break
finally:
    mcp.close()
sys.exit(1 if failed else 0)
