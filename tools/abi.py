#!/usr/bin/env python3
"""Calling convention, argument bytes and return register of a symbol, for tools/link_aliases.py.

A C++ name is read through MSVC's undname (the toolchain's own demangler: `undname` on PATH, or under wine on other
systems, where IBLIS_UNDNAME gives its path). A C name says less: `_f@N` is __stdcall with N bytes, `@f@N` __fastcall
with N bytes, `_f` __cdecl or data; for those the declaration's source text gives the parameters.
"""
import os, re, subprocess, shutil

SLOT8 = ("__int64", "long long", "double")
SMALL = ("char", "bool", "short", "wchar_t", "int", "long", "float", "enum ", "unsigned", "signed", "BOOL", "DWORD",
         "WORD", "BYTE", "UINT", "ULONG", "LONG", "HANDLE", "HWND", "HINSTANCE", "HMODULE", "size_t", "LPARAM", "WPARAM")
CONVS = ("__cdecl", "__stdcall", "__fastcall", "__thiscall")


class Sig:
    """kind: 'func' or 'data'; conv; params: list of slot sizes (4, 8, or 'S:<type>' for a struct by value) or
    None when unknown; nbytes for stdcall/fastcall when known; variadic; ret: 'void', 'eax', 'edx:eax', 'st0',
    'struct' or None."""

    def __init__(self, kind, conv=None, params=None, nbytes=None, variadic=False, ret=None, text=""):
        self.kind, self.conv, self.params, self.nbytes, self.variadic, self.ret, self.text = \
            kind, conv, params, nbytes, variadic, ret, text

    def bytes(self):
        if self.nbytes is not None:
            return self.nbytes
        if self.params is None or any(not isinstance(p, int) for p in self.params):
            return None
        return sum(self.params)


def split_params(s):
    out = []; depth = 0; cur = ""
    for c in s:
        if c in "(<[":
            depth += 1
        elif c in ")>]":
            depth -= 1
        if c == "," and depth == 0:
            out.append(cur.strip()); cur = ""
        else:
            cur += c
    if cur.strip():
        out.append(cur.strip())
    return out


TYPE_WORDS = {"unsigned", "signed", "char", "short", "int", "long", "float", "double", "bool", "wchar_t", "__int8",
              "__int16", "__int32", "__int64", "void", "struct", "union", "class", "enum", "const", "volatile"}


def slot(t):
    """The stack bytes one parameter takes: 4, 8, or 'S:<type>' for a struct by value (size not known here)."""
    t = re.sub(r"=.*$", "", t).strip()                          # a default argument
    if "*" in t or "&" in t or "[" in t or "(" in t:
        return 4
    words = re.sub(r"\b(const|volatile)\b", " ", t).split()
    if len(words) >= 2 and words[-1] not in TYPE_WORDS and re.match(r"^[A-Za-z_]\w*$", words[-1]):
        words = words[:-1]                                      # the parameter's name, in source text
    words = [w for w in words if w not in ("struct", "union", "class")]
    t = " ".join(words)
    if any(k in t for k in SLOT8):
        return 8
    if t.startswith("enum") or any(re.search(r"\b%s\b" % re.escape(k.strip()), t) for k in SMALL):
        return 4
    return "S:" + t if t else None


def ret_class(t):
    t = re.sub(r"\b(const|volatile|static|virtual|extern|inline|__declspec\(\w+\)|public:|private:|protected:)\s*", "", t).strip()
    if t in ("void", ""):
        return "void"
    if "*" in t or "&" in t:
        return "eax"
    if any(k in t for k in ("float", "double")):
        return "st0"
    if any(k in t for k in SLOT8):
        return "edx:eax"
    if re.match(r"^(struct|union|class)\s", t):
        return "struct"
    return "eax"


