"""でたらめに操作する試験（docs/lanes/monkeyprep1.md）。最後に 1 回だけ流す。

  monkey.py selftest                      門と囲いが効くかを確かめる（本番の前に必ず。run も初めに自分で流す）
  monkey.py run --minutes 60 --runs 8 --jobs 4 --seed 1 --mode both --out <フォルダー>
  monkey.py replay <見つけた物のフォルダー>   もう一度流す（出れば 1、出なければ 0 で終わる）
  monkey.py report <run の --out>          表を作り直す
"""
import argparse
import concurrent.futures
import glob
import json
import os
import random
import re
import shutil
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

import choose  # noqa: E402
import drive  # noqa: E402
import fence  # noqa: E402
import gate  # noqa: E402
import play  # noqa: E402

STARTS = ["blank", "e", "f", "g", "h", "j", "k", "n"]  # 例題 I は実在の家なので使わない
STEPS = 60        # 区切りまでの操作の数
RESTART_MB = 2500  # 白紙でもこれを超えたら起動し直す（囲いの上限に当たって落ちたのを、アプリの誤りと数えない）
FREE_GB = 4.0     # 空きメモリがこれより少なければ始めない・続けない


def write(path, value):
    with open(path, "w", encoding="utf-8") as f:
        json.dump(value, f, ensure_ascii=False, indent=1)


