# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Standalone Linux CPU modules. Platform hosts supply their own device callbacks."""
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import threading


def digest(path):
    with open(path, 'rb') as handle:
        return hashlib.file_digest(handle, 'sha256').hexdigest()


def compilation_units(folder, *, unity=False):
    names = (folder / "MANIFEST.txt").read_text().splitlines()
    if not names or len(set(names)) != len(names):
        raise ValueError("empty or repeated compilation unit")
    for name in names:
        p = folder / name
        pattern = r"(?:unity/)?[a-zA-Z0-9_.-]+\.c" if unity else r"[a-zA-Z0-9_.-]+\.c"
        if (not re.fullmatch(pattern, name) or not p.is_file() or p.is_symlink()
                or not p.resolve().is_relative_to(folder.resolve())):
            raise ValueError("invalid compilation unit: " + name)
        yield p


def prepare_sources(target, module_id, folder, runtime, output, *, processor=None):
    """Publish sources + CPU support with only relative paths. Use one plan for make and --compile."""
    iop = processor=='iop'
    vector_only = processor in ('vu0','vu1')
    cpu_dir = {'gc':'nimbus-cpu-r2', 'gba':'nimbus-cpu-agb',
               'psp':'nimbus-cpu-psp', 'ps2':'nimbus-cpu-ps2'}[target]
    cpu = runtime/cpu_dir
    support = output/'cpu'
    for subdir in ('include','src'):
        for f in sorted((cpu/subdir).rglob('*')):
            if not f.is_file() or f.suffix not in ('.h','.inc','.c'):
                continue
            if target=='psp' and f.name=='nimbus_psp_mem.c':
                continue
            if (target=='ps2' and (vector_only or iop) and f.suffix=='.c'):
                continue
            if (target=='ps2' and f.suffix=='.c' and
                    f.name not in ('nimbus_ps2_mmi.c','nimbus_ps2_vu0.c')):
                continue
            copy = support/f.relative_to(cpu)
            copy.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(f,copy)
    flags=['-std=gnu11','-fPIC','-Icpu/include','-Icpu/src','-I.']
    if folder!=output:
        flags.append('-I'+str(folder.relative_to(output)))
    if target in ('gc','gba'):
        flags.extend(['-ffp-contract=off','-fno-fast-math','-fwrapv','-fno-strict-aliasing'])
    else:
        flags.extend(shlex.split((cpu/'determinism.flags').read_text()))
    exports=['nimbus_get_module' if target=='gc' else
             'nimbus_'+('iop' if iop else 'agb' if target=='gba' else target)+'_get_module']
    if target=='gc' and not (folder/'MANIFEST.txt').is_file():
        from recomp.backend.module import emit
        doc=json.loads((folder/'manifest.json').read_text())
        (folder/'module.c').write_text(emit(doc,module_id))
        units=[folder/'unity'/b['file'] for b in doc['batches']]
        units.extend(folder/name for name in ('dispatch.c','replacements.c','module.c'))
    else:
        units=list(compilation_units(folder,unity=target=='gc'))
    if target=='gc':
        flags.append('-DNIMBUS_NO_FASTMEM')
    if target=='gba':
        # Use the caller's module ID. Do not depend on a game default in the ABI shim.
        adapter=runtime/'nimbus-agb/core/agb_native_module.c'
        text=adapter.read_text()
        text=re.sub(r'(?m)^#define NIMBUS_AGB_CORE_GAME "[^"]*"$',
                    '#define NIMBUS_AGB_CORE_GAME "'+module_id+'"',text)
        (support/'src/agb_native_module.c').write_text(text)
    if target=='ps2':
        # A non-AVX host uses the existing scalar path for VU0 macro FMAC.
        # Keep processor flags and ABI choices with the downstream builder.
        (support/'include/portable_vu.h').write_text(
            '#if (defined(__i386__) || defined(__x86_64__)) && !defined(__AVX__)\n'
            '#ifndef NIMBUS_PS2_VU0_SCALAR\n#define NIMBUS_PS2_VU0_SCALAR 1\n#endif\n#endif\n')
        flags.extend(['-include','portable_vu.h'])
        if vector_only:
            exports.clear()
        for vu in ('vu0','vu1'):
            if any((folder/(vu+'_'+mode+'.c')).is_file() for mode in ('native','aot')):
                exports.append('nimbus_ps2_'+vu+'_aot')
        if vector_only or len(exports)>1:
            hle=runtime/'nimbus-ps2-hle/src'
            for name in ('ps2_hle.h','ps2_vu1_native.h','ps2_vu1_model.h'):
                shutil.copyfile(hle/name,support/'src'/name)
            model=digest(hle/'ps2_vu1_model.h')[:16]
            (support/'include/model_id.h').write_text('#define NIMBUS_PS2_VU1_MODEL_ID "'+model+'"\n')
            flags.extend(['-include','model_id.h'])
        if iop and folder==output/'iop/lift':
            units.append(output/'iop/iop_link.c')
        if (folder/'iop/lift').is_dir():
            units.extend(compilation_units(folder/'iop/lift'))
            units.append(folder/'iop/iop_link.c')
            exports.append('nimbus_iop_get_module')
    if not vector_only and not iop:
        units.extend(sorted((support/'src').glob('*.c')))
    files=[str(p.relative_to(output)) for p in units]
    if len(files)!=len(set(files)) or any(not re.fullmatch(r'[a-zA-Z0-9_.\-/]+\.c',n) or
            '..' in n.split('/') or not (output/n).is_file() for n in files):
        raise ValueError('invalid portable source list')
    plan={'schema':1, 'target':target, 'units':files, 'exports':exports,'flags':flags}
    (output/'build.json').write_text(json.dumps(plan,indent=2)+'\n')
    (output/'SOURCES.txt').write_text(''.join(name+'\n' for name in files))
    # Hardware, system services and optional overrides are supplied when a port
    # links this relocatable object. No emulator or title shim is generated.
    make = ['# Nimbus standalone CPU source. The developer sets CC and CFLAGS.',
            'UNITS := $(shell cat SOURCES.txt)', 'OBJECTS := $(addprefix .obj/,$(UNITS:.c=.o))',
            'CPU_FLAGS := '+' '.join(flags), '.PHONY: all shared', 'all: lifted.o',
            'shared: lifted.so', 'lifted.o: $(OBJECTS)', '\t$(CC) -r -o $@ $^',
            'lifted.so: $(OBJECTS)', '\t$(CC) -shared -o $@ $^ -lm',
            '.obj/%.o: %.c Makefile', '\t@mkdir -p $(@D)',
            '\t$(CC) $(CPPFLAGS) $(CFLAGS) $(CPU_FLAGS) -MMD -MP -c $< -o $@',
            '-include $(OBJECTS:.o=.d)', '']
    (output/'Makefile').write_text('\n'.join(make))
    files=[f for f in output.rglob('*') if f.is_file() and
           (f.suffix in ('.c','.h','.inc') or f.name in ('Makefile','SOURCES.txt','build.json'))]
    (output/'SOURCE-SHA256SUMS').write_text(''.join(
        digest(f)+'  '+f.relative_to(output).as_posix()+'\n' for f in sorted(files)))
    return plan


