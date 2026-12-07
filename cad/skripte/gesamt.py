# Clock'n'Trol Gesamtgehaeuse. Koerperkoordinaten: x Breite, y oben, z Tiefe (0 = Sichtflaeche, 95 = Rueckwand aussen)
import numpy as np, struct
from collections import Counter
exec(open('probe2.py').read().split("# ---- Frontplatte")[0])
W2,H2,RA=124.5,35.0,9.0; WAND=2.4
IW,IH,IR=W2-WAND,H2-WAND,RA-WAND
TIEFE,DF,DR=95.0,4.0,3.0
COL=[(sx*118.6,sy*29.1) for sx in (-1,1) for sy in (-1,1)]
XS=[-90,-45,45,90]
def rr_(X,hx,hy,rr):
    q=np.abs(X)-[hx-rr,hy-rr]; return np.hypot(*np.maximum(q,0).T)+np.minimum(q.max(1),0)<rr
o=lambda X,x: X-[x,0]
def sd_near(Y):
    res=np.full(len(Y),99.0); m=np.abs(Y).max(1)<28
    if m.any(): res[m]=sd(Y[m])
    return res

# ---------------- Frontplatte (Druck: Sichtseite unten)
def loch_rund(X): return np.any([r(o(X,x))<16.6 for x in XS],axis=0)
def nut(X):
    return np.any([(r(o(X,x))>=17.4)&(r(o(X,x))<=21.1) for x in XS],axis=0)
def t_durch(X): return (r(X)<18.3)|(schlitz(X)&(r(X)<21.1))
def t_haut(X): return t_durch(X)|((sd_near(X)<=0.3)&(r(X)<20.6))
def t_tasche(X): return t_durch(X)|(sd_near(X)<=0.3)
def kragen(X):
    res=np.zeros(len(X),bool)
    for x in XS:
        Y=o(X,x); d=sd_near(Y); res|=(d>0.3)&(d<=1.5)&~schlitz(Y)
    return res
def aufn(X):
    res=np.zeros(len(X),bool)
    for cx in XS+[0]:
        for px,py in PEG:
            res|=box(X,cx+px,py,BOSS,BOSS)&~box(X,cx+px,py,PH+SPIEL_P,PH+SPIEL_P)
    return res
SP=0.15
def lippe(X):
    res=rr_(X,IW-SP,IH-SP,IR-SP)&~rr_(X,IW-SP-1.6,IH-SP-1.6,IR-1.6)
    for cx,cy in COL: res&=~box(X,cx,cy,3.8,3.8)
    return res
CH=[(0.0,0.4,1.2),(0.4,0.8,0.8),(0.8,1.2,0.4)]   # Fase an der Aussenkante
def aussen(X,c=0.0): return rr_(X,W2-c,H2-c,RA-c)
curves=[roundrect(W2,H2,RA)]
for cx in XS+[0]:
    for px,py in PEG: curves+=[quadr(cx+px,py,PH+SP,PH+SP),quadr(cx+px,py,BOSS,BOSS)]
sh=lambda c,x:c+[x,0]
curves+=[slotlines(18.3,21.1),circ(0,0,18.3),modoff(0.3),circ(0,0,20.6),circ(0,0,21.1)]
for x in XS: curves+=[sh(slotlines(18.0,20.2),x),sh(circ(0,0,16.6),x),sh(circ(0,0,17.4),x),sh(circ(0,0,21.1),x),sh(modoff(0.3),x),sh(modoff(1.5),x)]
curves+=[roundrect(W2-c,H2-c,RA-c) for c in (0.4,0.8,1.2)]
curves+=[roundrect(IW-SP,IH-SP,IR-SP),roundrect(IW-SP-1.6,IH-SP-1.6,IR-1.6)]
curves+=[quadr(cx,cy,3.8,3.8) for cx,cy in COL]
def front(z):
    def f(X):
        c=next((c for a,b,c in CH if a<=z<b),0.0)
        res=aussen(X,c)&~loch_rund(X)
        if z<2.5: res&=~nut(X)
        res&=~(t_haut(X) if z<0.8 else t_tasche(X))
        return res
    return f
build('front.stl',curves,[(a,b,front(a)) for a,b in [(0,0.4),(0.4,0.8),(0.8,1.2),(1.2,2.5),(2.5,4.0)]]+
 [(4.0,6.0,lambda X: kragen(X)|aufn(X)|lippe(X)),(6.0,8.0,lambda X: aufn(X)|lippe(X))],spacing=3.0)