def read(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def wait_for_memory(say=print):
    waited = 0
    while (fence.free_gb() or 99) < FREE_GB:
        if waited % 300 == 0:
            say(f"空きメモリ {fence.free_gb():.1f} GB：{FREE_GB:.0f} GB になるまで待つ")
        time.sleep(10)
        waited += 10
    return waited


def settings_of(a):
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    programs = os.path.join(out, "bin")
    libs = [l for l in a.libs.split(os.pathsep) if l]
    s = {"cli": drive.copy_program(a.cli, programs), "libs": libs, "platform": a.platform, "memory_gb": a.memory_gb,
         "app": drive.copy_program(a.app, programs) if os.path.exists(a.app) else ""}
    for app in (False, True):
        s["schema_app" if app else "schema"] = drive.read_schema(s["cli"], libs, app, os.path.join(out, "ask"))
    return s


def start_file(name):
    if name == "blank":
        return None
    if name.lower() == "i":
        raise SystemExit("例題 I は実在の家なので使いません")
    return os.path.join(ROOT, "examples", f"example_{name.lower()}.sbr")


# --- 1 本 -----------------------------------------------------------------------------------------------------------------
def one(settings, out, number, seed, mode, start, minutes, shrink_minutes):
    app = mode == "app"
    folder = os.path.join(out, f"run{number:03d}-{mode}-{start}-{seed}")
    os.makedirs(os.path.join(folder, "finds"), exist_ok=True)
    chooser = choose.Chooser(seed, settings["schema_app" if app else "schema"], choose.read_corpus(ROOT), app)
    player = play.Player(settings, os.path.join(folder, "work"), app)
    original = start_file(start)
    begin, seen, kept, segment, kinds, ended = original, {}, [], 0, {}, []
    log = open(os.path.join(folder, "steps.jsonl"), "w", encoding="utf-8")
    traced = open(os.path.join(folder, "memory.jsonl"), "w", encoding="utf-8")  # [区切り, 操作, その後の private MB, heap MB]
    end = time.time() + minutes * 60
    while time.time() < end and segment < 100000:
        end += wait_for_memory()
        segment += 1
        here = os.path.join(folder, "segment.sbr")
        if begin:
            shutil.copyfile(begin, here)
        steps, had = [], len(player.finds)

        def keep():
            for f in player.finds[had + len([k for k in kept if k["segment"] == segment]):]:
                f.update(segment=segment, run=number, seed=seed, mode=mode, start=start)
                kept.append(f)
                seen[f["key"]] = seen.get(f["key"], 0) + 1
                if seen[f["key"]] > 2:
                    continue
                f["folder"] = os.path.join(folder, "finds", f"{len(kept):04d}-{f['kind']}")
                os.makedirs(f["folder"], exist_ok=True)
                if begin:
                    shutil.copyfile(here, os.path.join(f["folder"], "start.sbr"))
                write(os.path.join(f["folder"], "replay.json"), {**f, "blank": not begin, "steps": steps[:]})

        next_begin = None
        try:
            player.begin(here if begin else None)
            look = random.Random(seed * 1000 + segment)
            first = chooser.furnish() if begin is None and chooser.r.random() < 0.7 else []
            for _ in range(STEPS):
                if time.time() > end:
                    break
                if first:
                    step, kind = first.pop(), "始めの物"
                elif app:
                    top = player.program.top()
                    widgets = player.program.widgets(menus=not top)
                    step, kind = chooser.screen(top, widgets, player.program.menu_items, lambda s: allowed(player.program.gate, s)), "画面"
                else:
                    step, kind = chooser.command()
                steps.append(step)
                log.write(json.dumps(step, ensure_ascii=False) + "\n")
                log.flush()
                done = player.do(step, close_look=look.random() < 0.15)
                traced.write(json.dumps([segment, player.label(step), round(player.program.memory_mb(), 1), round(player.program.child.heap_mb() or 0, 2)], ensure_ascii=False) + "\n")
                row = kinds.setdefault(kind, [0, 0, 0])
                row[0 if done else 2 if done is None else 1] += 1
                keep()
            next_begin = player.finish()
            keep()
        except drive.Gone:
            keep()
            player.stop()
        except (RuntimeError, OSError) as e:
            player.found("START", "(始め)", str(e), "")
            keep()
            player.stop()
            if sum(f["kind"] == "START" for f in kept) > 5:
                break
        ended.append([segment, len(steps)])
        if next_begin and chooser.r.random() < 0.7 and os.path.getsize(next_begin) < 40_000_000:
            begin = os.path.join(folder, "next.sbr")
            shutil.copyfile(next_begin, begin)
        else:
            begin = original
        if (fence.free_gb() or 99) < FREE_GB or (player.memory and (player.memory[-1] or 0) > RESTART_MB):
            player.stop()
        if player.program is None:
            player.memory.append(None)
        tidy(os.path.join(folder, "work", "files"))
    player.stop()
    log.close()
    traced.close()
    grown = memory_grows(player.memory)
    if grown:
        kept.append({"kind": "MEMORY", "command": "(全体)", "what": grown, "key": "MEMORY|(全体)|", "run": number, "seed": seed, "mode": mode, "start": start, "segment": 0, "at": 0})
    result = {"run": number, "seed": seed, "mode": mode, "start": start, "steps": sum(n for _, n in ended), "segments": segment, "kinds": kinds,
              "touched": player.touched, "words": player.words, "memory": player.memory, "finds": kept}
    write(os.path.join(folder, "result.json"), result)
    shrink_all(settings, folder, result, shrink_minutes)
    write(os.path.join(folder, "result.json"), result)
    return folder


def allowed(g, step):
    """門が必ず断る項目・物を、選ぶ時から外す（最後に決めるのは送る口の門）。"""
    args = step.get("args", {})
    widget = None
    if str(args.get("widget", "")).startswith("~"):
        kind, text, tip, ref = json.loads(args["widget"][1:].rsplit("#", 1)[0])[:4]
        widget = {"kind": kind, "text": text, "tooltip": tip, "ref": ref}
    try:
        g.screen(step, "", widget, "") if step["command"].startswith("ui_") else g.command(step)
        return True
    except gate.Refused:
        return False


def tidy(files):
    """書き出しがたまり過ぎたら、自分の files/ の中だけを空ける。"""
    paths = [p for p in glob.glob(os.path.join(files, "**"), recursive=True) if os.path.isfile(p)]
    if sum(os.path.getsize(p) for p in paths) > 500_000_000:
        for p in paths:
            if os.path.basename(p) not in ("start.sbr", "again.sbr", "m.sbr"):
                try:
                    os.remove(p)
                except OSError:
                    pass


def memory_grows(readings):
    """白紙に戻した時の MB の列（None は起動し直した所）。1 つの起動の中で、初めの慣れを除き、3 つに分けた真ん中の値が続けて
    増え、合わせて 300 MB を超えたら言う。区切り 20 回より短い列では、慣れと見分けられないので言わない。"""
    lives = [[]]
    for m in readings:
        lives[-1].append(m) if m else lives.append([])
    r = max(lives, key=len)[4:]
    if len(r) < 16:
        return ""
    n = len(r) // 3
    low, mid, high = (sorted(p)[len(p) // 2] for p in (r[:n], r[n:2 * n], r[2 * n:]))
    return f"白紙に戻しても増え続ける：{low} → {mid} → {high} MB（同じ起動での区切り {len(r) + 4} 回）" if high - low > 300 and mid - low > 75 and high - mid > 75 else ""


# --- 縮める ----------------------------------------------------------------------------------------------------------------
def shrink_all(settings, folder, result, minutes):
    began, done = time.time(), {}
    order = {"CRASH": 0, "HANG": 1, "REOPEN": 2, "SAVE": 2, "REFUSED_CHANGED": 3, "UNDO_ALL": 3, "REDO_ALL": 3}
    for f in sorted((f for f in result["finds"] if f.get("folder")), key=lambda f: order.get(f["kind"], 5)):
        if f["key"] in done:
            continue
        left = minutes * 60 - (time.time() - began)
        if left < 20:
            f["shrunk"] = "時間切れ"
            continue
        wait_for_memory()
        done[f["key"]] = True
        r = read(os.path.join(f["folder"], "replay.json"))
        short, state = shrink(settings, f["folder"], r, min(left, 600 if f["kind"] in ("CRASH", "HANG", "REOPEN", "SAVE") else 180))
        r.update(steps=short, shrunk=state)
        write(os.path.join(f["folder"], "replay.json"), r)
        f.update(shrunk=state, left=len(short), last=[s["command"] for s in short][-3:], steps=short if len(json.dumps(short)) < 3000 else [])


def shrink(settings, folder, r, seconds):
    """ddmin。毎回新しいプログラムで流す。"""
    end = time.time() + seconds
    start = None if r["blank"] else os.path.join(folder, "start.sbr")
    turn = [0]

    def fails(steps):
        turn[0] += 1
        finds = play.play(settings, os.path.join(folder, "try"), r["mode"] == "app", start, steps, want={r["key"]})
        return any(f["key"] == r["key"] for f in finds)

    steps = r["steps"]
    if not fails(steps):
        return steps, "もう一度流すと出ない"
    parts = 2
    while len(steps) > 1 and time.time() < end:
        size = max(1, len(steps) // parts)
        for i in range(0, len(steps), size):
            if time.time() > end:
                break
            less = steps[:i] + steps[i + size:]
            if less and fails(less):
                steps, parts = less, max(parts - 1, 2)
                break
        else:
            if size == 1:
                break
            parts = min(len(steps), parts * 2)
    return steps, f"縮めた（{turn[0]} 回流した）" if time.time() < end or len(steps) == 1 else f"途中まで縮めた（{turn[0]} 回流した）"


# --- 表 -------------------------------------------------------------------------------------------------------------------
def bare(text):
    return re.sub(r"(\.\.\.|…|&|▾|▸|\s|[：:]$)", "", text)


def screen_table(touched):
    """screen_commands.tsv の行と、触れた画面の物を字で合わせる。"""
    names = [k.split(" ", 2)[1:] for k in touched if k.startswith("画面 ") and any(h in touched[k] for h in ("できた", "送った"))]
    said = {bare(t) for _, n in names for t in (n, n.split("/")[-1])} - {""}
    tools = {n.replace("_", "") for kind, n in names if kind == "道具"}
    whole = "\n".join(said)
    rows = {"触れた": [], "触れていない": []}
    with open(os.path.join(ROOT, "tests", "data", "screen_commands.tsv"), encoding="utf-8") as f:
        for line in f:
            cells = line.rstrip("\n").split("\t")
            if line.startswith("#") or len(cells) < 3:
                continue
            hit = cells[1] == "tool" and cells[2].lower() in tools
            for text in cells[2].split(" | "):
                one_ = bare(text)
                if "%" in one_:
                    hit = hit or bool(re.search("(?m)^" + ".*".join(re.escape(p) for p in re.split(r"%\d|%n", one_)) + "$", whole)) and len(re.sub(r"%\d|%n", "", one_)) > 1
                else:
                    hit = hit or one_ in said
            rows["触れた" if hit else "触れていない"].append(cells[:3])
    return rows


def report(out):
    results = [read(p) for p in sorted(glob.glob(os.path.join(out, "run*", "result.json")))]
    groups, touched, words = {}, {}, {}
    for r in results:
        words.update(r["words"])
        for k, row in r["touched"].items():
            for how, n in row.items():
                touched.setdefault(k, {})[how] = touched.setdefault(k, {}).get(how, 0) + n
        for f in r["finds"]:
            # 縮めた後の最後の命令まで同じなら同じ原因と見る。
            g = groups.setdefault(f["key"], {"n": 0, "best": f})
            g["n"] += 1
            if f.get("left") and f["left"] < g["best"].get("left", 1e9):
                g["best"] = f
    merged = {}
    for g in groups.values():
        f = g["best"]
        cause = (f["kind"], f["last"][-1] if f.get("last") else f["command"], f["key"].split("|", 2)[2])
        m = merged.setdefault(cause, {"n": 0, "best": f})
        m["n"] += g["n"]
    lines = ["# でたらめに操作する試験の結果", "",
             f"{len(results)} 本、操作 {sum(r['steps'] for r in results)} 回、区切り {sum(r['segments'] for r in results)} 回。", "",
             "| 本 | 画面・命令 | 始まり | 種 | 操作 | できた・断った・門 | 白紙に戻した時のメモリ MB |", "|---|---|---|---|---|---|---|"]
    for r in results:
        kinds = "；".join(f"{k} {'・'.join(map(str, v))}" for k, v in r["kinds"].items())
        m = [x for x in r["memory"] if x]
        lines.append(f"| {r['run']} | {r['mode']} | {r['start']} | {r['seed']} | {r['steps']} | {kinds} | {m[0] if m else '-'} → {m[-1] if m else '-'} |")
    lines += ["", f"## 見つけた物（{len(merged)} 種類）", ""]
    order = ["CRASH", "HANG", "REOPEN", "SAVE", "REFUSED_CHANGED", "UNDO_ALL", "REDO_ALL", "MEMORY", "SLOW", "EMPTY", "ENGLISH", "CLOSE", "START"]
    for (kind, command, _), m in sorted(merged.items(), key=lambda t: (order.index(t[0][0]) if t[0][0] in order else 99, -t[1]["n"])):
        f = m["best"]
        lines += [f"- **{kind}** {command}（{m['n']} 回）：{' '.join(f['what'].split())[:400]}",
                  f"  - もう一度：`monkey.py replay {f.get('folder', '-')}`　{f.get('shrunk', '縮めていない')}、操作 {f.get('left', '-')}"]
    names = {k[3:] for k in touched if k.startswith("命令 ")}
    table = read(os.path.join(out, "commands.json"))
    g = gate.Gate(out, table)
    modes = {r["mode"] for r in results}
    asked = [c["name"] for c in table if c["cli"] or "app" in modes]
    never = [n for n in asked if n not in names]
    only_refused = [n for n in asked if n in names and "できた" not in touched["命令 " + n] and n not in g.out]
    lines += ["", "## 触れた命令・触れていない命令", "",
              f"表の {len(asked)} の命令のうち、送った {len(asked) - len(never)}（1 回でもできた {sum('できた' in touched.get('命令 ' + n, {}) for n in asked)}）。", "",
              "- 送っていない：" + ("、".join(f"{n}{'（門が断る）' if n in g.out else ''}" for n in never) or "無い"),
              "- 送ったが、断られただけ：" + ("、".join(only_refused) or "無い"), "- 門が断る命令：" + "、".join(sorted(g.out))]
    if "app" in modes:
        rows = screen_table(touched)
        total = len(rows["触れた"]) + len(rows["触れていない"])
        lines += ["", "## 触れたボタン・触れていないボタン（tests/data/screen_commands.tsv の行）", "",
                  f"{total} 行のうち、触れた {len(rows['触れた'])}。触れていない行は untouched_screen.tsv。",
                  "同じ字の物は 1 つ触れれば触れたと数える。", ""]
        by = {}
        for state, some in rows.items():
            for file, kind, _ in some:
                by.setdefault(kind, {"触れた": 0, "触れていない": 0})[state] += 1
        lines += ["| 種類 | 触れた | 触れていない |", "|---|---|---|"] + [f"| {k} | {v['触れた']} | {v['触れていない']} |" for k, v in sorted(by.items())]
        with open(os.path.join(out, "untouched_screen.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.writelines("\t".join(c) + "\n" for c in rows["触れていない"])
    lines += ["", f"## 英語だけの断り文（命令の口。{len(words)} 種類）", "", "命令の口の断り文は AI 向けの英語が決まりなので、誤りには数えず english_refusals.tsv に並べるだけ。",
              "画面に出た英語だけの文は、上の ENGLISH に出る。"]
    with open(os.path.join(out, "english_refusals.tsv"), "w", encoding="utf-8", newline="\n") as f:
        f.writelines(k.split("|", 1)[0] + "\t" + " ".join(v.split()) + "\n" for k, v in sorted(words.items()))
    write(os.path.join(out, "touched.json"), touched)
    with open(os.path.join(out, "report.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    return merged


# --- 門と囲いの試験 ----------------------------------------------------------------------------------------------------------
def selftest(settings, out):
    bad = []

    def check(ok, what):
        print(("  よい  " if ok else "  だめ  ") + what)
        if not ok:
            bad.append(what)

    work = os.path.join(os.path.abspath(out), "selftest")
    g = gate.Gate(work, settings["schema_app"])

    def refuses(f):
        try:
            f()
        except gate.Refused:
            return True
        return False

    button = lambda text, **k: {"kind": "button", "text": text, "ref": "#1", **k}
    click = {"command": "ui_click", "args": {"widget": "#1"}}
    for name in ("send_envelope_xml", "send_house_xml", "send_anything_new"):
        check(refuses(lambda: g.command({"command": name, "args": {"confirm": True}})), "命令を断る：" + name)
    check(refuses(lambda: g.command({"command": "batch", "args": {"commands": [{"command": "batch", "args": {"commands": [{"command": "send_house_xml"}]}}]}})), "batch の中の中でも断る")
    for text in ("送る", "国の Web プログラムに送る...", "地図を取る", "地図を見る", "印刷...", "記録のフォルダを開く", "報告用の情報をコピー", "コピー", "MCP 接続設定をコピー", "住所から探す"):
        check(refuses(lambda: g.screen(click, "", button(text), "")), "ボタンを断る：" + text)
    for path in ("ファイル/終了", "AI 連携/外部 AI からの操作を許可", "AI 連携/リモートMCP接続", "ファイル/DWG 変換ソフトの設定", "ファイル/印刷"):
        check(refuses(lambda: g.screen({"command": "ui_trigger", "args": {"action": path}}, "", None, "")), "項目を断る：" + path)
    for key in ("Ctrl+C", "ctrl+v", "Ctrl+X", "Ctrl+P", "Ctrl+Q", "Alt+F4", "Meta+R", "Shift+Insert", "Ctrl+O", "Ctrl+S", "Ctrl+Shift+S"):
        check(refuses(lambda: g.screen({"command": "ui_key", "args": {"key": key}}, "", None, "")), "キーを断る：" + key)
    check(not refuses(lambda: g.screen({"command": "ui_trigger", "args": {"action": "編集/コピー"}}, "", None, "")), "編集/コピー（アプリの中だけ）は通す")
    for path in ("C:/Users/x/Documents/a.sbr", "..\\..\\a.sbr", "\\\\server\\a", "/etc/passwd", "con", "a.dwg", "%APPDATA%/a", "https://example.com/a", "a:b.sbr", ""):
        sent = g.command({"command": "save_copy", "args": {"path": path}})["args"]["path"]
        check(os.path.dirname(os.path.normcase(os.path.abspath(sent))) == os.path.normcase(g.files) and not sent.endswith(".dwg"), f"保存先を files/ に直す：{path!r}")
    check(g.command({"command": "sweep", "args": {"path": "@Curve:1"}})["args"]["path"] == "@Curve:1", "ファイルでない path（スイープの道）は触らない")
    check(refuses(lambda: g.screen(click, "QFileDialog", button("保存"), "C:/Users/x/a.sbr")), "ファイルの窓：名前が外なら保存を押さない")
    check(refuses(lambda: g.screen(click, "QFileDialog", button("Documents"), "")), "ファイルの窓：ほかの場所へ移らない")
    check(not refuses(lambda: g.screen(click, "QFileDialog", button("保存"), g.files + "/a.sbr")), "ファイルの窓：名前が files/ の中なら押す")
    for name, outlet in gate.new_outlets(ROOT):
        check(False, f"src に、門が知らない外への口：{name} の {outlet}（gate.OUTLETS に足す前に、押さない仕組みを確かめる）")
    a, b = (choose.Chooser(7, settings["schema"], choose.read_corpus(ROOT)) for _ in range(2))
    check([a.command() for _ in range(500)] == [b.command() for _ in range(500)], "種が同じなら同じ列（500 個）")
    check(len(a.tools or choose.Chooser(1, settings["schema_app"], []).tools) > 20, "道具の名前が表から読める")

    watchers(check, work)
    fence.open_folder(work)
    outside = os.path.join(os.path.abspath(out), "outside.sbr")
    if fence.WINDOWS:
        p = fence.Fenced(["cmd.exe", "/c", f'echo x> in.txt & echo x> "{outside}"'], work, {}, pipes=True)
        check(p.clipboard_refused(), "囲い：クリップボードの読み書きを Windows が断る")
        for _ in range(100):
            if p.poll() is not None:
                break
            time.sleep(0.1)
        p.stop()
        check(os.path.exists(os.path.join(work, "in.txt")), "囲い：作業フォルダーには書ける")
        check(not os.path.exists(outside), "囲い：外には書けない")
    program = drive.Program(settings, work, False)
    r = program.ask("save_copy", {"path": outside})
    check(r.get("ok") and not os.path.exists(outside) and os.path.exists(os.path.join(program.files, "outside.sbr")), "sbr_cli：外への保存が files/ に入る")
    if fence.WINDOWS:
        r = program._raw({"command": "save_copy", "args": {"path": outside}})
        check(not r.get("ok") and not os.path.exists(outside), "sbr_cli：門を通さなくても、外へは保存できない")
    program.stop()
    print(f"{'全部よい' if not bad else f'だめ {len(bad)}'}")
    return not bad


def watchers(check, work):
    """わざと誤る偽物（fake_cli.py）で、見張る物が全部見つかり、1 つの操作まで縮むか。"""
    fake = [sys.executable, "-I", "-X", "utf8", os.path.join(HERE, "fake_cli.py")]
    table = [{"name": n, "effect": "model_write"} for n in ("add", "undo")] + [{"name": n, "effect": "external_io"} for n in ("save", "save_copy", "open", "new_document")]
    settings = {"cli": fake, "libs": [], "schema": table, "platform": ""}
    was = drive.SILENT_SECONDS, drive.GIVE_UP_SECONDS
    drive.SILENT_SECONDS, drive.GIVE_UP_SECONDS = 1, 4
    try:
        noise = [{"command": "add", "args": {}}] * 5
        check(play.play(settings, os.path.join(work, "fake"), False, None, noise) == [], "見張り：何も悪くなければ何も言わない")
        for bad, kind in (("bad_crash", "CRASH"), ("bad_hang", "HANG"), ("bad_slow", "SLOW"), ("bad_refuse", "REFUSED_CHANGED"), ("bad_empty", "EMPTY"),
                          ("bad_undo", "UNDO_ALL"), ("bad_save", "REOPEN")):
            steps = noise + [{"command": bad, "args": {}}] + noise
            finds = [f for f in play.play(settings, os.path.join(work, "fake"), False, None, steps) if f["kind"] == kind]
            short = shrink(settings, work, {"blank": True, "mode": "cli", "steps": steps, "key": finds[0]["key"]}, 60)[0] if finds else []
            check(short == [{"command": bad, "args": {}}], f"見張り：{kind} を見つけて 1 つに縮める")
    finally:
        drive.SILENT_SECONDS, drive.GIVE_UP_SECONDS = was
    def screen(ok=True, told=0, icon="question", mark="a"):
        """偽の画面：1 回押すと、断り・窓・中身が決まったとおりになる。"""
        class Screen:
            def __init__(self):
                self.gate, self.slow, self.pressed = type("G", (), {"effect": {}}), [], False

            def ask(self, command, args=None):
                if command != "ui_windows":
                    self.pressed = True
                    return {"ok": ok, **({} if ok else {"error": "できません"})}
                return {"ok": True, "result": {"windows": [{"class": "QDialog", "icon": icon}] if self.pressed else [], "refused": {"count": told if self.pressed else 0, "text": "できません"},
                                               **({"model": {"objects": mark if self.pressed else "a"}} if args else {})}}

            def top(self):
                return ""
        player = play.Player(settings, work, True)
        player.program, player.now, player.index, player.step = Screen(), None, None, 0
        player.do({"command": "ui_trigger", "args": {"action": "編集/削除"}})
        return [f["kind"] for f in player.finds]
    for how in ({"ok": False}, {"told": 1}, {"icon": "warning"}):
        check(screen(**how, mark="b") == ["REFUSED_CHANGED"] and screen(**how) == [], f"見張り：画面で断ったのに変わる（{how}）")
    check(screen(mark="b") == [], "見張り：画面で、断っていない変わりは言わない")
    check(memory_grows([50, 60] + [100 + 40 * i for i in range(24)]) and not memory_grows([50, 60] + [400, 420, 410] * 9) and not memory_grows([200, None] * 30), "見張り：メモリが増え続ける時だけ言う")


def main():
    build = os.path.join(ROOT, "build")
    exe = ".exe" if fence.WINDOWS else ""
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", choices=["run", "selftest", "replay", "report"])
    p.add_argument("folder", nargs="?", help="replay・report で見るフォルダー")
    p.add_argument("--minutes", type=float, default=10, help="1 本の長さ（分）")
    p.add_argument("--shrink-minutes", type=float, default=10, help="1 本ごとに、縮めるのに使う長さの上限（分）")
    p.add_argument("--runs", type=int, default=1)
    p.add_argument("--jobs", type=int, default=1, help="並べて流す数")
    p.add_argument("--seed", type=int, default=1, help="1 本目の種。n 本目は seed+n-1")
    p.add_argument("--mode", choices=["cli", "app", "both"], default="cli", help="cli 命令、app 画面、both 交互")
    p.add_argument("--starts", default=",".join(STARTS))
    p.add_argument("--cli", default=os.path.join(build, "tools", "cli", "sbr_cli" + exe))
    p.add_argument("--app", default=os.path.join(build, "src", "app", "SketchBRep" + exe))
    p.add_argument("--libs", default=os.environ.get("SBR_MONKEY_LIBS", ""), help="DLL と Qt のある Library フォルダー（; で区切る）")
    p.add_argument("--platform", default="windows" if fence.WINDOWS else "offscreen",
                   help="windows：人の見ていない別のデスクトップに出す。offscreen：窓を出さない")
    p.add_argument("--memory-gb", type=float, default=6, help="1 つのプログラムに許すメモリ")
    p.add_argument("--out", default=os.path.join(tempfile.gettempdir(), "sbr-monkey-" + time.strftime("%Y%m%d-%H%M%S")))
    a = p.parse_args()
    if a.what == "report":
        report(os.path.abspath(a.folder))
        return 0
    settings = settings_of(a)
    if a.what == "selftest":
        return 0 if selftest(settings, a.out) else 1
    if a.what == "replay":
        r = read(os.path.join(a.folder, "replay.json"))
        start = None if r["blank"] else os.path.join(a.folder, "start.sbr")
        finds = play.play(settings, os.path.join(os.path.abspath(a.out), "replay"), r["mode"] == "app", start, r["steps"])
        for f in finds:
            print(("★ " if f["key"] == r["key"] else "  ") + f["kind"], f["command"], f["what"])
        again = any(f["key"] == r["key"] for f in finds)
        print("また出た" if again else "出なかった")
        return 1 if again else 0
    if not selftest(settings, a.out):
        print("門か囲いが効いていないので、流しません")
        return 2
    out = os.path.abspath(a.out)
    plain_names = {c["name"] for c in settings["schema"]}
    write(os.path.join(out, "commands.json"), [{**c, "cli": c["name"] in plain_names} for c in settings["schema_app"]])
    starts = [s.strip() for s in a.starts.split(",") if s.strip()]
    for s in starts:
        if start_file(s) and not os.path.exists(start_file(s)):
            raise SystemExit("始まりのファイルがありません：" + str(start_file(s)))
    jobs = [(settings, out, n + 1, a.seed + n, ("cli", "app")[n % 2] if a.mode == "both" else a.mode,
             starts[(n // 2 if a.mode == "both" else n) % len(starts)], a.minutes, a.shrink_minutes) for n in range(a.runs)]
    if a.jobs <= 1:
        for j in jobs:
            print("終わった：" + one(*j), flush=True)
    else:
        with concurrent.futures.ProcessPoolExecutor(a.jobs) as pool:
            for f in concurrent.futures.as_completed([pool.submit(one, *j) for j in jobs]):
                try:
                    print("終わった：" + f.result(), flush=True)
                except Exception as e:  # 1 本がだめでも、ほかは続ける
                    print("道具の方の誤り：" + repr(e), flush=True)
    merged = report(out)
    print(f"見つけた物 {len(merged)} 種類：{os.path.join(out, 'report.md')}")
    return 0


if __name__ == "__main__":
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main())
