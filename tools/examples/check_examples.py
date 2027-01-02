#!/usr/bin/env python3
"""例題 8 軒の自動点検（docs/lanes/excheck1.md）。画面は要らない（sbr_cli --mcp）。

    python3 tools/examples/check_examples.py build/tools/cli/sbr_cli              # 全部（CI と同じ）
    python3 tools/examples/check_examples.py build/tools/cli/sbr_cli --only e,i   # 一部の家
    python3 tools/examples/check_examples.py build/tools/cli/sbr_cli --no-rebuild # .sbr だけ（台本を流さない）
    python3 tools/examples/check_examples.py build/tools/cli/sbr_cli --full       # 重い確かめも（下）
    python3 tools/examples/check_examples.py build/tools/cli/sbr_cli --update     # 比べる一覧を今の答えで作り直す（--full も付く）

1 軒ごとに 2 つを並べて流す：
  saved    examples/example_x.sbr の写しを開いて、答えを読む
  rebuilt  台本 tools/examples/example_x_calls.json で初めから組み直して、答えを読む（E は台本が無い）
どちらも、保存して別の sbr_cli で開き直し、ファイルの中身と答えが同じか見る。
比べる相手は tests/data/examples_expected.json。

図面一式の点検（check_drawing_set）は 1 回 30〜80 秒かかり、時間のほとんどを占める。いつもは saved の 1 回だけで、
工程の検査の重い段（SLOW_STAGES）も saved でだけ読む。--full の時は、組み直した家でも開き直した物でも全部読む。

落とす物：error の増加（種類ごと）、開き直しで変わる中身・答え、断られた命令、途中で終わる・時間切れ、一覧に無い家。
見せるだけ：error の減少、警告・紙の枚数・壁量・N 値・工程の検査の変化。
examples/ の .sbr には書かない。一覧も --update の時だけ書く。
"""
from __future__ import annotations

import argparse
import concurrent.futures
import json
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EXPECTED = ROOT / "tests" / "data" / "examples_expected.json"
HOUSES = "efghijkn"
NO_SCRIPT = "e"  # examples/README.md：配布の例題 E は台本では作り直せない

# 画面が要る命令。ui_* のほかはここに名前で書く（知らない命令を黙って飛ばさないため）。
WINDOW_ONLY = {"select", "render_drawing_set"}
# 台本の中の「見るだけ」の命令で、図面一式を描くか、同じ物を readings() が読む物。--full の時だけ流す。
LOOK_ONLY = {"check_drawing_set", "permit_intake_review", "permit_checks"}

STAGES = range(1, 13)
SLOW_STAGES = {7, 8, 11, 12}  # 架構・基礎を照らす段。1 回 11〜18 秒（11・12 は中で 7・8 を読む）
DRAWING_SET = ("drawing_set", "check_drawing_set", {"purpose": "submit", "limit": 100000})
READINGS = [
    ("wall_quantity", "check_wall_quantity", {}),
    ("n_values", "column_n_values", {}),
]
# 答えのうち、モデルではなく流し方・日付で変わる物。
NOT_THE_MODEL = {"revision", "as_of"}


class Refused(Exception):
    """命令が断られた、または sbr_cli が途中で終わった。"""


class Changed(Exception):
    """保存して開き直すと変わる。"""


