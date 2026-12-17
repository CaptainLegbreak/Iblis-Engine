"""Pack a mod folder into the one-file form the engine loads: Mods/<id>.zip (docs/MODDING.md, "packed mods").

    python3 tools/mod_zip.py MOD_FOLDER OUT.zip

The folder's layout is kept inside the zip (manifest.json at the top), with '/' between names, deflated. The engine's
reader takes neither Zip64 nor encrypted entries, so this refuses a mod past 65,535 files or 4 GiB. Windows treats
names that differ only in case as one file: two such files with the same bytes are packed once; with different bytes
it stops and names them. Decided 2026-12-16 (the owner): Iblis: Resurrected ships as one zip, loaded by the one engine
exe through its Mods screen, like the Darkening. Nothing here is committed: a mod built from the player's game data is
the player's.
"""
import os
import sys
import zipfile


def files_of(folder):
    out = []
    for root, dirs, names in os.walk(folder):
        dirs.sort()
        for n in sorted(names):
            p = os.path.join(root, n)
            out.append((os.path.relpath(p, folder).replace(os.sep, '/'), p))
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    folder, out = sys.argv[1], sys.argv[2]
    if not os.path.isfile(os.path.join(folder, 'manifest.json')):
        print('note: no manifest.json at the top: the engine loads it as a classic mod')
    seen, files, same = {}, [], 0
    for name, path in files_of(folder):
        key = name.lower()
        if key in seen:
            with open(seen[key][1], 'rb') as f1, open(path, 'rb') as f2:
                if f1.read() != f2.read():
                    sys.exit('%s and %s are one file on Windows but differ' % (seen[key][0], name))
            same += 1
            continue
        seen[key] = (name, path)
        files.append((name, path))
    if len(files) > 65535:
        sys.exit('%d files: past what a zip without Zip64 holds' % len(files))
    total = sum(os.path.getsize(p) for _, p in files)
    if total >= 1 << 32:
        sys.exit('%d bytes: past what a zip without Zip64 holds' % total)
    tmp = out + '.part'
    with zipfile.ZipFile(tmp, 'w', zipfile.ZIP_DEFLATED, allowZip64=False) as z:
        for name, path in files:
            z.write(path, name)
    if os.path.getsize(tmp) >= 1 << 32:
        os.remove(tmp)
        sys.exit('the zip is past 4 GiB')
    os.replace(tmp, out)
    print('%s: %d files (%d bytes), %d case duplicates packed once, %d bytes packed'
          % (out, len(files), total, same, os.path.getsize(out)))


if __name__ == '__main__':
    main()
