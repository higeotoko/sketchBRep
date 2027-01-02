"""続けて直した模型の答えと、同じ物を保存して開き直した答えが同じか（覚えておく答えの消し忘れ）。使い方: stale_answers.py 家.sbr"""
import json, re, sys, tempfile
from mcp import Mcp
ASK = ("check_wall_quantity", "check_structure", "permit_checks", "interior_area_table", "room_opening_inputs", "check_drawing_set", "column_n_values", "check_frame")
m = Mcp(sys.argv[1]); d = tempfile.mkdtemp(prefix="sbr-fc1-")
objs = m.must("list_objects"); objs = objs.get("objects", objs) if isinstance(objs, dict) else objs
kind = lambda o: str(o.get("kind") or o.get("type") or "") + " " + str(o.get("name", ""))
roof = [o["id"] for o in objs if "屋根" in kind(o) or "roof" in kind(o)][:1]; col = [o["id"] for o in objs if "柱" in kind(o) or "column" in kind(o)][:3]; op = [o["id"] for o in objs if "窓" in kind(o) or "window" in kind(o)][:1]; wall = [o["id"] for o in objs if "壁" in kind(o)][:1]
print("物", len(objs), "屋根", roof, "柱", len(col), "窓", op, "壁", wall)
clean = lambda t: re.sub(r'"(revision|sequence|elapsed_ms|expected_revision|generation_ms)": [\d.e+-]+', r'"\1": 0', t)  # 版の番号と時間は違って当たり前
ask = lambda x: {k: clean(json.dumps(x.call(k)[1], ensure_ascii=False, sort_keys=True)) for k in ASK}
half = int(sys.argv[2]) if len(sys.argv) > 2 else 0  # 1・2 に分けて同時に流せる
steps = [("はじめ", None, {}), ("屋根 6 寸", "change_roof", {"id": roof[0], "pitch": 6} if roof else {}), ("柱を消す", "delete", {"ids": col[:1]}), ("元に戻す", "undo", {}),
         ("動かす", "move", {"ids": col[1:2], "vector": [100, 0, 0]}), ("壁を消す", "delete", {"ids": wall}), ("元に戻す2", "undo", {}), ("やり直す", "redo", {})]
steps = steps[:4] if half == 1 else steps[:1] + steps[4:] if half == 2 else steps
for n, (w, c, a) in enumerate(steps):
    ask(m); r = m.call(c, **a) if c else (True, ""); live = ask(m); p = f"{d}/{n}.sbr"; m.must("save_copy", path=p)
    f = Mcp(p); again = ask(f); f.close(); bad = [k for k in ASK if live[k] != again[k]]
    print(w, "成功" if r[0] else "断り " + str(r[1])[:120], "違い", bad)
    for k in bad[:2]:
        i = next((i for i, (x, y) in enumerate(zip(live[k], again[k])) if x != y), 0); print("   続き", live[k][max(0, i-80):i+120]); print("   開直", again[k][max(0, i-80):i+120])
