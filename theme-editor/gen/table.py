"""Writes skin.tbl: what each of the skin's 638 pictures shows, without any colour in it. And scene lines for the app's preview."""
import json,re,shlex,os
S=os.environ["SR8_REPO"]+"/skin/"; TU=os.environ["SR8_WORK"]+"/th/a/Nightlight/Plugin Skins/TUI.json"
P=json.load(open(S+"params.json"))["params"]; key={p["key"]:p for p in P}
M=json.load(open("match.json")); rec=json.load(open("rec.json"))
role={"f0a020":"a","19b3c6":"e","a064e8":"t","58c24f":"u","b8b0a4":"dim","a8a094":"dim","e8e0d4":"ink","ff5c52":"warn",None:"ink","c83030":"rec"}
tab=-1; E=[]
for l in open(S+"layout.conf"):
    l=l.strip()
    if l.startswith("[tab"): tab+=1; continue
    if not l or l[0]=="#" or tab<0: continue
    try: q=shlex.split(l,comments=False)
    except ValueError: continue
    if q[0] not in("text","frame","readout","button","knob","picture","popup","enum_h"): continue
    d=dict(x.split("=",1) for x in q[1:] if "=" in x); d["op"]=q[0]; d["tab"]=tab; E.append(d)
F=lambda d,k,v=0: float(d.get(k,v))
g=lambda v:("%g"%v)
def prim(d,ox,oy):   # -> list of primitives, relative to ox, oy (page coordinates: y - 86)
    o=d["op"]; y0=86
    if o=="text":
        pl=not {"weight","spacing","align"}&set(d); sz=15 if pl else F(d,"size",1.5)*10; dn=4.5*F(d,"size",1.5) if pl else 0
        return ["T,%s,%s,%s,%s,%s,%s,%s,%s"%(g(F(d,"cx")-ox),g(F(d,"cy")-y0-oy+dn),g(sz),d.get("weight","600"),g(F(d,"spacing",sz*.04)),{"left":0,"center":1,"right":2}[d.get("align","center")],role[d.get("color")],d["label"].replace(","," ;"))]
    if o=="readout": return ["R,%s,%s,%s,%s"%(g(F(d,"cx")-F(d,"w")/2-ox),g(F(d,"cy")-F(d,"h")/2-y0-oy),d["w"],d["h"])]
    if o=="popup": x,y=F(d,"cx")-F(d,"w")/2-ox,F(d,"cy")-F(d,"h")/2-y0-oy; return ["R,%s,%s,%s,%s"%(g(x),g(y),d["w"],d["h"]),"V,%s,%s"%(g(x+F(d,"w")-21),g(y+F(d,"h")/2)),"T,%s,%s,15,600,1.2,0,dim,%s"%(g(x),g(y-15),d["label"])]
    if o=="enum_h": x=F(d,"cx")-F(d,"sw")*3.5-ox; return ["T,%s,%s,15,600,1.2,%s,dim,%s"%(g(F(d,"cx")-ox),g(F(d,"cy")-y0-oy-16.5-15),1,d["label"])]
    if o=="frame":
        im=d.get("img","").split("/")[-1]; b=",".join(g(v) for v in(F(d,"x")-ox,F(d,"y")-y0-oy,F(d,"w"),F(d,"h")))
        return ["%s,%s"%({"":"F","pf_panel.png":"G","lk_panel.png":"G","pst_frame.png":"H","lk_row.png":"I"}[im],b)]
    return []
out=[]; o=json.load(open(TU)); L=o["pageData"]["componentDefinitions"]["localComponentDefinitions"]
for f,v in M.items():
    if v is None: src,r="nav",["nav","l" if "gprev" in f else "r",int("_on" in f),72,42]
    else:
        src,r=v[0][:-4],v[1]
        if r[0]=="raw": r=["hit",*__import__("PIL.Image",fromlist=["x"]).open(os.path.dirname(TU)+"/"+f).size]
        m=re.match(r"nav_(left|right)_(on|off|dim)$",src)
        if m: r=["nav",m[1][0],{"off":0,"on":1,"dim":2}[m[2]],72,44]
        m=re.match(r"(shift_[lr]|tm_left|tm_right)(_on)?$",src)
        if m: r=["tri","l" if src.startswith(("shift_l","tm_left")) else "r",int(bool(m[2])),*((78,39) if src[0]=="s" else (80,33))]
        if re.match(r"shift_(on|off)$",src): r=["shiftbtn",int(src=="shift_on")]
    out.append(f+"|"+"|".join(str(x).replace("\n","\\n") for x in r))
