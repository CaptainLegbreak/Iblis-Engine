#!/usr/bin/env python3
"""Lists the places in Source/ that hard-code a game limit (docs/LIMITS_AUDIT.md).

    python3 tools/limits_audit.py [OUT.md]

Read-only: it searches the source text and writes the listing (default docs/LIMITS_SITES.md). It finds

  count sites     a comparison of a class, act, difficulty, level, quest, waypoint or player-slot value with a
                  literal, an enum of that family, or an array whose name says it is sized by one of them
  function tables global arrays whose entries are functions: a table row picks its behaviour by index into one
  bit widths      BITMANIP_Read/Write calls with a literal width (the save and network formats)

A hit is a place to look, not a verdict: `dwClassId == 6` on a monster is a monster id, not the Assassin. The
summary in docs/LIMITS_AUDIT.md says what each family comes to after reading the hits."""
import collections, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'Source')
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'docs', 'LIMITS_SITES.md')
SKIP = ('Storm', 'Runtime', 'SRP', 'Bnclient')          # libraries: no game limits in them

CMP = r'\s*(?:<=|>=|==|!=|<|>)\s*'
NUM = r'(?:0x[0-9A-Fa-f]+|\d+)\b'
def cmp_re(names, lits):
    return re.compile(r'\b(?:\w+(?:->|\.))*(?:' + names + r')\b' + CMP + r'(?:\(\w+\))?(' + lits + r')(?![\w.])')

FAMILIES = [
    ('Classes (7)', [
        cmp_re(r'n(?:Char|Player)?Class(?:Id)?|dwClassId|nClassNo', r'[4-7]'),
        re.compile(r'\bNUMBER_OF_PLAYERCLASSES\b|\bPCLASS_[A-Z]+\b'),
        re.compile(r'\b\w*Class\w*\[7\]|\[7\]\[4\]\[2\]'),
    ]),
    ('Acts (5)', [
        cmp_re(r'n(?:Current|Player|Game)?Act(?:No|Id)?|dwAct|bAct|nActNumber', r'[0-5]'),
        re.compile(r'\bNUM_ACTS\b|\bACT_(?:I|II|III|IV|V)\b|\bcase\s+ACT'),
        re.compile(r'\b\w*Act\w*\[[4-6]\]'),
    ]),
    ('Difficulties (3)', [
        cmp_re(r'n(?:Game)?Diff(?:iculty)?(?:Level)?|dwDifficulty', r'[0-3]'),
        re.compile(r'\b\w*Diff\w*\[3\]|\bDIFFMODE_[A-Z]+\b'),
    ]),
    ('Levels', [
        cmp_re(r'n(?:Dest|Src|Target|Current)?Level(?:Id|No)?|dwLevelNo|nArea(?:Id)?', r'(?:[1-9]\d{1,3}|0x[0-9A-Fa-f]{2,})'),
        re.compile(r'\b\w*Level\w*\[(?:1[0-9]{2}|2[0-9]{2}|1024)\]'),
    ]),
    ('Quests and waypoints', [
        cmp_re(r'n(?:Quest|Waypoint)(?:Id|No|State|Flag)?', r'(?:[1-9]\d?)'),
        re.compile(r'\b\w*(?:Quest|Waypoint)\w*\[(?:\d{1,3})\]'),
    ]),
    ('Player slots (8) and party', [
        cmp_re(r'n(?:Player|Client)(?:Id|No|Index|Count|s)?|nMaxPlayers', r'(?:8|16|64)'),
        re.compile(r'\b\w*(?:Player|Client)\w*\[(?:8|16|64)\]'),
    ]),
    ('Skill tabs, hotkeys, body locations, inventory', [
        re.compile(r'\bNUM_SKILLTABS\b|\b\w*(?:SkillTab|Hotkey|BodyLoc|Belt|Stash)\w*\[\d+\]'),
        cmp_re(r'n(?:Skill)?(?:Tab|Page)|nBodyLoc|nHotkey(?:Id)?', r'(?:[2-9]|1\d)'),
    ]),
]
TABLE = re.compile(r'^\s*(?:extern\s+(?:"C"\s+)?|static\s+)?(?:const\s+)?([A-Za-z_]\w*)\s*(?:\*\s*)?(?:const\s+)?'
                   r'(s?g\w+)\[(\d*)\]\s*=')
