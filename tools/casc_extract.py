#!/usr/bin/env python3
"""Reads files out of the player's own local D2R install (CASC storage, TVFS root), for the Resurrected mod's build.

    python3 tools/casc_extract.py "D2R/Data" BUILD_CONFIG_HEX list REGEX
    python3 tools/casc_extract.py "D2R/Data" BUILD_CONFIG_HEX get "data:data/global/sfx/quest/desecrated_enter.flac" OUT

BUILD_CONFIG_HEX is .build.info's Build Key. Plain and zlib BLTE chunks only. What it reads is Blizzard's and stays on
the player's disk (written 2026-12-11 to take desecrated_enter, which the owner's extract lacked)."""
import os, re, struct, sys, zlib

data_dir, build = sys.argv[1], sys.argv[2]


def config(h):
    with open(os.path.join(data_dir, 'config', h[:2], h[2:4], h)) as f:
        return {k.strip(): v.split() for k, v in (l.split('=', 1) for l in f if '=' in l)}


# the local indices: the newest .idx per bucket
idx = {}
best = {}
for n in os.listdir(os.path.join(data_dir, 'data')):
    if n.endswith('.idx'):
        b = int(n[:2], 16)
        if b not in best or n > best[b]:
            best[b] = n
for n in best.values():
    d = open(os.path.join(data_dir, 'data', n), 'rb').read()
    hlen = struct.unpack_from('<I', d, 0)[0]
    pos = (8 + hlen + 15) & ~15
    esize = struct.unpack_from('<I', d, pos)[0]
    pos += 8
    for k in range(esize // 18):
        e = d[pos + 18 * k: pos + 18 * k + 18]
        v = int.from_bytes(e[9:14], 'big')
        idx.setdefault(e[:9], (v >> 30, v & 0x3FFFFFFF, struct.unpack_from('<I', e, 14)[0]))

handles = {}


def raw(ekey):
    a, off, size = idx[ekey[:9]]
    if a not in handles:
        handles[a] = open(os.path.join(data_dir, 'data', 'data.%03d' % a), 'rb')
    f = handles[a]
    f.seek(off + 0x1E)
    return f.read(size - 0x1E)


def blte(b):
    assert b[:4] == b'BLTE', b[:4]
    hsize = struct.unpack_from('>I', b, 4)[0]
    if hsize == 0:
        chunks = [(len(b) - 8, None)]
        pos = 8
    else:
        n = int.from_bytes(b[9:12], 'big')
        chunks = [struct.unpack_from('>II', b, 12 + 24 * i) for i in range(n)]
        pos = hsize
    out = []
    for c in chunks:
        cs = c[0]
        part = b[pos:pos + cs]
        pos += cs
        mode = part[:1]
        if mode == b'N':
            out.append(part[1:])
        elif mode == b'Z':
            out.append(zlib.decompress(part[1:]))
        else:
            raise ValueError('BLTE mode %r' % mode)
    return b''.join(out)


def read_ekey(ekey):
    return blte(raw(ekey))


bc = config(build)

# encoding: content key -> encoding key
enc = read_ekey(bytes.fromhex(bc['encoding'][1]))
_, ver, ckl, ekl, cpk, epk, cpc, epc, _, esb = struct.unpack_from('>2sBBBHHIIBI', enc, 0)
pos = 22 + esb + cpc * 32
ckey_to_ekey = {}
for p in range(cpc):
    page = enc[pos + p * cpk * 1024: pos + (p + 1) * cpk * 1024]
    q = 0
    while q + 22 <= len(page):
        kc = page[q]
        if kc == 0:
            break
        ckey_to_ekey[page[q + 6:q + 22]] = page[q + 22:q + 22 + ekl]
        q += 22 + kc * ekl


def tvfs(b):
    """Path -> list of encoding keys (spans)."""
    (magic, fv, hs, eks, pks, flags, pto, pts, vto, vts, cto, cts) = struct.unpack_from('>4sBBBBIIIIIII', b, 0)
    cw = 1 if cts <= 0xFF else 2 if cts <= 0xFFFF else 3 if cts <= 0xFFFFFF else 4
    files = {}

    def vfs(off):
        p = vto + off
        n = b[p]
        p += 1
        keys = []
        for _ in range(n):
            p += 8
            c = int.from_bytes(b[p:p + cw], 'big')
            p += cw
            keys.append(b[cto + c:cto + c + eks])
        return keys

    def walk(p, end, path):
        while p < end:
            save = len(path)
            while True:
                if b[p] == 0:
                    path += '/'
                    p += 1
                if p < end and b[p] != 0xFF:
                    n = b[p]
                    path += b[p + 1:p + 1 + n].decode('latin-1')
                    p += 1 + n
                if p < end and b[p] == 0:
                    path += '/'
                    p += 1
                elif p < end and b[p] != 0xFF:
                    path += '/'   # another name follows: a separator between them (CascLib's implied post-separator)
                if p < end and b[p] == 0xFF:
                    v = struct.unpack_from('>I', b, p + 1)[0]
                    p += 5
                    if v & 0x80000000:
                        size = v & 0x7FFFFFFF
                        walk(p, p + size - 4, path)
                        p += size - 4
                    else:
                        files[path] = vfs(v)
                    break
            path = path[:save]

    walk(pto, pto + pts, '')
    return files


root = tvfs(read_ekey(bytes.fromhex(bc['vfs-root'][1])))
# subtrees: files that are TVFS themselves
allfiles = {}
vfs_keys = {bytes.fromhex(v[1])[:9] for k, v in bc.items() if re.match(r'vfs-\d+$', k) and len(v) > 1}
for path, keys in root.items():
    if len(keys) == 1 and keys[0][:9] in vfs_keys and (b := read_ekey(keys[0]))[:4] == b'TVFS':
        for sub, k in tvfs(b).items():
            allfiles[path + ':' + sub] = k
    else:
        allfiles[path] = keys

if sys.argv[3] == 'list':
    pat = re.compile(sys.argv[4], re.I)
    for p in sorted(allfiles):
        if pat.search(p):
            print(p)
else:
    keys = allfiles[sys.argv[4]]
    with open(sys.argv[5], 'wb') as f:
        for k in keys:
            f.write(read_ekey(k))
    print('wrote', sys.argv[5], os.path.getsize(sys.argv[5]))