seen={}
for c in L:
    t={"PROGRAM":0,"PERFORM":1,"SETUP":2}.get(c["key"].split("|")[0])
    if t is None: continue
    for d in c["value"]["componentsData"]:
        z=d["componentData"].get("data"); f=z.get("image","") if isinstance(z,dict) else ""
        if not f.startswith("sh_mode") or f in seen: continue
        x,y,w,h=map(int,d["bounds"]["bounds"].split()); m=re.match(r"IndexedEnabling/(\d+)/(\d+)/Parameter (\d+)",d["bounds"]["additionalInvalidatingHandles"][0]); p=P[int(m[3])]; k=p["key"]; i=int(m[1]); opt=p["options"][i]
        r=None
        if k.startswith("cell"): r=["layer",w,h,"C,2,2,%d"%i] if i<32 else ["layer",w,h]
        elif k.startswith("lk_s") and k[4:].isdigit(): r=["layer",w,h,"D,2,2,%d"%i]
        elif k.startswith("pgst"):
            n=int(k[4]); files=next(e["files"] for e in E if e["op"]=="picture" and e["key"]==k).split(","); s=files[i].split("/")[-1]; q=re.match(r"pg(\d)_(on|off)(_play)?\.png",s)
            r=["layer",w,h]+(["P,2,2,%s,%d,%d"%(["1-16","17-32","33-48","49-64"][int(q[1])-1],q[2]=="on",bool(q[3]))] if q else [])
        else:
            r=["layer",w,h]
            for e in E:
                if e["tab"]==t and e.get("when")==k+":"+opt: r+=prim(e,x,y)
            assert len(r)>3,(f,k,opt)
        seen[f]=1; out.append(f+"|"+"|".join(map(str,r)))
for t in range(3):
    r=["bg",t]
    for e in E:
        if e["tab"]==t and "when" not in e: r+=prim(e,0,0)
    out.append("sh_bg_%d.png|"%t+"|".join(map(str,r)))
have=set(l.split("|")[0] for l in out)
sp=key["trk_speed"]["options"]; cond=key["st_cond"]["options"]
for f in sorted(os.listdir(os.path.dirname(TU))):
    if not f.endswith(".png") or f in have: continue
    m=re.match(r"sh_seg_trk_speed_(\d+)_(on|off)",f)
    if m: out.append("%s|opt|%s|%d|76|33|0"%(f,sp[int(m[1])].upper(),m[2]=="on")); continue
    m=re.match(r"sh_popopt_0_st_cond_(\d+)_(on|off)",f)
    if m: out.append("%s|opt|%s|%d|130|40|1"%(f,cond[int(m[1])].upper(),m[2]=="on")); continue
    if f.startswith("sh_pop_"): out.append(f+"|pop|670|388"); continue
    m=re.match(r"sh_knob_r(\d+)",f)
    if m: from PIL import Image; w,h=Image.open(os.path.dirname(TU)+"/"+f).size; out.append("%s|knob|%s|%d|%d"%(f,m[1],w,h)); continue
    if f.startswith("sh_name_"): n=next(p["name"] for p in P if re.sub(r"\W","",p["name"])==f[8:-4]); out.append(f+"|name|"+n); continue
    print("?",f)
# the preview: 0 PATTERN EDIT, 1 PERFORM, 2 STEP EDIT, 3 TRACK EDIT, 4 EUCLIDIAN MODE (over TRACK EDIT), as steprunner8.cpp (value_of) sets them
base=dict(shuf_edit="OFF",shift_b="HIDDEN",pshiftv="HIDDEN",eu_opv="HIDDEN",pr_view="HIDDEN",rec_pads="OFF",ttl="HIDDEN",pf_ctrl="OFF",pst_act="NONE",pst_pat="P1",track="T1",**{"patv%d"%i:"HIDDEN" for i in range(1,9)},**{"mute%d"%i:"OFF" for i in range(1,9)})
pat=dict(zip(["patv%d"%i for i in range(1,9)],"EMPTY FULL PLAYING CUED BLINK EMPTY EMPTY FULL".split()))
V=[(0,0,dict(panel="PATTERN",lpanel="RANDOM",ptitle="NORMAL",lbtn="ORANGE",pshiftv="ON",slotv="HIDDEN",navv="RIGHT",**pat),{"pattern_edit","plen16"}),
 (1,1,{},{"pst1","pst3","mute3","pf_echo","pfx5"}),
 (2,0,dict(panel="LOCKS",lpanel="RANDOM",ptitle="EDIT",lbtn="TEAL",slotv="TIMING",navv="RIGHT"),{"step_edit"}),
 (3,0,dict(panel="TRACK",lpanel="RANDOM",ptitle="TRACK",lbtn="VIOLET",slotv="EUCLID",navv="RIGHT"),{"track_edit","len16","trk_fwd"}),
 (4,0,dict(panel="TRACK",lpanel="EUCLID",ptitle="EUCLID",lbtn="NONE",slotv="EUCLID",navv="RIGHT"),{"track_edit","euclid_edit","eu_enable","len16","trk_fwd"})]
