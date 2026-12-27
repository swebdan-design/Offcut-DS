import struct,sys,statistics as st
for path in sys.argv[1:]:
    d=open(path,'rb').read();p=12;ch={}
    while p<len(d):
        i,n=d[p:p+4],struct.unpack('<I',d[p+4:p+8])[0]
        if i==b'LIST':
            q=p+12
            while q<p+8+n:
                j,m=d[q:q+4],struct.unpack('<I',d[q+4:q+8])[0];ch[j]=d[q+8:q+8+m];q+=8+m+(m&1)
        p+=8+n+(n&1)
    rec=lambda k,f:[struct.unpack_from(f,ch[k],o) for o in range(0,len(ch[k]),struct.calcsize(f))]
    ph=rec(b'phdr','<20sHHHIII');pb=rec(b'pbag','<HH');pg=rec(b'pgen','<HH');ih=rec(b'inst','<20sH');ib=rec(b'ibag','<HH');ig=rec(b'igen','<HH');sh=rec(b'shdr','<20sIIIIIBbHH')
    print(path.split('/')[-1],'%.1f MB'%(len(d)/2**20),'presets',len(ph)-1,'index KB',sum(len(ch[k]) for k in(b'phdr',b'pbag',b'pgen',b'inst',b'ibag',b'igen',b'shdr'))//1024)
    def gens(b,g,i):return dict(g[b[i][0]:b[i+1][0]])
    rows=[]
    for a in range(len(ph)-1):
        ss=set();maxlay=0;zones=[]
        for z in range(ph[a][3],ph[a+1][3]):
            g=gens(pb,pg,z)
            if 41 not in g:continue
            k0=g.get(43,0x7f00);v0=g.get(44,0x7f00);ii=g[41]
            for y in range(ih[ii][1],ih[ii+1][1]):
                h=gens(ib,ig,y)
                if 53 not in h:continue
                k=h.get(43,0x7f00);v=h.get(44,0x7f00)
                lo,hi=max(k&255,k0&255),min(k>>8,k0>>8);vl,vh=max(v&255,v0&255),min(v>>8,v0>>8)
                if lo<=hi and vl<=vh:zones.append((lo,hi,vl,vh,h[53]));ss.add(h[53])
        lay=max(sum(1 for z in zones if z[0]<=n<=z[1] and z[2]<=100<=z[3]) for n in range(36,85)) if zones else 0
        full=sum((sh[s][2]-sh[s][1])*2 for s in ss)
        # slim load: one velocity layer (100), mono side only, keys C2-C6, resampled to <=32.7k, cut at loop end
        us={z[4] for z in zones if z[2]<=100<=z[3] and z[1]>=36 and z[0]<=84}
        slim=0
        for s in us:
            if sh[s][9]&2 and sh[s][8] in us:continue  # drop right half of stereo pairs
            slim+=(sh[s][2]-sh[s][1])*2*min(1,32728/sh[s][5])
        rows.append((full,slim,ph[a][0].split(b'\0')[0].decode('latin1'),ph[a][2],ph[a][1],lay))
    m=[r for r in rows if r[3]==0]
    f=[r[0]/2**20 for r in m];s=[r[1]/2**20 for r in m]
    print(' melodic',len(m),'full MB median %.2f max %.2f | slim MB median %.2f p90 %.2f max %.2f'%(st.median(f),max(f),st.median(s),sorted(s)[int(.9*len(s))],max(s)),'| slim under 2 MB:',sum(x<2 for x in s),'| under 1 MB:',sum(x<1 for x in s),'| layers per note median',st.median(r[5] for r in m),'max',max(r[5] for r in m))
    for r in m:
        if r[4] in(0,4,16,24,32,48,61,11): print('  %3d %-22s full %.2f slim %.2f MB layers %d'%(r[4],r[2],r[0]/2**20,r[1]/2**20,r[5]))
