"""未保存の仕事がある画面アプリに、AI の口から open / save を送るとどうなるか。使い方: python3 lose_by_open.py ほかの家.sbr"""
import glob, os, sys, tempfile, time
from app import App
home = tempfile.mkdtemp(prefix="sbr-fc1-")
for org in ("SketchBRep", "sketchbrep"):
    os.makedirs(f"{home}/config/{org}", exist_ok=True)
    open(f"{home}/config/{org}/SketchBRep.conf", "w").write("[autosave]\nminutes=1\n")
a = App(home=home)
count = lambda: len(a.call("list_objects").get("result", {}).get("objects", a.call("list_objects").get("result", [])))
title = lambda: [w for w in str(a.call("ui_windows"))[:400].split("'") if "SketchBRep" in w][:1]
print("窓", str(a.call("ui_windows"))[:300])
a.call("new_document", discard=True)
mine = os.path.join(a.home, "mine.sbr")
print("保存", a.call("save", path=mine))
for i in range(3): r = a.call("create_box", origin=[i * 2000, 0, 0], width=1000, depth=1000, height=1000); 
print("箱", str(r)[:200]); print("物の数（未保存）", count(), title())
print("new_document →", a.call("new_document"))
print("自動保存（1 分）を待つ"); time.sleep(66); print("復旧フォルダ", sorted(os.path.splitext(x)[1] for x in os.listdir(a.recovery)))
print("open →", str(a.call("open", path=sys.argv[1]))[:200])
print("物の数", count(), title()); print("undo →", a.call("undo"))
time.sleep(63); print("次の自動保存の後 復旧フォルダ", os.listdir(a.recovery)); print("mine.sbr", os.path.getsize(mine))
a.kill()
