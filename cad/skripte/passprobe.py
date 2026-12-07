import numpy as np, struct
from scipy.spatial import Delaunay
from collections import Counter
R, SPIEL, RAND = 18.0, 0.3, 1.2
def bez(p, n=24):
    t=np.linspace(0,1,n)[:,None]; p=np.array(p)
    return (1-t)**3*p[0]+3*(1-t)**2*t*p[1]+3*(1-t)*t**2*p[2]+t**3*p[3]
a0=np.arctan2(-np.sqrt(R*R-100),10)
arc=np.array([[R*np.cos(a),R*np.sin(a)] for a in np.linspace(a0,np.pi-a0,400)])
right=bez([(10,-np.sqrt(224)),(7.8,-16.8),(7.3,-18.5),(7.3,-22)])
left=right*[-1,1]
out=np.vstack([arc,left[1:],right[::-1][:-1]])  # geschlossener Umriss, gegen den Uhrzeigersinn
def dist(x):
    P=out; E=np.roll(out,-1,axis=0)-P; L=(E**2).sum(1); L[L==0]=1
    t=np.clip(((x-P)*E).sum(1)/L,0,1)
    return np.sqrt(((P+t[:,None]*E-x)**2).sum(1)).min()
def radius(th,off=0.0):
    d=np.array([np.cos(th),np.sin(th)]); hi=32.0
    while dist(hi*d)>off+1e-9 and hi>10: hi-=0.1
    lo,hi=hi,hi+0.1
    for _ in range(30):
        m=(lo+hi)/2
        lo,hi=(m,hi) if dist(m*d)<=off else (lo,m)
    return lo
th=np.linspace(0,2*np.pi,360,endpoint=False)
th=np.unique(np.concatenate([th,[np.arctan2(-y,x)%(2*np.pi) for x,y in [(7.6,22),(-7.6,22),(7.3,22.3),(-7.3,22.3),(8.5,22),(-8.5,22)]]]))
OEFF=22.0  # Öffnung oben für den 21-mm-Stecker
t0=np.arccos(OEFF/2/radius(np.arccos(OEFF/2/18.3),SPIEL)); t1=np.pi-t0
th=np.unique(np.concatenate([th,[t0,t1]]))
def offen(i): return t0 < (th[i]+th[(i+1)%len(th)])/2 < t1
rw,gi,go,rp=16.6,17.4,21.1,25.5
rings=[]
for t in th:
    ri=radius(t,SPIEL); ro=radius(t,SPIEL+RAND); assert ro<rp
    prof=[(rw,0),(gi,0),(gi,2.5),(go,2.5),(go,0),(rp,0),(rp,4),(ro,4),(ri,4),(rw,4)]
    P3=lambda r,z:(r*np.cos(t),r*np.sin(t),z)
    rings.append([P3(r,z) for r,z in prof]+[P3(ro,6),P3(ri,6)])
tri=[]; n=len(rings)
def quad(a,b,c,d): tri.extend([(a,b,c),(a,c,d)])
for i in range(n):
    A,B=rings[i],rings[(i+1)%n]
    for j in range(10):
        if j==7 and not offen(i):   # Kragen: Aussenwand, Oberseite, Innenwand
            for p,q in [(7,10),(10,11),(11,8)]: quad(A[p],A[q],B[q],B[p])
        else: quad(A[j],A[(j+1)%10],B[(j+1)%10],B[j])
    if offen(i)!=offen(i-1):        # Stirnflaechen an den Raendern der Oeffnung
        f=[A[7],A[10],A[11],A[8]]
        if offen(i-1): f=f[::-1]
        quad(*f)
def vol(T): T=np.array(T); return np.einsum('ij,ij->i',T[:,0],np.cross(T[:,1],T[:,2])).sum()/6
def check(T,name):
    E=Counter()
    for t in T:
        k=[tuple(np.round(v,5)) for v in t]
        for i in range(3): E[(k[i],k[(i+1)%3])]+=1
    bad=sum(1 for (a,b),c in E.items() if c!=1 or E.get((b,a),0)!=1)
    print(name,'Dreiecke',len(T),'offene Kanten',bad,'Volumen mm3',round(vol(T),1))
    assert bad==0 and vol(T)>0
def save(T,fn):
    with open(fn,'wb') as f:
        f.write(b'\0'*80+struct.pack('<I',len(T)))
        for t in T:
            v=np.array(t); nrm=np.cross(v[1]-v[0],v[2]-v[0]); nrm=nrm/np.linalg.norm(nrm)
            f.write(struct.pack('<12fH',*nrm,*v.ravel(),0))
if vol(tri)<0: tri=[(a,c,b) for a,b,c in tri]
check(tri,'Front'); save(tri,'passprobe_front.stl')
