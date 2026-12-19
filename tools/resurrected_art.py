#!/usr/bin/env python3
r"""Adds the classic Warlock's art to the Warlock mod from the player's own files (docs/WARLOCK_PORT.md).

    python3 tools/resurrected_art.py --chars CHARS_WK --out MODS/iblis-warlock [--ui UI_DIR] [--select SELECT_DIR] [--items ITEMS_DIR]

CHARS_WK is the Warlock's classic character folder (data\global\chars\wk: cof\ and the component folders, as the
IblisRoW mod has it). It is copied to the mod as data\global\chars\WK, and animdata\wk.txt is written from its COFs:
each animation's frames per direction, speed and frame events, which the engine adds to the game's AnimData.d2.
UI_DIR is a data\global\ui folder with the class's skill icons and skill tree (spells\waskillicon.dc6,
spells\skltree_w_back.dc6); SELECT_DIR holds the create screen's eight wk*.dc6 files. Both are copied under
data\global\ui. ITEMS_DIR holds inventory and drop art (inv*.dc6, flp*.dc6), copied to data\global\items. Nothing here is committed: the art is the player's.

Run tools/resurrected_tables.py with --token WK so the class uses the folder.
Run it after resurrected_tables.py: when the folder has the S3 and S4 animations (Mirrored Blades' two swings) for
every weapon class, it gives the mod's Warlock "mirrorModes" in manifest.json (engine/patches/0278); otherwise it
takes the key out.

    python3 tools/resurrected_art.py --out MODS/iblis-resurrected --base TABLES_114D --legacy DIR [--legacy DIR ...]

--legacy (R6, docs/RESURRECTED.md; 2026-12-10, Claude) gives the mod the classic art its tables name that 1.14d's
don't, so 1.14d's archives lack it: items' inventory and drop art (weapons, armor and misc's invfile, flippyfile,
uniqueinvfile, setinvfile; uniqueitems' and setitems' invfile; .dc6 under items), missiles' CelFile (.dcc under
missiles) and overlays' Filename (.dcc under overlays). Each DIR is a data/global folder of classic art: D2R's own
legacy files first (data/global of the player's D2R, extracted), then a mod's (IblisRoW's); a name is taken from the
first that has it, in any case. TABLES_114D is 1.14d's tables (as for resurrected_tables.py). The names no DIR has
are listed. --chars is then optional. Nothing here is committed: the art is the player's.
"""
import argparse
import csv, json, os, shutil, struct, sys


LEGACY_ART = (
    # (table, columns, folder under data/global, extension)
    ('weapons', ('invfile', 'flippyfile', 'uniqueinvfile', 'setinvfile'), 'items', '.dc6'),
    ('armor', ('invfile', 'flippyfile', 'uniqueinvfile', 'setinvfile'), 'items', '.dc6'),
    ('misc', ('invfile', 'flippyfile', 'uniqueinvfile', 'setinvfile'), 'items', '.dc6'),
    ('uniqueitems', ('invfile',), 'items', '.dc6'),
    ('setitems', ('invfile',), 'items', '.dc6'),
    ('missiles', ('CelFile',), 'missiles', '.dcc'),
    ('overlay', ('Filename',), 'overlays', '.dcc'),
)


def read_table(path):
    with open(path, encoding='latin1', newline='') as f:
        rows = list(csv.reader(f, delimiter='\t', quoting=csv.QUOTE_NONE))
    return (rows[0], rows[1:]) if rows else ([], [])


def column_values(header, rows, columns):
    lower = [c.lower() for c in header]
    out = set()
    for c in columns:
        if c.lower() in lower:
            i = lower.index(c.lower())
            out.update(r[i].strip() for r in rows if i < len(r) and r[i].strip())
    return out


