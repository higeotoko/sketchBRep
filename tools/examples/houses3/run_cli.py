"""docs/lanes/houses3.md：MCP の呼びの列（calls.json）を、画面を出さない `sbr_cli --mcp` に流す。

    python tools/examples/houses3/run_cli.py <sbr_cli.exe> <calls.json> [--out dir] [--full] [--open in.sbr]
                                             [--keep-going] [--from N] [--var NAME=VALUE ...]

calls.json の書き方は tools/handson/mcpcall.py と同じ（"save"・"$名前.道"・"stop_on_error"・"{NAME}"）。ui_* は画面の物なので飛ばす。
答えの全文は --out の answers.jsonl に 1 手 1 行で残る（表の数を突き合わせる時に読む）。絵は <手>-<命令>-<k>.png。
"""
import argparse
import json
import subprocess
import sys
import threading
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "handson"))
from run_handson import Mcp, substitute, utf8_console  # noqa: E402


class CliMcp(Mcp):
    def __init__(self, exe, opened=None):
        exe = str(Path(exe).resolve())  # the program runs in its own folder: a relative path would be read from there
        if opened:
            opened = str(Path(opened).resolve())
            if not Path(opened).is_file():
                sys.exit(f"--open：ファイルがありません：{opened}")
        self.proc = subprocess.Popen([exe, "--mcp"] + (["--open", opened] if opened else []), stdin=subprocess.PIPE,
                                     stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, cwd=str(Path(exe).parent))
        self.next_id = 1
        self.lock = threading.Lock()
        self.request("initialize", {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "houses3", "version": "1"}})
        self.send({"jsonrpc": "2.0", "method": "notifications/initialized"})


def fill(value, variables):
    if isinstance(value, str):
        for name, given in variables.items():
            value = value.replace("{" + name + "}", given)
        return value
    if isinstance(value, list):
        return [fill(v, variables) for v in value]
    if isinstance(value, dict):
        return {k: fill(v, variables) for k, v in value.items()}
    return value


def main():
    utf8_console()
    ap = argparse.ArgumentParser()
    ap.add_argument("cli")
    ap.add_argument("calls")
    ap.add_argument("--out")
    ap.add_argument("--full", action="store_true")
    ap.add_argument("--open")
    ap.add_argument("--keep-going", action="store_true")
    ap.add_argument("--from", dest="first", type=int, default=0)
    ap.add_argument("--var", action="append", default=[])
    a = ap.parse_args()
    variables = dict(v.split("=", 1) for v in a.var)
    calls = json.loads(Path(a.calls).read_text(encoding="utf-8"))
    out = Path(a.out) if a.out else None
    log = None
    if out:
        out.mkdir(parents=True, exist_ok=True)
        log = (out / "answers.jsonl").open("w", encoding="utf-8")
    mcp, saved, failed = CliMcp(a.cli, a.open), {}, 0
    try:
        for n, c in enumerate(calls):
            if n < a.first or c["tool"].startswith("ui_"):
                continue
            begun = time.time()
            try:
                args = substitute(fill(c.get("args", {}), variables), saved)
            except (KeyError, IndexError, TypeError) as e:
                r = {"ok": False, "result": None, "text": f"台本：前の答えに {e!r} が無い", "images": []}
            else:
                r = mcp.call(c["tool"], args)
            if c.get("save"):
                saved[c["save"]] = r["result"]
            print(f"{n} {c['tool']} ok={r['ok']} {time.time() - begun:.1f}s "
                  # 注（知らない引数など）は答えの後ろに付くので、切る前に先に出す
                  + "".join(f"【{note}】 " for note in r.get("notes", [])) + (r["text"] if a.full else r["text"][:600]), flush=True)
            if log:
                log.write(json.dumps({"n": n, "tool": c["tool"], "ok": r["ok"], "answer": r["result"]}, ensure_ascii=False) + "\n")
                log.flush()
                for k, img in enumerate(r["images"]):
                    (out / f"{n:03d}-{c['tool']}-{k}.png").write_bytes(img)
            if not r["ok"]:
                failed += 1
                if c.get("stop_on_error", True) and not a.keep_going:
                    break
    finally:
        mcp.close()
        if log:
            log.close()
    print(f"失敗 {failed}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