# ---------------- Korpus: reines Strangprofil, 88 lang
def profil(X):
    res=rr_(X,W2,H2,RA)&~rr_(X,IW,IH,IR)
    for cx,cy in COL: res|=box(X,cx,cy,3.5,3.5)&rr_(X,W2,H2,RA)
    return res
cv=[roundrect(W2,H2,RA),roundrect(IW,IH,IR)]+[circ(cx,cy,rh,0.35) for cx,cy in COL for rh in (1.7,2.0)]+[quadr(cx,cy,3.5,3.5) for cx,cy in COL]
VX,VZ=(-80,80),(30,68)          # Verbinder: x, Koerper-z
LW,LT=8.3,5.3                  # Loch quer x laengs
def unten(X): return np.any([(np.abs(X[:,0]-x)<LW/2)&(X[:,1]<-32.0) for x in VX],axis=0)
cv+=[line((x+k*LW/2,-35),(x+k*LW/2,-IH),0.3) for x in VX for k in (-1,1)]
lz=[v-DF for v in VZ]
# Einschmelzhuelsen M3 nur am HINTEREN Ende: 4,0 x 7 tief, darunter 3,4 Freiraum bis 15 tief
KL=TIEFE-DF-DR
zg=sorted({0.0,lz[0]-LT/2,lz[0]+LT/2,lz[1]-LT/2,lz[1]+LT/2,KL-15,KL-7,KL})
def korp(z0,z1):
    zm=(z0+z1)/2
    def f(X):
        res=profil(X)
        if any(abs(zm-v)<LT/2 for v in lz): res&=~unten(X)
        rh=2.0 if zm>KL-7 else (1.7 if zm>KL-15 else 0)
        if rh:
            for cx,cy in COL: res&=np.hypot(X[:,0]-cx,X[:,1]-cy)>rh
        return res
    return f
build('korpus.stl',cv,[(a,b,korp(a,b)) for a,b in zip(zg,zg[1:])],spacing=3.0)

# ---------------- Rueckwand (Druck: Aussenseite unten; Loch fuer die USB-Einbaubuchse (Strom), ESP-USB zum Flashen)
FLOOR=-IH                      # Innenboden
USB_Y0,USB_Y1=FLOOR+0.5,FLOOR+7.6
BUCHSE=((14+(W2-WAND))/2,-24.0)   # USB-Einbaubuchse 12,2 mm, mittig zwischen ESP-Oeffnung und Seitenwand
VENT=[(x,22.0) for x in (-60,-30,0,30,60)]
def rect(X,x0,x1,y0,y1): return (X[:,0]>x0)&(X[:,0]<x1)&(X[:,1]>y0)&(X[:,1]<y1)
def durch(X):
    res=np.zeros(len(X),bool)
    res|=rect(X,-14,14,USB_Y0,USB_Y1)
    res|=np.hypot(X[:,0]-BUCHSE[0],X[:,1]-BUCHSE[1])<6.1
    for s in (-1,1): res|=rect(X,s*17.5-2.15,s*17.5+2.15,FLOOR-0.15,FLOOR+1.75)
    for vx,vy in VENT: res|=rect(X,vx-12,vx+12,vy-1.2,vy+1.2)
    for cx,cy in COL: res|=np.hypot(X[:,0]-cx,X[:,1]-cy)<1.7
    return res
def senk(X): return np.any([np.hypot(X[:,0]-cx,X[:,1]-cy)<3.2 for cx,cy in COL],axis=0)
def lippe_h(X): return lippe(X)&~rect(X,-22,22,-40,-22)
def rueck(z):
    def f(X):
        c=next((c for a,b,c in CH if a<=z<b),0.0)
        res=aussen(X,c)&~durch(X)
        if z<1.2: res&=~senk(X)
        return res
    return f
cv=[roundrect(W2,H2,RA),circ(BUCHSE[0],BUCHSE[1],6.1,0.35),quadr(0,(USB_Y0+USB_Y1)/2,14,(USB_Y1-USB_Y0)/2)]
cv+=[quadr(s*17.5,FLOOR+0.8,2.15,0.95) for s in (-1,1)]+[quadr(vx,vy,12,1.2) for vx,vy in VENT]
cv+=[circ(cx,cy,1.7,0.35) for cx,cy in COL]+[circ(cx,cy,3.2,0.4) for cx,cy in COL]
cv+=[roundrect(W2-c,H2-c,RA-c) for c in (0.4,0.8,1.2)]
cv+=[roundrect(IW-SP,IH-SP,IR-SP),roundrect(IW-SP-1.6,IH-SP-1.6,IR-1.6)]+[quadr(cx,cy,3.8,3.8) for cx,cy in COL]+[quadr(0,-31,22,9)]
build('rueckwand.stl',cv,[(a,b,rueck(a)) for a,b in [(0,0.4),(0.4,0.8),(0.8,1.2),(1.2,3.0)]]+[(3.0,7.0,lippe_h)],spacing=3.0)

