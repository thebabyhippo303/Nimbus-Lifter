import re,pickle,sys,collections,struct
src=open(sys.argv[1],errors='replace').read(); chains=pickle.load(open(sys.argv[2],'rb'))
pcs={int(n):[int(x,16) for x in b.split(',')] for n,b in re.findall(r'vnd_pcs_(\d+)\[\] = \{ ([^}]*) \}',src)}
raws={int(n):[int(x.strip().rstrip('ull'),16) for x in b.split(',')] for n,b in re.findall(r'vnd_raw_(\d+)\[\] = \{ ([^}]*) \}',src)}
comp=collections.defaultdict(set); masked=collections.defaultdict(set)
for k in pcs:
    for pc,w in zip(pcs[k],raws[k]): comp[pc].add(w); masked[pc].add(w&~0x7FF)
print('compiled programs',len(pcs),'pairs',sum(len(v) for v in pcs.values()),'distinct pcs',len(comp))
blocks=[x for c in chains for x in c]; print('blocks',len(blocks))
full=none=part=0; tot=hit=0; rows=[]; seen=set(); uniq=0
for off,ad,n,s,b in blocks:
    h=(ad,b)
    dup=h in seen; seen.add(h); uniq+=not dup
    c=0
    for q in range(n):
        w=int.from_bytes(b[8*q:8*q+8],'little'); pc=ad+q
        if w in comp[pc] or (w&~0x7FF) in masked[pc]: c+=1
    if not dup: tot+=n; hit+=c
    if c==n: full+=1
    elif c==0: none+=1
    else: part+=1
    if not dup and c<n: rows.append((n-c,n,hex(off),hex(ad)))
print(f'unique blocks {uniq}; pairs covered {hit}/{tot} ({100*hit/tot:.1f}%)')
print(f'all blocks: fully covered {full}, partly {part}, none {none}')
rows.sort(reverse=True); print('largest gaps (missing,size,elf offset,load addr):',rows[:12])
