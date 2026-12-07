import numpy as np, struct
from scipy.spatial import Delaunay, cKDTree
from matplotlib.path import Path
from collections import Counter
exec(open('passprobe.py').read().split("th=np.linspace")[0])   # Modulumriss 'out', dist(), radius()
MP=Path(np.vstack([out,out[:1]]))
def sd(X):          # Abstand zum Modulumriss, innen negativ
    P=out; E=np.roll(out,-1,axis=0)-P; L=(E**2).sum(1); L[L==0]=1
    d=np.empty(len(X))
    for c in range(0,len(X),20000):
        x=X[c:c+20000]; t=np.clip(((x[:,None]-P)*E).sum(2)/L,0,1)
        d[c:c+20000]=np.sqrt(((P+t[:,:,None]*E-x[:,None])**2).sum(2)).min(1)
    return np.where(MP.contains_points(X),-d,d)
T0=np.arccos(11.0/18.3)
def schlitz(X):     # Kabelsektor oben
    a=np.arctan2(X[:,1],X[:,0]); return (a>T0)&(a<np.pi-T0)
r=lambda X:np.hypot(X[:,0],X[:,1])
def box(X,cx,cy,hx,hy): return (np.abs(X[:,0]-cx)<hx)&(np.abs(X[:,1]-cy)<hy)
def rbox(X,hx,hy,rr):
    q=np.abs(X)-[hx-rr,hy-rr]; return np.hypot(*np.maximum(q,0).T)+np.minimum(q.max(1),0)<rr
PEG=[(sx*17.5,sy*19.0) for sx in (-1,1) for sy in (-1,1)]
PH,SPIEL_P,BOSS=2.0,0.15,3.5          # halber Stift, Spiel je Seite, halbe Aufnahme
XR,XT=-22.5,22.5

# ---- Randpunkte
def circ(cx,cy,R_,s=0.45):
    n=int(2*np.pi*R_/s)+8; a=np.linspace(0,2*np.pi,n,endpoint=False); return np.c_[cx+R_*np.cos(a),cy+R_*np.sin(a)]
def line(p,q,s=0.45):
    p,q=np.array(p,float),np.array(q,float); n=max(2,int(np.linalg.norm(q-p)/s)+1)
    return p+(q-p)*np.linspace(0,1,n)[:,None]
def quadr(cx,cy,hx,hy):
    c=[(cx-hx,cy-hy),(cx+hx,cy-hy),(cx+hx,cy+hy),(cx-hx,cy+hy)]
    return np.vstack([line(c[i],c[(i+1)%4]) for i in range(4)])
def roundrect(hx,hy,rr):
    pts=[]
    for (sx,sy,a0) in [(1,1,0),(-1,1,90),(-1,-1,180),(1,-1,270)]:
        a=np.radians(np.linspace(a0,a0+90,30)); pts.append(np.c_[sx*(hx-rr)+rr*np.cos(a),sy*(hy-rr)+rr*np.sin(a)])
    return np.vstack([np.vstack([pts[i][:-1],line(pts[i][-1],pts[(i+1)%4][0])[:-1]]) for i in range(4)])
def modoff(off):
    t=np.linspace(0,2*np.pi,480,endpoint=False)
    return np.array([radius(a,off)*np.array([np.cos(a),np.sin(a)]) for a in t])
def slotlines(r0,r1):
    return np.vstack([line((r0*np.cos(a),r0*np.sin(a)),(r1*np.cos(a),r1*np.sin(a)),0.3) for a in (T0,np.pi-T0)])

def build(name,curves,slabs,spacing=2.0,flip=False):
    # curves in Reihenfolge der Wichtigkeit; zu nahe Punkte werden verworfen
    pts=np.empty((0,2))
    for c in curves:
        if len(pts): c=c[cKDTree(pts).query(c)[0]>0.2]
        pts=np.vstack([pts,c])
    lo,hi=pts.min(0),pts.max(0)
    g=np.stack(np.meshgrid(np.arange(lo[0],hi[0],spacing),np.arange(lo[1],hi[1],spacing)),-1).reshape(-1,2)
    g=g[cKDTree(pts).query(g)[0]>0.6]
    P=np.vstack([pts,g]); D=Delaunay(P); tri=D.simplices.copy(); nb=D.neighbors.copy()
    a,b,c=P[tri[:,0]],P[tri[:,1]],P[tri[:,2]]
    area=(b[:,0]-a[:,0])*(c[:,1]-a[:,1])-(b[:,1]-a[:,1])*(c[:,0]-a[:,0])
    neg=area<0
    tri[neg]=tri[neg][:,[0,2,1]]; nb[neg]=nb[neg][:,[0,2,1]]
    cen=P[tri].mean(1)
    zs=[s[0] for s in slabs]+[slabs[-1][1]]
    fill=[s[2](cen)&(np.abs(area)>1e-7) for s in slabs]
    S=[]
    v=lambda i,z:(P[i,0],P[i,1],z)
    for k,f in enumerate(fill):
        z0,z1=zs[k],zs[k+1]
        below=fill[k-1] if k else np.zeros(len(tri),bool)
        above=fill[k+1] if k+1<len(fill) else np.zeros(len(tri),bool)
        for t in np.where(f&~below)[0]: i,j,l=tri[t]; S.append((v(i,z0),v(l,z0),v(j,z0)))
        for t in np.where(f&~above)[0]: i,j,l=tri[t]; S.append((v(i,z1),v(j,z1),v(l,z1)))
        for t in np.where(f)[0]:
            for e in range(3):
                n=nb[t,e]
                if n>=0 and f[n]: continue
                i,j=tri[t,(e+1)%3],tri[t,(e+2)%3]
                S+=[(v(i,z0),v(j,z0),v(j,z1)),(v(i,z0),v(j,z1),v(i,z1))]
    if flip:
        zm=zs[-1]; S=[tuple((p[0],-p[1],zm-p[2]) for p in t) for t in S]
    else:
        S=[tuple((p[0],p[1],p[2]-zs[0]) for p in t) for t in S]
    E=Counter()
    for t in S:
        k=[tuple(np.round(p,5)) for p in t]
        for i in range(3): E[(k[i],k[(i+1)%3])]+=1
    bad=sum(1 for (a_,b_),c_ in E.items() if c_!=E.get((b_,a_),0))
    multi=sum(1 for c_ in E.values() if c_>1)
    A=np.array(S); vol=np.einsum('ij,ij->i',A[:,0],np.cross(A[:,1],A[:,2])).sum()/6
    print(name,'Dreiecke',len(S),'offene Kanten',bad,'Mehrfachkanten',multi,'Volumen',round(vol),'Masse',np.round(np.ptp(A.reshape(-1,3),axis=0),1))
    with open(name,'wb') as fh:
        fh.write(b'\0'*80+struct.pack('<I',len(S)))
        for t in A:
            n=np.cross(t[1]-t[0],t[2]-t[0]); n/=np.linalg.norm(n)+1e-12
            fh.write(struct.pack('<12fH',*n,*t.ravel(),0))