# ---------------- ESP-Halter (Quader auf Rechengitter). X quer, V = Koerper-z, W = Hoehe ueber Innenboden
def quaderteil(name,boxes):
    ax=[sorted({round(v,4) for b in boxes for v in b[i]}) for i in range(3)]
    n=[len(a)-1 for a in ax]; F=np.zeros(n,bool)
    c=[(np.array(a[:-1])+a[1:])/2 for a in ax]
    for b in boxes:
        m=[(c[i]>b[i][0])&(c[i]<b[i][1]) for i in range(3)]
        F[np.ix_(*m)]=True
    S=[]
    for d in range(3):
        u,v=(d+1)%3,(d+2)%3
        for idx in zip(*np.where(F)):
            for side in (0,1):
                j=list(idx); j[d]+=1 if side else -1
                if 0<=j[d]<n[d] and F[tuple(j)]: continue
                q=[]
                for du,dv in [(0,0),(1,0),(1,1),(0,1)]:
                    p=[0,0,0]; p[d]=ax[d][idx[d]+side]; p[u]=ax[u][idx[u]+du]; p[v]=ax[v][idx[v]+dv]; q.append(tuple(p))
                if not side: q=q[::-1]
                S+=[(q[0],q[1],q[2]),(q[0],q[2],q[3])]
    write(name,S)
def write(name,S):
    E=Counter()
    for t in S:
        k=[tuple(np.round(p,4)) for p in t]
        for i in range(3): E[(k[i],k[(i+1)%3])]+=1
    bad=sum(1 for (a,b),c in E.items() if c!=E.get((b,a),0)); multi=sum(1 for c in E.values() if c>1)
    A=np.array(S,float); vol=np.einsum('ij,ij->i',A[:,0],np.cross(A[:,1],A[:,2])).sum()/6
    print(name,'Dreiecke',len(S),'offene Kanten',bad,'Mehrfachkanten',multi,'Volumen',round(vol),'Masse',np.round(np.ptp(A.reshape(-1,3),axis=0),1))
    with open(name,'wb') as fh:
        fh.write(b'\0'*80+struct.pack('<I',len(S)))
        for t in A:
            nr=np.cross(t[1]-t[0],t[2]-t[0]); nr/=np.linalg.norm(nr)+1e-12
            fh.write(struct.pack('<12fH',*nr,*t.ravel(),0))
PCB_V0,PCB_V1,h=27.8,90.8,5.6
def both(x0,x1): return [(x0,x1),(-x1,-x0)]
B=[((-20,20),(20,92),(0,1.6))]
for xr in both(15.5,19.5): B.append((xr,(92,94.5),(0,1.6)))
for v0,v1 in [(PCB_V0,PCB_V0+2.4),(PCB_V1-2.4,PCB_V1)]:
    for xr in both(13.25,14.85): B.append((xr,(v0,v1),(1.6,8.2)))       # Federwand
    for xr in both(12.75,13.25): B.append((xr,(v0,v1),(h+1.75,8.2)))    # Rastnase
for xr in both(9.8,12.9): B.append((xr,(PCB_V0,PCB_V0+2.4),(1.6,h)))     # Auflage Antennenende
for xr in both(11.8,12.9): B.append((xr,(PCB_V1-2.4,PCB_V1),(1.6,h)))    # Auflage USB-Ende
for xr in both(10.0,12.9): B.append((xr,(PCB_V0-1.6,PCB_V0-0.15),(1.6,h+1.2)))  # Anschlag vorn
for xr in both(11.8,12.9): B.append((xr,(PCB_V1+0.15,92),(1.6,h+1.2)))   # Anschlag hinten
quaderteil('esp_halter.stl',B)