class Cli:
    """sbr_cli --mcp と 1 行 1 JSON で話す。limit 秒で止める（固まった時に CI を待たせない）。"""

    def __init__(self, exe: Path, limit: float):
        # 図の線は 1 スレッドで：家を並べて流すので、1 軒の中では並べない。
        env = {**os.environ, "SBR_DRAWING_THREADS": "1"}
        self.stderr = tempfile.TemporaryFile()
        self.proc = subprocess.Popen([str(exe), "--mcp"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.stderr, env=env)
        self.limit, self.timed_out, self.next_id = limit, False, 0
        self.timer = threading.Timer(limit, self._stop)
        self.timer.daemon = True
        self.timer.start()

    def __enter__(self):
        self.request("initialize", {"protocolVersion": "2025-06-18", "capabilities": {},
                                    "clientInfo": {"name": "sbr-check-examples", "version": "1"}}, "initialize")
        self._send({"jsonrpc": "2.0", "method": "notifications/initialized"})
        return self

    def __exit__(self, *_):
        self.timer.cancel()
        try:
            self.proc.stdin.close()
        except OSError:
            pass
        try:
            self.proc.wait(10)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()
        self.proc.stdout.close()
        self.stderr.close()

    def _stop(self):
        self.timed_out = True
        self.proc.kill()

    def _send(self, message: dict):
        self.proc.stdin.write((json.dumps(message, ensure_ascii=False) + "\n").encode("utf-8"))
        self.proc.stdin.flush()

    def _ended(self, what: str) -> Refused:
        code = self.proc.wait()
        if self.timed_out:
            return Refused(f"{what}：{self.limit:.0f} 秒で終わらないので止めた")
        self.stderr.seek(0)
        said = self.stderr.read().decode("utf-8", "replace").strip()[-400:]
        return Refused(f"{what}：sbr_cli が途中で終わった（終了コード {code}）{said}")

    def request(self, method: str, params: dict, what: str) -> dict:
        self.next_id += 1
        try:
            self._send({"jsonrpc": "2.0", "id": self.next_id, "method": method, "params": params})
        except OSError:
            raise self._ended(what) from None
        while True:
            line = self.proc.stdout.readline()
            if not line:
                raise self._ended(what)
            answer = json.loads(line.decode("utf-8"))
            if answer.get("id") == self.next_id:
                return answer

    def call(self, tool: str, args: dict, what: str | None = None):
        what = what or tool
        answer = self.request("tools/call", {"name": tool, "arguments": args}, what)
        result = answer.get("result", {})
        texts = [c.get("text", "") for c in result.get("content", []) if c.get("type") == "text"]
        if "error" in answer or result.get("isError", True):
            raise Refused(f"{what}：{(' '.join(texts) or json.dumps(answer.get('error'), ensure_ascii=False))[:600]}")
        return json.loads(texts[0])  # 長い答えの後ろに付く「note: ...」は 2 つ目の字


def model_only(value):
    if isinstance(value, dict):
        return {k: model_only(v) for k, v in value.items() if k not in NOT_THE_MODEL}
    if isinstance(value, list):
        return [model_only(v) for v in value]
    return value


def readings(cli: Cli, drawing_set: bool, stages=STAGES) -> dict:
    wanted = ([DRAWING_SET] if drawing_set else []) + [("permit", "permit_checks", {"stages": list(stages)})] + READINGS
    return {key: model_only(cli.call(tool, args)) for key, tool, args in wanted}


def stages_for(full: bool) -> list[int]:
    return [s for s in STAGES if full or s not in SLOW_STAGES]


def same_number(a, b) -> bool:
    """保存のたびに変わる丸め（15 桁目あたり）は同じと見る。"""
    return math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9)


# OCCT の形の印 7 つ（Free・Modified・Checked・Orientable・Closed・Infinite・Convex）。Free と Checked は読み書きの
# 覚え書きで、形ではない（J・K は、開いて保存するとここが変わる）。
SHAPE_FLAGS = re.compile("[01]{7}")


def same_text(a: str, b: str) -> bool:
    """形（brep）の字は、数の並びとして比べる。ほかの字は 1 字も違わない事。"""
    if a == b:
        return True
    if "CASCADE Topology" not in a[:40]:
        return False
    x, y = a.split(), b.split()
    if len(x) != len(y):
        return False
    for p, q in zip(x, y):
        if p != q:
            if SHAPE_FLAGS.fullmatch(p) and SHAPE_FLAGS.fullmatch(q):
                if p[1] + p[3:] == q[1] + q[3:]:
                    continue
                return False
            try:
                if not same_number(float(p), float(q)):
                    return False
            except ValueError:
                return False
    return True


