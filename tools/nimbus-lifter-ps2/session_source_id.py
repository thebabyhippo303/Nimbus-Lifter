#!/usr/bin/env python3
"""Hash final BT3 EE/VU/IOP source inputs for the opt-in session core identity.
No builds, extraction or writes. Relative labels make the identity portable.
The output directory is excluded so generated identity headers cannot hash
 themselves. Existing normal core builds never invoke this helper.
"""
import argparse
import hashlib
from pathlib import Path

def source_id(lift, output, determinism, iop=None):
    lift, output, determinism = Path(lift).resolve(), Path(output).resolve(), Path(determinism).resolve()
    if lift.is_relative_to(output):
        raise ValueError("build output cannot contain the lift source directory")
    dispatch=lift/"dispatch.c"
    manifest=lift/"MANIFEST.txt"
    if dispatch.is_symlink() or manifest.is_symlink() or not dispatch.resolve().is_relative_to(lift):
        raise ValueError("source symlinks/outside paths are not accepted")
    if not manifest.is_file() or "nimbus_ps2_bt3_hooks_v1" not in dispatch.read_text():
        raise ValueError("a BT3 session-hook lift is required")
    h=hashlib.sha256(b"Nimbus-BT3-session-source-v1\0")
    def file(label,p,root):
        if p.is_symlink() or not p.resolve().is_relative_to(root):
            raise ValueError("source symlinks/outside paths are not accepted")
        h.update(label.encode()+b"\0")
        size=p.stat().st_size;h.update(size.to_bytes(8,"little"))
        with p.open("rb") as f:
            while True:
                data=f.read(1024*1024)
                if not data:break
                h.update(data)
    def tree(label,root):
        manifest=root/"MANIFEST.txt"
        if manifest.is_symlink():raise ValueError("source symlinks are not accepted")
        for name in manifest.read_text().splitlines():
            rel=Path(name)
            if rel.is_absolute() or ".." in rel.parts or not (root/rel).is_file():
                raise ValueError("invalid core manifest member")
        file(label+"/MANIFEST.txt",manifest,root)
        for p in sorted(root.rglob("*")):
            if p.is_file() and p.suffix in (".c",".h") and not p.resolve().is_relative_to(output):
                file(label+"/"+p.relative_to(root).as_posix(),p,root)
    tree("EE",lift)
    if iop:
        iop=Path(iop).resolve();tree("IOP",iop)
        file("IOP/iop_link.c",iop.parent/"iop_link.c",iop.parent)
    file("determinism.flags",determinism,determinism.parent)
    return h.hexdigest()

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lift",required=True);parser.add_argument("--out",required=True)
    parser.add_argument("--determinism",required=True);parser.add_argument("--iop")
    args=parser.parse_args()
    print(source_id(args.lift,args.out,args.determinism,args.iop))
