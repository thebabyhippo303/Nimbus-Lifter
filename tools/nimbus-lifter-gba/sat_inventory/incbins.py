import os, re, sys
root, out = sys.argv[1], sys.argv[2]
pat = re.compile(r"(\w+)\s*\[[^\]]*\]\s*=\s*(INC\w+)\s*\(\s*\"([^\"]+)\"", re.S)
pat_s = re.compile(r"C_DECL\((\w+)\)?:?\)?\s*:?\s*(?:@[^\n]*)?\n\s*\.incbin\s+\"([^\"]+)\"")
rows = []
for d, _, fs in os.walk(root):
    if "/.git" in d or "/build" in d or "/tools" in d: continue
    for f in fs:
        if not f.endswith((".c", ".h", ".s", ".inc")): continue
        p = os.path.join(d, f)
        try: t = open(p, errors="replace").read()
        except: continue
        for m in pat.finditer(t): rows.append((m.group(1), m.group(2), m.group(3), os.path.relpath(p, root)))
        for m in pat_s.finditer(t): rows.append((m.group(1), "incbin", m.group(2), os.path.relpath(p, root)))
        if f.endswith((".s", ".inc")):
            for m in re.finditer(r"^(\w+):[^\n]*\n\s*\.incbin\s+\"([^\"]+)\"", t, re.M): rows.append((m.group(1), "incbin", m.group(2), os.path.relpath(p, root)))
with open(out, "w") as o:
    for r in rows: o.write("\t".join(r) + "\n")
print(len(rows))
# second pass: brace initializers that contain INC*/RGB macros (arrays of palettes, inline colours)
pat2 = re.compile(r"(\w+)\s*(?:\[[^\]]*\])+\s*=\s*\{")
rows2 = []
for d, _, fs in os.walk(root):
    if "/.git" in d or "/build" in d or "/tools" in d: continue
    for f in fs:
        if not f.endswith((".c", ".h", ".inc")): continue
        p = os.path.join(d, f)
        t = open(p, errors="replace").read()
        for m in pat2.finditer(t):
            i = m.end(); depth = 1
            while i < len(t) and depth:
                depth += (t[i] == "{") - (t[i] == "}"); i += 1
            body = t[m.end():i]
            incs = re.findall(r"INC\w+\s*\(\s*\"([^\"]+)\"", body)
            rgb = len(re.findall(r"\bRGB\w*\s*\(", body))
            if incs or rgb:
                rows2.append((m.group(1), "init", ";".join(sorted(set(incs)))[:300] or ("RGB x%d" % rgb), os.path.relpath(p, root)))
with open(out.replace(".tsv", "_init.tsv"), "w") as o:
    for r in rows2: o.write("\t".join(r) + "\n")
print("initializers with INC/RGB", len(rows2))
