#!/usr/bin/env python3
"""Let the linker keep one of several identical copies of a function.

Iblis Codex keeps some functions in more than one file: a copy compiled next to its call sites so their code comes
out as 1.14d's did. The byte-exact build places only the original; an ordinary link sees each copy as a definition
of the same name (LNK2005). Where every copy compiles to the same code, they are one function, as in 1.14d, and the
linker may keep any one of them.

With /Gy each function is a COMDAT section. This marks the listed symbols' COMDAT sections IMAGE_COMDAT_SELECT_ANY
in the given objects, so the linker keeps one and drops the rest. The list (cmake/comdat_any.txt) is written by
tools/dup_report.py from a build, and holds only symbols whose copies were compared identical; it is regenerated
after each sync, like Source/Main/link_aliases.cpp.

Two more kinds of line, written by tools/static_export.py: "export SOURCE SYMBOL" makes that object's static
definition external (a static of one 1.14d object that Codex's pieces of the object refer to by name), and
"drop SOURCE SYMBOL" also takes a static copy (the piece's own copy then refers to the exported one).

usage: comdat_any.py LIST OBJ_OR_DIR...   (run before each static library is archived; a directory is searched for
                                          .obj files; changes nothing else)
"""
import os
import struct
import sys

SELECT_ANY = 2
BIGOBJ_CLASSID = bytes.fromhex("c7a1bad1eebaa94baf20faf66aa4dcb8")


def coff_layout(data):
    """(symbol table offset, symbol count, symbol record size, section-number size) of a COFF object, plain or
    /bigobj."""
    if data[:4] == b"\x00\x00\xff\xff" and data[12:28] == BIGOBJ_CLASSID:
        nsec, symptr, nsym = struct.unpack_from("<III", data, 44)
        return symptr, nsym, 20, 4
    nsec, _, symptr, nsym = struct.unpack_from("<HHII", data, 2)
    return symptr, nsym, 18, 2


def mark(path, wanted):
    data = bytearray(open(path, "rb").read())
    symptr, nsym, rec, secsize = coff_layout(data)
    strtab = symptr + nsym * rec

    def name(off):
        raw = data[off:off + 8]
        if raw[:4] == b"\0\0\0\0":
            s = strtab + struct.unpack_from("<I", raw, 4)[0]
            return data[s:data.index(b"\0", s)].decode("latin-1")
        return raw.rstrip(b"\0").decode("latin-1")

    # each section's definition record (the aux record of its section symbol) and the symbols defined in it
    secdef = {}
    want_sec = set()
    i = 0
    while i < nsym:
        off = symptr + i * rec
        sec = struct.unpack_from("<i" if secsize == 4 else "<h", data, off + 12)[0]
        typ_off = off + 8 + 4 + secsize
        storage = data[typ_off + 2]
        naux = data[typ_off + 3]
        nm = name(off)
        if storage == 3 and naux >= 1 and sec > 0 and nm.startswith("."):      # a section symbol: aux = definition
            secdef.setdefault(sec, off + rec)
        if storage == 2 and sec > 0 and nm in wanted:                         # an external defined here
            want_sec.add(sec)
        i += 1 + naux
    changed = 0
    for sec in want_sec:
        aux = secdef.get(sec)
        if aux is None:
            continue
        sel_off = aux + 14                     # Length 4, NumRelocs 2, NumLines 2, CheckSum 4, Number 2, Selection 1
        if data[sel_off] not in (0, SELECT_ANY):
            data[sel_off] = SELECT_ANY
            changed += 1
    if changed:
        open(path, "wb").write(bytes(data))
    return changed


IMAGE_SCN_LNK_REMOVE = 0x800


def section_headers(data):
    """Offset of the section table and the section count."""
    if data[:4] == b"\x00\x00\xff\xff" and data[12:28] == BIGOBJ_CLASSID:
        return 56, struct.unpack_from("<I", data, 44)[0]
    nsec = struct.unpack_from("<H", data, 2)[0]
    opt = struct.unpack_from("<H", data, 16)[0]
    return 20 + opt, nsec


