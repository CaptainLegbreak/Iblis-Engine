#!/usr/bin/env python3
r"""Gives the Warlock mod the sounds its tables name, from the player's own D2R files (docs/WARLOCK_PORT.md).

    python3 tools/resurrected_sounds.py --sounds D2R_SOUNDS_TXT --base TABLES_114D --mod MODS/iblis-warlock --sfx DIR [--sfx DIR ...] [--voice warlock:necromancer]

Run it after tools/resurrected_tables.py. It reads the mod's patch tables for the sound names their sound columns
give (skills' stsound and dosound, missiles' TravelSound and HitSound, overlays', states'), keeps those 1.14d's
sounds.txt lacks, and takes their rows from D2R's sounds.txt (data/global/excel/sounds.txt of the player's D2R, as
text) with the rest of each row's group (Group Size rows from it, which the game picks among), into
patches/base/sounds.patch.txt. D2R's columns map to 1.14d's by name; Volume is D2R's Volume Max.

--voice PREFIX:BASE also takes the class's voice and body sounds: for each 1.14d row named BASE_x (necromancer_hit_1,
necromancer_cantcarry_1, necromancer_act1_complete_andariel) the row PREFIX_x, when D2R has it. The manifest's
soundPrefix makes the game play those in place of the base class's.

Each row's file is looked for under the --sfx folders (D2R's data/global/sfx and data/hd/global/sfx, extracted from
the player's install), converted with ffmpeg from FLAC to the WAV 1.14d plays (16-bit PCM, 22,050 Hz, mono) and
written under the mod's data/global/sfx with the row's FileName, .flac changed to .wav. A row whose file isn't found
is D2R's HD take on a stock sound (sorceress_fireball_impact_4_hd.flac, used by the Tainted's
fire) plays 1.14d's own sound for it instead, which every install has: the stock row whose Redirect names an HD row
with that file (sorceress_fireball_impact_1 -> boom1.wav), and where D2R's HD group is longer than the stock one,
its members in turn (4 -> boom1). Any other missing file keeps its name, so the game finds no file there and stays
silent. Nothing it writes is committed: the rows and the
sounds are Blizzard's and stay on the player's disk.
"""
import argparse, csv, json, os, re, subprocess, sys

SOUND_COLUMNS = ('ondiedsound', 'startsound',   # missiles' and overlays' (engine columns, patches/update; 0254)
                 'song', 'day ambience', 'night ambience', 'day event', 'night event',   # soundenviron's (0253)
                 'stsound', 'dosound', 'dosound a', 'dosound b', 'tgtsound', 'prgsound', 'travelsound', 'hitsound', 'progsound',
                 'sound', 'onsound', 'offsound', 'deathsound', 'castsound',
                 'dropsound', 'usesound')   # items' (weapons, armor, misc; R6, 2026-12-10)


def load(path):
    with open(path, encoding='latin1', newline='') as f:
        rows = list(csv.reader(f, delimiter='\t', quoting=csv.QUOTE_NONE))
    return rows[0], [r for r in rows[1:] if r and r[0]]


