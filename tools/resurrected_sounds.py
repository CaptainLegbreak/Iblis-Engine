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
keeps its name, so the game finds no file there and stays silent. Nothing it writes is committed: the rows and the
sounds are Blizzard's and stay on the player's disk.
"""
import argparse, csv, os, subprocess, sys

SOUND_COLUMNS = ('stsound', 'dosound', 'dosound a', 'dosound b', 'tgtsound', 'prgsound', 'travelsound', 'hitsound', 'progsound',
                 'sound', 'onsound', 'offsound', 'deathsound', 'castsound')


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
    for name in sorted(os.listdir(patches)):
        if name == 'sounds.patch.txt':
            continue
        h, rows = load(os.path.join(patches, name))
        cols = [i for i, c in enumerate(h) if c.lower() in SOUND_COLUMNS]
        for r in rows:
            for i in cols:
                v = r[i].strip() if i < len(r) else ''
                if v and v.lower() not in have and v.lower() not in wanted:
                    wanted.append(v.lower())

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

    out_rows, found, missing = [], 0, []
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
            else:
                missing.append(rel)
        out_rows.append(row)

    with open(os.path.join(patches, 'sounds.patch.txt'), 'w', encoding='latin1', newline='') as f:
        for row in [bh] + out_rows:
            f.write('\t'.join(row) + '\r\n')
    print('sounds        %d names the tables give, %d rows (with their groups), %d files converted, %d not found'
          % (len(wanted), len(out_rows), found, len(missing)))
    if unknown:
        print('not in D2R\'s sounds.txt: ' + ', '.join(unknown))
    if missing:
        print('files not found: ' + ', '.join(missing[:20]) + (' ...' if len(missing) > 20 else ''))


if __name__ == '__main__':
    sys.exit(main())
