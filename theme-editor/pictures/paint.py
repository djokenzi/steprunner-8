"""Eight candidates for the 22nd theme (2026-12-29). paint.py [name ...]: paints the backgrounds into app/skin/pictures/NAME.jpg"""
import sys,math,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../skin/themes")); from soft import *
from PIL import Image
h_=lambda *a:c3(*a)
def nebula(h,w):
    n1=fbm(h,w,520*Z,None,6,71,.56); n2=fbm(h,w,640*Z,None,4,72); n3=fbm(h,w,300*Z,None,6,73,.6); yy,xx=grid(h,w); u,v=xx/w,yy/h
    band=np.exp(-(((v-.52)+(u-.5)*.34+.10*n2)/.34)**2); d=np.clip(band*(.74+.36*n1),0,1.4); col=lerp([(0,"3b1a78"),(.35,"a0338f"),(.62,"ff6a88"),(1,"ffc890")],np.clip(.42+.30*n2+.18*n1,0,1)); a=np.ones((h,w,3),F)*c3("090714"); a=screen(a,mesh(h,w,"0a0a20",[(.15,.2,.4,.5,0,"14305e",.9),(.9,.85,.4,.5,0,"24124e",.9)],74)*.8); a=screen(a,col*(smooth(.12,1.15,d)*.92)[...,None]); dust=smooth(.1,1.5,n3)*band; a=a*(1-.34*dust)[...,None]
    return screen(a,(stars(h,w,900,9)*.8)[...,None]*c3("eef0ff"))
def dune(h,w):
    yy,xx=grid(h,w); u=np.arange(w,dtype=F)/w; v=yy/h; a=lerp([(0,"f7d9c4"),(.35,"fbe6cf"),(.6,"fff1dc")],v); a=screen(a,c3("fff0c8")*(np.exp(-(((xx/w-.72)/.22)**2+((v-.20)/.32)**2))*.55)[...,None])
    L_=[(.36,.05,"f3c9a6","e2a883"),(.50,.07,"eeb48c","cf8763"),(.66,.08,"e89d72","b76a4c"),(.84,.07,"dc875c","9a4f3a")]
    for k,(y0,am,hi,lo) in enumerate(L_):
        r=np.random.default_rng(80+k); p=r.uniform(0,6.28,4); y=y0+am*(np.sin(u*(3.0+k*.5)+p[0])*.75+np.sin(u*6.7+p[1])*.28); s=np.gradient(y)*w; m=smooth(-1.2,1.2,(v-y[None])*h); q=np.clip((v-y[None])/.34,0,1); sh=smooth(-.18,.22,s)[None]*np.ones_like(v); wind=.018*np.sin((v*h/Z*.42+18*np.sin(u*5+k)[None]+3*fbm(h,w,200*Z,None,2,90+k)))
        c=c3(hi)*(1-sh)[...,None]+(c3(hi)*.45+c3(lo)*.55)*sh[...,None]; c=c*(1-q*.55)[...,None]+c3(lo)*(q*.55)[...,None]; c=c*(1+wind*(1-q))[...,None]; e=np.exp(-((v-y[None])*h/(2.2*Z))**2)*.35*(1-sh); c=screen(c,e[...,None]*np.ones(3,F)); a=a*(1-m[...,None])+c*m[...,None]
    return a
def bokeh(h,w):
    a=mesh(h,w,"0b1020",[(.2,.9,.5,.4,0,"3a1c3c",.9),(.8,.75,.5,.5,0,"3d2416",.9),(.5,.05,.6,.4,0,"0c1c38",.9)],101); r=np.random.default_rng(12); C=["ffb35c","ff8a4a","ffd58a","ff6f91","6fb8ff","ffe9c0","c58cff"]
    for rad,n,k,bl in((62,16,.16,9),(38,26,.24,3.0),(20,34,.34,1.4)):
        lay=np.zeros((h,w,3),F)
        for _ in range(n):
            x,y=r.uniform(-.02,1.02)*w,(r.beta(3.2,1.7))*h; R=rad*Z*r.uniform(.7,1.15); c=c3(C[r.choice(7,p=[.27,.2,.18,.11,.11,.08,.05])]); x0,x1,y0,y1=int(max(0,x-R-4)),int(min(w,x+R+4)),int(max(0,y-R-4)),int(min(h,y+R+4))
            if x1<=x0 or y1<=y0: continue
            yy,xx=np.mgrid[y0:y1,x0:x1].astype(F); d=np.hypot(xx-x,yy-y)/R; m=(1-smooth(.96,1.02,d))*(.72+.28*smooth(.6,.98,d)); lay[y0:y1,x0:x1]=screen(lay[y0:y1,x0:x1],m[...,None]*c*k*r.uniform(.5,1.35))
        a=screen(a,blur(lay,bl*Z*.5))
    return a
