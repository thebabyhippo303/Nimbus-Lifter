"""Bind the Nimbus PSP intake reports to Allegrex discovery."""
import csv
import json
import subprocess
import sys

from profile_io import number, words


def prepare(p,tool,image,dst):
    o = p.options
    sys.path.insert(0,str(tool))
    import elf_psp
    try:
        elf = elf_psp.PspElf(image.read_bytes()).parse()
    except elf_psp.ElfError as exc:
        raise ValueError('malformed PSP ELF') from exc
    with (dst/'imports.tsv').open('w',newline='') as f:
        report = csv.writer(f,delimiter='\t',lineterminator='\n')
        report.writerow(['library','nid','name','stub'])
        for lib in elf.import_libs:
            for entry in lib.imports:
                if not entry.is_var and entry.stub_addr:
                    report.writerow([lib.name,f'{entry.nid:08x}',entry.name or '',f'{entry.stub_addr:08x}'])
    if hasattr(p,'packed_region'):
        if o.get('overlay_format','pack')!='pack':
            raise ValueError('pack_member requires packed ELF overlays')
        start,size = p.packed_region
        if size<=0 or start+size>p.media.stat().st_size:
            raise ValueError('PSP pack is outside its disc image')
        table=dst/'packed.tsv'
        # The original scanner has optional NID name sources. Empty roots
        # leave import labels to the executable and caller's import table.
        subprocess.run([sys.executable,'-IB',tool/'overlays_report.py',p.media,
                        str(start//2048),str(size),table,'',''],check=True)
        with table.open() as f:
            entries=list(csv.DictReader(f,delimiter='\t'))
        if not entries:
            raise ValueError('no PSP overlay ELFs found')
        regions=[]
        previous=0
        with p.media.open('rb') as f:
            for row in entries:
                pos,n = int(row['offset'],0),int(row['size_guess'])
                if n<=0 or n>16<<20 or pos<previous or pos+n>size:
                    raise ValueError('invalid PSP overlay extent')
                previous=pos+n
                f.seek(start+pos)
                bank=elf_psp.PspElf(f.read(n))
                code=[(s.vaddr,s.vaddr+s.memsz) for s in bank.segments
                      if s.type==1 and s.flags&1 and s.filesz]
                if (bank.type!=0xffa8 or bank.machine!=8 or not code or
                        len(bank.segments)!=bank.phnum or len(bank.sections)!=bank.shnum):
                    raise ValueError('invalid packed Allegrex ELF')
                regions.extend(code)
        lo=min(t[0] for t in regions)
        hi=max(t[1] for t in regions)
        if 'overlay_region' not in o:
            loads=[s for s in elf.segments if s.type==1]
            if (not any((s.vaddr+s.memsz+3)&~3==lo for s in loads)
                    or not any(s.vaddr==hi for s in loads)):
                raise ValueError('ambiguous bank bounds, supply overlay_region')
            o['overlay_region']=[lo,hi]
        left,right=words(o['overlay_region'],2,'overlay_region')
        if not left<=lo<hi<=right:
            raise ValueError('packed ELF outside overlay region')
        o.update(iso=str(p.media),overlays=str(table),pack_extent=start//2048)
        return len(entries)
    if o.get('overlay_format')=='mwo3' and 'overlays' not in o:
        archive=p.file(o.get('archive'),'archive')
        sys.path.insert(0,str(tool.parent/'psp-intake'))
        import mwo_report
        summary,rows=mwo_report.report(archive,image)
        bases=sorted({r['load_base'] for r in rows})
        if not bases:
            raise ValueError('empty MWo3 archive')
        strides={b-a for a,b in zip(bases,bases[1:])}
        stride=number(o.get('overlay_bank_bytes',next(iter(strides),0)),1)
        span=[bases[0],bases[-1]+stride]
        if (len(strides)>1 or strides and stride not in strides or
                number(o.get('overlay_members',len(rows)))!=len(rows) or
                words(o.get('overlay_region',span),2,'overlay_region')!=tuple(span)):
            raise ValueError('inconsistent MWo3 bank configuration')
        table=dst/'MWO-OVERLAYS.tsv'
        with table.open('w', newline='') as f:
            writer=csv.DictWriter(f,fieldnames=list(rows[0]),delimiter='\t',lineterminator='\n')
            writer.writeheader()
            writer.writerows(rows)
        (dst/'MWO-REPORT.json').write_text(json.dumps(summary,indent=2)+'\n')
        o.update(overlays=str(table),overlay_region=span,
                 overlay_members=len(rows),overlay_bank_bytes=stride)
        return len(rows)
    return 0