def differences(a, b, where="", out=None, most=12, added_ok=False) -> list[str]:
    """2 つの答え・ファイルの違う所（where：前 → 後）。most か所まで。added_ok：後に項目が増えただけなら違いにしない。"""
    out = [] if out is None else out
    if len(out) >= most or a == b:
        return out
    if isinstance(a, (int, float)) and isinstance(b, (int, float)) and not isinstance(a, bool) and not isinstance(b, bool):
        if same_number(a, b):
            return out
    if isinstance(a, str) and isinstance(b, str) and same_text(a, b):
        return out
    if isinstance(a, dict) and isinstance(b, dict):
        for k in sorted(set(a) | set(b)):
            if k not in a and added_ok:
                continue
            if k not in a or k not in b:
                out.append(f"{where}.{k}：{'増えた' if k not in a else '消えた'}")
            else:
                differences(a[k], b[k], f"{where}.{k}", out, most, added_ok)
    elif isinstance(a, list) and isinstance(b, list):
        if len(a) != len(b):
            out.append(f"{where}：{len(a)} 件 → {len(b)} 件")
        for i, (x, y) in enumerate(zip(a, b)):
            differences(x, y, f"{where}[{i}]", out, most, added_ok)
    else:
        out.append(f"{where}：{str(a)[:120]} → {str(b)[:120]}")
    return out[:most]


# ---- 1 軒を流す ------------------------------------------------------------------------------------------------------

def without_ties(answers: dict) -> dict:
    """同じ距離の壁が 2 枚有る時、「最短」にどちらの名前を出すかは丸めで変わる（docs/lanes/excheck1.md。K を組み直した物）。
    距離と判定は比べ、その行の壁の名前と id だけ外す。"""
    def row(r):
        if NEAREST.search(r.get("details", "")):
            return {**r, "details": NEAREST.sub(r"\1", r["details"]), "targets": len(r.get("targets", []))}
        return r
    return {**answers, "permit": {**answers["permit"], "stages": [{**s, "rows": [row(r) for r in s["rows"]]} for s in answers["permit"]["stages"]]}}


NEAREST = re.compile(r"(外壁・柱の面から敷地境界線までの最短 [\d,]+ mm)（[^（）。]*")


def without_known(house: str, answers: dict) -> dict:
    """図面一式の指摘を、紙ごとの並びだけにして（数は並びから決まる）、KNOWN_AFTER_REOPENING の物を外す。"""
    if "drawing_set" not in answers:
        return answers
    drawn = {k: v for k, v in answers["drawing_set"].items() if k not in ("total", "warnings")}
    drawn["sheets"] = [{**{k: v for k, v in s.items() if k != "counts"},
                        "findings": [f for f in s["findings"] if (house, f["kind"], f["text"]) not in KNOWN_AFTER_REOPENING]}
                       for s in drawn["sheets"]]
    return {**answers, "drawing_set": drawn}


# --full で分かっている違い：H を組み直した直後の配置図では「面 1,300」に寸法の線が掛かり、保存して開き直すと掛からない
# （原因は未確認。docs/lanes/excheck1.md）。直ったら、ここから消す。
KNOWN_AFTER_REOPENING = {("h", "line_through_text", "面 1,300")}


def opened(cli: Cli, path: Path):
    answer = cli.call("open", {"path": str(path)})
    if answer.get("warnings"):
        raise Refused(f"open：読めない物がある {answer['warnings']}")


def check_reopened(exe, house, before: Path, first: Path, answers: dict, limit, full):
    """before を開いて（または組んで）保存した物が first。first を別の sbr_cli で開き直しても同じか。"""
    second = first.with_name(first.stem + "_2.sbr")
    with Cli(exe, limit) as cli:
        opened(cli, first)
        cli.call("save_copy", {"path": str(second)})
        again = readings(cli, full, stages_for(full))
    old, saved, again_saved = (json.loads(p.read_text(encoding="utf-8")) for p in (before, first, second))
    old["version"] = saved["version"]
    if "contents" in old.get("app", {}): old["app"]["contents"] = saved["app"]["contents"]  # 版と同じで、保存したアプリが知る物の数
    # 中身の検査値（app.sum。docs/lanes/importfuzz1.md）は文字の並びの値なので、上で同じと見る 15 桁目の丸めでも変わる。
    # 合っているかは open が見ている（違えば知らせを出し、opened() で落ちる）。
    for file in (old, saved, again_saved):
        file.get("app", {}).pop("sum", None)
    # アプリが新しい項目や版の番号を保存するようになっただけなら、前からの .sbr は正しい（消えた物・変わった物は落とす）。
    changed = differences(old, saved, "ファイル", added_ok=True) + differences(saved, again_saved, "ファイル（2 度目）")
    read = {s["stage"] for s in again["permit"]["stages"]}
    before_it = {k: answers[k] for k in again}
    before_it["permit"] = {**answers["permit"], "stages": [s for s in answers["permit"]["stages"] if s["stage"] in read]}
    changed += differences(*(without_known(house, without_ties(x)) for x in (before_it, again)), "答え")
    if changed:
        raise Changed("保存して開き直すと変わる\n　" + "\n　".join(changed))