val={"st_vel":("100",.79),"st_prob":("100%",1),"st_len":("--",.0),"st_pan":("--",.0),"trk_len":("16",.25),"trk_num":("36",.3),"shuffle":("50%",.5)}
trig={1,5,9,13,11}; img2f={}
for f,v in M.items():
    if v: img2f.setdefault(v[0],f)
img2f.setdefault("btn_rnd_trig_e.png",img2f["btn_rnd_trig_c.png"])   # one picture for both: RND STEPS does nothing in STEP EDIT
seg={}
def find(x,b=None):
    if isinstance(x,dict):
        if isinstance(x.get("bounds"),dict): b=x["bounds"].get("bounds",b)
        for v in x.values():
            if isinstance(v,str) and v.startswith("sh_seg_trk_speed"): seg.setdefault(v,b)
            else: find(v,b)
    elif isinstance(x,list): [find(v,b) for v in x]
find(o)
sc=[]; miss=set(); kn=set()
for v,t,st,lit in V:
    st={**base,**st}; lit=lit|{"trk1"}
    for p in P: st.setdefault(p["key"],p["options"][p.get("default",0)] if p.get("options") and isinstance(p.get("default",0),int) else None)
    for e in E:
        if e["tab"]!=t: continue
        if "when" in e and st.get(e["when"].split(":")[0])!=e["when"].split(":")[1]: continue
        x=F(e,"cx")-F(e,"w")/2 if "cx" in e else F(e,"x"); y=(F(e,"cy")-F(e,"h")/2 if "cy" in e else F(e,"y"))-86
        if e["op"]=="button" and e.get("img"):
            im=(e.get("img_on") if e["key"] in lit else e["img"]).split("/")[-1]
            if "hit" in im or "blank" in im: continue
            if im in img2f: sc.append("S%d|%s|%g|%g"%(v,img2f[im],x,y))
            else: miss.add(im)
        elif e["op"]=="picture":
            k=e["key"]
            if k.startswith("cell"): n=int(k[4:]); md={2:1,3:2,4:3}.get(v,0); sc.append("L%d|0|0|C,%g,%g,%d"%(v,x,y,(3 if n==9 else 1 if n in trig else 0)+(4 if v==2 and n==5 else 0)+8*md))
            elif k.startswith("pgst"): n=int(k[4]); sc.append("L%d|0|0|P,%g,%g,%s,%d,0"%(v,x,y,["1-16","17-32","33-48","49-64"][n-1],n==1))
        elif e["op"]=="knob":
            kn.add(e["key"]); a,q=val.get(e["key"],("--",0)) if v else ("50%",.5)
            if "pulse" in key[e["key"]]["name"].lower(): a,q="5",.3
            elif "rotate" in key[e["key"]]["name"].lower(): a,q="0",0
            elif v==4 and "length" in key[e["key"]]["name"].lower(): a,q="16",.25
            sc.append("K%d|%s|%g|%g|%s~%s~%g"%(v,e["r"],F(e,"cx"),F(e,"cy")-86,key[e["key"]]["name"],a,q))
        elif "when" in e:
            for q in prim(e,0,0): sc.append("L%d|0|0|%s"%(v,q))
            if e["op"]=="enum_h":
                for f,b in seg.items():
                    n,w=re.match(r"sh_seg_trk_speed_(\d+)_(on|off)",f).groups(); X,Y,W_,H_=map(float,b.split())
                    if (w=="on")==(int(n)==4): sc.append("S%d|%s|%g|%g"%(v,f,F(e,"cx")+(int(n)-3.5)*F(e,"sw"),F(e,"cy")-86-16.5))
print("scene",len(sc),"missing",miss,"knobs",sorted(kn),"speed",sorted(seg.items())[:3])
open("skin.tbl","w").write("\n".join(out)+"\n"); open("scene.tbl","w").write("\n".join(sc)+"\n"); print(len(out),"files")
