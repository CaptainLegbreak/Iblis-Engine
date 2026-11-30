#!/usr/bin/env python3
"""Compare the engine-compiled copies of every symbol the link reports defined more than once (LNK2005).

Writes OUT_JSON (every duplicated symbol: its objects and whether the copies' code is identical, different, or data)
and, with --list FILE, the symbols whose copies are all identical, for tools/comdat_any.py (cmake/comdat_any.txt).
Run it on a link without that list (an empty cmake/comdat_any.txt), after each sync, like tools/link_aliases.py.
Code is compared as llvm-objdump disassembles it, with jump and call targets and object-local labels ($SG, $LN)
taken out and relocations compared by the symbol they name.

Where copies differ, the one Iblis Codex places at the function's address is the definition: Codex's
build/units.json names the unit that verifies each function (--codex DIR). The other copies exist so their own
file compiles as 1.14d's did; the list marks them "drop", and tools/comdat_any.py turns them into references to
the definition (the copy becomes local, the file's calls bind to the definition by name).

usage: dup_report.py BUILD_DIR LINK_LOG OUT_JSON [--list FILE] [--codex DIR]
"""
import re, sys, os, json, subprocess, collections
build, log, out = sys.argv[1:4]
lst = sys.argv[sys.argv.index("--list") + 1] if "--list" in sys.argv else None
codex = sys.argv[sys.argv.index("--codex") + 1] if "--codex" in sys.argv else None
placed = {}                                            # decorated name -> the Codex unit (source path) that places it
if codex:
    for u in json.load(open(os.path.join(codex, "build", "units.json")))["units"]:
        for f in u["functions"]:
            if f.get("name"):
                placed.setdefault(f["name"], u["file"])
objs = {}
for dp, _, fs in os.walk(os.path.join(build, "CMakeFiles")):
    for f in fs:
        if f.endswith(".obj"):
            objs[f] = objs.get(f, []) + [os.path.join(dp, f)]
dups = collections.defaultdict(set)
for line in open(log, errors="replace"):
    m = re.search(r"^(?:(\w+)\.lib\()?([^()\s]+\.obj)\)? : error LNK2005: .*\((\S+)\) already defined in (?:(\w+)\.lib\()?([^()\s]+\.obj)", line)
    if m:
        dups[m.group(3)].update([(m.group(1) or "Game") + "/" + m.group(2), (m.group(4) or "Game") + "/" + m.group(5)])
def path(o):
    lib, f = o.split("/", 1)
    p = [x for x in objs.get(f, []) if os.sep + lib + ".dir" + os.sep in x]
    return p[0] if len(p) == 1 else None
def body(objpath, sym):
    r = subprocess.run(["llvm-objdump", "-d", "-r", "--x86-asm-syntax=intel", "--no-show-raw-insn",
                        "--disassemble-symbols=" + sym, objpath], capture_output=True, text=True, errors="replace").stdout
    lines = []
    started = False
    for l in r.splitlines():
        if l.rstrip().endswith(">:"):
            started = True; continue
        if not started or not l.strip():
            continue
        m = re.match(r"\s*[0-9a-f]+:\s+(IMAGE_REL_I386_\w+)\s+(\S+)", l)
        if m:
            lines.append("R %s %s" % (m.group(1), re.sub(r"^\$(SG|LN)\d+$", r"$\1", m.group(2)))); continue
        m = re.match(r"\s*[0-9a-f]+:\s+(.*)$", l)
        if m:
            ins = re.sub(r"<[^>]*>", "", m.group(1)).strip()
            ins = re.sub(r"0x[0-9a-f]+", "N", ins) if ins.split()[0].startswith(("j", "call")) else ins
            lines.append(ins)
    return lines
def source_of(objpath):
    """CMakeFiles/<target>.dir/Source/.../X.cpp.obj -> Source/.../X.cpp"""
    rel = objpath.split(".dir" + os.sep, 1)[1] if ".dir" + os.sep in objpath else objpath
    return rel[:-4].replace(os.sep, "/")
res = {}
for sym, os_ in sorted(dups.items()):
    ps = [path(o) for o in sorted(os_)]
    if None in ps:
        res[sym] = {"objects": sorted(os_), "verdict": "object path ambiguous"}; continue
    bodies = [body(p, sym) for p in ps]
    if not any(bodies):
        res[sym] = {"objects": sorted(os_), "verdict": "data"}; continue
    if any(not b for b in bodies):
        res[sym] = {"objects": sorted(os_), "verdict": "function in some, not others"}; continue
    same = all(b == bodies[0] for b in bodies)
    res[sym] = {"objects": sorted(os_), "verdict": "identical" if same else "different", "sizes": [len(b) for b in bodies],
                "sources": [source_of(p) for p in ps]}
    if not same:
        home = placed.get(sym)
        if home and home in res[sym]["sources"]:
            res[sym]["definition"] = home
            res[sym]["drop"] = [s for s in res[sym]["sources"] if s != home]
json.dump(res, open(out, "w"), indent=1)
print(collections.Counter(v["verdict"] for v in res.values()),
      "different with a Codex definition:", sum(1 for v in res.values() if v.get("definition")))
if lst:
    same = sorted(k for k, v in res.items() if v["verdict"] == "identical")
    with open(lst, "w") as f:
        f.write("# Symbols whose copies compile to identical code in every object that defines them (tools/dup_report.py).\n")
        f.write("# tools/comdat_any.py marks their COMDATs select-any, so the link keeps one. Regenerated after each sync.\n")
        for s in same:
            f.write(s + "\n")
        f.write("# Copies that differ from the definition Iblis Codex places (build/units.json): dropped in these files.\n")
        for s, v in sorted(res.items()):
            for src in v.get("drop", []):
                f.write("drop %s %s\n" % (src, s))