def drop(path, wanted):
    """Turn this object's copies of the wanted functions into references to the one definition elsewhere.

    The copy's own symbol becomes local (static: it stays the leader of its COMDAT section, which nothing outside
    can then bind to), and a new undefined external symbol of the same name is added; every relocation in the
    object that pointed at the copy now points at that external, so the object's calls bind by name to the
    definition another object exports. Returns how many were dropped."""
    data = bytearray(open(path, "rb").read())
    symptr, nsym, rec, secsize = coff_layout(data)
    strtab = symptr + nsym * rec
    shoff, nsec = section_headers(data)
    secfmt = "<i" if secsize == 4 else "<h"

    def name(off):
        raw = data[off:off + 8]
        if raw[:4] == b"\0\0\0\0":
            s = strtab + struct.unpack_from("<I", raw, 4)[0]
            return data[s:data.index(b"\0", s)].decode("latin-1")
        return raw.rstrip(b"\0").decode("latin-1")

    remap = {}                                     # old symbol index -> new external's index
    added = []
    i = 0
    while i < nsym:
        off = symptr + i * rec
        sec = struct.unpack_from(secfmt, data, off + 12)[0]
        storage = data[off + 12 + secsize + 2]
        naux = data[off + 12 + secsize + 3]
        nm = name(off)
        if storage in (2, 3) and sec > 0 and not nm.startswith(".") and nm in wanted and not (storage == 3 and naux):
            ext = bytearray(rec)
            ext[0:8] = data[off:off + 8]                               # the same name (short, or string offset)
            struct.pack_into("<H", ext, 12 + secsize, struct.unpack_from("<H", data, off + 12 + secsize)[0])
            ext[12 + secsize + 2] = 2                                  # external, undefined (section 0, value 0)
            remap[i] = nsym + len(added)
            added.append(bytes(ext))
            data[off + 12 + secsize + 2] = 3                           # the copy itself: static
        i += 1 + naux
    if not remap:
        return 0
    for k in range(nsec):
        hdr = shoff + k * 40
        relptr = struct.unpack_from("<I", data, hdr + 24)[0]
        nrel = struct.unpack_from("<H", data, hdr + 32)[0]
        ch = struct.unpack_from("<I", data, hdr + 36)[0]
        if ch & 0x01000000:                                            # IMAGE_SCN_LNK_NRELOC_OVFL
            nrel = struct.unpack_from("<I", data, relptr)[0]
        for r in range(nrel):
            ro = relptr + r * 10
            idx = struct.unpack_from("<I", data, ro + 4)[0]
            if idx in remap:
                struct.pack_into("<I", data, ro + 4, remap[idx])
    # the new symbols go after the old ones, ahead of the string table (whose offsets don't change)
    out = data[:strtab] + b"".join(added) + data[strtab:]
    if secsize == 4:
        struct.pack_into("<I", out, 52, nsym + len(added))
    else:
        struct.pack_into("<I", out, 12, nsym + len(added))
    open(path, "wb").write(bytes(out))
    return len(remap)


def export(path, wanted):
    """Make this object's static definitions of the wanted symbols external, so other objects bind to them."""
    data = bytearray(open(path, "rb").read())
    symptr, nsym, rec, secsize = coff_layout(data)
    strtab = symptr + nsym * rec
    secfmt = "<i" if secsize == 4 else "<h"

    def name(off):
        raw = data[off:off + 8]
        if raw[:4] == b"\0\0\0\0":
            s = strtab + struct.unpack_from("<I", raw, 4)[0]
            return data[s:data.index(b"\0", s)].decode("latin-1")
        return raw.rstrip(b"\0").decode("latin-1")

    changed = 0
    i = 0
    while i < nsym:
        off = symptr + i * rec
        sec = struct.unpack_from(secfmt, data, off + 12)[0]
        storage = data[off + 12 + secsize + 2]
        naux = data[off + 12 + secsize + 3]
        if storage == 3 and naux == 0 and sec > 0 and name(off) in wanted:
            data[off + 12 + secsize + 2] = 2
            changed += 1
        i += 1 + naux
    if changed:
        open(path, "wb").write(bytes(data))
    return changed


def main():
    lst, args = sys.argv[1], sys.argv[2:]
    wanted, drops, exports = set(), {}, {}
    for line in open(lst):
        line = line.split("#")[0].strip()
        if not line:
            continue
        w = line.split()
        if w[0] == "drop" and len(w) == 3:
            drops.setdefault(w[1], set()).add(w[2])
        elif w[0] == "export" and len(w) == 3:
            exports.setdefault(w[1], set()).add(w[2])
        else:
            wanted.add(w[0])
    objs = []
    for a in args:
        if os.path.isdir(a):
            for dp, _, fs in os.walk(a):
                objs += [os.path.join(dp, f) for f in sorted(fs) if f.endswith(".obj")]
        else:
            objs.append(a)
    for o in objs:
        src = o.replace(os.sep, "/")
        src = src.split(".dir/", 1)[1][:-4] if ".dir/" in src else src
        if src in drops:
            drop(o, drops[src])
        if src in exports:
            export(o, exports[src])
        mark(o, wanted)
    return 0


if __name__ == "__main__":
    sys.exit(main())