def find(root, parts):
    """The file under root whose path is parts in any case (D2R's names don't keep one), or None."""
    p = root
    for part in parts:
        if not os.path.isdir(p):
            return None
        match = [f for f in os.listdir(p) if f.lower() == part.lower()]
        if not match:
            return None
        p = os.path.join(p, match[0])
    return p if os.path.isfile(p) else None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--sounds', required=True)
    ap.add_argument('--base', required=True)
    ap.add_argument('--mod', required=True)
    ap.add_argument('--sfx', action='append', default=[])
    ap.add_argument('--voice')
    a = ap.parse_args()

    bh, brows = load(os.path.join(a.base, 'sounds.txt'))
    have = {r[0].lower() for r in brows}
    dh, drows = load(a.sounds)
    at = {r[0].lower(): i for i, r in enumerate(drows)}

    # the sound names the mod's tables give
    wanted = []
    patches = os.path.join(a.mod, 'patches', 'base')
    update = os.path.join(a.mod, 'patches', 'update')
    tables = [os.path.join(patches, n) for n in sorted(os.listdir(patches)) if n != 'sounds.patch.txt']
    tables += [os.path.join(update, n) for n in sorted(os.listdir(update))] if os.path.isdir(update) else []
    for path in tables:
        h, rows = load(path)
        cols = [i for i, c in enumerate(h) if c.lower() in SOUND_COLUMNS]
        for r in rows:
            for i in cols:
                v = r[i].strip() if i < len(r) else ''
                if v and not v.startswith('*') and not v.lstrip('-').isdigit() and v.lower() not in have and v.lower() not in wanted:
                    wanted.append(v.lower())

    # D2R's sounds for coming into a terrorized area and drawing a Herald's ire, which the engine plays by name
    # (engine/patches/0253, 0254), when the mod's Terror Zones are on
    try:
        with open(os.path.join(a.mod, 'manifest.json')) as f:
            terror = json.load(f).get('terrorZones') is True
    except (OSError, ValueError):
        terror = False
    for name in ('desecrated_enter', 'desecrated_zone_unique_chance_gained') if terror else ():   # 0253, 0254
        if name not in have and name not in wanted:
            wanted.append(name)

    # the class's voice: its rows named as the base class's
    if a.voice:
        prefix, base = (s.lower() for s in a.voice.split(':'))
        for r in brows:
            n = r[0].lower()
            if n.startswith(base + '_'):
                own = prefix + n[len(base):]
                if own in at and own not in have and own not in wanted:
                    wanted.append(own)

    # their rows, each with the rest of its group, in D2R's order
    take, unknown = set(), []
    for v in wanted:
        if v not in at:
            unknown.append(v)
            continue
        i = at[v]
        size = drows[i][dh.index('Group Size')] if 'Group Size' in dh else ''
        for j in range(i, i + max(1, int(size or 0))):
            if j < len(drows) and drows[j][0].lower() not in have:
                take.add(j)
    order = sorted(take)

    def get(r, col):
        src = {'Volume': 'Volume Max'}.get(col, col)
        return r[dh.index(src)] if src in dh and dh.index(src) < len(r) else ''

    # D2R's HD files of stock sounds -> the stock row's own file. A stock row's Redirect names its HD row; the HD
    # group's members take the stock group's in turn (D2R's HD groups are often longer).
    fi, gi = dh.index('FileName'), dh.index('Group Size')
    ri = dh.index('Redirect') if 'Redirect' in dh else None

    def group(i):
        size = drows[i][gi] if gi < len(drows[i]) else ''
        return [drows[j][fi].replace('/', '\\') for j in range(i, min(len(drows), i + max(1, int(size or 0)))) if fi < len(drows[j])]

    # an HD group several stock groups redirect to (fire impacts) takes the first's, so its members stay one set
    legacy_of = {}
    if ri is not None:
        for i, r in enumerate(drows):
            if ri < len(r) and r[ri] and r[ri].lower() in at:
                legacy_of.setdefault(at[r[ri].lower()], group(i))
    stock_of_hd = {}
    # redirects to a group's first row before those into its middle (druid_meteor_explode_1 -> ..._hd6)
    def heads_first(item):
        size = drows[item[0]][gi] if gi < len(drows[item[0]]) else ''
        return (0 if int(size or 0) > 0 else 1, item[0])
    for h, legacy in sorted(legacy_of.items(), key=heads_first):
        for k, f in enumerate(group(h)):
            if f and f.lower() != 'none.flac' and legacy:
                stock_of_hd.setdefault(f.lower(), legacy[k % len(legacy)])

    def stock_file(rel):
        rel = rel.lower()
        if rel in stock_of_hd:
            return stock_of_hd[rel]
        m = re.match(r'^(.*?)(\d+)(_hd\.flac)$', rel)
        if not m:
            return None
        members = sorted((int(k[len(m.group(1)):-len(m.group(3))]), v) for k, v in stock_of_hd.items()
                         if k.startswith(m.group(1)) and k.endswith(m.group(3)) and k[len(m.group(1)):-len(m.group(3))].isdigit())
        return members[(int(m.group(2)) - 1) % len(members)][1] if members else None

    out_rows, found, stock, missing = [], 0, 0, []
    for n, j in enumerate(order):
        r = drows[j]
        row = []
        for col in bh:
            v = get(r, col)
            if col == 'Index':
                v = str(len(brows) + n)
            elif col in ('Stereo', 'Reverb', 'Cache', 'Async Only') and not v:
                v = '0'
            row.append(v)
        name = get(r, 'FileName')
        if name:
            rel = name.replace('/', '\\')
            wav = rel[:-5] + '.wav' if rel.lower().endswith('.flac') else rel
            row[bh.index('FileName')] = wav
            src = None
            for root in a.sfx:
                src = find(root, rel.split('\\'))
                if src:
                    break
            if src:
                dst = os.path.join(a.mod, 'data', 'global', 'sfx', *wav.lower().split('\\'))
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', src, '-ac', '1', '-ar', '22050', '-c:a', 'pcm_s16le', dst],
                               check=True)
                found += 1
            elif stock_file(rel):
                # 1.14d's own file, in the player's MPQs: nothing to convert
                legacy = stock_file(rel)
                row[bh.index('FileName')] = legacy[:-5] + '.wav' if legacy.lower().endswith('.flac') else legacy
                stock += 1
            else:
                missing.append(rel)
        out_rows.append(row)

    with open(os.path.join(patches, 'sounds.patch.txt'), 'w', encoding='latin1', newline='') as f:
        for row in [bh] + out_rows:
            f.write('\t'.join(row) + '\r\n')
    print('sounds        %d names the tables give, %d rows (with their groups), %d files converted, %d stock sounds in'
          ' place of D2R\'s HD ones, %d not found' % (len(wanted), len(out_rows), found, stock, len(missing)))
    if unknown:
        print('not in D2R\'s sounds.txt: ' + ', '.join(unknown))
    if missing:
        print('files not found: ' + ', '.join(missing[:20]) + (' ...' if len(missing) > 20 else ''))


if __name__ == '__main__':
    sys.exit(main())
