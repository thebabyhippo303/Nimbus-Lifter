# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Test-only integer semantics from the IBM manual, with EM compatibility rules.

Uses Python integers and explicit modular arithmetic, independently of the IR
and C printer. The implementation deliberately evaluates all inputs first.
"""
MASK=(1<<32)-1


def signed32(n):return n if n<1<<31 else n-(1<<32)


def execute(i,registers,cr,xer):
    g=list(registers);n=i.name;a=registers[i.a];b=registers[i.b];s=registers[i.d]
    result=None;destination=i.d;carry=None;overflow=None;record=i.rc
    if i.spec.family=='immediate':
        if n=='mulli':result=signed32(a)*i.imm
        elif n=='subfic':
            full=(MASK-a)+(i.imm&MASK)+1;result=full;carry=full>>32
        elif n.startswith('addic'):
            full=a+(i.imm&MASK);result=full;carry=full>>32;record=n.endswith('.')
        else:result=(a if i.a else 0)+(i.imm*(65536 if n=='addis' else 1))
    elif i.spec.family=='arithmetic':
        if n=='neg':result=-a;overflow=a==1<<31
        else:
            left=MASK-a if n.startswith('subf') else a
            right=MASK if n.endswith('me') else 0 if n.endswith('ze') else b
            c=(xer>>29)&1 if n.endswith(('e','me','ze')) else int(n.startswith('subf'))
            full=left+right+c;result=full
            if n not in ('add','subf'):carry=full>>32
            x,y,z=signed32(left),signed32(right),signed32(result&MASK)
            overflow=(x<0)==(y<0) and (z<0)!=(x<0)
    elif i.spec.family=='multiply':
        x,y=(a,b) if n in ('mulhwu','divwu') else (signed32(a),signed32(b))
        if n.startswith('mul'):
            full=x*y;result=full if n=='mullw' else (full%(1<<64))//(1<<32)
            overflow=not -(1<<31)<=full<(1<<31)
        else:
            overflow=y==0 or n=='divw' and x==-(1<<31) and y==-1
            if overflow:result=MASK if n=='divw' and x<0 else 0
            else:
                result=abs(x)//abs(y)
                if (x<0)!=(y<0):result=-result
    elif i.spec.family=='compare':
        if n in ('cmpi','cmpli'):b=i.imm&MASK if n=='cmpi' else i.uimm
        x,y=(signed32(a),signed32(b)) if n in ('cmp','cmpi') else (a,b)
        field=(8 if x<y else 4 if x>y else 2)|((xer>>31)&1)
        shift=28-4*i.crd
        return g,(cr&~(15<<shift))|(field<<shift),xer
    elif i.spec.family in ('logical','logical_imm'):
        destination=i.a
        if i.spec.family=='logical_imm':
            b=i.uimm*(65536 if n in ('oris','xoris','andis.') else 1)
            result=s&b if n.startswith('and') else s^b if n.startswith('xor') else s|b
            record=n.startswith('and')
        elif n in ('extsb','extsh'):
            width=8 if n=='extsb' else 16
            result=s% (1<<width)
            if result>=1<<(width-1):result-=1<<width
        elif n=='cntlzw':result=32-s.bit_length()
        else:
            if n in ('andc','orc'):b=MASK-b
            result=s&b if n in ('and','andc','nand') else s|b if n in ('or','orc','nor') else s^b
            if n in ('nand','nor','eqv'):result=MASK-result
    elif i.spec.family=='shift':
        destination=i.a;amount=i.b if n=='srawi' else b%64
        if n=='slw':result=(s<<amount) if amount<32 else 0
        elif n=='srw':result=s>>amount if amount<32 else 0
        else:
            result=signed32(s)>>amount
            carry=int(signed32(s)<0 and ((s&((1<<amount)-1))!=0 or amount>=32))
    elif i.spec.family=='cr':
        if n=='mfcr':g[i.d]=cr
        elif n=='mtcrf':
            select=(i.word>>12)&255
            for field in range(8):
                if select&(128>>field):
                    mask=15<<(28-4*field);cr=(cr&~mask)|(s&mask)
        elif n=='mcrf':
            source=(cr>>(28-4*i.crs))&15;shift=28-4*i.crd
            cr=(cr&~(15<<shift))|(source<<shift)
        elif n=='mcrxr':
            shift=28-4*i.crd;cr=(cr&~(15<<shift))|((xer>>28)<<shift);xer&=0x1FFFFFFF
        else:
            left=bool(cr&(1<<(31-i.a)));right=bool(cr&(1<<(31-i.b)))
            operations={'crand':left and right,'crandc':left and not right,
                        'cror':left or right,'crorc':left or not right,
                        'crxor':left!=right,'creqv':left==right,
                        'crnand':not(left and right),'crnor':not(left or right)}
            mask=1<<(31-i.d);cr=(cr&~mask)|(mask if operations[n] else 0)
        return g,cr,xer
    elif i.spec.family=='rotate':
        destination=i.a;amount=(b if n=='rlwnm' else i.b)%32
        rotated=((s<<amount)|(s>>(32-amount)))&MASK
        begin=i.c;end=(i.word>>1)&31;mask=0;position=begin
        while True:
            mask|=1<<(31-position)
            if position==end:break
            position=(position+1)%32
        result=(a&~mask)|(rotated&mask) if n=='rlwimi' else rotated&mask
    else:raise ValueError('reference does not implement '+n)
    result&=MASK;g[destination]=result
    if carry is not None:xer=(xer&~(1<<29))|((carry&1)<<29)
    if i.oe:
        xer=(xer&~(1<<30))|(int(overflow)<<30)
        if overflow:xer|=1<<31
    if record:cr=(cr&0x0FFFFFFF)|((8 if result>>31 else 4 if result else 2)|((xer>>31)&1))<<28
    return g,cr,xer