def lagoon(h,w):
    yy,xx=grid(h,w); g=2; H2,W2=h//g,w//g; Y,X=np.mgrid[0:H2,0:W2].astype(F); t=np.zeros((H2,W2),F)
    for k,(s,wt) in enumerate(((150,1.0),(96,.75),(62,.4))):
        wx,wy=fbm(H2,W2,260,None,3,110+k),fbm(H2,W2,260,None,3,120+k); r=np.random.default_rng(130+k); s2=s*Z/g; p=[]; 
        for j in range(-1,int(H2/s2)+2):
            for i in range(-1,int(W2/s2)+2): p.append(((i+.5+r.uniform(-.42,.42))*s2,(j+.5+r.uniform(-.42,.42))*s2))
        d1=np.full((H2,W2),1e9,F); d2=d1.copy(); px_,py_=X+wx*s2*.16,Y+wy*s2*.16
        for (cx,cy) in p: d=np.hypot(px_-cx,py_-cy); lt=d<d1; d2=np.where(lt,d1,np.minimum(d2,d)); d1=np.where(lt,d,d1)
        e=(d2-d1)/s2; t+=wt*(np.exp(-(e/.045))*.85+np.exp(-(e/.16))*.28)
    t=cv2.resize(t,(w,h),interpolation=cv2.INTER_CUBIC); q=mesh(h,w,"7fdfe0",[(.1,.1,.4,.5,0,"b8f1ea",1),(.9,.2,.4,.5,0,"5fd0df",1),(.3,.95,.5,.4,0,"4fc2d6",1),(.9,.95,.35,.4,0,"8fe6d8",1)],111); t=blur(t,1.0*Z); return screen(q,np.clip(t,0,1.3)[...,None]*.62*np.ones(3,F))
def eclipse(h,w):
    yy,xx=grid(h,w); cx,cy,R=.405*w,.50*h,.30*h; dx,dy=xx-cx,yy-cy; q=np.hypot(dx,dy)/R; t=np.arctan2(dy,dx); n=fbm(8,4096,60,999,5,141,.6)[4]; bl=np.linspace(0,1,512,dtype=F); n=n.copy(); n[-512:]=n[-512:]*(1-bl)+n[:512][::-1]*0+n[0]*bl; ix=((t/(2*math.pi)+.5)*4095).astype(int); s=blur(np.tile(n[None],(3,1)),6)[1]; ray=np.clip(1+.55*s[ix],.25,2.2)
    out=np.clip(q-1,0,None); a=np.ones((h,w,3),F)*c3("060505"); a=screen(a,c3("3a1c10")*(np.exp(-out/1.1)*.75)[...,None]); a=screen(a,c3("ff9a3c")*(np.exp(-out/.26*1/ray)*.62)[...,None]); a=screen(a,c3("ffe2a8")*(np.exp(-out/.045)*.95)[...,None]); a=a*smooth(.985,1.0,q)[...,None]+c3("050404")*(1-smooth(.985,1.0,q))[...,None]
    b=np.exp(-(((dx/R-math.cos(-.85))/.05)**2+((dy/R-math.sin(-.85))/.05)**2)); g=np.exp(-(((dx/R-math.cos(-.85))/.20)**2+((dy/R-math.sin(-.85))/.20)**2)); a=screen(a,(b*1.0+g*.55)[...,None]*c3("fff2d6")); return screen(a,(stars(h,w,240,15)*.35*(q>1.4))[...,None])
