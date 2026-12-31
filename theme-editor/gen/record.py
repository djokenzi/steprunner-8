"""Which drawing makes each of the skin's files? Runs the theme drawing with marked colours, records every call, and matches files by picture."""
import sys,os,json,re,hashlib,collections
sys.path.insert(0,os.path.join(os.environ["SR8_REPO"],"skin/themes"))
import themes as T
from PIL import Image
W=os.environ["SR8_WORK"]+"/"; THA=lambda n:[x+n for x in(W+"th/a/",W+"th/b/") if os.path.isdir(x+n)][0]; WK=lambda n:THA(n).replace("/"+n,"/work/"+n)
roles="a e t u g c grey ink dim".split()
s=T.Theme("Nightlight"); s.white=False
magic={r:(10+i*20,200-i*13,77+i) for i,r in enumerate(roles)}
for r,v in magic.items(): setattr(s,r,v)
back={v:k for k,v in magic.items()}; rec={}
def tag(im,*a): im.info["rec"]=json.dumps(a); return im
def role(c):
    c=tuple(c); return back.get(c) or {T.DIM:"dimgrey",(40,70,40):"dimu"}.get(c) or "?%s"%(c,)
o={k:getattr(T.Theme,k) for k in("btn","seg","segm","pad","cell","patcell","tile")}
s.btn=lambda text,col,pressed,ink=None,BTN_W=132,BTN_H=39,size=15: tag(o["btn"](s,text,col,pressed,ink,BTN_W,BTN_H,size),"btn",text,role(col),int(bool(pressed)),BTN_W,BTN_H,size)
s.seg=lambda on,text="STEP EDIT",BW=144: tag(o["seg"](s,on,text,BW),"seg",text,int(bool(on)),BW)
s.segm=lambda on,text,BW: tag(o["segm"](s,on,text,BW),"segm",text,int(bool(on)),BW)
s.cell=lambda st: tag(o["cell"](s,st),"cell",st)
s.patcell=lambda f,b,k,ink: tag(o["patcell"](s,f,b,k,ink),"pat",k,T.PATSTATE[(tuple(f),tuple(b) if b else None)])
s.tile=lambda st: tag(o["tile"](s,st),"tile",st)
save=Image.Image.save
def pad(text,fill_on,on,name,size=22): rec["%s.png"%name]=["pad",text,role(fill_on),int(on),size]; o["pad"](s,text,fill_on,on,name,size)
s.pad=pad
def sv(im,f,*a,**k):
    n=os.path.basename(str(f)); 
    if n not in rec: rec[n]=json.loads(im.info["rec"]) if "rec" in im.info else ["raw"]
    k.pop("pnginfo",None); im=im.copy(); im.info={}; save(im,f,*a,**k)
Image.Image.save=sv
s.knobs=lambda p:None; s.background=lambda p:None
os.makedirs("/tmp/recw",exist_ok=True); T.images(s,"/tmp/recw",os.environ["MPC_VST"]); Image.Image.save=save
print(collections.Counter(v[0] for v in rec.values())); print([k for k,v in rec.items() if v[0]=="raw"][:80])
N=["Nightlight","Rack","Daylight","Walnut","Glass"]

import numpy as np
json.dump(rec,open("rec.json","w"))
TU={n:json.load(open(THA(n)+"/Plugin Skins/TUI.json")) for n in N}
def flat(x,p=()):
    if isinstance(x,dict):
        for k,v in x.items(): yield from flat(v,p+(k,))
    elif isinstance(x,list):
        for i,v in enumerate(x): yield from flat(v,p+(i,))
    else: yield p,x
F={n:dict(flat(TU[n])) for n in N}
C={}
def pm(f):
    if f not in C: a=np.asarray(Image.open(f).convert("RGBA")).astype(np.float32); a=a.copy(); a[...,:3]*=a[...,3:]/255; C[f]=a
    return C[f]
size={}
for f in rec:
    p=WK("Nightlight")+"/images/"+f
    if os.path.exists(p): size.setdefault(Image.open(p).size,[]).append(f)
res={}; bad=[]
for k,v in F["Nightlight"].items():
    if isinstance(v,str) and v.endswith(".png") and v not in res and v.startswith("sh_btn"):
        q=[THA(n)+"/Plugin Skins/"+F[n][k] for n in N]; best=[]
        for f in size.get(Image.open(q[0]).size,[]): best.append((sum(float(np.abs(pm(a)-pm(WK(n)+"/images/"+f)).mean()) for a,n in zip(q,N)),f))
        best.sort(); res[v]=[best[0][1],rec[best[0][1]],round(best[0][0],3)] if best else None
        if not best or best[0][0]>1: bad.append((v,best[:2]))
json.dump(res,open("match.json","w"),indent=0); print(len(res),"matched; worst",sorted(r[2] for r in res.values() if r)[-5:],"bad",bad[:12],len(bad)); print({r[0]:r[1] for r in res.values() if r and r[1][0]=="raw"})
print([r[0] for r in res.values() if r and re.match("nav|shift|tm_|pg",r[0])])
