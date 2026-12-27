import numpy as np
FS=32728;rng=np.random.default_rng(3)
def drum(kind):
    n=int(FS*{'k':.25,'s':.18,'h':.05}[kind]);t=np.arange(n)/FS
    if kind=='k':return np.sin(2*np.pi*(50*t+ (120*.03)*(1-np.exp(-t/.03))))*np.exp(-t/.09)
    if kind=='s':return (rng.normal(size=n)*.35+np.sin(2*np.pi*190*t)*.5)*np.exp(-t/.05)
    return np.diff(rng.normal(size=n+1))*.12*np.exp(-t/.012)
def ep(f,n):
    t=np.arange(n)/FS;a=np.minimum(1,t/.012);return a*np.exp(-t/.9)*(np.sin(2*np.pi*f*t)+.35*np.sin(4*np.pi*f*t)*np.exp(-t/.2)+.1*np.sin(2*np.pi*7*f*t)*np.exp(-t/.05))
def brk(noise):
    s=int(FS*60/90/4);x=np.zeros(s*32+FS);on=[]
    for i in range(32):
        k=[c for c,p in(('k',[0,7,10,16,23,26]),('s',[4,12,20,28,31]),('h',range(0,32,2))) if i in p]
        if not k:continue
        o=i*s+int(rng.normal(0,.006)*FS);o=max(o,0);on.append(o)
        for c in k:d=drum(c)*rng.uniform(.6,1);x[o:o+len(d)]+=d
    return x+rng.normal(size=len(x))*noise,on
def keys(noise):
    s=int(FS*60/90/2);x=np.zeros(s*16+2*FS);on=[]
    for i in range(0,16,2):
        o=i*s+(s//2 if i%4 else 0);on.append(o);r=rng.choice([174.6,155.6,207.7,138.6])
        for m in(1,1.189,1.498,1.782):d=ep(r*m,int(FS*1.3));x[o:o+len(d)]+=d*.25
    return x+rng.normal(size=len(x))*noise,on
def det(x,thr,hop=128,gap=.06):
    x=np.round(x/np.abs(x).max()*32000).astype(np.int64);d=np.abs(np.diff(x,prepend=0)) # integer-only first difference
    e=np.add.reduceat(d,np.arange(0,len(d)-hop,hop))//hop+8;f=[];slow=e[0];last=-1e9
    for i,v in enumerate(e):
        if v*16>slow*thr and v>60 and (i*hop-last)>gap*FS:f.append(i*hop);last=i*hop;slow=v
        slow+=(v-slow)>>2
    return f
def score(f,on,tol=.02):
    u=set();h=0
    for o in on:
        c=[j for j,a in enumerate(f) if abs(a-o)<tol*FS and j not in u]
        if c:u.add(c[0]);h+=1
    return h/max(len(on),1),h/max(len(f),1)
for name,g in(('drum break',brk),('soft electric-piano loop',keys)):
  for noise in(.001,.01,.03):
    best=None
    for thr in(20,24,32,40,56):
        S=[g(noise) for _ in range(12)];r=[score(det(x,thr),on) for x,on in S]
        R,P=np.mean(r,0);F=2*R*P/(R+P+1e-9)
        if best is None or F>best[0]:best=(F,R,P,thr)
    print('%-26s hiss %.3f  found %.0f%%  correct %.0f%%  (sens %d)'%(name,noise,best[1]*100,best[2]*100,best[3]))