# ---- Frontplatte: z=0 Sichtseite, Platte 4, Kragen bis 6, Aufnahmen bis 8
o=lambda X,x: X-[x,0]
def platte(X): return rbox(X,50,35,9)
def loch_rund(X): return r(o(X,XR))<16.6
def nut_ring(X): q=r(o(X,XR)); return (q>=17.4)&(q<=21.1)
def touch_durch(X): Y=o(X,XT); return (r(Y)<18.3)|(schlitz(Y)&(r(Y)<21.1))
def touch_haut(X): Y=o(X,XT); return touch_durch(X)|((sd(Y)<=0.3)&(r(Y)<20.6))
def touch_tasche(X): Y=o(X,XT); return touch_durch(X)|(sd(Y)<=0.3)
def kragen(X):
    Y=o(X,XR); d=sd(Y); return (d>0.3)&(d<=1.5)&~schlitz(Y)
def aufnahmen(X):
    res=np.zeros(len(X),bool)
    for cx in (XR,XT):
        for px,py in PEG:
            res|=box(X,cx+px,py,BOSS,BOSS)&~box(X,cx+px,py,PH+SPIEL_P,PH+SPIEL_P)
    return res
curves=[roundrect(50,35,9)]
for cx in (XR,XT):
    for px,py in PEG: curves+=[quadr(cx+px,py,PH+SPIEL_P,PH+SPIEL_P),quadr(cx+px,py,BOSS,BOSS)]
sh=lambda c,x:c+[x,0]
curves+=[sh(slotlines(18.3,21.1),XT),sh(circ(0,0,18.3),XT),sh(modoff(0.3),XT),sh(circ(0,0,20.6),XT),sh(circ(0,0,21.1),XT)]
curves+=[sh(slotlines(18.0,20.2),XR),sh(circ(0,0,16.6),XR),sh(circ(0,0,17.4),XR),sh(circ(0,0,21.1),XR),sh(modoff(0.3),XR),sh(modoff(1.5),XR)]
build('probe_front.stl',curves,[
 (0.0,0.8,lambda X: platte(X)&~loch_rund(X)&~nut_ring(X)&~touch_haut(X)),
 (0.8,2.5,lambda X: platte(X)&~loch_rund(X)&~nut_ring(X)&~touch_tasche(X)),
 (2.5,4.0,lambda X: platte(X)&~loch_rund(X)&~touch_tasche(X)),
 (4.0,6.0,lambda X: kragen(X)|aufnahmen(X)),
 (6.0,8.0,aufnahmen)])

# ---- Steckbuegel: Platte auf den Bolzen, vier Stifte 4x4 nach vorne bis z=4,2
def buegel(name,hx,hy,hr,z0,dicke):
    holes=[(sx*hx,sy*hy) for sx in (-1,1) for sy in (-1,1)]
    def pegs(X):
        res=np.zeros(len(X),bool)
        for px,py in PEG: res|=box(X,px,py,PH,PH)
        return res
    def plate(X):
        res=rbox(X,19.5,21.0,0.5)&~(box(X,0,22,11,10))&(r(X)>7)
        for h in holes: res&=np.hypot(X[:,0]-h[0],X[:,1]-h[1])>hr
        return res
    cv=[circ(h[0],h[1],hr,0.3) for h in holes]+[quadr(px,py,PH,PH) for px,py in PEG]
    cv+=[quadr(0,22,11,10),circ(0,0,7),roundrect(19.5,21,0.5)]
    build(name,cv,[(4.2,z0,pegs),(z0,z0+dicke,plate)],1.5,flip=True)
buegel('buegel_rund.stl',13.5,6.0,1.7,4+9.6,2.5)
buegel('buegel_touch.stl',12.5,9.5,1.2,9.6,4.5)
