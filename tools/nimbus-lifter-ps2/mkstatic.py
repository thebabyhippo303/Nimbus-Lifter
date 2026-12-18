import pickle,sys,hashlib,shutil,re,collections,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)));   # 2.2: the tool's own folder (was a fixed laptop path)
sys.setrecursionlimit(20000); import vu1aot
chains=pickle.load(open(sys.argv[1],'rb')); src=sys.argv[2]; out=sys.argv[3]
shutil.rmtree(out,ignore_errors=True); shutil.copytree(src,out)
txt=open(sys.argv[4],errors='replace').read()
comp=collections.defaultdict(set)
pcs={int(n):[int(x,16) for x in b.split(',')] for n,b in re.findall(r'vnd_pcs_(\d+)\[\] = \{ ([^}]*) \}',txt)}
raws={int(n):[int(x.strip().rstrip('ull'),16) for x in b.split(',')] for n,b in re.findall(r'vnd_raw_(\d+)\[\] = \{ ([^}]*) \}',txt)}
for k in pcs:
    for pc,w in zip(pcs[k],raws[k]): comp[pc].add(w&~0x7FF)
lines=[];done=set();imgs=set();blocks=0
for c in chains:
    st=bytearray(16384)
    for off,ad,n,s,b in c:
        st[8*ad:8*ad+8*n]=b
        need=[ad+q for q in range(n) if (int.from_bytes(b[8*q:8*q+8],'little')&~0x7FF) not in comp[ad+q]]
        if not need: continue
        im=bytes(st); k=hashlib.sha256(im).hexdigest()[:16]; bk=hashlib.sha256(bytes([ad&255,ad>>8])+b).hexdigest()
        if bk in done: continue
        done.add(bk); blocks+=1
        if k not in imgs: imgs.add(k); open(f'{out}/{k}.imem','wb').write(im)
        covered=set(); starts=[]; left=set(need)
        while left:
            x=min(left); starts.append(x); r=vu1aot.reachable(im,x); covered|=set(r); left-=covered; left.discard(x)
        lines.append(f'{k} '+','.join('%03x'%x for x in starts))
open(out+'/static_programs.txt','w').write('\n'.join(lines)+'\n')
print('unique uncovered blocks',blocks,'images',len(imgs),'total starts',sum(l.count(',')+1 for l in lines))
