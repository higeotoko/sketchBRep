# An independent reader (standard library only) of R12 DXF and of the JWW entity list.
import struct,math,json
ACI={1:(255,0,0),2:(255,255,0),3:(0,255,0),4:(0,255,255),5:(0,0,255),6:(255,0,255),7:(0,0,0),8:(128,128,128),9:(192,192,192)}  # printed
def jww_colors(b):
    "a JWW's line colours as printed: number -> ((r, g, b), width in mm); 1-9 the standard's, 100 on the extended ones"
    rgb=lambda v:(v&255,v>>8&255,v>>16&255)
    at=b.find(struct.pack("<IIII",2576980377,4,1,5))-160; out={}
    for n in range(10): c,w,_=struct.unpack_from("<IId",b,at+16*n); out[n]=(rgb(c),w/100)
    p=b.find(b"\x05black")
    for n in range(1,257):
        p+=1+b[p]; c,w,_=struct.unpack_from("<IId",b,p); p+=16; out[100+n]=(rgb(c),w/100)
    return out
from collections import Counter,defaultdict
def dxf(path):
    raw=open(path,"rb").read().split(b"\n"); raw=[r.rstrip(b"\r") for r in raw]
    g=[(int(raw[i]),raw[i+1].decode("cp932")) for i in range(0,len(raw)-1,2)]
    head={};layers={};ltypes={};styles={};ents=[];sec=None;i=0
    def rec(i):
        j=i+1
        while j<len(g) and g[j][0]!=0: j+=1
        return g[i+1:j],j
    while i<len(g):
        c,v=g[i]
        if c!=0: i+=1; continue
        body,j=rec(i)
        if v=="SECTION":
            sec=body[0][1]
            if sec=="HEADER":
                key=None
                for c2,v2 in body[1:]:
                    if c2==9: key=v2; head[key]={}
                    else: head[key][c2]=v2
        elif sec=="TABLES":
            d=defaultdict(list)
            for c2,v2 in body: d[c2].append(v2)
            if v=="LAYER": layers[d[2][0]]=(int(d[62][0]),d[6][0])
            if v=="LTYPE": ltypes[d[2][0]]=[float(x) for x in d[49]]
            if v=="STYLE": styles[d[2][0]]=(d[3][0],d[4][0])
        elif sec=="ENTITIES" and v not in("ENDSEC","EOF"):
            d={}
            for c2,v2 in body: d.setdefault(c2,v2)
            if v=="VERTEX": ents[-1][2].append((float(d[10]),float(d[20])))
            elif v!="SEQEND": ents.append((v,d,[]))
        i=j
    return dict(head=head,layers=layers,ltypes=ltypes,styles=styles,ents=ents)
def jww(path):
    b=open(path,"rb").read(); assert b[:8]==b"JwwData."; ver=struct.unpack_from("<I",b,8)[0]
    at=min(x for x in (b.find(b"\xff\xff"+struct.pack("<HH",ver,len(n))+n) for n in(b"CDataSen",b"CDataEnko",b"CDataMoji",b"CDataSolid",b"CDataTen")) if x>0)
    n=struct.unpack_from("<H",b,at-2)[0]; p=at
    if n==0xffff or True:
        if struct.unpack_from("<H",b,at-6)[0]==0xffff: n=struct.unpack_from("<I",b,at-4)[0]
    cls={};m=1;out=[]
    def s(p):
        l=b[p];p+=1
        if l==255: l=struct.unpack_from("<H",b,p)[0];p+=2
        return b[p:p+l].decode("cp932"),p+l
    for _ in range(n):
        t=struct.unpack_from("<H",b,p)[0];p+=2
        if t==0xffff:
            l=struct.unpack_from("<H",b,p+2)[0]; name=b[p+4:p+4+l].decode(); p+=4+l; cls[m]=name; m+=2
        elif t==0x7fff:
            name=cls[struct.unpack_from("<I",b,p)[0]&0x7fffffff];p+=4;m+=1
        else: name=cls[t&0x7fff];m+=1
        attr=struct.unpack_from("<IBHHHHH",b,p);p+=15
        def f(k):
            nonlocal p
            v=struct.unpack_from("<%dd"%k,b,p);p+=8*k;return v
        if name=="CDataSen": out.append(("LINE",attr,f(4)))
        elif name=="CDataEnko": v=f(7);p+=4;out.append(("ARC",attr,v))
        elif name=="CDataMoji":
            v=f(4);p+=4;v+=f(4);font,p=s(p);tx,p=s(p);out.append(("TEXT",attr,v+(tx,font)))
        elif name=="CDataSolid":
            v=f(8)
            if attr[2]==10:p+=4
            out.append(("SOLID",attr,v))
        else: raise SystemExit("class "+name)
    return dict(version=ver,ents=out,colors=jww_colors(b))
def lines(d,scale,w,h,colors=False):
    "DXF as line segments, arcs, solids and texts in paper mm from the centre"
    P=lambda x,y:(x/scale-w/2,y/scale-h/2)
    L=[];A=[];S=[];T=[]
    for v,e,pts in d["ents"]:
        n=len(L); color=int(e[62]) if 62 in e else None
        F=lambda c:float(e.get(c,0))
        if v=="LINE": L.append(P(F(10),F(20))+P(F(11),F(21)))
        elif v=="POLYLINE":
            q=[P(*x) for x in pts]
            if int(e.get(70,0))&1 and len(q)>2:q.append(q[0])
            L+= [a+b for a,b in zip(q,q[1:])]
        elif v=="CIRCLE": A.append(P(F(10),F(20))+(F(40)/scale,360.0))
        elif v=="ARC": A.append(P(F(10),F(20))+(F(40)/scale,(F(51)-F(50))%360 or 360.0))
        elif v=="SOLID": S.append(P(F(10),F(20))+P(F(11),F(21))+P(F(12),F(22)))
        elif v=="TEXT": T.append((e[1],F(40)/scale,F(50),int(e.get(72,0)),int(e.get(73,0)))+P(F(10),F(20)))
        else: raise SystemExit("entity "+v)
        if colors: L[n:]=[(q,color) for q in L[n:]]
    return L,A,S,T
