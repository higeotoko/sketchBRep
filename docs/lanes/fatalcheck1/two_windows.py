"""画面：自動保存の後に落とす→次の起動で復旧が出るか。同じファイルを 2 つの窓で開いて両方保存。python3 two_windows.py 家.sbr"""
import os, shutil, sys, tempfile, time
from app import App
home = tempfile.mkdtemp(prefix="sbr-fc1-"); os.makedirs(home + "/config/SketchBRep"); open(home + "/config/SketchBRep/SketchBRep.conf", "w").write("[autosave]\nminutes=1\n")
f = home + "/a.sbr"; shutil.copy(sys.argv[1], f)
wins = lambda a: [(w.get("title"), str(w.get("text", ""))[:80]) for w in a.call("ui_windows")["result"]["windows"]]
box = lambda a, x: a.call("create_box", origin=[x, 0, 9000], width=100, depth=100, height=100)["ok"]
a = App(f, home=home); b = App(f, home=tempfile.mkdtemp(prefix="sbr-fc1-"))
time.sleep(2); print("2 窓", wins(a), wins(b)); box(a, 0); box(b, 1)
print("A の保存", a.call("save", path=f)["ok"]); b.call("ui_trigger", action="ファイル/保存"); time.sleep(3); print("B の保存の窓", wins(b)); b.kill()
box(a, 5); time.sleep(64); print("復旧", os.listdir(a.recovery)); a.kill()
c = App(f, home=home); time.sleep(2); print("落ちた後の起動", wins(c)); c.kill()
