#!/usr/bin/env python3
"""ISO9660 lister/extractor (read-only on the ISO). usage: isolist.py ISO [list|extract OUTDIR]"""
import sys, struct, os
SEC=2048
def rd(f,lba,n=1):
    f.seek(lba*SEC); return f.read(n*SEC)
def parse_dir(f,lba,size,path,out,parents=()):
    if lba in parents or len(parents)>=64 or size>32*1024*1024:
        raise ValueError("invalid ISO directory graph")
    end=os.fstat(f.fileno()).st_size
    if lba*SEC+size>end:
        raise ValueError("directory outside ISO")
    f.seek(lba*SEC); buf=f.read(size)
    if len(buf)!=size:
        raise ValueError("truncated ISO directory")
    pos=0
    while pos<size:
        l=buf[pos]
        if l==0:
            pos=(pos//SEC+1)*SEC; continue
        if l<34 or pos+l>size:
            raise ValueError("invalid ISO directory record")
        rec=buf[pos:pos+l];pos+=l
        elba=struct.unpack_from('<I',rec,2)[0];esz=struct.unpack_from('<I',rec,10)[0]
        flags=rec[25];nl=rec[32]
        if not nl or nl+33>l or elba*SEC+esz>end:
            raise ValueError("bad ISO member extent")
        name=rec[33:33+nl].decode('latin1')
        if name in ('\x00','\x01'):continue
        name=name.split(';')[0]
        if name in ('','.','..') or any(c in name for c in ('/','\\','\x00')):
            raise ValueError("unsafe ISO path")
        if len(out)>=1000000:raise ValueError("too many ISO entries")
        full=path+'/'+name
        if flags&2:
            out.append((full+'/',elba,esz,flags));parse_dir(f,elba,esz,full,out,parents+(lba,))
        else:
            out.append((full,elba,esz,flags))

def walk(iso):
    f=open(iso,'rb')
    try:
        pvd=rd(f,16)
        if len(pvd)!=SEC or pvd[:6]!=b'\x01CD001' or struct.unpack_from('<H',pvd,128)[0]!=SEC:
            raise ValueError("expected a 2048-byte sector ISO9660 primary descriptor")
        root=pvd[156:190]
        elba=struct.unpack_from('<I',root,2)[0];esz=struct.unpack_from('<I',root,10)[0]
        out=[];parse_dir(f,elba,esz,'',out)
        return f,out,pvd
    except BaseException:
        f.close()
        raise

if __name__=='__main__':
    iso=sys.argv[1]; cmd=sys.argv[2] if len(sys.argv)>2 else 'list'
    f,out,pvd=walk(iso)
    if cmd=='list':
        for p,l,s,fl in out: print(f"{l}\t{s}\t{p}")
    elif cmd=='extract':
        od=sys.argv[3]
        for p,l,s,fl in out:
            dst=od+p
            if p.endswith('/'): os.makedirs(dst,exist_ok=True); continue
            os.makedirs(os.path.dirname(dst),exist_ok=True)
            f.seek(l*SEC); n=s
            with open(dst,'wb') as o:
                while n>0:
                    c=f.read(min(n,1<<24)); o.write(c); n-=len(c)