BITS = re.compile(r'\b(BITMANIP_(?:Read|Write|ReadSigned|ReadBits)|ITEMS_(?:Read|Write)Bits)\([^;()]*?,\s*(\d+)\)')
MARK = re.compile(r'^// 0x([0-9A-Fa-f]{8})\s*$')
FUNC = re.compile(r'([A-Za-z_]\w*)\s*\(')


def files():
    for dp, dn, fn in os.walk(SRC):
        rel = os.path.relpath(dp, SRC)
        if rel.split(os.sep)[0] in SKIP:
            continue
        for f in sorted(fn):
            if f.endswith(('.cpp', '.h')):
                yield os.path.join(dp, f)


hits = collections.OrderedDict((name, []) for name, _ in FAMILIES)
tables, bits = [], []
for path in sorted(files()):
    rel = os.path.relpath(path, SRC).replace(os.sep, '/')
    lines = open(path, encoding='latin-1').read().split('\n')
    func, pending = '', False
    for no, line in enumerate(lines, 1):
        if MARK.match(line):
            pending = True
            continue
        if pending:
            names = [x.group(1) for x in FUNC.finditer(line) if x.group(1) not in ('__declspec', 'noinline', 'align')]
            func = names[0] if names and '(' in line and '=' not in line.split('(')[0] else func
            pending = False
        code = line.split('//')[0]
        if not code.strip():
            continue
        scope = func if line[:1] in ' \t' else ''          # a line at column 0 is a declaration at file scope
        for name, pats in FAMILIES:
            if any(p.search(code) for p in pats):
                hits[name].append((rel, no, scope, code.strip()))
        m = TABLE.match(code)
        if m:
            body = code
            k = no
            while body.count('{') > body.count('}') and k < len(lines) and k - no < 400:
                body += lines[k].split('//')[0]
                k += 1
            refs = len(re.findall(r'&\s*[A-Za-z_]\w*\b(?!\s*\[)', body))
            if refs >= 2 or re.search(r'(?:Fn|Func|Function|Callback|Handler|Proc)', m.group(1)):
                count = m.group(3) or str(body.count(',') + 1)
                tables.append((rel, no, m.group(1), m.group(2), count, refs))
        for m in BITS.finditer(code):
            bits.append((rel, no, scope, m.group(1), int(m.group(2)), code.strip()[:100]))

with open(OUT, 'w') as f:
    w = f.write
    w('# Hard-coded limits: the sites\n\nGenerated by `tools/limits_audit.py`; read with docs/LIMITS_AUDIT.md. '
      'A hit is a place to look, not a verdict.\n\n')
    w('| Family | Hits | Functions | Files |\n|---|---:|---:|---:|\n')
    for name, rows in hits.items():
        w(f'| {name} | {len(rows)} | {len({(r[0], r[2]) for r in rows})} | {len({r[0] for r in rows})} |\n')
    w(f'| Function tables | {len(tables)} | | {len({t[0] for t in tables})} |\n')
    w(f'| Literal bit widths | {len(bits)} | {len({(b[0], b[2]) for b in bits})} | {len({b[0] for b in bits})} |\n')
    for name, rows in hits.items():
        w(f'\n## {name}\n\n')
        mods = collections.Counter(r[0].split('/')[0] for r in rows)
        w('By module: ' + ', '.join(f'{m} {n}' for m, n in mods.most_common()) + '.\n\n')
        w('| File | Line | Function | Code |\n|---|---:|---|---|\n')
        for rel, no, func, code in rows:
            w(f'| `{rel}` | {no} | `{func}` | `{code[:110].replace("|", chr(92) + "|")}` |\n')
    w('\n## Function tables\n\n| File | Line | Entry type | Table | Entries | Functions named |\n|---|---:|---|---|---:|---:|\n')
    for rel, no, typ, name, count, refs in sorted(tables, key=lambda t: (t[0].split('/')[0], -int(t[4] or 0))):
        w(f'| `{rel}` | {no} | `{typ}` | `{name}` | {count} | {refs} |\n')
    w('\n## Literal bit widths\n\n| File | Line | Function | Call | Bits | Code |\n|---|---:|---|---|---:|---|\n')
    for rel, no, func, kind, n, what in bits:
        w(f'| `{rel}` | {no} | `{func}` | {kind} | {n} | `{what}` |\n')

print(f'{OUT}:')
for name, rows in hits.items():
    print(f'  {name:48s} {len(rows):5d} hits in {len({(r[0], r[2]) for r in rows}):4d} functions')
print(f'  {"Function tables":48s} {len(tables):5d}')
print(f'  {"Literal bit widths":48s} {len(bits):5d}')