def _host_fma_flags(compiler):
    """Enable hardware FMA3 on native x86-64 hosts that advertise it.

    With -ffp-contract=off still active, -mfma never fuses ordinary a*b+c
    expressions; it only lowers explicit __builtin_fma calls to vfmadd*sd
    instead of libm fma@plt calls. Portable build.json/Makefile stay baseline.
    """
    if platform.machine().lower() not in ('x86_64', 'amd64'):
        return []
    try:
        target = subprocess.check_output([compiler, '-dumpmachine'], text=True).strip()
    except (OSError, subprocess.SubprocessError):
        return []
    if not target.startswith('x86_64'):
        return []
    try:
        for line in Path('/proc/cpuinfo').read_text(errors='replace').splitlines():
            if line.startswith('flags') and ':' in line:
                return ['-mfma'] if 'fma' in line.split(':', 1)[1].split() else []
    except OSError:
        return []
    return []


def compile_module(plan, module_id, folder, destination, jobs, cc, opt, images=(), direct_calls=False):
    """Compile the portable output exactly as a downstream build would consume it.

    images: (prefix, plan, folder) for more images in the same module (GameCube
    RELs). Each is linked on its own into one relocatable object and every
    symbol it defines is renamed prefix + name, so two images at the same guest
    address and their own runtime copies never collide; its exports are
    checked under the prefix."""
    compiler = shutil.which(cc)
    if compiler is None:
        raise ValueError(f"missing compiler {cc}")
    compiler = str(Path(compiler).absolute())
    objcopy = shutil.which("llvm-objcopy-20") or shutil.which("llvm-objcopy") or shutil.which("objcopy")
    if images and objcopy is None:
        raise ValueError("missing objcopy (needed to link images into one module)")
    sources = plan['units']
    arch_flags = _host_fma_flags(compiler)
    flags = [*plan['flags'], *arch_flags, '-'+opt]
    destination.mkdir(parents=True, exist_ok=False)
    binary = destination / (module_id + ".so")
    with tempfile.TemporaryDirectory(dir=destination, prefix=".obj-") as tmp:
        # progress on stderr for a front end: "progress compile DONE/TOTAL" after each unit
        total = len(sources) + sum(len(image_plan['units']) for _, image_plan, _ in images)
        done = [0]
        lock = threading.Lock()
        def compile_all(units, cwd, unit_flags, out):
            out.mkdir(parents=True, exist_ok=True)
            def compile_one(item):
                idx, src = item
                obj = out / f"part{idx:05d}.o"
                subprocess.run([compiler, *unit_flags, "-c", str(src), "-o", str(obj)], cwd=cwd, check=True)
                with lock:
                    done[0] += 1
                    print(f"progress compile {done[0]}/{total}", file=sys.stderr, flush=True)
                return obj
            with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
                return list(pool.map(compile_one, enumerate(units)))
        objects = compile_all(sources, folder, flags, Path(tmp) / "main")
        exports = list(plan['exports'])
        for prefix, image_plan, image_folder in images:
            parts = compile_all(image_plan['units'], image_folder, [*image_plan['flags'], *arch_flags, '-'+opt], Path(tmp) / prefix)
            joined = Path(tmp) / f"{prefix}image.o"
            subprocess.run([compiler, "-r", "-nostdlib", "-o", str(joined), *map(str, parts)], check=True)
            listing = subprocess.check_output(["nm", "--defined-only", "--extern-only", str(joined)], text=True)
            names = sorted({line.split()[-1] for line in listing.splitlines() if line.split()})
            renames = Path(tmp) / f"{prefix}renames.txt"
            renames.write_text("".join(f"{n} {prefix}{n}\n" for n in names))
            subprocess.run([objcopy, f"--redefine-syms={renames}", str(joined)], check=True)
            objects.append(joined)
            exports += [prefix + e for e in image_plan['exports']]
        result = Path(tmp) / "module.so"
        link_checks = ['-Wl,-z,defs'] if plan['target'] in ('gc','gba') else []
        # direct_calls: calls from lifted code to the runtime helpers bind inside the
        # module (direct calls, not PLT stubs). The host overrides none of them.
        if direct_calls:
            link_checks.append('-Wl,-Bsymbolic')
        subprocess.run([compiler, "-shared", *link_checks, "-o", str(result), *map(str, objects), "-lm"], check=True)
        symbols = subprocess.check_output(["nm", "-D", "--defined-only", str(result)], text=True)
        public = {s.split()[-1] for s in symbols.splitlines() if s.split()}
        for expected in exports:
            if expected not in public:
                raise ValueError("missing public module export: " + expected)
        os.replace(result, binary)
    return binary
