"""同じ操作だけを繰り返して、1 回あたり何 KB 残るかを量る（docs/lanes/memgrow1.md）。

  grow.py --app … --cli … --libs … --out … [--start e] [--times 60] [--only 名前,名前]

操作ごとに新しいアプリを、monkey と同じ門と囲いの中（別のデスクトップ）で動かす。初めの 5 回は慣れとして数えない。
「5〜20 回」と「20〜60 回」の 1 回あたりを並べる：後の方が小さければ途中で止まる増え方、同じなら増え続ける。
"""
import argparse
import json
import os
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import drive  # noqa: E402
import monkey  # noqa: E402

WINDOWS = {"計画概要": "申請/計画概要の項目", "構造材料": "申請/構造・材料の入力（材料・内装・地盤・構造と防火の仕様・金物・鋼製束・荷重・梁の材）",
           "外皮": "省エネ/外皮の入力表", "一次エネ": "省エネ/一次エネの設備と計算（Web プログラム）", "束石": "ツール/基礎/束石・独立基礎計画（床束・柱から）",
           "架構": "ツール/木造/木造架構を作成・作り直し", "図面一式": "ファイル/図面一式", "レベル": "ツール/通り芯・レベル/レベル（GL・FL）を編集"}


def wait_close(p, seconds=30):
    """窓が開くのを待ち、やめて、閉じるのを待つ。"""
    end = time.time() + seconds
    while not p.top():
        if time.time() > end:
            raise RuntimeError("窓が開かない")
        time.sleep(0.02)
    while p.top() and time.time() < end:
        p.ask("ui_key", {"key": "Escape"})
        time.sleep(0.02)
    if p.top():
        raise RuntimeError("窓が閉じない")


def ok(r):
    if not r.get("ok"):
        raise RuntimeError(str(r)[:300])
    return r.get("result")


def actions(p):
    box = {"width": 1000, "depth": 1000, "height": 500, "origin": [0, 0, 0]}
    wall = {"height": 2800, "points": [[-9000, 0], [-5000, 0]], "thickness": 120}
    ids = [o["id"] for o in ok(p.ask("query_objects", {"fields": ["id"], "limit": 1000}))["objects"]]

    def open_blank():
        ok(p.ask("open", {"path": "start.sbr", "discard": True}))
        ok(p.ask("new_document", {"discard": True}))

    def blank():
        ok(p.ask("new_document", {"discard": True}))

    def add(command, args):
        def run():
            ok(p.ask(command, args))
            ok(p.ask("undo"))
        return run

    def keep():
        ok(p.ask("create_box", box))

    def select():
        if ids:
            ok(p.ask("select", {"ids": ids[:200]}))
        ok(p.ask("select", {"ids": []}))

    def orbit():
        ok(p.ask("ui_view_drag", {"from": [0, 0, 0], "to": [3000, 2000, 0], "button": "middle"}))

    def view():
        for v in ("top", "front", "iso"):
            ok(p.ask("set_view", {"view": v}))

    def window(item):
        def run():
            ok(p.ask("ui_trigger", {"action": item}))
            wait_close(p)
        return run

    out = {"何もしない": p.windows, "白紙": blank, "開く→白紙": open_blank, "箱を足す→戻す": add("create_box", box), "壁を足す→戻す": add("create_wall", wall),
           "箱を足す（戻さない）": keep, "選ぶ→外す": select, "3D を回す": orbit, "向きを変える": view,
           "図面一式の下見（命令）": lambda: ok(p.ask("render_drawing_set", {"brief": True}))}
    out.update({"窓：" + k: window(v) for k, v in WINDOWS.items()})
    return out


def reading(p):
    """(private MB, heap で使っている MB か None)"""
    time.sleep(0.3)
    p.windows()
    heap = p.child.heap_mb()
    return round(p.memory_mb(), 2), None if heap is None else round(heap, 2)


def measure(settings, out, start, name, times):
    p = drive.Program(settings, os.path.join(out, "grow"), True)
    try:
        here = os.path.join(p.files, "start.sbr")
        source = monkey.start_file(start)
        if source:
            with open(source, "rb") as a, open(here, "wb") as b:
                b.write(a.read())
            ok(p.ask("open", {"path": "start.sbr", "discard": True}))
        else:
            ok(p.ask("save_copy", {"path": "start.sbr", "replace": True}))
        run, marks, seen = actions(p)[name], sorted({5, 20, times} | set(range(20, times, 10))), {}
        for n in range(1, times + 1):
            run()
            if n % (5 if source else 1) == 0:
                ok(p.ask("ui_capture"))  # 人の見ていないデスクトップでは窓を描かないので、絵を撮って本当に描かせる
            if n in marks:
                seen[n] = reading(p)
        return seen
    finally:
        p.stop()


def per(seen, a, b, which):
    if seen[a][which] is None:
        return None
    return round((seen[b][which] - seen[a][which]) * 1024 / (b - a))


def main():
    q = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    q.add_argument("--cli", required=True)
    q.add_argument("--app", required=True)
    q.add_argument("--libs", default=os.environ.get("SBR_MONKEY_LIBS", ""))
    q.add_argument("--platform", default="windows" if os.name == "nt" else "offscreen")
    q.add_argument("--memory-gb", type=float, default=6)
    q.add_argument("--start", default="e")
    q.add_argument("--times", type=int, default=60)
    q.add_argument("--only", default="")
    q.add_argument("--out", default=os.path.join(tempfile.gettempdir(), "sbr-grow"))
    a = q.parse_args()
    settings = monkey.settings_of(a)
    names = ["何もしない", "白紙", "開く→白紙", "箱を足す→戻す", "壁を足す→戻す", "箱を足す（戻さない）", "選ぶ→外す", "3D を回す", "向きを変える",
             "図面一式の下見（命令）"] + ["窓：" + k for k in WINDOWS]
    if a.only:
        names = [n for n in names if any(w in n for w in a.only.split(","))]
    print("| 操作 | 始まり | private KB/回 5〜20 | 20〜%d | heap KB/回 5〜20 | 20〜%d | private MB の列 | heap MB の列 |" % (a.times, a.times), flush=True)
    for name in names:
        monkey.wait_for_memory()
        try:
            s = measure(settings, a.out, a.start, name, a.times)
            print(f"| {name} | {a.start} | {per(s, 5, 20, 0)} | {per(s, 20, a.times, 0)} | {per(s, 5, 20, 1)} | {per(s, 20, a.times, 1)} | "
                  + json.dumps([v[0] for v in s.values()]) + " | " + json.dumps([v[1] for v in s.values()]) + " |", flush=True)
        except (RuntimeError, drive.Gone, KeyError) as e:
            print(f"| {name} | {a.start} | できない：{e} |", flush=True)
    return 0


if __name__ == "__main__":
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main())
