import sys, struct
sys.path.insert(0,"tools"); import agb_sat_inventory as q
g, wd = sys.argv[1], sys.argv[2]
r=q.Rom("/home/charles-ruble/Games/GBA/%s/intake/x/rom.gba"%g); B=q.B
known=set(int(l.split("\t")[0],16) for l in open(wd+"/tilemaps.tsv") if not l.startswith("#"))
code_end=int(sys.argv[3],16)
out=[]
for o in range(code_end-B, r.n-0x1c, 4):
    a=B+o
    if a in known or not q.is_tilemap(r,a): continue
    x,y=r.u16(a),r.u16(a+2); t,ts,p,pl,m=r.u32(a+8),r.u32(a+12),r.u32(a+16),r.u16(a+22),r.u32(a+24)
    if not (t%4==0 and (p==0 or p%2==0) and (m==0 or m%2==0) and pl in (16,32,48,64,80,96,112,128,144,160,176,192,208,224,240,256) and ts%32==0 and r.u8(a+6)<=16): continue
    if t < code_end or (p and p<code_end) or (m and m<code_end): continue
    refs=sum(1 for k in range(0,r.n-3,4) if struct.unpack_from("<I",r.b,k)[0]==a)
    out.append((a,x,y,t,ts,p,pl,m,refs))
for x in out: print("%08x %dx%d tiles %08x+%d pal %08x(%d) map %08x refs %d"%x)
print(len(out))
