"""書き出した物を切る・化かす・数を変えて読み込ませる（60 件ずつ）：落ちるか。使い方: broken_import.py step（brep iges dae dxf jww も）"""
import os,random,tempfile,time,sys
from mcp import Mcp
random.seed(3); d=tempfile.mkdtemp(prefix="sbr-fc1-")
m=Mcp(); m.must("create_box",origin=[0,0,0],width=1000,depth=800,height=600); m.call("create_cylinder",center=[3000,0,0],radius=300,height=500)
K={"step":("export_step","import_step"),"brep":("export_brep","import_brep"),"iges":("export_iges","import_iges"),"dae":("export_dae","import_dae"),"dxf":("export_drawing","import_dxf"),"jww":("export_drawing","import_jww")}
src={}
for e,(x,_) in K.items():
    p=f"{d}/a.{e}"; kw={"kind":"top"} if x=="export_drawing" else {}
    ok,r=m.call(x,path=p,**kw)
    if not ok:
        ok,r=m.call(x,path=p,kind="plan"); 
    print(e,ok,"" if ok else str(r)[:200])
    if ok and os.path.exists(p): src[e]=open(p,"rb").read()
m.close(); m=Mcp(); m.must("create_box",origin=[0,0,0],width=1,depth=1,height=1)
for e,b in [(k,v) for k,v in src.items() if k==sys.argv[1]]:
    c={"ok":0,"no":0,"crash":0,"slow":0}
    for i in range(60):
        v=bytearray(b); k=i%4
        if k==0: v=v[:random.randrange(len(v))]
        elif k==1:
            for _ in range(random.randint(1,12)): v[random.randrange(len(v))]=random.randrange(256)
        elif k==2:
            a=random.randrange(len(v)); v[a:a]=v[random.randrange(len(v)):][:200]
        else:
            import re
            ns=[x for x in re.finditer(rb"\d+",bytes(v))]
            if ns: q=random.choice(ns); v[q.start():q.end()]=random.choice([b"99999999999",b"-1",b"1e308",b"0"])
        p=f"{d}/b{i}.{e}"; open(p,"wb").write(v); t=time.time()
        try: ok,_=m.call(K[e][1],path=p); c["ok" if ok else "no"]+=1
        except RuntimeError as x:
            c["crash"]+=1; os.system(f"cp {p} {d}/CRASH_{i}.{e}"); print("CRASH",e,i,k,str(x)[:60]); m=Mcp(); m.must("create_box",origin=[0,0,0],width=1,depth=1,height=1)
        if time.time()-t>5: c["slow"]+=1; print("SLOW",e,i,k,round(time.time()-t))
    print(e,len(b),c,flush=True)
print(d)