def sumi(h,w):
    yy,xx=grid(h,w); v=yy/h; a=lerp([(0,"e9ecee"),(.4,"f3f2ee"),(1,"eef0f1")],v); d=np.hypot(xx-.585*w,yy-.045*h)/(.125*h); m=(1-smooth(.985,1.015,d))*.80; a=a*(1-m[...,None])+c3("d8463a")*m[...,None]
    for k,(y0,am,c) in enumerate(((.40,.15,"c3ccd4"),(.53,.15,"a3b0bb"),(.68,.13,"7d8c99"),(.86,.10,"566673"))):
        n=fbm(8,w,(210-k*22)*Z,999,7,150+k*3,.50)[4]; y=y0-am*(.55*n+.25*np.abs(fbm(8,w,90*Z,999,5,170+k)[4])); q=v-y[None]; ys=cv2.GaussianBlur(np.tile(y[None].astype(F),(3,1)),(0,0),90*Z)[1]; m=smooth(-1/h,1.6/h,q)*(1-smooth(.02,.24+.02*k,v-ys[None]-.03+.02*fbm(h,w,260*Z,60*Z,3,190+k))*(.93 if k<3 else .5)); m=m*(1+.06*fbm(h,w,60*Z,None,4,180+k)); m=np.clip(m,0,1)[...,None]; a=a*(1-m)+c3(c)*m
    return np.clip(a*(1+.012*fbm(h,w,3,None,2,199))[...,None],0,1)
def contour(h,w):
    n=blur(fbm(h,w,430*Z,None,4,203,.42),5*Z); f=n*5.2; gy,gx=np.gradient(f); gr=np.hypot(gx,gy)+1e-5
    def ln(st,wd): q=np.abs((f/st+.5)%1-.5)*st/gr; return 1-smooth(wd*.5,wd*.5+1.3,q)
    a=lerp([(0,"0d1513"),(.5,"14211d"),(1,"1d2f29")],np.clip(.5+.22*n,0,1)); c=lerp([(0,"3f7f6d"),(.5,"8fcf8a"),(1,"e2ec8c")],np.clip(.5+.24*n,0,1)); m1,m5=ln(.5,1.1*Z*.8),ln(2.5,1.9*Z); a=a*(1-(m1*.34)[...,None])+c*(m1*.34)[...,None]; a=a*(1-(m5*.80)[...,None])+c*(m5*.80)[...,None]; return screen(a,blur(c*(m5)[...,None],8*Z)*.16)
def laser(h,w):
    yy,xx=grid(h,w); a=lerp([(0,"05060f"),(.6,"0a0d22"),(1,"0c0a1e")],yy/h); hz=np.clip(.62+.34*fbm(h,w,330*Z,170*Z,5,211,.55),.12,1.5); 
    for sx,sy,cols,a0,a1,n in((.16,-.10,("3d6bff","5aa0ff"),22,86,9),(.86,-.10,("7a4dff","b06bff"),96,160,9)):
        for i in range(n):
            t=math.radians(a0+(a1-a0)*i/(n-1)); X,Y=xx-sx*w,yy-sy*h; al=X*math.cos(t)+Y*math.sin(t); ac=np.abs(-X*math.sin(t)+Y*math.cos(t)); f=np.exp(-al/(1.15*w))*(al>0); c=c3(cols[0])*(1-i/(n-1))+c3(cols[1])*(i/(n-1)); a=screen(a,c*((np.exp(-(ac/(1.3*Z))**2)*.85*(.55+.45*hz)+np.exp(-(ac/(9*Z))**2)*.26*hz)*f)[...,None])
        a=screen(a,c3(cols[0])*(np.exp(-(np.hypot(xx-sx*w,(yy-sy*h)*1.1)/(.36*w))**1.3)*.45*hz)[...,None])
    return screen(a,c3("2a2f80")*(smooth(.55,1.1,yy/h)*hz*.35)[...,None])
Q={"Nebula":nebula,"Dune":dune,"Citylights":bokeh,"Lagoon":lagoon,"Eclipse":eclipse,"Sumi":sumi,"Contour":contour,"Laser":laser}
if __name__=="__main__":
    import time
    for n in sys.argv[1:] or Q:
        t=time.time(); a=Q[n](H*2,W*2); Image.fromarray((np.clip(a,0,1)*255+.5).astype("uint8")).resize((1280,628),Image.BOX).save(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../app/skin/pictures/%s.jpg"%n.lower()),quality=91,optimize=True); print(n,"%.0f s"%(time.time()-t),os.path.getsize("/home/claude/w/new/%s.jpg"%n.lower())//1024,"KB",flush=True)