def parse_text(text):
    """A demangled name or a source declaration -> Sig."""
    s = text.strip().rstrip(";{").strip()
    s = re.sub(r"//.*$", "", s).strip()
    s = re.sub(r"^(extern\s+\"C\"\s+|extern\s+|static\s+|inline\s+|__declspec\(\w+\)\s+)+", "", s)
    s = re.sub(r"^(public|private|protected):\s*", "", s)
    s = re.sub(r"^(static|virtual)\s+", "", s)
    # the function's own convention is the one right before its name and argument list; one inside a
    # function-pointer type (a pointer return or parameter) is not
    m = re.search(r"\b(__cdecl|__stdcall|__fastcall|__thiscall)\s+(?:[\w:~]+::)*[\w~]+\s*\(", s)
    for mm in ([] if m else re.finditer(r"\b(__cdecl|__stdcall|__fastcall|__thiscall)\b", s)):
        # skip a convention inside parentheses (a function-pointer return or parameter type)
        if s[:mm.start()].count("(") == s[:mm.start()].count(")"):
            m = mm; break
    p = s.find("(") if not m else (m.end() - 1 if s[m.end() - 1] == "(" else s.find("(", m.end()))
    if p < 0 or (m is None and not re.search(r"\w\s*\(", s)):
        return Sig("data", text=text)
    conv = m.group(1) if m else "__cdecl"
    ret = ret_class(s[:m.start()] if m else s[:p].rsplit(None, 1)[0] if " " in s[:p].strip() else "")
    depth = 0; q = p
    for i in range(p, len(s)):
        if s[i] == "(":
            depth += 1
        elif s[i] == ")":
            depth -= 1
            if depth == 0:
                q = i; break
    inner = s[p + 1:q].strip()
    params = [] if inner in ("", "void") else split_params(inner)
    variadic = bool(params) and params[-1] == "..."
    if variadic:
        params = params[:-1]
    return Sig("func", conv, [slot(x) for x in params], None, variadic, ret, text)


def c_name(sym):
    """What a C symbol's name tells: (kind, conv, nbytes) or None for a C++ name."""
    if sym.startswith("?"):
        return None
    m = re.match(r"^@\w+@(\d+)$", sym)
    if m:
        return ("func", "__fastcall", int(m.group(1)))
    m = re.match(r"^_\w+@(\d+)$", sym)
    if m:
        return ("func", "__stdcall", int(m.group(1)))
    return ("?", "__cdecl", None)


_cache = {}


def undname(syms):
    """{decorated: demangled} through MSVC's undname."""
    todo = [s for s in syms if s.startswith("?") and s not in _cache]
    exe = os.environ.get("IBLIS_UNDNAME") or "undname"
    wine = [] if os.name == "nt" else ["wine"]
    for i in range(0, len(todo), 200):
        chunk = todo[i:i + 200]
        out = subprocess.run(wine + [exe] + chunk, capture_output=True, text=True, errors="replace",
                             env=dict(os.environ, WINEDEBUG="-all")).stdout
        got = re.findall(r'is :- "(.*)"', out)
        for s, d in zip(chunk, got):
            _cache[s] = d
    return {s: _cache.get(s) for s in syms if s.startswith("?")}


def sig_of(sym, source_text=None):
    """The Sig of a decorated symbol; source_text (its declaration in the source) fills in a C name's parameters."""
    c = c_name(sym)
    if c is None:
        d = _cache.get(sym) or undname([sym]).get(sym)
        if not d:
            return None
        if "`" in d or re.match(r"^\?[A-Za-z_0-9]+(?:@[A-Za-z_0-9]+)*@@[23]", sym):   # @@3 global, @@2 static member
            return Sig("data", text=d)
        sg = parse_text(d)
        if sg.kind == "func" and re.search(r"\b(public|private|protected):", d) and "static" not in d:
            # a non-static member: `this` comes first. __thiscall passes it in ECX; a member declared __stdcall or
            # __cdecl pushes it as the first stack argument
            if re.search(r"\b(__stdcall|__cdecl)\b", d.split("(")[0]):
                if sg.params is not None:
                    sg.params = [4] + sg.params
            else:
                sg.conv = "__thiscall"
        return sg
    kind, conv, nbytes = c
    if source_text:
        sg = parse_text(source_text)
        if kind == "func":
            sg.kind, sg.conv, sg.nbytes = "func", conv, nbytes
        return sg
    return Sig(kind, conv, None, nbytes)


