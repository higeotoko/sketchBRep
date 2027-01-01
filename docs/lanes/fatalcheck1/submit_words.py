"""提出用の紙（purpose submit）と全部の紙（all）の文字を比べる：提出用で消える但し書き。使い方: submit_words.py 家.sbr"""
import glob, os, re, sys, tempfile, time
from mcp import Mcp
WORDS = ["判定ではありません", "照査は行っていません", "概略検討用", "適合の判断ではありません", "安全を確かめたものではありません", "判定・保証しません",
         "最新の基準を確認", "未評価", "参考値内", "範囲内", "未入力", "要確認", "未完", "適合", "満たす", "SketchBRep", "概算"]
m = Mcp(sys.argv[1]); texts = {}
for p in ("all", "submit"):
    d = tempfile.mkdtemp(prefix=f"sbr-fc1-{p}-"); t = time.time(); r = m.must("export_drawing_set", folder=d, purpose=p)
    lines = []
    for f in sorted(glob.glob(d + "/*.dxf")):
        raw = open(f, "rb").read()
        try: s = raw.decode("utf-8")
        except UnicodeDecodeError: s = raw.decode("cp932", "replace")
        s = re.sub(r"\\U\+([0-9A-Fa-f]{4})", lambda k: chr(int(k[1], 16)), s).replace("\r", "").split("\n")
        lines += [(os.path.basename(f), v) for c, v in zip(s[0::2], s[1::2]) if c.strip() in ("1", "3")]
    texts[p] = lines; print(p, d, "枚", len(glob.glob(d + "/*.dxf")), f"{time.time()-t:.0f} 秒", "unfinished", r.get("unfinished"))
for w in WORDS: print(w, {p: sum(w in v for _, v in l) for p, l in texts.items()})
have = {v for _, v in texts["submit"]}
for f, v in texts["all"]:
    if v not in have and any(w in v for w in WORDS[:8]): print("消えた:", f, v[:140])
print("--- 表紙など提出用に残る断り")
for f, v in texts["submit"]:
    if re.search("確認してください|建築士|責任|照査|参考|ソフト", v): print(f, v[:140])
