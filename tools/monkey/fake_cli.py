"""selftest だけが使う、わざと誤る sbr_cli の代わり。bad_* の命令が 1 つずつ決まった誤りをする。見張りと縮め方が働くかを見る。"""
import json
import os
import sys
import time

NAMES = ["undo", "redo", "save", "save_copy", "open", "new_document", "add", "query_objects", "get_levels", "list_materials", "list_openings",
         "bad_crash", "bad_hang", "bad_slow", "bad_refuse", "bad_empty", "bad_undo", "bad_save"]


def main():
    if "--schema" in sys.argv:
        print(json.dumps([{"name": n, "effect": "external_io" if n in ("save", "save_copy", "open", "new_document") else "model_write",
                           "input_schema": {"properties": {}}} for n in NAMES]))
        return
    model, back, forward = {"objects": [], "lost": 0}, [], []
    for line in sys.stdin:
        r = json.loads(line)
        name, args = r["command"], r.get("args", {})
        answer = {"ok": True, "result": {}}
        if name == "undo":
            answer["result"]["undone"] = bool(back)
            if back:
                forward.append(json.dumps(model))
                model = {**json.loads(back.pop()), **({"stuck": 1} if "stuck" in model else {})}
        elif name == "redo":
            if forward:
                back.append(json.dumps(model))
                model = json.loads(forward.pop())
        elif name in ("save", "save_copy"):
            with open(args["path"], "w", encoding="utf-8") as f:
                json.dump({k: v for k, v in model.items() if k != "lost" or name == "save_copy"}, f)
        elif name in ("open", "new_document"):
            model, back, forward = {"objects": [], "lost": 0}, [], []
            if name == "open":
                with open(args["path"], encoding="utf-8") as f:
                    model.update(json.load(f))
        elif name == "query_objects":
            answer["result"]["objects"] = []
        elif name in ("add", "bad_undo", "bad_save"):
            back.append(json.dumps(model))
            forward = []
            model["objects"].append({"n": len(model["objects"])})
            model.update({"bad_undo": {"stuck": 1}, "bad_save": {"lost": 5}}.get(name, {}))
        elif name == "bad_crash":
            os._exit(77)
        elif name == "bad_hang":
            time.sleep(1000)
        elif name == "bad_slow":
            time.sleep(1.5)
        elif name == "bad_refuse":
            model["objects"].append({"n": "残った"})
            answer = {"ok": False, "error": "できません"}
        elif name == "bad_empty":
            answer = {"ok": False, "error": ""}
        print(json.dumps(answer), flush=True)


main()
