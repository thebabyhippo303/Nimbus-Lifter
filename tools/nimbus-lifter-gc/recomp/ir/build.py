# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Lift decoded instructions into typed value operations and explicit observations.

Semantics follow EM-1..45 of the owner's redacted specification. Runtime calls
are ABI operations; no generated C or external implementation is consulted.
"""
import struct
from dataclasses import replace
from .ops import Builder, Expr, Function, InstructionIR, MemoryAccess, Node, Type, const, expr
from .cfg import analyse,cycle_regions
from ..frontend.decode import decode, signed, rotate_mask, INLINE_SPRS
from ..passes.cleanup import prune

U32,U64,I32,I64,F64,BOOL = Type.U32,Type.U64,Type.I32,Type.I64,Type.F64,Type.BOOL


def cast(value, type): return expr("cast",value,type=type)
def binary(op,a,b,type=U32): return expr(op,a,b,type=type)
def helper(name,*args,type=U32): return expr("helper",name,*args,type=type)
def choose(test,a,b,type=U32): return expr("select",test,a,b,type=type)
def invert(a): return expr("~",a)
def compare(op,a,b): return binary(op,a,b,BOOL)


class Lifter(Builder):
    def __init__(self, instruction, function_range, loops, return_points, budget,
                 movie_interval=False):
        super().__init__()
        self.i=instruction
        self.range=function_range
        self.loops=loops
        self.return_points=return_points
        self.budget=budget
        self.movie_interval=movie_interval

    def g(self,n): return self.read(f"gpr[{n}]")
    def f(self,n,lane=0): return self.read(f"{'ps1' if lane else 'fpr'}[{n}]",F64)
    def wg(self,n,v): self.write(f"gpr[{n}]",v)
    def wf(self,n,v,lane=0): self.write(f"{'ps1' if lane else 'fpr'}[{n}]",v)
    def cr(self,n,v): self.write(f"cr:{n}",v)
    def ca(self,v): self.write("xer:ca",cast(v,U32))
    def record(self,value):
        relation=choose(compare("<",cast(value,I32),const(0,I32)),const(8),
                        choose(compare("==",value,const(0)),const(2),const(4)))
        self.cr(0,binary("|",relation,self.read("xer:so")))
    def fp_record(self):
        if self.i.rc:
            self.cr(1,binary(">>",self.read("fpscr"),const(28)))
    def fault_exit(self):
        self.condition(compare("!=",self.read("exception"),const(0)),[Node("return",())])
    def ea(self, quantized=False, immediate_only=False, indexed=False):
        i=self.i
        update=i.name.endswith(("u","ux"))
        base=self.g(i.a) if i.a or update else const(0)
        if immediate_only:
            return self.let(base)
        offset=self.g(i.b) if indexed or i.name.endswith("x") or i.name in ("stwcx.",) else const(signed(i.word,12) if quantized else i.imm)
        return self.let(binary("+",base,offset))
    def immediate(self):
        i=self.i; n=i.name
        a=const(0) if i.a==0 and n in ("addi","addis") else self.g(i.a)
        imm=const(i.imm << 16 if n=="addis" else i.imm)
        if n=="mulli":
            value=cast(binary("*",cast(cast(a,I32),I64),const(i.imm,I64),I64),U32)
        elif n in ("subfic","addic","addic."):
            left=invert(a) if n=="subfic" else a
            wide=self.let(binary("+",binary("+",cast(left,U64),cast(imm,U64),U64),const(n=="subfic",U64),U64))
            value=cast(wide,U32)
            self.ca(binary(">>",wide,const(32),U64))
        else:
            value=binary("+",a,imm)
        result=self.let(value); self.wg(i.d,result)
        if n=="addic.": self.record(result)
    def logical_imm(self):
        i=self.i; n=i.name
        immediate=i.uimm << (16 if n in ("oris","xoris","andis.") else 0)
        result=self.let(binary("&" if n.startswith("and") else "^" if n.startswith("xor") else "|",self.g(i.d),const(immediate)))
        self.wg(i.a,result)
        if n.startswith("and"): self.record(result)
    def compare(self):
        i=self.i
        a=self.g(i.a)
        b=const(i.uimm if i.name=="cmpli" else i.imm) if i.name.endswith("i") else self.g(i.b)
        if i.name in ("cmp","cmpi"): a,b=cast(a,I32),cast(b,I32)
        relation=choose(compare("<",a,b),const(8),choose(compare(">",a,b),const(4),const(2)))
        self.cr(i.crd,binary("|",relation,self.read("xer:so")))
    def arithmetic(self):
        i=self.i; n=i.name; a=self.g(i.a)
        if n=="neg":
            result=self.let(binary("-",const(0),a))
            if i.oe: self.call("nimbus_ppc_set_xer_ov",compare("==",a,const(0x80000000)))
        else:
            left=invert(a) if n.startswith("subf") else a
            right=const(0xFFFFFFFF) if n.endswith("me") else const(0) if n.endswith("ze") else self.g(i.b)
            carry=self.read("xer:ca") if n.endswith(("e","me","ze")) else const(n.startswith("subf"))
            wide=self.let(binary("+",binary("+",cast(left,U64),cast(right,U64),U64),cast(carry,U64),U64))
            result=self.let(cast(wide,U32))
            if n not in ("add","subf"):
                self.ca(binary(">>",wide,const(32),U64))
            if i.oe:
                self.call("nimbus_ppc_set_xer_ov",helper("nimbus_ppc_add_overflowed",left,right,result,type=BOOL))
        self.wg(i.d,result)
        if i.rc: self.record(result)
    def multiply(self):
        i=self.i; n=i.name; a,b=self.g(i.a),self.g(i.b)
        if n.startswith("mul"):
            unsigned=n=="mulhwu"
            t=U64 if unsigned else I64
            product=self.let(binary("*",cast(a,t) if unsigned else cast(cast(a,I32),I64),
                                    cast(b,t) if unsigned else cast(cast(b,I32),I64),t))
            result=self.let(cast(binary(">>",cast(product,U64),const(32),U64) if n!="mullw" else product,U32))
            if i.oe:
                self.call("nimbus_ppc_set_xer_ov",compare("!=",product,cast(cast(result,I32),I64)))
        else:
            bad=compare("==",b,const(0))
            if n=="divw":
                bad=binary("||",bad,binary("&&",compare("==",a,const(0x80000000)),compare("==",b,const(0xFFFFFFFF)),BOOL),BOOL)
                exceptional=choose(compare("<",cast(a,I32),const(0,I32)),const(0xFFFFFFFF),const(0))
                quotient=cast(binary("/",cast(a,I32),cast(b,I32),I32),U32)
            else:
                exceptional=const(0); quotient=binary("/",a,b)
            bad=self.let(bad)
            result=self.let(choose(bad,exceptional,quotient))
            if i.oe: self.call("nimbus_ppc_set_xer_ov",bad)
        self.wg(i.d,result)
        if i.rc: self.record(result)
    def logical(self):
        i=self.i; n=i.name; a=self.g(i.d)
        if n=="cntlzw":
            value=choose(compare("==",a,const(0)),const(32),helper("__builtin_clz",a))
        elif n in ("extsb","extsh"):
            width=8 if n=="extsb" else 16
            low=binary("&",a,const((1<<width)-1))
            value=binary("-",binary("^",low,const(1<<(width-1))),const(1<<(width-1)))
        else:
            b=self.g(i.b)
            if n in ("andc","orc"): b=invert(b)
            op="&" if n in ("and","andc","nand") else "|" if n in ("or","orc","nor") else "^"
            value=binary(op,a,b)
            if n in ("nand","nor","eqv"): value=invert(value)
        result=self.let(value);self.wg(i.a,result)
        if i.rc:self.record(result)
    def rotate(self):
        i=self.i; source=self.g(i.d)
        amount=self.g(i.b) if i.name=="rlwnm" else const(i.b)
        mask=const(rotate_mask(i.c,(i.word>>1)&31))
        rotated=helper("nimbus_rotl32",source,amount)
        value=binary("&",rotated,mask)
        if i.name=="rlwimi": value=binary("|",binary("&",self.g(i.a),invert(mask)),value)
        result=self.let(value); self.wg(i.a,result)
        if i.rc:self.record(result)
    def shift(self):
        i=self.i; a=self.g(i.d)
        amount=const(i.b) if i.name=="srawi" else self.let(binary("&",self.g(i.b),const(63)))
        small=binary("&",amount,const(31))
        if i.name in ("slw","srw"):
            value=choose(compare(">=",amount,const(32)),const(0),binary("<<" if i.name=="slw" else ">>",a,small))
        else:
            negative=compare("!=",binary("&",a,const(0x80000000)),const(0))
            # Explicit unsigned sign-fill avoids implementation-defined signed right shifts.
            shifted=binary(">>",a,small)
            fill=choose(compare("==",small,const(0)),const(0),binary("<<",const(0xFFFFFFFF),binary("&",binary("-",const(32),small),const(31))))
            value=choose(compare(">=",amount,const(32)),choose(negative,const(0xFFFFFFFF),const(0)),
                         binary("|",shifted,choose(negative,fill,const(0))))
            lost=compare("!=",binary("&",a,binary("-",binary("<<",const(1),small),const(1))),const(0))
            self.ca(binary("&&",negative,binary("||",compare(">=",amount,const(32)),lost,BOOL),BOOL))
        result=self.let(value);self.wg(i.a,result)
        if i.rc:self.record(result)
    def cr_ops(self):
        i=self.i; n=i.name
        if n=="mfcr": self.wg(i.d,self.read("cr"))
        elif n=="mtcrf":
            source=self.g(i.d);mask=(i.word>>12)&255
            for f in range(8):
                if mask & (128>>f): self.cr(f,binary("&",binary(">>",source,const(28-4*f)),const(15)))
        elif n=="mcrf":self.cr(i.crd,self.read(f"cr:{i.crs}"))
        elif n=="mcrxr":
            source=self.read("xer");self.cr(i.crd,binary(">>",source,const(28)))
            self.write("xer",binary("&",source,const(0x1FFFFFFF)))
        else:
            state=self.read("cr")
            a=binary("&",binary(">>",state,const(31-i.a)),const(1))
            b=binary("&",binary(">>",state,const(31-i.b)),const(1))
            if n in ("crandc","crorc"): b=binary("^",b,const(1))
            op="&" if n in ("crand","crandc","crnand") else "|" if n in ("cror","crorc","crnor") else "^"
            value=binary(op,a,b)
            if n in ("crnand","crnor","creqv"):value=binary("^",value,const(1))
            self.write("cr",binary("|",binary("&",state,const(~(1<<(31-i.d)))),binary("<<",value,const(31-i.d))))
    def memory(self):
        i=self.i; n=i.name; address=self.ea()
        if n in ("lmw","stmw"):
            for reg in range(i.d,32):
                ea=binary("+",address,const(4*(reg-i.d)))
                if n=="lmw": self.wg(reg,self.call("nimbus_mem_read32",ea,type=U32))
                else:self.call("nimbus_mem_write32",ea,self.g(reg))
            return
        load=n.startswith("l")
        width=8 if n.startswith(("lb","stb")) else 16 if n.startswith(("lh","sth")) else 32
        if load:
            value=self.call(f"nimbus_mem_read{width}",address,type=U32)
            if "brx" in n:value=helper(f"__builtin_bswap{width}",value)
            if n.startswith("lha"):value=binary("-",binary("^",value,const(0x8000)),const(0x8000))
            self.wg(i.d,value)
        else:
            value=self.g(i.d)
            if "brx" in n:value=helper(f"__builtin_bswap{width}",value)
            self.call(f"nimbus_mem_write{width}",address,value)
        if n.endswith(("u","ux")):self.wg(i.a,address)
    def float_memory(self):
        i=self.i;n=i.name;address=self.ea()
        if n.startswith("lfs"):
            value=self.call("nimbus_mem_read32",address,type=U32)
            value=self.let(helper("nimbus_f64_from_f32_bits",value,type=F64))
            self.wf(i.d,value);self.wf(i.d,value,1)
        elif n.startswith("lfd"):
            self.wf(i.d,helper("nimbus_f64_from_bits",self.call("nimbus_mem_read64",address,type=U64),type=F64))
        elif n.startswith("stfs"):
            self.call("nimbus_mem_write32",address,helper("nimbus_f32_bits_from_f64",self.f(i.d)))
        elif n=="stfiwx":
            self.call("nimbus_mem_write32",address,cast(helper("nimbus_f64_bits",self.f(i.d),type=U64),U32))
        else:
            self.call("nimbus_mem_write64",address,helper("nimbus_f64_bits",self.f(i.d),type=U64))
        if n.endswith(("u","ux")):self.wg(i.a,address)
    def quantized(self):
        i=self.i;indexed=i.name.endswith("x");address=self.ea(quantized=True)
        w=(i.word>>(10 if indexed else 15))&1
        gqr=(i.word>>(7 if indexed else 12))&7
        self.call("nimbus_ppc_psq_load_inline" if i.name.startswith("psq_l") else "nimbus_ppc_psq_store_inline",
                  const(i.d),address,const(w),const(gqr),const(indexed),const(i.address))
        self.fault_exit()
        if i.name.endswith(("u","ux")):self.wg(i.a,address)
    def memory_special(self):
        i=self.i;n=i.name
        address=self.ea(immediate_only=n in ("lswi","stswi"))
        if n=="lwarx":
            self.wg(i.d,self.call("nimbus_mem_read32",address,type=U32))
            self.write("reserve_addr",address);self.write("reserve_valid",const(1,BOOL))
        elif n=="stwcx.":
            yes=binary("&&",self.read("reserve_valid",BOOL),compare("==",self.read("reserve_addr"),address),BOOL)
            yes=self.let(yes);value=self.g(i.d)
            self.condition(yes,[Node("call",("nimbus_mem_write32",(address,value)),memory=MemoryAccess(32,'write')),
                                Node("write",("reserve_valid",const(0,BOOL)))])
            self.cr(0,binary("|",choose(yes,const(2),const(0)),self.read("xer:so")))
        else:
            # Unroll the architecturally bounded byte count. Every memory access remains ordered.
            count=const(i.b or 32) if n.endswith("i") else self.let(binary("&",self.read("xer"),const(127)))
            maximum=(i.b or 32) if n.endswith("i") else 127
            if n=="lswx":
                overlap=[]
                for j in range(32):
                    if (i.d+j)%32 in (i.a,i.b):overlap.append(compare(">",count,const(j*4)))
                condition=const(0,BOOL)
                for q in overlap:condition=binary("||",condition,q,BOOL)
                self.condition(condition,[Node("call",("nimbus_ppc_program_exception",(const(0x80000),const(i.address)))),Node("return",())])
            for j in range(maximum):
                begin=len(self.nodes)
                register=(i.d+j//4)%32; shift=24-8*(j%4)
                ea=binary("+",address,const(j))
                if n.startswith("l"):
                    if j%4==0:self.wg(register,const(0))
                    value=self.call("nimbus_mem_read8",ea,type=U32)
                    self.wg(register,binary("|",self.g(register),binary("<<",value,const(shift))))
                else:self.call("nimbus_mem_write8",ea,binary(">>",self.g(register),const(shift)))
                body=self.nodes[begin:];del self.nodes[begin:]
                if n.endswith("x"):self.condition(compare(">",count,const(j)),body)
                else:self.nodes.extend(body)
    def fp(self):
        i=self.i;n=i.name
        operations={"fadds","fsubs","fmuls","fdivs","fadd","fsub","fmul","fdiv"}
        if n in operations:
            self.call("nimbus_ppc_"+n,const(i.d),const(i.a),const(i.c if "mul" in n else i.b))
        elif "madd" in n or "msub" in n:
            a,c,b=self.f(i.a),self.f(i.c),self.f(i.b)
            out=self.allocate(F64)
            ok=self.call("nimbus_ppc_fma",a,c,b,const(n.endswith("s")),const("msub" in n),const(n.startswith("fn")),expr("address",out),type=BOOL)
            writes=[Node("write",(f"fpr[{i.d}]",out))]
            if n.endswith("s"):writes.append(Node("write",(f"ps1[{i.d}]",out)))
            self.condition(ok,writes)
        elif n in ("fres","frsqrte","fctiw","fctiwz"):
            b=self.f(i.b);out=self.allocate(U64 if n.startswith("fctiw") else F64)
            args=(b,const(n=="fctiwz"),expr("address",out)) if n.startswith("fctiw") else (b,expr("address",out))
            ok=self.call("nimbus_ppc_fctiw" if n.startswith("fctiw") else "nimbus_ppc_"+n,*args,type=BOOL)
            value=helper("nimbus_f64_from_bits",out,type=F64) if n.startswith("fctiw") else out
            writes=[Node("write",(f"fpr[{i.d}]",value))]
            if n=="fres":writes.append(Node("write",(f"ps1[{i.d}]",value)))
            self.condition(ok,writes)
        elif n=="frsp":self.call("nimbus_ppc_frsp",const(i.d),const(i.b))
        elif n=="fsel":
            a,b,c=self.f(i.a),self.f(i.b),self.f(i.c)
            self.wf(i.d,choose(compare(">=",a,const(0,F64)),c,b,F64))
        elif n=="fmr":self.wf(i.d,self.f(i.b))
        elif n in ("fneg","fabs","fnabs"):
            bits=helper("nimbus_f64_bits",self.f(i.b),type=U64)
            value=binary("^" if n=="fneg" else "&" if n=="fabs" else "|",bits,const(0x7FFFFFFFFFFFFFFF if n=="fabs" else 0x8000000000000000,U64),U64)
            self.wf(i.d,helper("nimbus_f64_from_bits",value,type=F64))
        else:raise ValueError(f"unlowered floating opcode {n}")
        self.fp_record()
    def float_compare(self):
        i=self.i;lane=int(i.name[-1]) if i.name.startswith("ps_") else 0
        self.call("nimbus_ppc_fcmp",const(i.crd),self.f(i.a,lane),self.f(i.b,lane),const("cmpo" in i.name))
    def paired(self):
        i=self.i;n=i.name
        if n in ("ps_add","ps_sub","ps_mul","ps_div"):
            self.call("nimbus_ppc_"+n+"_op",const(i.d),const(i.a),const(i.c if n=="ps_mul" else i.b))
        elif n in ("ps_madd","ps_msub","ps_nmadd","ps_nmsub"):
            self.call("nimbus_ppc_ps_madd_op",const(i.d),const(i.a),const(i.c),const(i.b),const("msub" in n),const("_n" in n))
        elif n in ("ps_res","ps_rsqrte"):
            self.call("nimbus_ppc_"+n+"_op",const(i.d),const(i.b))
        elif n in ("ps_sum0","ps_sum1","ps_madds0","ps_madds1"):
            # Both sum and madds use A,C,B in the runtime ABI.
            middle=(i.a,i.c,i.b)
            self.call("nimbus_ppc_"+n,const(i.d),*(const(r) for r in middle))
        elif n in ("ps_muls0","ps_muls1"):
            self.call("nimbus_ppc_"+n,const(i.d),const(i.a),const(i.c))
        else:
            values=[]
            for lane in range(2):
                if n.startswith("ps_merge"):
                    value=self.f(i.a if lane==0 else i.b,int(n[-2+lane]))
                elif n=="ps_mr":value=self.f(i.b,lane)
                elif n=="ps_sel":
                    a,b,c=self.f(i.a,lane),self.f(i.b,lane),self.f(i.c,lane)
                    # Comparison after single conversion, as specified in EM-29.
                    single=cast(a,Type.F32)
                    value=choose(compare(">=",single,const(0,F64)),c,b,F64)
                elif n in ("ps_neg","ps_abs","ps_nabs"):
                    bits=helper("nimbus_f32_bits_from_f64",self.f(i.b,lane))
                    changed=binary("^" if n=="ps_neg" else "&" if n=="ps_abs" else "|",bits,const(0x7FFFFFFF if n=="ps_abs" else 0x80000000))
                    value=helper("nimbus_f64_from_f32_bits",changed,type=F64)
                else:raise ValueError(f"unlowered paired opcode {n}")
                values.append(self.let(value))
            for lane,value in enumerate(values):self.wf(i.d,value,lane)
        self.fp_record()
    def fpscr_ops(self):
        i=self.i;n=i.name
        if n in ("mtfsb0","mtfsb1"):
            # EM-27 compatibility: intentionally do not call nimbus_ppc_fpscr_updated.
            if i.d not in (1,2):
                mask=1<<(31-i.d)
                self.write("fpscr",binary("&" if n=="mtfsb0" else "|",self.read("fpscr"),const(~mask if n=="mtfsb0" else mask)))
        elif n=="mffs":
            self.wf(i.d,helper("nimbus_f64_from_bits",binary("|",const(0xFFF8000000000000,U64),cast(self.read("fpscr"),U64),U64),type=F64))
        else:
            old=self.read("fpscr")
            if n=="mcrfs":
                self.cr(i.crd,binary("&",binary(">>",old,const(28-4*i.crs)),const(15)))
                value=binary("&",old,const(~(0x83F80700 & (15<<(28-4*i.crs)))))
            elif n=="mtfsfi":
                shift=28-4*i.crd
                value=binary("|",binary("&",old,const(~(15<<shift))),const(((i.word>>12)&15)<<shift))
            elif n=="mtfsf":
                fm=(i.word>>17)&255
                mask=sum(15<<(4*f) for f in range(8) if fm & (1<<f))
                bits=cast(helper("nimbus_f64_bits",self.f(i.b),type=U64),U32)
                value=binary("|",binary("&",old,const(~mask)),binary("&",bits,const(mask)))
            else:raise ValueError(n)
            self.write("fpscr",value);self.call("nimbus_ppc_fpscr_updated")
        self.fp_record()
    def branch(self):
        i=self.i;dynamic=i.name in ("bclr","bcctr")
        target=self.let(binary("&",self.read("lr" if i.name=="bclr" else "ctr"),const(0xFFFFFFFC))) if dynamic else const(i.target)
        condition=const(1,BOOL)
        if i.name!="b":
            bo=i.d
            if not bo & 4:
                ctr=self.let(binary("-",self.read("ctr"),const(1)));self.write("ctr",ctr)
                condition=compare("==" if bo&2 else "!=",ctr,const(0))
            if not bo & 16:
                bit=binary("&",binary(">>",self.read("cr"),const(31-i.a)),const(1))
                condition=binary("&&",condition,compare("==",bit,const(bool(bo&8))),BOOL)
        start=len(self.nodes)
        if i.link:self.write("lr",const(i.address+4))
        if dynamic:
            if self.movie_interval and i.name=="bclr" and not i.link and self.return_points:
                is_external=compare("!=",target,const(self.return_points[0]))
                for address in self.return_points[1:]:
                    is_external=binary("&&",is_external,
                                       compare("!=",target,const(address)),BOOL)
                self.condition(is_external,[Node("call",("sagas_movie_interval_return",()))])
            self.write("pc",target)
            if i.name=="bclr" and self.return_points:
                if i.link:
                    self.nodes.append(Node("observe_indirect",(target,const(i.address+4),min(self.return_points),max(self.return_points))))
                self.nodes.append(Node("resume",()))
            else:self.stop()
        else:
            local=self.range.start <= i.target < self.range.end
            backward=i.target <= i.address
            if local and (not backward or i.link or i.address in self.loops):
                if backward:
                    self.condition(compare("<=",self.read("downcount",I64),const(-self.budget,I64)),
                                   [Node("write",("pc",target)),Node("return",())])
                self.jump(i.target)
            else:self.write("pc",target);self.stop()
        body=self.nodes[start:];del self.nodes[start:]
        if i.name=="b":self.nodes.extend(body)
        else:self.condition(condition,body)
    def trap(self):
        i=self.i
        b=const(i.imm) if i.name=="twi" else self.g(i.b)
        condition=helper("nimbus_ppc_trap_condition",const(i.d),self.g(i.a),b,type=BOOL)
        self.condition(condition,[Node("call",("nimbus_ppc_program_exception",(const(0x20000),const(i.address)))),Node("return",())])
    def system(self):
        i=self.i;n=i.name
        if n in ("mfmsr","mtmsr"):
            # EM-41 compatibility: mtmsr deliberately has no interrupt reevaluation.
            if n=="mfmsr":self.wg(i.d,self.read("msr"))
            else:self.write("msr",self.g(i.d))
        elif n in ("mfspr","mtspr") and i.spr in INLINE_SPRS:
            if n=="mfspr":self.wg(i.d,self.read(INLINE_SPRS[i.spr]))
            else:self.write(INLINE_SPRS[i.spr],self.g(i.d))
        elif n=="mftb" or n=="mfspr" and i.spr in (268,269):
            value=self.call("nimbus_ppc_mftb",const(i.spr),const(i.address),type=U32)
            # The runtime result is committed even when an exception is already pending.
            self.wg(i.d,value);self.fault_exit()
        elif n=="mfspr":
            value=self.call("nimbus_ppc_mfspr",const(i.spr),const(i.address),type=U32)
            self.fault_exit()
            self.wg(i.d,value)
        elif n=="mtspr":
            self.call("nimbus_ppc_mtspr",const(i.spr),self.g(i.d),const(i.address))
            self.fault_exit()
        elif n in ("dcbst","dcbf","dcbi","icbi"):
            # The generated block knows the operation; the host owns the cache.
            op=("dcbst","dcbf","dcbi","icbi").index(n)
            self.call("nimbus_ppc_cache_control",const(op),self.ea(indexed=True),const(i.address))
            self.fault_exit()
        elif n in ("mfsr","mtsr","mfsrin","mtsrin"):
            index=binary(">>",self.g(i.b),const(28)) if n.endswith("in") else const(i.a&15)
            if n.startswith("mf"):self.wg(i.d,self.let(expr("array_state","sr",index)))
            else:self.nodes.append(Node("array_write",("sr",index,self.g(i.d))))
        elif n=="dcbz":
            address=self.let(binary("&",self.ea(indexed=True),const(0xFFFFFFE0)))
            for offset in range(0,32,4):self.call("nimbus_mem_write32",binary("+",address,const(offset)),const(0))
        elif n in ("dcbt","dcbtst"):pass
        elif n in ("sync","eieio","isync","tlbsync"):self.call("nimbus_ppc_memory_fence")
        elif n in ("sc","rfi"):
            self.call("nimbus_ppc_system_call_exception" if n=="sc" else "nimbus_ppc_rfi",const(i.address));self.stop()
        elif n in ("dcbz_l","tlbie","eciwx","ecowx"):
            address=self.g(i.b) if n=="tlbie" else self.ea(indexed=True)
            args=(address,self.g(i.d),const(i.address)) if n=="ecowx" else (address,const(i.address))
            value=self.call("nimbus_ppc_"+n,*args,type=U32 if n=="eciwx" else None)
            self.fault_exit()
            if n=="eciwx":self.wg(i.d,value)
        else:raise ValueError(f"unlowered system opcode {n}")
    def lower(self):
        i=self.i
        if i.embedded:return self.nodes
        if i.native_system and i.name in ("dcbst","dcbf","dcbi","icbi"):
            self.system();return self.nodes
        if i.fallback:
            self.call("nimbus_ppc_fallback_instruction",const(i.word),const(i.address));self.stop();return self.nodes
        if i.spec.floating:
            available=self.call("nimbus_ppc_fp_available_inline",const(i.address),type=BOOL)
            self.condition(expr("!",available,type=BOOL),[Node("return",())])
        method={"cr":"cr_ops","float":"fp","fpscr":"fpscr_ops"}.get(i.spec.family,i.spec.family)
        getattr(self,method)()
        return self.nodes


def build(image, function_range, budget=256, *, movie_interval=False, native_system=False, unknown_is_data=False):
    """unknown_is_data: the caller has shown that no execution edge reaches a word outside the instruction set
    (chain_print.check_entries), so such a word is data inside text, like a string or a pointer table."""
    if budget <= 0:raise ValueError("budget must be positive")
    data=image.read(function_range.start,function_range.end-function_range.start)
    instructions=[decode(word,function_range.start+4*i) for i,(word,) in enumerate(struct.iter_unpack(">I",data))]
    if native_system:
        instructions=[replace(i,native_system=True) if i.name in
                      ("mfspr","mtspr","dcbst","dcbf","dcbi","icbi") else i for i in instructions]
    if unknown_is_data:
        instructions=[replace(i,embedded=True) if i.name=="unknown" else i for i in instructions]
    costs,returns,loops,transparent=analyse(instructions)
    if movie_interval and not returns:
        raise ValueError('movie interval hooks require at least one proven linked return point')
    def has_observer_call(items):
        return any((node.op=='call' and node.args[0] in
                    ('sagas_movie_interval_enter','sagas_movie_interval_return')) or
                   (node.op=='if' and (has_observer_call(node.args[1]) or
                                       has_observer_call(node.args[2])))
                   for node in items)
    rows=[];block=function_range.start
    for ins in instructions:
        if ins.address in costs:block=ins.address
        nodes=prune(Lifter(ins,function_range,loops,returns,budget,movie_interval).lower())
        if movie_interval and ins.address==function_range.start:
            nodes.insert(0,Node("call",("sagas_movie_interval_enter",())))
        materialize_pc=not ins.embedded and ins.address not in transparent
        if movie_interval and (ins.address==function_range.start or has_observer_call(nodes)):
            materialize_pc=True
        rows.append(InstructionIR(ins,nodes,0 if ins.embedded else costs.get(ins.address,0),
                                  materialize_pc,block))
    return Function(function_range,rows,returns,loops,budget,cycle_regions(instructions,loops))
