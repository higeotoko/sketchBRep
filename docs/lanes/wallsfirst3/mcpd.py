"""One sbr_cli --mcp kept alive per house. serve: mcpd.py serve NAME [file]; call: mcpd.py NAME tool '{json}' [--max N]"""
import sys, json, subprocess, socket, os, time
D=os.environ.get("OUT",os.getcwd()); EXE=os.environ.get("SBR","build/tools/cli/sbr_cli")
def serve(name, f=None):
    p=subprocess.Popen([EXE,"--mcp"]+(["--open",f] if f else []),stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=open(f"{D}/{name}.err","w"))
    path=f"{D}/{name}.sock"
    if os.path.exists(path): os.unlink(path)
    s=socket.socket(socket.AF_UNIX); s.bind(path); s.listen(); i=0
    def rpc(m,a):
        nonlocal i; i+=1
        p.stdin.write((json.dumps({"jsonrpc":"2.0","id":i,"method":m,"params":a})+"\n").encode()); p.stdin.flush()
        while True:
            l=p.stdout.readline()
            if not l: return {"error":"server ended"}
            r=json.loads(l)
            if r.get("id")==i: return r
    init=rpc("initialize",{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"w3","version":"1"}})
    json.dump(init,open(f"{D}/init.json","w"),ensure_ascii=False,indent=1)
    while True:
        c,_=s.accept(); b=b""
        with c, c.makefile("rwb") as fh:
            q=json.loads(fh.readline())
            if q["m"]=="quit": p.kill(); return
            r=rpc(q["m"],q["a"]); fh.write((json.dumps(r)+"\n").encode())
def rpc(name,m,a):
    c=socket.socket(socket.AF_UNIX); c.connect(f"{D}/{name}.sock"); fh=c.makefile("rwb"); fh.write((json.dumps({"m":m,"a":a})+"\n").encode()); fh.flush()
    l=fh.readline(); return json.loads(l) if l else None
def call(name,tool,a=None,note=""):
    t=time.time(); r=rpc(name,"tools/call",{"name":tool,"arguments":a or {}}); res=(r or {}).get("result",{})
    if "result" not in (r or {}): res={"isError":True,"content":[{"type":"text","text":json.dumps(r,ensure_ascii=False)}]}
    tx=[x["text"] for x in res.get("content",[]) if x["type"]=="text"]; ok=not res.get("isError")
    with open(f"{D}/{name}.jsonl","a") as g: g.write(json.dumps({"tool":tool,"args":a,"ok":ok,"bytes":sum(len(x.encode()) for x in tx),"s":round(time.time()-t,1),"answer":tx,"note":note},ensure_ascii=False)+"\n")
    return ok,tx,res
if __name__=="__main__":
    if sys.argv[1]=="serve": serve(*sys.argv[2:])
    elif sys.argv[2]=="quit": rpc(sys.argv[1],"quit",{})
    else:
        mx=int(sys.argv[sys.argv.index("--max")+1]) if "--max" in sys.argv else 3000
        a=sys.argv[3] if len(sys.argv)>3 and not sys.argv[3].startswith("--") else "{}"
        a=json.load(open(a[1:])) if a.startswith("@") else json.loads(a)
        ok,tx,_=call(sys.argv[1],sys.argv[2],a); print("OK" if ok else "FAIL",sum(map(len,tx)),"\n".join(tx)[:mx])