# ---------------- Sockel (Keil, 10 Grad) mit 4 Verbinderloechern senkrecht zur Schraege
t10=np.radians(10); ct,st=np.cos(t10),np.sin(t10)
D=73*ct; HR=9.0; HF=HR+73*st
hx,hy,cr=112.0,D/2,3.0
TL=7.0                          # Lochtiefe
def sockel():
    pts=[]
    for sx,sy,a0 in [(1,1,0),(-1,1,90),(-1,-1,180),(1,-1,270)]:
        for a in np.radians(np.linspace(a0,a0+90,10)): pts.append((sx*(hx-cr)+cr*np.cos(a),sy*(hy-cr)+cr*np.sin(a)+hy))
    out_=np.array(pts)
    rects=[(x,(z-12)*ct,LW/2,LT/2*ct) for x in VX for z in VZ]
    P=np.vstack([out_]+[quadr(x,d,a,b) for x,d,a,b in rects])
    g=np.stack(np.meshgrid(np.arange(-106,107,4.0),np.arange(5,D-4,4.0)),-1).reshape(-1,2)
    g=g[cKDTree(P).query(g)[0]>1.0]; P=np.vstack([P,g])
    tri=Delaunay(P).simplices.copy()
    a,b,c=P[tri[:,0]],P[tri[:,1]],P[tri[:,2]]
    ar=(b-a)[:,0]*(c-a)[:,1]-(b-a)[:,1]*(c-a)[:,0]
    tri[ar<0]=tri[ar<0][:,[0,2,1]]; tri=tri[np.abs(ar)>1e-7]
    cen=P[tri].mean(1)
    inh=np.zeros(len(tri),bool)
    for x,d,a_,b_ in rects: inh|=box(cen,x,d,a_,b_)
    top=lambda i:(P[i,0],P[i,1],HF-(HF-HR)*P[i,1]/D)
    deep=lambda i:(P[i,0],P[i,1]-TL*st,top(i)[2]-TL*ct)
    bot=lambda i:(P[i,0],P[i,1],0.0)
    S=[]
    edges={}
    for k,(i,j,l) in enumerate(tri):
        S.append((bot(i),bot(l),bot(j)))
        f=deep if inh[k] else top
        S.append((f(i),f(j),f(l)))
        for e in ((i,j),(j,l),(l,i)): edges[e]=k
    for (i,j),k in edges.items():
        n=edges.get((j,i))
        if n is None:   # Aussenkante
            S+=[(bot(i),bot(j),top(j)),(bot(i),top(j),top(i))]
        elif inh[k] and not inh[n]:   # Lochwand
            S+=[(deep(j),deep(i),top(i)),(deep(j),top(i),top(j))]
    write('sockel.stl',S)
sockel()

# ---------------- Verbinder: flach gedruckt, Rastzunge oben, Klemmsitz im Sockel
half=[(4.05,0),(4.05,3.0),(4.22,3.5),(4.22,4.5),(4.05,5.0),(4.05,9.45),(4.45,9.85),(4.45,10.25),(3.6,11.8),(2.0,11.8),(2.0,1.2)]
poly=half+[(-x,y) for x,y in half[::-1]]
def ohren(P):
    P=np.array(P,float)
    cr_=lambda a,b,c:(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
    if sum(P[i][0]*P[(i+1)%len(P)][1]-P[(i+1)%len(P)][0]*P[i][1] for i in range(len(P)))<0: P=P[::-1]
    idx=list(range(len(P))); T=[]
    while len(idx)>3:
        for k in range(len(idx)):
            i,j,l=idx[k-1],idx[k],idx[(k+1)%len(idx)]
            if cr_(P[i],P[j],P[l])<=1e-9: continue
            if any(min(cr_(P[i],P[j],P[m]),cr_(P[j],P[l],P[m]),cr_(P[l],P[i],P[m]))>=-1e-9 for m in idx if m not in (i,j,l)): continue
            T.append((i,j,l)); idx.pop(k); break
        else: raise SystemExit('Triangulation fehlgeschlagen')
    T.append(tuple(idx)); return P,T
def verbinder(name,T_=5.0):
    P,T=ohren(poly); v=lambda i,z:(P[i,0],P[i,1],z); S=[]
    for i,j,l in T: S+=[(v(i,0),v(l,0),v(j,0)),(v(i,T_),v(j,T_),v(l,T_))]
    for i in range(len(P)):
        j=(i+1)%len(P); S+=[(v(i,0),v(j,0),v(j,T_)),(v(i,0),v(j,T_),v(i,T_))]
    write(name,S)
verbinder('verbinder.stl')