def layout(sg):
    """How a call with this signature passes its arguments on x86: (registers, stack slots, bytes the callee pops),
    or None where the parameters aren't known. Registers is a list like ['ecx', 'edx']; stack slots a list of
    sizes (4, 8 or 'S:<type>')."""
    if sg.params is None:
        if sg.nbytes is None:
            return None
        n = sg.nbytes
        if sg.conv == "__fastcall":       # a C name @f@N: up to two 4-byte arguments in ECX and EDX, the rest pushed
            regs = ["ecx", "edx"][:min(n // 4, 2)]
            rest = n - 4 * len(regs)
            return regs, [4] * (rest // 4), rest
        if sg.conv == "__stdcall":
            return [], [4] * (n // 4), n
        return None
    regs, stack = [], []
    params = list(sg.params)
    unknown = [i for i, x in enumerate(params) if not isinstance(x, int)]
    if len(unknown) == 1 and sg.nbytes is not None:
        # a C name's @N counts every argument: one parameter of unknown size (a typedef'd pointer, a small struct)
        # is the rest, and is then placed like any argument of that size
        rest = sg.nbytes - sum(x for x in params if isinstance(x, int))
        if rest > 0 and rest % 4 == 0:
            params[unknown[0]] = rest
    if sg.conv == "__thiscall":
        regs.append("ecx")
    for x in params:
        if sg.conv == "__fastcall" and x == 4 and len(regs) < 2:
            regs.append(["ecx", "edx"][len(regs)])
        else:
            stack.append(x)
    if any(not isinstance(x, int) for x in stack):
        nbytes = sg.nbytes if sg.conv != "__cdecl" else None
        if nbytes is not None:
            nbytes -= 4 * len(regs)
    else:
        nbytes = sum(stack)
    pops = 0 if sg.conv == "__cdecl" or sg.variadic else nbytes
    return regs, stack, pops


def compatible(ref, dfn, dead=None):
    """'' when an alias ref -> dfn keeps the call right, else why not.

    Decided by what the x86 calling conventions do at the call, not by their names: the callee must pop the bytes
    the caller expects popped, read only registers the caller sets and stack slots the caller pushes, and give a
    value in EAX if the caller reads one. So a function of no arguments is called the same way under __cdecl,
    __stdcall and __fastcall, and a __stdcall member (`this` pushed first) the same way as a free __stdcall
    function whose first argument is the object."""
    if ref is None or dfn is None:
        return "signature unknown"
    if ref.kind == "data" and dfn.kind == "data":
        return ""
    if ref.kind == "?" or dfn.kind == "?":
        return "" if "data" in (ref.kind, dfn.kind) and "func" not in (ref.kind, dfn.kind) else \
            ("signature unknown" if ref.params is None and dfn.params is None else "")
    if ref.kind != dfn.kind:
        return "function and data"
    if ref.variadic or dfn.variadic:
        if ref.conv != dfn.conv or ref.variadic != dfn.variadic:
            return "variadic vs not"
    la, lb = layout(ref), layout(dfn)
    if la is None or lb is None:
        if ref.conv == dfn.conv and ref.params is not None and ref.params == dfn.params:
            pass
        else:
            return "argument bytes unknown"
    else:
        (ra, sa, pa), (rb, sb, pb) = la, lb
        if pa is None or pb is None:
            if sa != sb:
                return "argument bytes unknown"
        elif pa != pb:
            return "callee pops %d vs %d bytes (%s vs %s)" % (pa, pb, ref.conv, dfn.conv)
        for r in rb:
            if (r not in ra or ra.index(r) != rb.index(r)) and dead is not None and dead(r):
                continue        # declared as an argument, but the definition's code never reads it (see reg_dead_on_entry)
            if r not in ra:
                return "definition reads %s, the caller doesn't set it (%s vs %s)" % (r.upper(), ref.conv, dfn.conv)
            if ra.index(r) != rb.index(r):
                return "register arguments in another order (%s vs %s)" % (ref.conv, dfn.conv)
        # the stack bytes the definition reads must be bytes the caller pushes. How they are split into
        # parameters doesn't matter to the call (two ints and one __int64 are the same 8 bytes); what they mean is
        # the source's business, and Codex's byte-exact build already shows each side reads what 1.14d's did
        known = lambda sl: all(isinstance(s, int) for s in sl)
        if known(sa) and known(sb):
            if sum(sb) > sum(sa):
                return "definition reads %d stack bytes, the caller pushes %d (%s vs %s)" % (
                    sum(sb), sum(sa), ref.conv, dfn.conv)
        elif sa != sb:
            # equal up to the first slot of unknown size, and the same unknown type there
            return "argument bytes unknown"
    r, d = ref.ret, dfn.ret
    if r == d or r == "void" or r is None or d is None:
        return ""
    if r == "eax" and d == "eax":
        return ""
    return "return %s vs %s" % (r, d)


def code_references(obj_path):
    """The symbols an object file refers to from code (relocations in sections marked as code). A symbol referred to
    only from data (a table of function pointers, an initialiser) is used for its address, never called through
    this object's declaration of it."""
    import struct
    d = open(obj_path, "rb").read()
    if d[:2] == b"\0\0":                                     # /bigobj
        nsec = struct.unpack_from("<I", d, 44)[0]; symptr = struct.unpack_from("<I", d, 48)[0]
        nsym = struct.unpack_from("<I", d, 52)[0]; sechdr = 56; size = 20
    else:
        nsec = struct.unpack_from("<H", d, 2)[0]; symptr = struct.unpack_from("<I", d, 8)[0]
        nsym = struct.unpack_from("<I", d, 12)[0]; sechdr = 20 + struct.unpack_from("<H", d, 16)[0]; size = 18
    strtab = symptr + size * nsym

    def name(i):
        o = symptr + i * size
        raw = d[o:o + 8]
        if raw[:4] == b"\0\0\0\0":
            k = struct.unpack_from("<I", raw, 4)[0]
            return d[strtab + k:d.index(b"\0", strtab + k)].decode("latin-1")
        return raw.rstrip(b"\0").decode("latin-1")
    out = set()
    for k in range(nsec):
        h = sechdr + 40 * k
        flags = struct.unpack_from("<I", d, h + 36)[0]
        if not flags & 0x20:                                    # IMAGE_SCN_CNT_CODE
            continue
        rel = struct.unpack_from("<I", d, h + 24)[0]; nrel = struct.unpack_from("<H", d, h + 32)[0]
        for r in range(nrel):
            out.add(name(struct.unpack_from("<I", d, rel + 10 * r + 4)[0]))
    return out

_ALIAS = {"ecx": ("ecx", "cx", "cl", "ch"), "edx": ("edx", "dx", "dl", "dh")}


def reg_dead_on_entry(obj_path, symbol, reg):
    """True only when the definition's compiled code (the engine's own object) writes `reg` before any instruction
    reads it, within its entry block (before the first branch, call or return, which every path runs). A register
    argument the declaration names but the code never reads is then safe to leave unset. Anything this can't decide
    (a read, a partial write, a branch or call first) is False."""
    exe = shutil.which("llvm-objdump")
    if not exe or not obj_path or not os.path.exists(obj_path):
        return False
    out = subprocess.run([exe, "-d", "--x86-asm-syntax=intel", "--no-show-raw-insn", "--disassemble-symbols=" + symbol,
                          obj_path], capture_output=True, text=True, errors="replace").stdout
    names = _ALIAS[reg]
    mention = re.compile(r"\b(%s)\b" % "|".join(names))
    started = False
    for line in out.splitlines():
        if line.rstrip().endswith(">:"):
            started = True
            continue
        if not started:
            continue
        m = re.match(r"\s*[0-9a-f]+:\s+(\S+)\s*(.*)$", line)
        if not m:
            continue
        op, args = m.group(1), m.group(2).split("<")[0].strip()
        if op.startswith("j") or op in ("call", "ret", "retn", "int3", "ud2"):
            return False
        if op == "cdq" and reg == "edx":
            return True                                     # EDX = the sign of EAX: a write
        if not mention.search(args):
            continue
        dst, _, src = args.partition(",")
        dst, src = dst.strip(), src.strip()
        if dst == reg and not mention.search(src) and op in ("mov", "movzx", "movsx", "lea", "pop"):
            return True
        if op in ("xor", "sub") and dst == reg and src == reg:
            return True
        return False                                        # any other mention reads it (or writes part of it)
    return False
