import sys,glob,os,shutil; sys.path.insert(0,sys.argv[1]+"/tools"); import presets as sp
d=sys.argv[3]; shutil.rmtree(d,ignore_errors=True); os.makedirs(d)
for f in sorted(glob.glob(sys.argv[2]+"/*.xpl")):
    r=sp.read_xpl(f); st=r["state"] if isinstance(r,dict) else [x for x in r if isinstance(x,bytes)][0]
    open(d+"/"+os.path.basename(f)[:-4]+".chunk","wb").write(sp.fxb_unwrap(st)[3].rstrip(b"\0"))
