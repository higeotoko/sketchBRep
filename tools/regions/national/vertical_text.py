import pdfplumber, sys
sys.stdout.reconfigure(encoding="utf-8")
def vtext(path, pages=None):
    out=[]
    with pdfplumber.open(path) as p:
        for i,pg in enumerate(p.pages):
            if pages and i not in pages: continue
            ch=[c for c in pg.chars if c["text"].strip()]
            cols={}
            for c in ch:
                key=round((c["x0"]+c["x1"])/2/4)
                cols.setdefault(key,[]).append(c)
            for k in sorted(cols, reverse=True):
                out.append("".join(c["text"] for c in sorted(cols[k], key=lambda c:c["top"])))
            out.append("<<PAGE %d>>"%(i+1))
    return "\n".join(out)
if __name__=="__main__":
    print(vtext(sys.argv[1]) if len(sys.argv)<3 else vtext(sys.argv[1])[:int(sys.argv[2])])