def run_saved(exe, house, folder, limit, full, keep):
    copy, first = folder / f"{house}.sbr", folder / f"{house}_1.sbr"
    shutil.copyfile(ROOT / "examples" / f"example_{house}.sbr", copy)
    with Cli(exe, limit) as cli:
        opened(cli, copy)
        # 読む前に保存する：点検の命令に触れていない、開いただけの物を保存して開き直す。
        cli.call("save_copy", {"path": str(first)})
        keep(answers := readings(cli, True))
    check_reopened(exe, house, copy, first, answers, limit, full)


def filled(value, saved: dict, path: str):
    """"$名前.道" は前の答えの値、"{example_x}" は書き出し先。"""
    if isinstance(value, str) and value.startswith("$"):
        name, *steps = value[1:].split(".")
        found = saved[name]
        for step in steps:
            found = found[int(step)] if isinstance(found, list) else found[step]
        return found
    if isinstance(value, str) and value.startswith("{example_"):
        return path
    if isinstance(value, list):
        return [filled(v, saved, path) for v in value]
    if isinstance(value, dict):
        return {k: filled(v, saved, path) for k, v in value.items()}
    return value


def run_rebuilt(exe, house, folder, limit, full, keep):
    calls = json.loads((ROOT / "tools" / "examples" / f"example_{house}_calls.json").read_text(encoding="utf-8"))
    saved, first = {}, folder / f"{house}_rebuilt_1.sbr"
    with Cli(exe, limit) as cli:
        for n, c in enumerate(calls):
            tool = c["tool"]
            if tool.startswith("ui_") or tool in WINDOW_ONLY or (tool in LOOK_ONLY and not full):
                continue
            what = f"台本の {n} 番 {tool}"
            try:
                args = filled(c.get("args", {}), saved, str(folder / f"{house}_rebuilt.sbr"))
            except (KeyError, IndexError, TypeError) as e:
                raise Refused(f"{what}：前の答えに {e!r} が無い") from None
            # stop_on_error が false の命令も、断られたら落とす。
            answer = cli.call(tool, args, what)
            if c.get("save"):
                saved[c["save"]] = answer
        cli.call("save_copy", {"path": str(first)})
        keep(answers := readings(cli, full, stages_for(full)))
    check_reopened(exe, house, first, first, answers, limit, full)


RUNS = {"saved": run_saved, "rebuilt": run_rebuilt}


# ---- 比べる一覧 ------------------------------------------------------------------------------------------------------

def findings(drawing_set: dict):
    for sheet in drawing_set["sheets"]:
        for f in sheet["findings"]:
            yield sheet["name"], f
    for f in drawing_set["model"]:
        yield "（モデル）", f


def drawing_summary(drawn: dict) -> dict:
    kinds = {"error": Counter(), "warning": Counter()}
    errors = []
    for sheet, f in findings(drawn):
        kinds["error" if f["severity"] == "error" else "warning"][f["kind"]] += 1
        if f["severity"] == "error":
            errors.append(f"{sheet}：{f['kind']}：{f['text']}")
    counted = (sum(kinds["error"].values()), sum(kinds["warning"].values()))
    if counted != (drawn["errors"], drawn["warnings"]):
        raise Refused(f"check_drawing_set：errors・warnings {drawn['errors']}・{drawn['warnings']} が、並んだ物の数 {counted} と違う")
    return {"sheets": len(drawn["sheets"]), "errors": dict(sorted(kinds["error"].items())), "error_texts": sorted(errors),
            "warnings": dict(sorted(kinds["warning"].items()))}


