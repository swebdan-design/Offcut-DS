import re
exec(open('trans.py').read().split("for name,g in")[0])
# taps on the sounding hits: human late mean 25 ms sd 18 ms; app already removes its own fixed output delay
def ok(e,t):return np.mean(np.abs(e)<=t)*100
for name,g,beats in(('drum break',brk,4),('soft electric piano',keys,2)):
    raw=[];pull=[];hits=[];grid=[];att=[]
    for _ in range(25):
        x,on=g(.005);on=np.array(sorted(set(on)))/FS
        tg=on[::2] if name=='drum break' else on
        tap=tg+rng.normal(.025,.018,len(tg));f=np.array(det(x,32))/FS
        s16=60/90/4
        for a,t in zip(tap,tg):
            raw.append(a-t);p=a-.025;pull.append(p-t)
            q=f[np.argmin(abs(f-p))] if len(f) else p;hits.append((q if abs(q-p)<.06 else p)-t)
            grid.append(round(p/s16)*s16-t)
    print(name,'within 10 ms: raw %.0f%% | pulled back %.0f%% | +snap to hits %.0f%% | +snap to 1/16 %.0f%%'%tuple(ok(np.array(v),.010) for v in(raw,pull,hits,grid)))
import math
print('90->86 repitch %.2f st; 100->85 %.2f st'%(12*math.log2(86/90),12*math.log2(85/100)))
print('gap when 90 BPM slices play at 86, per beat ms: %.0f'%((60/86-60/90)*1e3),' 100->85: %.0f'%((60/85-60/100)*1e3))
# offline stretch cost: 512 hop, 1024 window, 64 candidates x 128 points then refine 16x128
mac=(64+16)*128;print('stretch cycles/sample ~%.0f -> 8 bar loop %.1f s at 67 MHz'%((mac*5+1024*12)/512,(mac*5+1024*12)/512*22.3*FS/67e6))
