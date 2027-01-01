"""壁だけの家から（直す前の道）。run1.py NAME BIN STEPS"""
import sys,subprocess,mcpd
from conf import *; import kit,late,rlib
class A(rlib.H):
    def __init__(s,n): super().__init__(n); from pathlib import Path; s.dir=Path(mcpd.D); s.name=n; s.fails=[]
    def __call__(s,t,show=0,_may_fail=False,**a):
        r=super().__call__(t,show,**a)
        if r is None: s.fails.append(t); r={} 
        return r
pt=lambda l:[[x*P,y*P] for x,y in l]
def shell(h,c):
    for lv,rooms in zip(("1FL","2FL"),c["rooms"]): h("layout_storey",level=lv,rooms=rooms)
    hosts=h("list_openings",brief=True)["hosts"]
    h("batch",brief=True,commands=[dict(command="set_opening_no_fitting",args=dict(host=x["host"],no_fitting=True,openings=[o["index"]])) for x in hosts for o in x["openings"] if not o.get("fitting")])
    h("create_slab",outline=pt(c["foot"][0]),top=600,thickness=24); h("create_slab",outline=pt(c["foot"][1]),top=3450,thickness=24)
    s=dict(c["stair"]); s["path"]=pt(s["path"]); s=h("create_stair",base=600,top=3450,width=750,handrail="right",open_floor=True,**s); print("stair",s.get("why_not_ok"),s.get("going_min"))
    rs=[h("create_roof",outline=pt(c["foot"][1]),height=6150,**c["roof"])["id"]]
    for o,f in c["sheds"]: rs.append(h("create_roof",outline=pt(o),kind="shed",fall=f,height=3450,pitch=2,eave=450,gable_eave=300,wall_sides="auto")["id"])
    h("set_roof_type",ids=rs,type="metal_standing_seam")
    for r in rs:
        f=h("fit_walls_to_roof",roof=r)
        for l in f.get("left",[]): print("   left",json.dumps(l,ensure_ascii=False)[:400])
        for l in f.get("left",[])[:1]:
            # 断られたら（窓が分ける点にある）、断りの言葉どおり窓を寄せてからもう一度（架空の人が「寄せてよい」と答えた、とする）
            if not h("fit_walls_to_roof",roof=r,split=True) and c.get("nudge"): mv=c["nudge"].pop(0); w=next(x for x in f["left"] if [round(v) for v in x["at"][0]]==mv["at"]); h("move_opening",host=w["wall"],opening=mv["opening"],by=mv["by"]); h("fit_walls_to_roof",roof=r,split=True)
    h("make_ceilings")
def frame(h,c):
    c["frame"]=dict(roof="gable",roof_pitch=4,**({"ridge_axis":"x"} if False else {})); c["stair_"]=1
    kit.frame(h,{**c,"_keep":c})
STEPS=dict(site=kit.site,shell=shell,frame=frame,equip=late.equipment,mat=late.materials,out=late.outside,look=late.look,sheets=late.sheets)
if __name__=="__main__":
    n=sys.argv[1]; c=CONF[n[0]]; c['roof_frame']=dict(value=5000,source='架空の設計者の答え') if n[0]=='l' else None
    if n[0]=='c': c['stock']=7000
    if n=='l': c['nudge']=[dict(at=[8190,0],opening=3,by=[-910,0,0]),dict(at=[5460,8190],opening=2,by=[0,-455,0])]
    c["_windows"]=late.hosts_with_openings; h=A(n)
    for s in sys.argv[2:]:
        a=h.count; STEPS[s](h,c); print("==",n,s,h.count-a,"calls","fails",h.fails)