def copy_legacy(a):
    """The art the mod's patch tables name that 1.14d's don't, from the --legacy folders (see the module's text)."""
    copied, missing = 0, []
    for folder, ext in sorted({(f, e) for _, _, f, e in LEGACY_ART}):
        wanted = set()
        for table, columns, f, e in LEGACY_ART:
            if (f, e) != (folder, ext):
                continue
            known = set()
            base = os.path.join(a.base, table + '.txt')
            if os.path.exists(base):
                known = {v.lower() for v in column_values(*read_table(base), columns)}
            for kind in ('base', 'update'):
                p = os.path.join(a.out, 'patches', kind, table + '.patch.txt')
                if os.path.exists(p):
                    wanted |= {v for v in column_values(*read_table(p), columns) if v.lower() not in known}
        wanted = {v for v in wanted if v.lower() not in ('none', 'xxx', 'dummy', '0')}
        found = {}
        for root in a.legacy:
            d = os.path.join(root, folder)
            if os.path.isdir(d):
                for name in os.listdir(d):
                    found.setdefault(name.lower(), os.path.join(d, name))
        out = os.path.join(a.out, 'data', 'global', folder)
        for name in sorted(wanted):
            src = found.get(name.lower() + ext)
            if not src:
                missing.append('%s/%s%s' % (folder, name, ext))
                continue
            os.makedirs(out, exist_ok=True)
            shutil.copyfile(src, os.path.join(out, name + ext))
            copied += 1
    print('%d legacy art files copied' % copied)
    for m in missing:
        print('  not found in --legacy: %s' % m)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--chars')
    ap.add_argument('--base')
    ap.add_argument('--legacy', action='append', default=[])
    ap.add_argument('--out', required=True)
    ap.add_argument('--ui')
    ap.add_argument('--select')
    ap.add_argument('--items')
    a = ap.parse_args()
    if a.legacy:
        if not a.base:
            sys.exit('--legacy needs --base, 1.14d\'s tables')
        copy_legacy(a)
    if not a.chars:
        return

    dst = os.path.join(a.out, 'data', 'global', 'chars', 'WK')
    files = 0
    for root, _, names in os.walk(a.chars):
        rel = os.path.relpath(root, a.chars)
        os.makedirs(os.path.join(dst, rel), exist_ok=True)
        for name in names:
            shutil.copyfile(os.path.join(root, name), os.path.join(dst, rel, name))
            files += 1

    cofs = os.path.join(a.chars, 'cof')
    if not os.path.isdir(cofs):
        sys.exit('%s has no cof folder' % a.chars)
    lines = ['CofName\tFramesPerDirection\tAnimationSpeed\t' + '\t'.join('FrameData%03d' % i for i in range(144))]
    for name in sorted(os.listdir(cofs)):
        if not name.lower().endswith('.cof'):
            continue
        d = open(os.path.join(cofs, name), 'rb').read()
        layers, frames = d[0], d[1]
        speed = struct.unpack_from('<I', d, 24)[0]
        events = list(d[28 + 9 * layers:28 + 9 * layers + frames])[:144]
        lines.append('\t'.join([name[:-4].upper(), str(frames), str(speed)] + [str(e) for e in events + [0] * (144 - len(events))]))
    os.makedirs(os.path.join(a.out, 'animdata'), exist_ok=True)
    with open(os.path.join(a.out, 'animdata', 'wk.txt'), 'w', newline='') as f:
        f.write('\r\n'.join(lines) + '\r\n')

    # Mirrored Blades' swings (engine/patches/0278, manifest "mirrorModes"; 2026-12-19, Claude): once the folder has the
    # S3 and S4 animations (D2R's A1 and A2) for every weapon class, the Warlock draws the skill's cast with them and
    # its S5-S8 weapon copies. Without them the key stays out and the cast is drawn as before.
    names = {n.lower() for n in os.listdir(cofs)}
    have = all('wk%s%s.cof' % (m, wc) in names for m in ('s3', 's4')
               for wc in ('1hs', '1ht', '2hs', '2ht', 'stf', 'bow', 'xbw'))
    manifest = os.path.join(a.out, 'manifest.json')
    if os.path.exists(manifest):
        with open(manifest, encoding='utf-8') as f:
            m = json.load(f)
        for c in m.get('classes', []):
            if c.get('art', {}).get('token', '').upper() == 'WK':
                if have:
                    c['mirrorModes'] = ['S3', 'S4']
                else:
                    c.pop('mirrorModes', None)
        with open(manifest, 'w', encoding='utf-8') as f:
            json.dump(m, f, indent=2)
        print('Mirrored Blades swings: %s' % ('S3 and S4' if have else 'none (no S3/S4 animations)'))

    ui = 0
    for src, sub in ((a.ui, ''), (a.select, os.path.join('frontend', 'warlock'))):
        if not src:
            continue
        for root, _, names in os.walk(src):
            rel = os.path.relpath(root, src)
            out = os.path.join(a.out, 'data', 'global', 'ui', sub, rel)
            os.makedirs(out, exist_ok=True)
            for name in names:
                if name.lower().endswith('.dc6'):
                    shutil.copyfile(os.path.join(root, name), os.path.join(out, name))
                    ui += 1
    items = 0
    if a.items:
        out = os.path.join(a.out, 'data', 'global', 'items')
        os.makedirs(out, exist_ok=True)
        for name in os.listdir(a.items):
            if name.lower().endswith('.dc6'):
                shutil.copyfile(os.path.join(a.items, name), os.path.join(out, name))
                items += 1
    print('%d item files' % items)
    print('%d character files, %d animation records, %d UI files' % (files, len(lines) - 1, ui))


if __name__ == '__main__':
    main()
