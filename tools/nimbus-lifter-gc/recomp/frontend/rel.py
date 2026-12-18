# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""REL versions 1..3, based on the public WiiBrew-linked REL format.

Parsing and linking are separate. Relocation is transactional: an invalid import
or patch leaves every input module untouched.
"""
from dataclasses import dataclass
import struct
from .dol import Image,Section


def align(value,boundary):
    if boundary<=0 or boundary&(boundary-1):raise ValueError('REL alignment must be a power of two')
    return (value+boundary-1)&-boundary


@dataclass(frozen=True)
class Module:
    identifier: int
    version: int
    sections: tuple[Section,...]
    imports: tuple[tuple[int,tuple],...]
    prolog: int
    epilog: int
    unresolved: int
    base: int
    end: int

    def image(self):return Image(tuple(s for s in self.sections if s.data),self.prolog)


def load(data,base,bss=None):
    """bss: the address OSLink was given for the module's BSS (None: right after the image)."""
    if len(data)<0x40:raise ValueError('truncated REL header')
    identifier,_,_,count,table,_,_,version,bss_size,rel_offset,imports,import_size=struct.unpack_from('>12I',data)
    header={1:0x40,2:0x48,3:0x4C}.get(version)
    if header is None or len(data)<header or not identifier:raise ValueError('invalid REL version or module id')
    alignment,bss_align=struct.unpack_from('>2I',data,0x40) if version>=2 else (32,32)
    if align(base,alignment)!=base or base<0 or base+len(data)>1<<32:raise ValueError('invalid REL base')
    if table<header or table+8*count>len(data):raise ValueError('invalid REL section table')
    if import_size%8 or imports+import_size>len(data) or import_size and imports<header:raise ValueError('invalid REL import table')
    sections=[];extent=base+len(data);bss_total=0;file_intervals=[]
    for index in range(count):
        packed,size=struct.unpack_from('>2I',data,table+index*8)
        offset=packed&~1;executable=bool(packed&1)
        if not size:sections.append(Section(index,0,b'',executable,offset));continue
        if offset:
            if offset<header or offset+size>len(data):raise ValueError('REL section outside file')
            if any(offset<b and a<offset+size for a,b in file_intervals):raise ValueError('overlapping REL sections')
            file_intervals.append((offset,offset+size));address=base+offset;body=data[offset:offset+size]
        else:
            bss_total+=size
            if bss_total>bss_size:raise ValueError('REL BSS sections exceed header size')
            address=align(extent if bss is None else bss+bss_total-size,bss_align);extent=max(extent,address+size)
            if extent>1<<32:raise ValueError('REL BSS address overflow')
            body=bytes(size)
        if executable and (address|size)&3:raise ValueError('unaligned REL code')
        sections.append(Section(index,address,body,executable,offset))
    if bss_total!=bss_size:raise ValueError('REL BSS size mismatch')
    entry=[]
    for j in range(3):
        index=data[0x30+j];offset=struct.unpack_from('>I',data,0x34+j*4)[0]
        if not index:entry.append(0);continue
        if index>=count or offset>=len(sections[index].data):raise ValueError('invalid REL entry point')
        entry.append(sections[index].address+offset)
    streams=[];seen=set()
    for position in range(imports,imports+import_size,8):
        module,stream=struct.unpack_from('>2I',data,position)
        if module in seen:raise ValueError('duplicate REL import')
        seen.add(module)
        if stream<rel_offset or stream<header:raise ValueError('invalid REL relocation stream')
        rows=[]
        while True:
            if stream+8>len(data):raise ValueError('unterminated REL relocations')
            row=struct.unpack_from('>HBBI',data,stream);stream+=8
            rows.append(row)
            if row[1]==203:break
        streams.append((module,tuple(rows)))
    return Module(identifier,version,tuple(sections),tuple(streams),*entry,base,extent)


def patch(buffer,offset,kind,target,place):
    if not 0<=target<1<<32:raise ValueError('REL target address overflow')
    width=2 if kind in (3,4,5,6) else 4
    if offset<0 or offset+width>len(buffer) or offset&(width-1):raise ValueError('REL patch out of bounds or unaligned')
    if kind==1:value=target
    elif kind in (3,4,5,6):
        if kind==3 and target>65535:raise ValueError('ADDR16 overflow')
        value=(target if kind in (3,4) else target>>16 if kind==5 else (target+0x8000)>>16)&65535
    elif kind in (2,7,8,9,10,11,12,13):
        relative=kind>=10
        displacement=target-place if relative else target
        displacement=(displacement+(1<<31))%(1<<32)-(1<<31)
        bits=26 if kind in (2,10) else 16
        if displacement&3 or not -(1<<(bits-1))<=displacement<(1<<(bits-1)):
            raise ValueError('REL branch relocation overflow or misalignment')
        mask=((1<<bits)-1)&~3
        previous=int.from_bytes(buffer[offset:offset+4],'big')
        value=(previous&~mask)|(displacement&mask)
        if kind in (8,9,12,13):
            prediction=(kind in (8,12)) != (displacement<0)
            value=(value&~0x200000)|(0x200000 if prediction else 0)
    else:raise ValueError(f'unsupported REL relocation {kind}')
    buffer[offset:offset+width]=value.to_bytes(width,'big')


def link(module,modules=()):
    peers={module.identifier:module}
    for other in modules:
        if other.identifier in peers:raise ValueError('duplicate REL module identifier')
        peers[other.identifier]=other
    bodies=[bytearray(s.data) for s in module.sections]
    for identifier,rows in module.imports:
        if identifier and identifier not in peers:raise ValueError(f'unresolved REL import {identifier}')
        section=None;offset=0
        for delta,kind,index,addend in rows:
            if kind==203:break
            if kind==202:
                if index>=len(bodies) or not bodies[index]:raise ValueError('invalid REL patch section')
                section=index;offset=0;continue
            offset+=delta
            if kind in (0,201):continue
            if section is None:raise ValueError('REL patch before SECTION')
            target=addend
            if identifier:
                sections=peers[identifier].sections
                if index>=len(sections) or not sections[index].data or addend>len(sections[index].data):
                    raise ValueError('invalid REL symbol section or offset')
                target+=sections[index].address
            patch(bodies[section],offset,kind,target,module.sections[section].address+offset)
    sections=tuple(Section(s.index,s.address,bytes(bodies[s.index]),s.executable,s.offset) for s in module.sections)
    return Module(module.identifier,module.version,sections,module.imports,module.prolog,module.epilog,module.unresolved,module.base,module.end)
