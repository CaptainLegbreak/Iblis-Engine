#!/usr/bin/env python3
"""Writes a small MPQ (format 0) for mod tests (docs/MODDING.md): files stored as they are, the hash and block tables
encrypted as Storm reads them. No compression; a (listfile) naming the files is added, as tools that list an MPQ expect.

    python3 tools/mkmpq.py OUT.mpq "data\\global\\palette\\act1\\pal.pl2=PATH" ...
"""
import struct, sys
crypt = [0]*0x500
seed = 0x00100001
for i in range(0x100):
    idx = i
    for j in range(5):
        seed = (seed*125+3) % 0x2AAAAB; t1 = (seed & 0xFFFF) << 16
        seed = (seed*125+3) % 0x2AAAAB; t2 = seed & 0xFFFF
        crypt[idx] = t1 | t2; idx += 0x100
def h(s, t):
    s1, s2 = 0x7FED7FED, 0xEEEEEEEE
    for ch in s.upper().replace('/', '\\').encode():
        s1 = crypt[t*0x100 + ch] ^ ((s1 + s2) & 0xFFFFFFFF)
        s2 = (ch + s1 + s2 + (s2 << 5) + 3) & 0xFFFFFFFF
    return s1
def enc(data, key):
    out = bytearray(); s2 = 0xEEEEEEEE
    for (v,) in struct.iter_unpack('<I', data):
        s2 = (s2 + crypt[0x400 + (key & 0xFF)]) & 0xFFFFFFFF
        c = v ^ ((key + s2) & 0xFFFFFFFF)
        key = ((((~key) << 0x15) + 0x11111111) | (key >> 0x0B)) & 0xFFFFFFFF
        s2 = (v + s2 + (s2 << 5) + 3) & 0xFFFFFFFF
        out += struct.pack('<I', c)
    return bytes(out)
def build(out, files):
    files = list(files) + [('(listfile)', ''.join(name + '\r\n' for name, _ in files).encode())]
    n = 16
    while n < len(files)*2: n *= 2
    data = b''; blocks = []
    for name, b in files:
        blocks.append((32 + len(data), len(b), len(b), 0x80000000)); data += b
    hashes = [(0xFFFFFFFF, 0xFFFFFFFF, 0xFFFF, 0xFFFF, 0xFFFFFFFF)]*n
    for i, (name, b) in enumerate(files):
        k = h(name, 0) & (n-1)
        while hashes[k][4] != 0xFFFFFFFF: k = (k+1) & (n-1)
        hashes[k] = (h(name, 1), h(name, 2), 0, 0, i)
    ht = b''.join(struct.pack('<IIHHI', *e) for e in hashes)
    bt = b''.join(struct.pack('<IIII', *e) for e in blocks)
    hto = 32 + len(data); bto = hto + len(ht)
    hdr = struct.pack('<4sIIHHIIII', b'MPQ\x1a', 32, bto + len(bt), 0, 3, hto, bto, n, len(blocks))
    open(out, 'wb').write(hdr + data + enc(ht, h('(hash table)', 3)) + enc(bt, h('(block table)', 3)))
if __name__ == '__main__':
    out = sys.argv[1]; files = []
    for a in sys.argv[2:]:
        name, path = a.split('=', 1); files.append((name, open(path, 'rb').read()))
    build(out, files)