def summary(answers: dict) -> dict:
    """一覧に入れる物（人が読んで差が分かる量に）。"""
    n = answers["n_values"]
    return {
        **(drawing_summary(answers["drawing_set"]) if "drawing_set" in answers else {}),
        "wall_quantity": {f"{r['floor']}{r['direction']}": wall_row(r) for r in answers["wall_quantity"]["rows"]},
        "n_values": {k: n[k] for k in ("status", "evaluated", "not_evaluated", "joints")},
        "permit": {str(s["stage"]): dict(sorted(Counter(r["state"] for r in s["rows"]).items())) for s in answers["permit"]["stages"]},
    }


def wall_row(r: dict) -> str:
    def m(v):
        return "－" if v is None else f"{v:.2f}"
    return f"{r['status']} 存在 {m(r['existing_m'])} 必要 {m(r['required_m'])}"


def compare(house: str, run: str, want: dict, got: dict) -> tuple[list[str], list[str]]:
    """(落とす物, 見せるだけの物)"""
    bad, shown = [], []
    if "errors" not in got:  # 図面一式を読んでいない（組み直した家の、--full でない時）
        want = {**want, "errors": {}, "warnings": {}, "sheets": 0}
        got = {**got, "errors": {}, "warnings": {}, "sheets": 0}
    for kind in sorted(set(want["errors"]) | set(got["errors"])):
        a, b = want["errors"].get(kind, 0), got["errors"].get(kind, 0)
        if b > a:
            bad.append(f"error が増えた：{kind} {a} → {b}")
        elif b < a:
            shown.append(f"error が減った：{kind} {a} → {b}（直しなら --update で一覧を作り直す）")
    new = list((Counter(got.get("error_texts", [])) - Counter(want.get("error_texts", []))).elements())
    if bad:
        bad += [f"　増えた物：{t}" for t in new]
    elif "error_texts" in got and got["errors"]:  # 数は同じか減ったが、別の所の物（1 つ直り 1 つ増えた）
        shown += [f"前に無かった error：{t}" for t in new]
    if want["sheets"] != got["sheets"]:
        shown.append(f"紙の枚数 {want['sheets']} → {got['sheets']}")
    for title, key in (("警告", "warnings"), ("壁量", "wall_quantity"), ("N 値", "n_values")):
        a, b = want[key], got[key]
        shown += [f"{title} {k}：{a.get(k, 0)} → {b.get(k, 0)}" for k in sorted(set(a) | set(b)) if a.get(k) != b.get(k)]
    for stage in sorted(got["permit"], key=int):  # 読んだ段だけ
        a, b = want["permit"].get(stage, {}), got["permit"].get(stage, {})
        shown += [f"工程 {stage} の{k}：{a.get(k, 0)} → {b.get(k, 0)}" for k in sorted(set(a) | set(b)) if a.get(k) != b.get(k)]
    return bad, shown


def write_expected(path: Path, houses: dict):
    text = json.dumps({"about": "例題 8 軒の点検の答え。手で直さない：tools/examples/check_examples.py <sbr_cli> --update（docs/lanes/excheck1.md）",
                       "houses": {h: houses[h] for h in sorted(houses)}}, ensure_ascii=False, indent=1)
    path.write_text(text + "\n", encoding="utf-8", newline="\n")


# ---- 全体 ------------------------------------------------------------------------------------------------------------

