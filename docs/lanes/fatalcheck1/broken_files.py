"""保存のこわれ方：新しい版の入れ子の項目、途中で殺す、容量不足、切れたファイル、壊した値。python3 broken_files.py 家.sbr（root で。tmpfs を 1 つ作る）"""
import copy, glob, json, os, random, signal, subprocess, sys, tempfile, time
from mcp import Mcp, CLI
src = sys.argv[1]; T = tempfile.mkdtemp(prefix="fc1-"); text = open(src, encoding="utf-8").read(); d = json.loads(text)
# 1. 新しい版が足した（この版の知らない）項目：上の段・物の中・設定の中
n = copy.deepcopy(d); n["futureTop"] = {"a": 1}; n["objects"][5]["futureInObject"] = "x"; n["siteBoundary"]["futureInSite"] = "y"
n["levels"][0]["futureInLevel"] = "z"
p = f"{T}/new.sbr"; json.dump(n, open(p, "w"), ensure_ascii=False)
m = Mcp(p); ok, r = m.call("open", path=p); print("1 開いた時の注意", r.get("warnings")); m.must("save", path=p, overwrite=True); m.close()
after = open(p, encoding="utf-8").read(); print("  保存後に残る:", {k: k in after for k in ("futureTop", "futureInObject", "futureInSite", "futureInLevel")})
# 2. 保存の途中で殺す
bad = 0; N = 25
for i in range(N):
    q = f"{T}/k.sbr"; open(q, "w", encoding="utf-8").write(text)
    m = Mcp(q); m.must("create_box", origin=[0, 0, 0], width=10, depth=10, height=10)
    m.p.stdin.write(json.dumps({"jsonrpc": "2.0", "id": 9, "method": "tools/call", "params": {"name": "save", "arguments": {"path": q}}}) + "\n"); m.p.stdin.flush()
    time.sleep(random.uniform(0.0, 0.25)); m.p.kill(); m.p.wait()
    try: json.loads(open(q, encoding="utf-8").read())
    except Exception: bad += 1
print(f"2 保存中に {N} 回殺した：こわれた元ファイル", bad, "残った半端な物", len(glob.glob(T + "/k.sbr.*tmp*")))
# 3. 容量不足
fs = f"{T}/small"; os.mkdir(fs); size = os.path.getsize(src)
if subprocess.call(["mount", "-t", "tmpfs", "-o", f"size={int(size * 1.5)}", "tmpfs", fs]) == 0:
    q = f"{fs}/a.sbr"; open(q, "w", encoding="utf-8").write(text); m = Mcp(q); m.must("create_box", origin=[0, 0, 0], width=10, depth=10, height=10)
    print("3 容量不足の保存", m.call("save", path=q), "元のまま", open(q, encoding="utf-8").read() == text, os.listdir(fs)); m.close(); subprocess.call(["umount", fs])
# 4. 切れた・化けたファイル
res = {}
random.seed(1)
def tryopen(s, tag):
    q = f"{T}/b.sbr"; open(q, "w", encoding="utf-8").write(s)
    x = subprocess.run([CLI, "--open", q, "/dev/null"], capture_output=True, timeout=60); res.setdefault((tag, x.returncode), 0); res[(tag, x.returncode)] += 1
for i in range(8): tryopen(text[:random.randrange(len(text))], "切れた")
for i in range(25):
    c = copy.deepcopy(d); o = random.choice(c["objects"]); k = random.choice(list(o)); o[k] = random.choice([None, -1, "x", [], {}, 1e308]); tryopen(json.dumps(c), "値を化かす")
print("4 終わりの番号（負は落ちた）", res)
