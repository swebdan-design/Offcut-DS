import numpy as np
rng=np.random.default_rng(7)
FS=32728.5
print('== swing/time claims')
b=86;s16=60/b/4
print('58%% swing at 86: %.1f ms late'%((0.58*2*s16-s16)*1e3),'| 8 bars @90: %.2f s'%(8*4*60/90),'| 16 bars @40: %.0f s, @86 %.1f s'%(16*4*60/40,16*4*60/86))
print('== memory (seconds of pool)')
for n,p in(('DS 4MB',4096-1100),('DSi 16MB',16384-1600)):
    print(n,'pool KB',p,{k:round(p*1024/r,0) for k,r in(('32k16',FS*2),('22k16',22050*2),('32k ima4',FS/2),('11k8',11025))})
for bars,bpm in((4,90),(8,90),(8,86),(16,90)):
    t=bars*240/bpm; print(bars,bpm,'%.1fs'%t,'32k16 mono %.2f MiB'%(t*FS*2/2**20),'22k %.2f'%(t*44100/2**20))
print('== event store: dense grid vs list')
print('dense 64pat x256step x65trk x8B = %.1f MB'%(64*256*65*8/2**20),'| 16384-event pool = %d KB'%(16384*8/1024))
print('busy 16-bar pattern events',16*(16+4+4+8+16),' -> patterns that busy in pool: %.0f'%(16384/(16*48)))
print('== latency monte carlo ms (event to speaker)')
N=200000;blk=128/FS*1e3
def lat(poll):
    # input seen at next poll, quantised to next block boundary, plays 2 blocks later; + 0..blk phase
    t=rng.uniform(0,1000,N);seen=np.ceil(t/poll)*poll;start=np.ceil(seen/blk)*blk+2*blk
    d=start-t;return d.mean(),np.percentile(d,5),np.percentile(d,95),d.std()
for n,p in(('60 Hz input (ETCH today)',1000/59.83),('input every audio block',blk)): print(n,'mean %.1f p5 %.1f p95 %.1f sd %.1f'%lat(p))
print('== choke click: energy above 4 kHz vs hard cut')
n=4096;t=np.arange(n)/FS
def hf(f):
    out=[]
    for ph in np.linspace(0,2*np.pi,32,False):
        x=np.sin(2*np.pi*110*t+ph)*0.8;g=np.ones(n);c=n//2;L=int(f*FS/1e3)
        g[c:]=0
        if L:g[c:c+L]=np.linspace(1,0,L)
        X=np.abs(np.fft.rfft(x*g*np.hanning(n)))**2;fr=np.fft.rfftfreq(n,1/FS);out.append(X[fr>4000].sum())
    return np.mean(out)
h=hf(0)
for f in(1,2,3,5):print(f,'ms: %.0f dB'%(10*np.log10(hf(f)/h)))
print('== interpolation error (dB below signal)')
def snr(f,r,mode):
    m=6000;pos=np.arange(m)*r;src=np.round(np.sin(2*np.pi*f/FS*np.arange(int(m*r)+4))*30000);i=pos.astype(int);fr=pos-i
    y=src[i] if mode=='near' else src[i]*(1-fr)+src[i+1]*fr
    w=2*np.pi*f/FS*r*np.arange(m);A=np.c_[np.sin(w),np.cos(w)];c=np.linalg.lstsq(A,y,rcond=None)[0];e=y-A@c
    return 10*np.log10(np.mean((A@c)**2)/np.mean(e**2))
for st in(-3,-12,7):
    print(st,{f:(round(snr(f,2**(st/12),'near')),round(snr(f,2**(st/12),'lin'))) for f in(200,1000,4000)},'(raw, linear)')
print('== streaming KB/s needed: mono 32k16 %.0f, stereo %.0f; record master stereo %.0f'%(FS*2/1024,FS*4/1024,FS*4/1024))
