# N値：N = A1·B1 − L（最上階・平家）、A1·B1 + A2·B2 − L（2 階建ての 1 階）。国交省 審査マニュアル 正誤表（001845917.pdf、p.101 の式）と北海道の手引き（本文は handcheck2.md）。
import json, os
from spec import H,M,walls
def inpl(pl,x,y):  # 外形の頂点（出隅）か
    return False
def convex(pl,p):
    if p not in pl: return False
    i=pl.index(p); a=pl[i-1]; b=pl[(i+1)%len(pl)]
    return (p[0]-a[0])*(b[1]-p[1])-(p[1]-a[1])*(b[0]-p[0])>0
res={}
for k,h in H.items():
    rate=h["rate"][1]; brace=h["rate"][0].startswith("brace"); wl=walls(h); R={}
    def side(st,p,d):
        lo=hi=0
        for s,dd,c,a,b in wl:
            if s!=st or dd!=d: continue
            q=(p[1],p[0]) if d=="X" else p   # (通り, 位置)
            if q[0]!=c: continue
            if b==q[1]: lo=rate
            if a==q[1]: hi=rate
        return lo,hi
    def A(st,p,d):
        lo,hi=side(st,p,d); a=abs(lo-hi)
        if brace and a:   # 片筋かい：上の端が + の側。左（−側）の壁なら柱頭に付く ＋0.5、右なら柱脚 −0.5
            a+=0.5 if lo else -0.5
        elif brace and lo and hi: a+=0.5
        return a
    pts={(st,)+((c,e) if d=="Y" else (e,c)) for st,d,c,a,b in wl for e in (a,b)}
    f2=h["f2"]; x0,x1=min(p[0] for p in f2),max(p[0] for p in f2); y0,y1=min(p[1] for p in f2),max(p[1] for p in f2)
    for st,x,y in sorted(pts):
        p=(x,y); corner=convex(h["f%d"%st],p); best=None
        for d in "XY":
            a1=A(st,p,d)
            if st==2: n=a1*(.8 if corner else .5)-(.4 if corner else .6)
            else:
                over=x0<=x<=x1 and y0<=y<=y1
                c2=convex(f2,p)
                if over: n=a1*(.8 if corner else .5)+A(2,p,d)*(.8 if c2 else .5)-(1.0 if corner and c2 else 1.6)
                else: n=a1*(.8 if corner else .5)-(.4 if corner else .6)
            if a1 or (st==1 and A(2,p,d)): best=n if best is None else max(best,n)
        R[(st,x,y)]=(round(best,3),corner)
    res[k]=[[*q,v[0]] for q,v in sorted(R.items())]
    if not os.path.exists(f'ans_{k}.json'): continue   # アプリの答え（ans.py）が無ければ手計算だけ
    app=json.load(open(f"ans_{k}.json",encoding="utf-8"))["column_n_values"]
    got={}
    for c in app["columns"]:
        key=(c["storey"],round(c["at"][0]/M,2),round(c["at"][1]/M,2)); got[key]=(c["N"],c["corner"],c)
    bad=0
    for q in sorted(set(R)|set(got)):
        g=got.get(q); r=R.get(q)
        if not g or not r or abs(g[0]-r[0])>.011:
            bad+=1; print(k,q,"手",r,"アプリ",g and g[:2], g and {d:{x:v.get(x) for x in("A1","B1","A2","B2","L","N","correction","correction_upper","wall_left","wall_right")} for d,v in g[2]["directions"].items()})
    print(k,"点",len(R),len(got),"違い",bad)
json.dump(res,open("n.json","w",encoding="utf-8"))
