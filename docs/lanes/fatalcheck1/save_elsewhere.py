"""AI が別の場所へ save した後、開いている自分のファイルは保存済みの扱いになるか（閉じる時に聞かれるか）。"""
import os, time
from app import App
a = App()
title = lambda: str([w.get("title") for w in a.call("ui_windows")["result"]["windows"]])
mine, other = os.path.join(a.home, "mine.sbr"), os.path.join(a.home, "other.sbr")
box = lambda x: a.call("create_box", origin=[x, 0, 0], width=1000, depth=1000, height=1000)["ok"]
a.call("new_document", discard=True); box(0); print(a.call("save", path=mine)["ok"]); a.call("open", path=mine)
for x in (2000, 4000): box(x)
print("直した後", title(), "mine", os.path.getsize(mine))
print("AI が other.sbr へ save", a.call("save", path=other)); print("窓", title())
a.call("ui_trigger", action="ファイル/終了"); time.sleep(4)
print("終了したか（聞かれずに）", a.p.poll(), "mine", os.path.getsize(mine), "other", os.path.getsize(other))
if a.p.poll() is None: print(title()); a.kill()
