#!/usr/bin/env python3
"""Makes a mod's table patches independent of the mods loaded before it (docs/MODDING.md, "Tables").

An update patch keyed by *row picks rows by their number when it applies. For 1.14d's own rows that number is fixed,
since mods only add rows after them. A row past the end of 1.14d's table is a row some mod added, and which mod's
depends on the load order: a mod that edits its own added rows by number edits another mod's rows when that mod
adds rows before it. Iblis: Resurrected did (D2R's new monsters, skills, missiles, overlays and items, 2026-12-15):
loaded after iblis-scions, its monstats edits renamed Scions' monsters and left their BaseIds naming no row.

For each table the mod patches by *row in patches/update, this moves every edit aimed past 1.14d's last row into
the base patch row that adds that row, matched by the base patch's key (its name), or, for a base patch keyed *row,
the "+" row in the same place. It also blanks monstats.txt's hcIdx on the rows the mod adds, which the engine
numbers itself (the number after the row before). A table the mod replaces whole (data/global/excel/<table>.txt) is
left alone: its row numbers are its own file's. Loaded first, the mod's merged tables are the same as before.

    python tools/mod_fold_rows.py --mod <the mod's folder> --base <1.14d's data/global/excel as text>

Iblis: Resurrected's builder (tools/resurrected_tables.py) runs it on what it writes.
"""
import argparse
import os
import sys


def read_table(path):
    with open(path, encoding='latin-1', newline='') as f:
        rows = [line.rstrip('\r\n').split('\t') for line in f if line.strip('\r\n')]
    return rows[0], rows[1:]


def write_table(path, header, rows):
    with open(path, 'w', encoding='latin-1', newline='') as f:
        f.write('\t'.join(header) + '\r\n')
        for r in rows:
            f.write('\t'.join(r + [''] * (len(header) - len(r))) + '\r\n')


def stock_table(base, table):
    for name in os.listdir(base):
        if name.lower() == table + '.txt':
            return read_table(os.path.join(base, name))
    return None


def fold(mod, base, report):
    """Folds the mod's update-patch edits of its own added rows into its base patches. Returns the number moved."""
    update_dir = os.path.join(mod, 'patches', 'update')
    if not os.path.isdir(update_dir):
        return 0
    whole = os.path.join(mod, 'data', 'global', 'excel')
    whole = {n.lower()[:-4] for n in os.listdir(whole)} if os.path.isdir(whole) else set()
    moved_total = 0
    for name in sorted(os.listdir(update_dir)):
        if not name.lower().endswith('.patch.txt'):
            continue
        table = name[:-len('.patch.txt')].lower()
        upath = os.path.join(update_dir, name)
        uh, ur = read_table(upath)
        if uh[0] != '*row' or table in whole:
            continue
        stock = stock_table(base, table)
        if stock is None:
            report.append('%-13s no 1.14d table to count rows by; left as it is' % table)
            continue
        sh, sr = stock
        last = len(sr)
        past = [r for r in ur if r and r[0].isdigit() and int(r[0]) > last]
        if not past:
            continue
        bpath = os.path.join(mod, 'patches', 'base', name)
        if not os.path.isfile(bpath):
            report.append('%-13s %d update rows past 1.14d\'s %d, and no base patch adds rows; left as they are' % (table, len(past), last))
            continue
        bh, br = read_table(bpath)
        key = bh[0]
        if key == '*row':
            added = [r for r in br if r and r[0] == '+']
        else:
            low = [c.lower() for c in sh]
            if key.lower() not in low:
                report.append('%-13s the base patch\'s key %r isn\'t a column of 1.14d\'s table; left as it is' % (table, key))
                continue
            ki = low.index(key.lower())
            have = {r[ki].lower() for r in sr if ki < len(r)}
            added = [r for r in br if r and r[0].lower() not in have]
        kept, moved = [], 0
        for r in ur:
            if not (r and r[0].isdigit() and int(r[0]) > last):
                kept.append(r)
                continue
            i = int(r[0]) - last - 1
            if i >= len(added):
                report.append('%-13s update row %s is past the rows the base patch adds; left as it is' % (table, r[0]))
                kept.append(r)
                continue
            target = added[i]
            ok = True
            for c, v in zip(uh[1:], r[1:]):
                if v and key != '*row' and c.lower() == key.lower() and v.lower() != target[0].lower():
                    report.append('%-13s update row %s names %r where the base patch adds %r; left as it is' % (table, r[0], v, target[0]))
                    ok = False
            if not ok:
                kept.append(r)
                continue
            for c, v in zip(uh[1:], r[1:]):
                if not v or (key != '*row' and c.lower() == key.lower()):
                    continue
                if c not in bh:
                    bh.append(c)
                j = bh.index(c)
                target += [''] * (j + 1 - len(target))
                target[j] = v
            moved += 1
        write_table(bpath, bh, br)
        write_table(upath, uh, kept)
        report.append('%-13s %d edits of the mod\'s own rows (past 1.14d\'s %d) moved into its base patch, by %s' % (table, moved, last, key))
        moved_total += moved
    # monstats.txt's hcIdx on added rows, also when no update row was folded
    bpath = os.path.join(mod, 'patches', 'base', 'monstats.patch.txt')
    if os.path.isfile(bpath) and 'monstats' not in whole and stock_table(base, 'monstats'):
        bh, br = read_table(bpath)
        sh, sr = stock_table(base, 'monstats')
        if bh[0].lower() == 'id' and 'hcIdx' in bh:
            ki = [c.lower() for c in sh].index('id')
            have = {r[ki].lower() for r in sr if ki < len(r)}
            j, n = bh.index('hcIdx'), 0
            for t in br:
                if t and t[0].lower() not in have and j < len(t) and t[j]:
                    t[j] = ''
                    n += 1
            if n:
                write_table(bpath, bh, br)
                report.append('monstats      %d added rows\' hcIdx left to the engine' % n)
    return moved_total


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    p.add_argument('--mod', required=True, help="the mod's folder (with patches/)")
    p.add_argument('--base', required=True, help="1.14d's data/global/excel tables as text")
    a = p.parse_args()
    report = []
    fold(a.mod, a.base, report)
    print('\n'.join(report) if report else 'nothing to fold')


if __name__ == '__main__':
    sys.exit(main())
