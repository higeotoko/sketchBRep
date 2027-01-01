import sys,json,mcpd
P=910
DRY=dict(floor="複合フローリング t12", wall="ビニルクロス", ceiling="ビニルクロス", ceiling_height=2400, skirting="木製巾木 H60")
WET=dict(DRY, floor="クッションフロア"); TILE=dict(DRY, floor="磁器質タイル")
BATH=dict(floor="ユニットバス", wall="ユニットバス", ceiling="ユニットバス", ceiling_height=2100, skirting="なし")
LIVE,NONE=dict(kind="dwelling",ventilation="window"),dict(kind="none")
def room(n,r,use,f=DRY,l=NONE):
    r=[[v*P for v in x] for x in r]; return dict(name=n,use=use,finish=f,daylight=l,**({"rect":r[0]} if len(r)==1 else {"rects":r}))
class H:
    def __init__(s,n): s.n=n; s.count=0
    def __call__(s,t,show=400,note="",**a):
        ok,tx,_=mcpd.call(s.n,t,a,note); s.count+=1
        print(("ok  " if ok else "FAIL"),t,sum(map(len,tx)),("" if ok and not show else tx[0][:show if ok else 1500]),*[x[:300] for x in tx[1:]])
        try: return json.loads(tx[0]) if ok else None
        except ValueError: return None
    def twice(s,t,show=400,**a):
        r=s(t,show,**a)
        if r and "apply" in r: return s(t,show,**a,**r["apply"])
        return r