def main() -> int:
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8", errors="backslashreplace")
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cli", type=Path, help="sbr_cli の場所")
    ap.add_argument("--only", default=HOUSES, help="家の字（例 e,i）")
    ap.add_argument("--no-rebuild", action="store_true", help="台本から組み直す確かめを流さない")
    ap.add_argument("--full", action="store_true", help="組み直した家と、開き直した物でも、図面一式の点検を読む")
    ap.add_argument("--update", action="store_true", help="比べる一覧を今の答えで書き直す（断られた命令などが有る時は書かない）")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 1, help="同時に流す数")
    ap.add_argument("--limit", type=float, default=240, help="1 つの sbr_cli を止めるまでの秒")
    ap.add_argument("--out", type=Path, help="答えの全部をここに JSON で残す")
    ap.add_argument("--expected", type=Path, default=EXPECTED)
    a = ap.parse_args()
    a.full = a.full or a.update
    exe = a.cli.resolve()
    houses = [h for h in a.only.replace(",", "").lower()]
    if not exe.is_file() or not houses or set(houses) - set(HOUSES):
        ap.error(f"sbr_cli が無いか、家の字が {','.join(HOUSES)} でない")
    if a.out:
        a.out.mkdir(parents=True, exist_ok=True)

    answers, failed, seconds = {}, {}, {}  # (家, saved か rebuilt) ごと
    started = time.monotonic()

    def work(house, run):
        t = time.monotonic()
        try:
            RUNS[run](exe, house, folder, a.limit, a.full, lambda got: answers.__setitem__((house, run), got))
        except Exception as e:  # どんな終わり方でも、ほかの家は流し切る
            failed[house, run] = str(e) if isinstance(e, (Refused, Changed)) else f"{type(e).__name__}: {e}"
        seconds[house, run] = time.monotonic() - t

    with tempfile.TemporaryDirectory(prefix="sbr-examples-") as name, concurrent.futures.ThreadPoolExecutor(max(1, a.jobs)) as pool:
        folder = Path(name)
        runs = [(h, run) for h in houses for run in RUNS if run == "saved" or not (a.no_rebuild or h in NO_SCRIPT)]
        # 長い物から始めると、終わりがそろう。家の大きさは .sbr の大きさで見る。
        runs.sort(key=lambda k: -(ROOT / "examples" / f"example_{k[0]}.sbr").stat().st_size)
        concurrent.futures.wait([pool.submit(work, *k) for k in runs])

    results, bad, shown = {}, {}, {}
    for key, answer in answers.items():
        if a.out:
            (a.out / f"{key[0]}_{key[1]}.json").write_text(json.dumps(answer, ensure_ascii=False, indent=1), encoding="utf-8")
        try:
            results[key] = summary(answer)
        except (Refused, KeyError, TypeError) as e:
            failed[key] = f"答えの形が思った物と違う：{e!r}"

    listed = json.loads(a.expected.read_text(encoding="utf-8"))["houses"] if a.expected.exists() else {}
    if a.update:
        if failed:
            print("一覧は書いていない（下の物を先に直す）")
        else:
            for (house, run), got in results.items():
                listed.setdefault(house, {})[run] = got
            write_expected(a.expected, listed)
            print(f"書いた：{a.expected}")
    for (house, run), got in results.items():
        want = listed.get(house, {}).get(run)
        if want is None:
            bad[house, run] = ["一覧に無い（--update で作る）"]
        else:
            bad[house, run], shown[house, run] = compare(house, run, want, got)

    names = {"saved": ".sbr", "rebuilt": "台本から"}
    lines = ["| 例題 | 見た物 | error | 警告 | 紙 | 秒 | 結果 |", "|---|---|---|---|---|---|---|"]
    for key in sorted(seconds, key=lambda k: (k[0], list(RUNS).index(k[1]))):
        got = results.get(key)
        numbers = [sum(got["errors"].values()), sum(got["warnings"].values()), got["sheets"]] if got and "errors" in got else ["", "", ""]
        ok = "落ちた" if key in failed or bad.get(key) else "変化あり" if shown.get(key) else "同じ"
        lines.append(f"| {key[0].upper()} | {names[key[1]]} | {numbers[0]} | {numbers[1]} | {numbers[2]} | {seconds[key]:.0f} | {ok} |")
    problems = [(k, t) for k, t in failed.items()] + [(k, "\n".join(v)) for k, v in bad.items() if v]
    details = [f"落ちた {k[0].upper()}（{names[k[1]]}）{t}" for k, t in sorted(problems)]
    details += [f"変化（落とさない）{k[0].upper()}（{names[k[1]]}）{t}" for k, v in sorted(shown.items()) for t in v]
    print("\n".join(lines + [""] + details))
    print(f"全部で {time.monotonic() - started:.0f} 秒、落ちた物 {len(problems)}")
    if os.environ.get("GITHUB_ACTIONS"):
        for k, t in sorted(problems):
            text = f"例題 {k[0].upper()}（{names[k[1]]}）{t}".replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")
            print(f"::error::{text}")
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as f:
            f.write("## 例題 8 軒の点検\n\n" + "\n".join(lines) + "\n\n" + "\n".join("- " + d.replace("\n", "<br>") for d in details) + "\n")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
