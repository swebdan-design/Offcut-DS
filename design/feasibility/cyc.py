import re
# ARM9E-S issue cycles; +interlock when a result is used too soon
fn=None;F={}
for l in open('k.s'):
    m=re.match(r'^(k\d\w*):',l)
    if m: fn=m[1];F[fn]=[];continue
    if fn and (re.match(r'^\.L\d+:',l) or re.match(r'^\t[a-z]',l)): F[fn].append(l.strip())
def loop(b):
    lab={x[:-1]:i for i,x in enumerate(b) if x.endswith(':')};best=None
    for i,x in enumerate(b):
        m=re.match(r'b\w*\s+(\.L\d+)',x)
        if m and m[1] in lab and lab[m[1]]<i:
            c=b[lab[m[1]]:i+1]
            if best is None or len(c)>len(best): best=c
    return [x for x in best if not x.endswith(':')]
def cost(ins):
    ready={};t=0
    for rep in (0,1):
        if rep: t0=t
        for x in ins:
            op=x.split()[0];r=re.findall(r'\b(r\d+|ip|lr|sp|fp|sl)\b',x[len(op):])
            store=op.startswith('str');src=r if store or op.startswith(('cmp','tst')) else r[1:]
            if op.startswith(('mla','smla')): src=r[1:]
            for s in src: t=max(t,ready.get(s,0))
            c=1;lat=1
            if op.startswith('ldrd') or op.startswith('ldm'): c=2;lat=3
            elif op.startswith('ldrsh') or op.startswith('ldrh'): lat=3
            elif op.startswith('ldr'): lat=2
            elif re.match(r'smul|smla',op): lat=2
            elif op.startswith(('mul','mla')): c=2;lat=3
            elif x is ins[-1]: c=3
            elif re.match(r'b\w*\s+\.L',x): c=1
            if r and not store and not op.startswith(('cmp','tst','b')): ready[r[0]]=t+max(c,lat)
            if '!' in x or re.search(r'\], ',x):
                m=re.search(r'\[(\w+)',x); 
                if m: ready[m[1]]=t+1
            t+=c
    return t-t0,len(ins)
B=67027964/32728.5
print('cycles per output sample available: %.0f'%B)
for k,b in F.items():
    c,n=cost(loop(b)); print('%-15s %3d instr %3d cycles  %.2f%% per voice (no RAM wait)'%(k,n,c,100*c/B))
