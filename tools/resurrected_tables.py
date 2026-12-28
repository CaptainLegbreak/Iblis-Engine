#!/usr/bin/env python3
r"""Builds Iblis: Resurrected's tables as an Iblis Engine mod from the player's own files (docs/RESURRECTED.md,
docs/WARLOCK_PORT.md).

    python3 tools/resurrected_tables.py --d2r D2R_EXCEL --base TABLES_114D --out MODS/iblis-warlock [--token NE] [--strings DIR] [--armor FILE]

D2R_EXCEL is a folder with D2R's excel tables (data/global/excel of the player's D2R, as text), TABLES_114D a folder
with the player's 1.14d tables as text (`-modlog` writes each table a profile's mods patch to ModMerged\: a mod
with a patch `*row` / `1` for every table, and a game started, gives them all).
Nothing from either is committed: the mod it writes holds Blizzard's rows and stays on the player's disk.

It writes a mod with a manifest (the class); D2R's changes to 1.14d's item rows (R1, `item_changes`); and for each
table below a patch table (docs/MODDING.md) with the rows
D2R has and 1.14d lacks, in D2R's order, so the rows the game numbers (skills, states, missiles, monsters) get D2R's
numbers. Only columns the 1.14d table has are written, with the ids the
game reads and D2R keeps as comment columns (skills' Id, monstats' hcIdx). A row D2R renamed in place (Sword Mastery to Blade Mastery)
is not a new row: it keeps its 1.14d name, and the new rows' references to it are written with that name. The one
table whose renames are applied is itemstatcost, where D2R turned unused stats into real ones.

--armor is an armor.txt to take the new armour rows from in place of D2R's: the IblisRoW mod's, whose grimoire rows
name the classic Warlock's inventory and drop art (invwa1 to invwa5, flpwa1 to flpwa5).

--strings is a folder with D2R's string files (data/local/lng/strings/*.json of the player's D2R, which has the
Warlock's text; strings-legacy does not). Of them skills.json, item-modifiers.json, item-names.json,
item-nameaffixes.json and monsters.json are copied into the mod, for the real names and descriptions; the others
(ui.json and the rest) are left out so the stock menus keep 1.14d's wording. Without it the new skills are named from
the tables.

--legacy-ui is D2R's data/global/ui folder (its legacy-mode art): its 10x10 stash panel (panel/expandedstash.dc6) is
copied into the mod as the stash's art (TradeStash.dc6), with inventory.txt's Big Bank grid at 10x10 where D2R's
legacy layout puts it (engine/patches/0110), and its Personal and Shared tabs with the shared pages' panel and arrows
(buyselltabs, additionalstash, buysellbtn as StashTabs, SharedStash, StashNav; the manifest's "sharedStashPages",
engine/patches/0113). Without it the stash stays 1.14d's 6x8, with no shared stash.

--row-ui is the IblisRoW mod's data/global/ui folder: D2R's gem, material and rune stash tabs in classic art
(panel/advstash*.dc6, copied as AdvStashTabs, AdvStashGems, AdvStashMats, AdvStashRunes and AdvStashCube), with
their slots from its layouts/bankexpansionlayout.json written as the manifest's "advancedStash" (engine/patches/0210).
It needs --legacy-ui's shared stash.

--token is the animation token the class's plrtype row gets: the base class's (NE, the default) until the Warlock's
own art is installed, then WK.
"""
import argparse, json, os, re, sys

# D2R's shared stash pages offline: 3, and 2 more for a Reign of the Warlock character (D2Common's shared-stash tab
# count, 0x140388C70: 3, plus 2 when the character's expansion byte is 3, plus purchased tabs online)
SHARED_STASH_PAGES = 5

# The AIs D2R added that the engine has no code for yet, and the 1.14d AI each monster using one gets until it is
# ported (none now: the Warlock's demons' GenericPet, engine/patches/0076, and the Colossal Ancients' and their
# barbarians', 0082, are ported; their monai.txt rows are added, NATIVE_AIS, and the engine runs D2R's AI for them).
AI_STAND_INS = {}

STRING_FILES = ('skills.json', 'item-modifiers.json', 'item-names.json', 'item-nameaffixes.json', 'monsters.json')
# D2R's other string files: not copied whole, only searched for the keys a written cell names (the mercenaries'
# names, the scroll lines), which then go into zz-d2r-lines.json with the description lines (2026-12-10, Claude)
LOOKUP_STRING_FILES = ('ui.json', 'mercenaries.json', 'levels.json', 'npcs.json', 'objects.json')

# D2R's description lines that fill their string's own %d/%s codes (136 is the engine's number for D2R's 36), and the
# prefix of the copies of D2R's strings they name: 1.14d's text for a key it has takes other arguments.
D2R_FILLED_LINES = {'74', '75', '76', '78', '79', '136'}
PRIVATE_PREFIX = 'D2R.'

# table -> its key column (the name other tables refer to its rows by)
TABLES = {
    'playerclass': 'Player Class', 'plrtype': 'Name', 'charstats': 'class', 'events': 'event',
    'itemstatcost': 'Stat', 'states': 'state', 'skillcalc': 'code', 'misscalc': 'code', 'overlay': 'overlay',
    'missiles': 'Missile', 'monstats2': 'Id', 'monstats': 'Id', 'pettype': 'pet type', 'skilldesc': 'skilldesc',
    'skills': 'skill', 'itemtypes': 'Code', 'armor': 'code', 'properties': 'code', 'uniqueitems': 'index',
    'monai': 'AI', 'levels': 'Name', 'lvlprest': 'Name', 'misc': 'code', 'cubemain': 'description',
    # D2R's new item content (docs/RESURRECTED.md, R2): its rows checked by NEW_ITEM_ROWS
    'runes': 'Name', 'sets': 'index', 'setitems': 'index', 'magicprefix': 'Name', 'magicsuffix': 'Name',
    'automagic': 'Name',
}

# D2R's Colossal Summit (levels.txt 137): the Arreat Summit's map (D2R's own copy, Garden/ColossalSummit, is not a
# 1.14d file; the engine puts the fight's objects in place of the Arreat Ancients', engine/patches/0095), its way in
# the cube recipe of the five statues (misc.txt ua1-ua5) that opens a red portal to it.
COLOSSAL_LEVEL = 'Act 5 - Colossal Summit'
COLOSSAL_MAP = 'Expansion/mountaintop/MtnTop.ds1'
COLOSSAL_STATUES = ('ua1', 'ua2', 'ua3', 'ua4', 'ua5')
# the fight's reward: the last Ancient standing drops one of its two Colossal Jewels (misc.txt cjw, uniqueitems.txt)
COLOSSAL_JEWELS = ("defender's bile", "defender's fire", "guardian's thunder", "guardian's light", "protector's frost",
                   "protector's stone")

# D2R's Worldstone Shards (misc.txt xa1-xa5, item spell 15): using one terrorizes its act for the game (engine/patches/0106)
WORLDSTONE_SHARDS = ('xa1', 'xa2', 'xa3', 'xa4', 'xa5')

# The D2R AIs the engine runs natively (their monai.txt rows are added; the others stay stand-ins, AI_STAND_INS).
NATIVE_AIS = ('GenericPet', 'ColossalWhirlwind', 'ColossalThrow', 'ColossalLeap', 'ColBarbWhirl', 'ColBarbThrow',
              'ColBarbFrenzy')

# Of these tables, only the new rows a rule takes: D2R's Sunder charms (2.6's, and 3.4's PreCrafted and Crafted ones
# with their Grand Charm cs2), the Warlock's uniques, and the properties they name. The other new rows are D2R's
# placeholders (Warlock Class Pack, no item).
NEW_PROPERTIES = ('pierce-immunity-cold', 'pierce-immunity-fire', 'pierce-immunity-light', 'pierce-immunity-poison',
                  'pierce-immunity-damage', 'pierce-immunity-magic', 'war', 'pierce-mag', 'pierce-dmg', 'extra-mag',
                  'dmg-mag/lvl',
                  # Mosaic's: finishing moves may keep their charges (item_charge_noconsume, engine/patches/0132)
                  'charge-noconsume')
WARLOCK_UNIQUES = ("ars al'diablolos", "ars tor'baalos", "ars dul'mephistos", 'measured wrath', 'dreadfang',
                   'wraithstep', 'bloodpact shard', 'sling', 'opalvein', 'entropy locket', "gheed's wager",
                   'unique warlock helm')
NEW_ROWS = {
    'monai': lambda name, row: name in NATIVE_AIS,
    'levels': lambda name, row: name == COLOSSAL_LEVEL,
    'lvlprest': lambda name, row: name == COLOSSAL_LEVEL,
    # and cs2, the crafted Sunder charms' Grand Charm (D2R 3.4, docs/HERALDS.md)
    'misc': lambda name, row: name.lower() in COLOSSAL_STATUES + ('cjw', 'cs2') + WORLDSTONE_SHARDS,
    'cubemain': lambda name, row: True,   # the Colossal Summit's portal, and the recipes NEW_ITEM_ROWS lets in
    'properties': lambda name, row: name.lower() in NEW_PROPERTIES,
    # D2R 3.4's Sunder charms: the PreCrafted ones Heralds drop, the Crafted ones the cube makes of them, and ladder
    # season 2's, which D2R keeps but no longer rolls (spawnable blank)
    'uniqueitems': lambda name, row: name.lower() in WARLOCK_UNIQUES or name.lower() in COLOSSAL_JEWELS or any(c.lower().startswith('pierce-immunity-') for c in row),
}
RENAME_IN_PLACE = {'itemstatcost'}

# R2: D2R's new item rows, each checked against what the game will have: a row naming a property, a skill, an item, an
# item type or a set the game lacks is left out whole (an item without its point is worse than none), and listed.
# The skills a new item may name: 1.14d's and the Warlock's (ported); D2R's other new skills (Mark of the Bear, of the
# Wolf: Metamorphosis) are rows without code yet.
# D2R's other new skills that work in the engine: the Marks (Metamorphosis) are 1.14d's defensive buff (server do
# function 18) with D2R's states, kept to their form by ItemUseRestrict (engine/patches/0133)
WORKING_SKILLS = {'mark of the bear', 'mark of the wolf'}
DUPLICATE_NAMES = {'magicprefix', 'magicsuffix', 'automagic'}   # D2R names an affix's levels alike (Virulent x5)
CUBE_WORDS = {'any', 'usetype', 'useitem', 'cow portal', 'pandemonium portal', 'pandemonium finale portal', 'red portal'}


NEW_ITEM_TABLES = {'runes', 'sets', 'setitems', 'magicprefix', 'magicsuffix', 'automagic'}
_BASE_KNOWN = {}


def item_known(a, plans):
    """What the game will have that a new item row may name: 1.14d's rows and the ones the mod adds."""
    if not _BASE_KNOWN:
        col = lambda h, name: [c.lower() for c in h].index(name)
        b = _BASE_KNOWN
        b['props'] = {r[0].lower() for r in load(a.base, 'properties')[1] if r} | {p.lower() for p in NEW_PROPERTIES}
        h, rows = load(a.base, 'skills')
        b['skills'] = {r[col(h, 'skill')].lower() for r in rows if len(r) > col(h, 'skill')}
        h, rows = load(a.base, 'itemtypes')
        b['types'] = {r[col(h, 'code')].lower() for r in rows if len(r) > col(h, 'code')}
        b['items'] = set()
        for t in ('weapons', 'armor', 'misc'):
            h, rows = load(a.base, t)
            b['items'] |= {r[col(h, 'code')].lower() for r in rows if len(r) > col(h, 'code')}
        h, rows = load(a.base, 'states')
        b['states'] = {r[col(h, 'state')].lower() for r in rows if r}
        h, rows = load(a.base, 'sets')
        b['sets'] = {r[col(h, 'index')].lower() for r in rows if r}
        h, rows = load(a.base, 'uniqueitems')
        b['uniques'] = {r[col(h, 'index')].lower() for r in rows if r}
    added = lambda t: plans[t][4] if t in plans else []
    key = lambda t, r: r[plans[t][3]].lower() if plans[t][3] < len(r) else ''
    k = {n: set(v) for n, v in _BASE_KNOWN.items()}
    sh = plans['skills'][1] if 'skills' in plans else []
    cls = [c.lower() for c in sh].index('charclass') if 'charclass' in [c.lower() for c in sh] else -1
    k['skills'] |= {key('skills', r) for r in added('skills') if 0 <= cls < len(r) and r[cls] == 'war'}
    k['skills'] |= {s for s in WORKING_SKILLS if s in {key('skills', r) for r in added('skills')}}
    k['types'] |= {key('itemtypes', r) for r in added('itemtypes')}
    k['items'] |= {key(t, r) for t in ('armor', 'misc') for r in added(t)}
    k['sets'] |= {key('sets', r) for r in added('sets')}
    k['states'] |= {key('states', r) for r in added('states')}
    k['uniques'] |= {key('uniqueitems', r) for r in added('uniqueitems')}
    return k


def item_row_problem(table, dh, r, known):
    """Why D2R's new row r of an item table can't go into the game as it is, or None."""
    low = [c.lower() for c in dh]
    cell = lambda name: r[low.index(name)].strip().strip('"') if name in low and low.index(name) < len(r) else ''
    for s in slots(dh):
        code = r[s[0]].strip().lower() if s[0] < len(r) else ''
        par = r[s[1]].strip() if s[1] < len(r) else ''
        if code and code not in known['props']:
            return 'property ' + code
        if code and par and not re.match(r'^-?\d+$', par) and par.lower() not in known['skills'] | known['states']:
            return 'skill or state ' + par
    if table == 'runes':
        if cell('complete') != '1':
            return 'not complete'
        for c in low:
            if re.match(r'^rune\d$', c) and cell(c) and cell(c).lower() not in known['items']:
                return 'rune ' + cell(c)
    if table in ('magicprefix', 'magicsuffix') and cell('spawnable') != '1':
        return 'not spawnable'   # D2R's pierce affixes, which only its disabled Worldstone Shard recipes give
    if table in ('runes', 'magicprefix', 'magicsuffix', 'automagic'):
        for c in low:
            if re.match(r'^[ie]type\d$', c) and cell(c) and cell(c).lower() not in known['types']:
                return 'item type ' + cell(c)
    if table == 'setitems':
        if cell('item').lower() not in known['items']:
            return 'item ' + cell('item')
        if cell('set').lower() not in known['sets']:
            return 'set ' + cell('set')
    if table == 'cubemain':
        if cell('enabled') != '1':
            return 'not enabled'
        for c in low:
            if re.match(r'^(input \d|output( b)?)$', c) and cell(c):
                first = cell(c).split(',')[0].strip().lower()
                if first not in known['items'] | known['types'] | CUBE_WORDS and not first.startswith('red portal') \
                        and first not in known['uniques']:
                    return '%s %s' % (c, cell(c))
    return None


def property_groups(a):
    """D2R's property groups the game can expand: code (lower case) -> its row in propertygroups.txt (from 0)."""
    try:
        h, rows = load(a.d2r, 'propertygroups')
    except SystemExit:
        return {}
    low = [c.lower() for c in h]
    known = {r[0].lower() for r in load(a.base, 'properties')[1] if r} | {p.lower() for p in NEW_PROPERTIES}
    known |= {r[0].lower() for r in rows if r}   # a group may name another
    out = {}
    for i, r in enumerate(rows):
        props = [r[low.index('prop%d' % n)].strip().lower() for n in range(1, 9)
                 if 'prop%d' % n in low and low.index('prop%d' % n) < len(r) and r[low.index('prop%d' % n)].strip()]
        if r and r[0] and props and all(p in known for p in props):
            out[r[0].lower()] = i
    return out


# Columns D2R renamed, by D2R's name: read under 1.14d's (a 1.14d table never has D2R's names). levels: D2R calls the
# monster level columns MonLvl, MonLvl(N), MonLvl(H) and MonLvlEx..., where 1.14d has MonLvl1-3 and MonLvl1Ex-3Ex; without
# this the 16 Hell areas D2R raised to 85 kept 1.14d's levels (docs/D2R_GAPS.md, 2026-12-10)
D2R_RENAMED_COLUMNS = {
    'levels': {'MonLvl': 'MonLvl1', 'MonLvl(N)': 'MonLvl2', 'MonLvl(H)': 'MonLvl3',
               'MonLvlEx': 'MonLvl1Ex', 'MonLvlEx(N)': 'MonLvl2Ex', 'MonLvlEx(H)': 'MonLvl3Ex'},
    # skills: D2R's globaldelay is 1.14d's delay, the delay every skill with a delay shares; its localdelay, the skill's
    # own cooldown, is the engine's column (engine/patches/0220)
    'skills': {'globaldelay': 'delay'},
}


def load(folder, table):
    for name in os.listdir(folder):
        if name.lower() == table + '.txt':
            with open(os.path.join(folder, name), encoding='latin-1', newline='') as f:
                rows = [line.rstrip('\r\n').split('\t') for line in f if line.strip('\r\n')]
            if table in D2R_RENAMED_COLUMNS:
                names = D2R_RENAMED_COLUMNS[table]
                rows[0] = [names.get(c, c) for c in rows[0]]
            return rows[0], rows[1:]
    sys.exit('%s has no %s.txt' % (folder, table))


def column(header, name):
    low = [c.lower() for c in header]
    if name.lower() not in low:
        sys.exit('no column %r' % name)
    return low.index(name.lower())


def skill_tree_close(path):
    """Where the skill tree art leaves its close button's square on each page: left, middle or right.

    The art (a .dc6 of 16 frames: the frame, then each page's four tiles) has, in its bottom row, one square of a single
    colour where 1.14d draws the close button; the stock classes' places are in the engine (gaSkillTabX), so a class
    with its own art names its own (manifest "skillTreeClose"). None when the file isn't there."""
    if not os.path.isfile(path):
        return None
    import struct
    d = open(path, 'rb').read()
    dirs, per = struct.unpack_from('<ii', d, 16)
    ptrs = struct.unpack_from('<%dI' % (dirs * per), d, 24)

    def frame(k):
        flip, w, h = struct.unpack_from('<iii', d, ptrs[k])
        size = struct.unpack_from('<i', d, ptrs[k] + 28)[0]
        data, img = d[ptrs[k] + 32:ptrs[k] + 32 + size], [[None] * w for _ in range(h)]
        x, y, i = 0, (0 if flip else h - 1), 0
        while i < len(data) and 0 <= y < h:
            b = data[i]
            i += 1
            if b == 0x80:
                x, y = 0, y + (1 if flip else -1)
            elif b & 0x80:
                x += b & 0x7f
            else:
                for n in range(b):
                    if x < w:
                        img[y][x] = data[i + n]
                    x += 1
                i += b
        return img

    if len(ptrs) < 16:
        return None
    out = []
    for page in range(1, 4):
        tile = frame(4 * page + 2)   # the page's bottom-left tile: the panel's x 0-255, y 256 down
        best = None
        for name, x0 in (('left', 20), ('middle', 105), ('right', 176)):
            cells = [tile[y][x] for y in range(130, 154) for x in range(x0, x0 + 24) if y < len(tile) and x < len(tile[y])]
            top = max((cells.count(v) for v in set(cells)), default=0)
            if best is None or top > best[0]:
                best = (top, name)
        out.append(best[1])
    return out



# D2R's changes to 1.14d's own item rows (docs/RESURRECTED.md, R1): table -> key column; rows matched by key and occurrence (magicprefix names "Sturdy" three times)
ITEM_TABLES = {
    'runes': 'Name', 'uniqueitems': 'index', 'setitems': 'index', 'sets': 'index', 'gems': 'name',
    'magicprefix': 'Name', 'magicsuffix': 'Name', 'automagic': 'Name', 'weapons': 'code', 'armor': 'code',
    'misc': 'code', 'itemtypes': 'Code', 'cubemain': 'description',
}
# presentation: art, sounds, text keys and colours; and version, which would make a classic item expansion-only
SKIP = {'chrtransform', 'invtransform', 'flippyfile', 'invfile', 'uniqueinvfile', 'setinvfile', 'dropsound',
        'dropsfxframe', 'usesound', 'transform', 'transformcolor', 'alternategfx', 'namestr', 'rune name', 'version',
        'name', 'spelldescstr', 'spelldesccolor', 'szflavortext', 'invgfx1', 'invgfx2', 'invgfx3', 'invgfx4',
        'invgfx5', 'invgfx6', 'varinvgfx', 'openbetagfx', 'normcode', 'ubercode', 'ultracode', 'letter', 'invtrans',
        'spellicon', 'spelldesc', 'spelldesccalc',
        # numbers the game's code gives a meaning: D2R numbers its item spells (pSpell) and quests its own way (1.14d's
        # pSpell 10 is a fireball, D2R's a herb), so these keep 1.14d's until the code behind D2R's is ported
        'pspell', 'quest', 'special'}
# D2R's names for 1.14d's vendor columns (Hralti, Drehya)
COLUMN_ALIASES = (('hralti', 'hratli'), ('drehya', 'anya'))


def slots(header):
    """The property slots of a table: (code, param, min, max) column indexes."""
    low = [c.lower() for c in header]
    out = []
    for i, c in enumerate(low):
        for pat, rep in ((r'^prop(\d+)$', ('par{}', 'min{}', 'max{}')), (r'^t1code(\d+)$', ('t1param{}', 't1min{}', 't1max{}')),
                         (r'^aprop(\d+[ab])$', ('apar{}', 'amin{}', 'amax{}')), (r'^pcode(\d+[ab])$', ('pparam{}', 'pmin{}', 'pmax{}')),
                         (r'^fcode(\d+)$', ('fparam{}', 'fmin{}', 'fmax{}')), (r'^mod(\d+)code$', ('mod{}param', 'mod{}min', 'mod{}max')),
                         (r'^(weapon|helm|shield)mod(\d+)code$', None), (r'^(b )?mod (\d+)$', None)):
            m = re.match(pat, c)
            if not m:
                continue
            if pat.startswith('^(weapon'):
                names = ['%smod%sparam' % m.groups(), '%smod%smin' % m.groups(), '%smod%smax' % m.groups()]
            elif pat.startswith('^(b )'):
                p = (m.group(1) or '') + 'mod ' + m.group(2)
                names = [p + ' param', p + ' min', p + ' max']
            else:
                names = [r.format(m.group(1)) for r in rep]
            if all(n in low for n in names):
                out.append((i,) + tuple(low.index(n) for n in names))
    return out


# D2R's number columns 1.14d's tables lack, which the engine keeps beside them (engine/platform/Mods.cpp kIntColumns),
# by table: (key column, [D2R's column names]) (docs/D2R_GAPS.md, 2026-12-10)
ENGINE_INT_COLUMNS = {
    'monstats': ('Id', ['nopreventmonsterheal', 'CannotHerald', 'CannotDesecrate', 'ShieldBlockOverride']),   # 0218
    'difficultylevels': ('Name', ['MonsterFireEnchantExplosionDamagePercent', 'PlayerHitReactBufferVSPlayer',
                                  'PlayerHitReactBufferVSMonster']),   # 0219, 0857
    'skills': ('skill', ['localdelay', 'alwayshit', 'prgchargesconsumed', 'srvstopfunc', 'KeepCursorStateOnKill',
                         'ContinueCastUnselected', 'ClearSelectedOnHold']),   # 0220, 0222, 0236, 0238
    'charstats': ('class', ['MinimumCastingDelay', 'HealthPotionPercent', 'ManaPotionPercent',
                            'TwoHandedOffHandRestrictItemType']),   # 0220, 0223, 0252 (an item type code)
    'levels': ('Name', ['PreventTownPortal']),   # 0224
    'itemtypes': ('Code', ['Restricted']),   # 0871
    'pettype': ('pet type', ['pool']),   # 0813
    'uniqueitems': ('index', ['DropConditionCalc']),   # 0227 (a condition, kept as text)
    'misc': ('code', ['spelldesccolor']),   # 0250
    'missiles': ('Missile', ['OnDiedSound']),   # 0254 (a sound name)
    'overlay': ('overlay', ['StartSound']),   # 0254 (a sound name)
}


def engine_int_columns(a, plans, renamed, report):
    """The cells of ENGINE_INT_COLUMNS D2R fills, by the row the mod's table has (1.14d's, then the rows it adds), in the
    table's update patch. A row D2R renamed in place is found by its 1.14d name."""
    for table, (key, names) in ENGINE_INT_COLUMNS.items():
        bh, br = load(a.base, table)
        dh, dr = load(a.d2r, table)
        bk, dk = column(bh, key), column(dh, key)
        row_of = {}
        for i, r in enumerate(br):
            if r and bk < len(r) and r[bk]:
                row_of.setdefault(r[bk].lower(), i + 1)
        if table in plans:
            plan = plans[table]
            for i, r in enumerate(plan[4]):
                row_of.setdefault(r[plan[3]].lower(), len(br) + i + 1)
        cols = [(n, column(dh, n)) for n in names if n.lower() in [c.lower() for c in dh]]
        rows, seen = {}, set()
        for r in dr:
            k = r[dk].strip() if dk < len(r) else ''
            kl = renamed.get(k.lower(), k).lower()
            if not k or kl in seen or kl not in row_of:
                continue
            seen.add(kl)
            cells = {n: r[i].strip() for n, i in cols if i < len(r) and r[i].strip() not in ('', '0')}
            if cells:
                rows[row_of[kl]] = dict({bh[bk]: br[row_of[kl] - 1][bk] if row_of[kl] <= len(br) else k}, **cells)
        extra = ROW_ENGINE_CELLS.get(table, {})
        for kl, (k, cells) in extra.items():   # --row-excel's engine columns (0271)
            if kl in row_of:
                rows.setdefault(row_of[kl], {bh[bk]: br[row_of[kl] - 1][bk] if row_of[kl] <= len(br) else k}).update(cells)
        if rows:
            merge_update(a.out, table, bh[bk], rows)
        names_ = [n for n, _ in cols] + sorted({c for _, (k, cells) in extra.items() for c in cells})
        report.append('%-13s %3d rows with the engine\'s columns %s' % (table, len(rows), ', '.join(names_)))


# D2R's strings the engine shows by their key: a Herald's ire drawn (engine/patches/0254)
ENGINE_STRING_KEYS = ['DesecratedZoneUniqueTokenGained']


# D2R's soundenviron.txt rows with InheritEnvrionment (3.4: ESOUNDENVIRON_INHERIT_DESECRATED, a terrorized area's
# music, ambience and events over the area's own reverb; engine/patches/0253), as rows the mod adds. 1.14d's columns
# only; a sound 1.14d's sounds.txt lacks takes the 1.14d row playing the same file (music_desecrated is
# common\options.flac, 1.14d's music_options: common\options.wav), else keeps D2R's name for resurrected_sounds.py
SOUND_ENVIRON_114D_ROWS = 50   # 1.14d's soundenviron.txt: Index 0 to 49, which D2R keeps
SOUND_ENVIRON_COLUMNS = ['Handle', 'Song', 'Day Ambience', 'Night Ambience', 'Day Event', 'Night Event', 'Event Delay']


def sound_environ_rows(a, report):
    if not any(n.lower() == 'soundenviron.txt' for n in os.listdir(a.d2r)):
        return
    dh, dr = load(a.d2r, 'soundenviron')
    if 'InheritEnvrionment' not in dh:
        return
    sh, sr = load(a.d2r, 'sounds')
    bh, br = load(a.base, 'sounds')
    have = {r[0].lower(): r[0] for r in br if r}
    stem = lambda f: re.sub(r'\.(flac|wav)$', '', f.replace('/', '\\').lower())
    by_file = {}
    for r in br:
        if r and len(r) > 2:
            by_file.setdefault(stem(r[bh.index('FileName')]), r[0])
    d2r_file = {r[0].lower(): r[sh.index('FileName')] for r in sr if r and sh.index('FileName') < len(r)}

    def sound(v):
        if not v or v.lower() in have:
            return have.get(v.lower(), v)
        return by_file.get(stem(d2r_file.get(v.lower(), '')), v)

    rows = []
    for r in dr:
        if r and r[0] and dh.index('InheritEnvrionment') < len(r) and r[dh.index('InheritEnvrionment')] == '1':
            rows.append([r[0]] + [sound(r[dh.index(c)]) if c != 'Event Delay' else r[dh.index(c)]
                                  for c in SOUND_ENVIRON_COLUMNS[1:]])
    # 1.14d's rows (D2R keeps them first, at the same Index): D2R's ambient events and how often they play (3.4: nine
    # rows' Event Delay, and events for the Rogue Encampment and the Arcane Sanctuary); a blank event is 1.14d's 0
    update = {}
    for r in dr:
        if r and r[0] and r[1].isdigit() and int(r[1]) < SOUND_ENVIRON_114D_ROWS:
            update[int(r[1]) + 1] = {'Handle': r[0], 'Day Event': sound(r[dh.index('Day Event')]) or '0',
                                     'Night Event': sound(r[dh.index('Night Event')]) or '0',
                                     'Event Delay': r[dh.index('Event Delay')] or '0'}
    if update:
        merge_update(a.out, 'soundenviron', 'Handle', update)
        report.append('%-13s %3d of 1.14d\'s rows with D2R\'s Day Event, Night Event and Event Delay' % ('soundenviron', len(update)))
    if rows:
        with open(os.path.join(a.out, 'patches', 'base', 'soundenviron.patch.txt'), 'w', encoding='latin-1', newline='') as f:
            for row in [SOUND_ENVIRON_COLUMNS] + rows:
                f.write('\t'.join(row) + '\r\n')
    report.append('%-13s %3d rows with InheritEnvrionment (a terrorized area\'s music): %s' % (
        'soundenviron', len(rows), '; '.join('%s song %s' % (r[0], r[1]) for r in rows)))


# D2R's monstats2 SpawnUniqueMod: a unique mod every monster of the class gets when it spawns. D2R's only one is
# hidedead (Bone Wall, the Hydras, the Valkyrie, the Shadows, the Druid's summons...), whose handler (umod 44) does
# nothing but turn on the hidedead state, so the dead summon isn't drawn or targeted. 1.14d's unique mod handlers stop
# at 43: the engine's monstats2 column SpawnUniqueState names the state instead, by its row (engine/patches/0230)
SPAWN_UNIQUE_MOD_STATES = {'hidedead': 'hidedead'}


def spawn_unique_states(a, plans, report):
    sh, sr = load(a.base, 'states')
    sk = column(sh, 'state')
    state_row = {}
    for i, r in enumerate(sr):
        if r and r[sk]:
            state_row.setdefault(r[sk].lower(), i)
    if 'states' in plans:
        plan = plans['states']
        for i, r in enumerate(plan[4]):
            state_row.setdefault(r[plan[3]].lower(), len(sr) + i)
    bh, br = load(a.base, 'monstats2')
    dh, dr = load(a.d2r, 'monstats2')
    if 'spawnuniquemod' not in [c.lower() for c in dh]:
        return
    bk, dk, uc = column(bh, 'Id'), column(dh, 'Id'), column(dh, 'SpawnUniqueMod')
    row_of = {}
    for i, r in enumerate(br):
        if r and bk < len(r) and r[bk]:
            row_of.setdefault(r[bk].lower(), i + 1)
    rows = {}
    for r in dr:
        mod = r[uc].strip().lower() if uc < len(r) else ''
        k = r[dk].strip().lower() if dk < len(r) else ''
        state = SPAWN_UNIQUE_MOD_STATES.get(mod)
        if mod and state in state_row and k in row_of:
            rows[row_of[k]] = {bh[bk]: br[row_of[k] - 1][bk], 'SpawnUniqueState': str(state_row[state])}
    if rows:
        merge_update(a.out, 'monstats2', bh[bk], rows)
    report.append('%-13s %3d rows with the engine\'s column SpawnUniqueState (D2R\'s SpawnUniqueMod)' % ('monstats2', len(rows)))


def consume_bonuses(a, plans, report):
    """D2R's monpet.txt consumestat1-5, consumepar1-5 and consumecalc1-5 (what consuming a bound demon gives the
    Warlock), written as the engine's monstats.txt columns of the same names, by the row of the monster monpet names
    (its first row, as for bindhp). The engine evaluates the calc (Mods.cpp IBLIS_ModConsumeBonus)."""
    try:
        mh, mr = load(a.d2r, 'monpet')
    except SystemExit:
        return
    bh, br = load(a.base, 'monstats')
    row_of = {}
    for i, r in enumerate(br):
        if r and r[0]:
            row_of.setdefault(r[0].lower(), i + 1)
    plan = plans['monstats']
    for i, r in enumerate(plan[4]):
        row_of.setdefault(r[plan[3]].lower(), len(br) + i + 1)
    low = [c.lower() for c in mh]
    rows = {}
    for r in mr:
        if not r or not r[0] or r[0].lower() not in row_of:
            continue
        cells = {}
        for n in range(1, 6):
            for k in ('consumestat', 'consumepar', 'consumecalc'):
                c = '%s%d' % (k, n)
                if c in low and low.index(c) < len(r) and r[low.index(c)].strip():
                    cells[c] = r[low.index(c)].strip().strip('"')
        if cells.get('consumestat1') or cells.get('consumestat2') or cells.get('consumestat3'):
            rows[row_of[r[0].lower()]] = dict({'Id': r[0]}, **cells)
    if rows:
        merge_update(a.out, 'monstats', 'Id', rows)
    report.append('%-13s %3d monsters with Consume bonuses (consumestat)' % ('monpet', len(rows)))
    # calc2's gate: 22 rows ask Bind Demon's base level 20 whatever the monster's quality (engine/patches/0226)
    ci = low.index('calc2') if 'calc2' in low else -1
    gate = {}
    for r in mr:
        if r and r[0] and r[0].lower() in row_of and 0 <= ci < len(r):
            m = re.match(r"^\(sksrc\('BindDemon'\.blvl\)>=(\d+)\)\?1:0$", r[ci].strip().strip('"').replace(' ', ''))
            if m:
                gate[row_of[r[0].lower()]] = {'Id': r[0], 'bindminlevel': m.group(1)}
    if gate:
        merge_update(a.out, 'monstats', 'Id', gate)
    report.append('%-13s %3d monsters Bind Demon takes only from base level 20 (bindminlevel)' % ('monpet', len(gate)))
    # numunderlingcalc (D2R 3.4: 5 for the Fallen Shamans and Vile Mothers, 7 for the Fetish Shamans): how many raised
    # or spawned underlings a bound summoner may have, as the engine's monstats column numunderlings. D2R's code for it
    # isn't in the image (D2RLoader's D2RCore serves monpet); the engine's own logic reads it (engine/patches/0242)
    ui = low.index('numunderlingcalc') if 'numunderlingcalc' in low else -1
    under = {}
    for r in mr:
        if r and r[0] and r[0].lower() in row_of and 0 <= ui < len(r) and r[ui].strip().isdigit() and int(r[ui]) > 0:
            under[row_of[r[0].lower()]] = {'Id': r[0], 'numunderlings': r[ui].strip()}
    if under:
        merge_update(a.out, 'monstats', 'Id', under)
    report.append('%-13s %3d bound summoners with an underling cap (numunderlings)' % ('monpet', len(under)))
    # monpet's superunique rows (22: Bishibosh, the Smith, ...): the same columns on superuniques.txt, which the engine
    # uses for that superunique in place of its monster's row (engine/patches/0226)
    sh, sr = load(a.base, 'superuniques')
    su_row = {}
    for i, r in enumerate(sr):
        if r and r[0]:
            su_row.setdefault(r[0].lower(), i + 1)
    if 'superuniques' in plans:
        plan = plans['superuniques']
        for i, r in enumerate(plan[4]):
            su_row.setdefault(r[plan[3]].lower(), len(sr) + i + 1)
    bi = low.index('bindchancecalc') if 'bindchancecalc' in low else -1
    bc = low.index('boundcalc1') if 'boundcalc1' in low else -1
    c4 = low.index('calc4') if 'calc4' in low else -1
    su_rows = {}
    for r in mr:
        if not r or not r[0] or r[0].lower() in row_of or r[0].lower() not in su_row:
            continue
        cells = {}
        m = re.search(r'hpct\s*<\s*(\d+)', r[bi]) if 0 <= bi < len(r) else None
        if m:
            cells['bindhp'] = m.group(1)
        mc = re.search(r"pcl5>(\d+)\).*\+\((\d+)\*\(stat\('monster_playercount", r[bc]) if 0 <= bc < len(r) else None
        if mc:
            cells['boundmaxhp'], cells['boundmaxhpplayer'] = mc.group(1), mc.group(2)
        mg = re.match(r"^\(sksrc\('BindDemon'\.blvl\)>=(\d+)\)\?1:0$", r[ci].strip().strip('"').replace(' ', '')) if 0 <= ci < len(r) else None
        if mg:
            cells['bindminlevel'] = mg.group(1)
        # calc4, the chance missing life adds: (100-hpct)/K on these rows, K their own (25 to 50), where the monster
        # rows divide by quality (engine/patches/0267)
        md = re.match(r'^\(100-hpct\)/(\d+)$', r[c4].strip().strip('"').replace(' ', '')) if 0 <= c4 < len(r) else None
        if md:
            cells['bindhpdiv'] = md.group(1)
        for n in range(1, 6):
            for k in ('consumestat', 'consumepar', 'consumecalc'):
                c = '%s%d' % (k, n)
                if c in low and low.index(c) < len(r) and r[low.index(c)].strip():
                    cells[c] = r[low.index(c)].strip().strip('"')
        if cells:
            su_rows[su_row[r[0].lower()]] = dict({'Superunique': r[0]}, **cells)
    if su_rows:
        merge_update(a.out, 'superuniques', 'Superunique', su_rows)
    report.append('%-13s %3d superuniques with their own row (bindhp, boundmaxhp, bindminlevel, bindhpdiv, consumestat)' % ('monpet', len(su_rows)))


def belt_defaults(a, plans, report):
    """D2R's belts.txt defaultItemTypeColN and defaultItemCodeColN: the column of the belt a picked-up potion or scroll
    goes to when no column holds its kind yet (engine/patches/0249; 2026-12-11, Claude). The engine reads them as the
    belts' number columns iblisbelttypeN and iblisbeltcodeN: the item type's or item's code packed as the game packs
    one (its four characters, spaces after, little end first), 0 for none."""
    pack = lambda code: str(int.from_bytes((code + '    ')[:4].encode('latin-1'), 'little'))
    bh, br = load(a.base, 'belts')
    dh, dr = load(a.d2r, 'belts')
    bk, dk = column(bh, 'name'), column(dh, 'name')
    row_of = {r[bk].lower(): i + 1 for i, r in enumerate(br) if r and bk < len(r) and r[bk]}
    rows = {}
    for r in dr:
        k = r[dk].strip().lower() if dk < len(r) else ''
        if k not in row_of:
            continue
        cells = {}
        for c in range(1, 5):
            t = r[column(dh, 'defaultItemTypeCol%d' % c)].strip()
            code = r[column(dh, 'defaultItemCodeCol%d' % c)].strip()
            if t:
                cells['iblisbelttype%d' % c] = pack(t)
            if code:
                cells['iblisbeltcode%d' % c] = pack(code)
        if cells:
            rows[row_of[k]] = dict({bh[bk]: br[row_of[k] - 1][bk]}, **cells)
    if rows:
        merge_update(a.out, 'belts', bh[bk], rows)
    report.append('%-13s %3d belts with D2R\'s default columns' % ('belts', len(rows)))

def item_proc_text(load, column, a, d2r_text, report):
    """D2R's skilldesc "item proc text" (the Mark of the Bear and of the Wolf, which Metamorphosis casts on striking):
    the lines D2R writes under such a chance-to-cast line, its string filled with the skill's own description lines
    in order (engine/patches/0250; 2026-12-11, Claude). The engine shows the result, keyed IblisItemProc<the skill's
    row>, under the chance-to-cast line. Only the description kinds those rows use are worked out: 74 (a string with
    one number), 75 (two) and 12 (seconds); par1 to par8 and len (the aura's length, auralencalc, in frames) as
    their values. A row with any other kind or value is left to the plain line."""
    sh, sr = load(a.d2r, 'skills')
    dh, dr = load(a.d2r, 'skilldesc')
    if 'item proc text' not in [c.lower() for c in dh]:
        return {}
    dk, pk = column(dh, 'skilldesc'), column(dh, 'item proc text')
    nk = column(dh, 'item proc descline count')
    desc_rows = {r[dk].lower(): r for r in dr if r and dk < len(r) and r[dk]}
    out = {}
    cell = lambda h, r, c: r[column(h, c)].strip() if column(h, c) < len(r) else ''
    for i, r in enumerate(sr):
        if not r or column(sh, 'skilldesc') >= len(r):
            continue
        d = desc_rows.get(r[column(sh, 'skilldesc')].strip().lower())
        if not d or pk >= len(d) or not d[pk].strip() or d[pk].strip() not in d2r_text:
            continue
        values = {'par%d' % n: cell(sh, r, 'Param%d' % n) or '0' for n in range(1, 9)}
        values['len'] = cell(sh, r, 'auralencalc') or '0'
        lines, ok = [], True
        for n in range(1, int(cell(dh, d, 'item proc descline count') or 0) + 1):
            kind, text, calc = cell(dh, d, 'descline%d' % n), cell(dh, d, 'desctexta%d' % n), cell(dh, d, 'desccalca%d' % n)
            if calc not in values or not values[calc].lstrip('-').isdigit():
                ok = False
                break
            v = int(values[calc])
            if kind == '74' and text in d2r_text:
                lines.append(d2r_text[text].replace('%+d', '%+d' % v).replace('%d', str(v)).replace('%%', '%'))
            elif kind == '12':
                lines.append('%d %s' % (v // 25, 'Seconds'))
            else:
                ok = False
                break
        if not ok:
            continue
        text = d2r_text[d[pk].strip()]
        for line in lines:
            text = text.replace('%s', line, 1)
        out['IblisItemProc%d' % i] = text
    report.append('strings       %d skills\' item proc text (%s)' % (len(out), ', '.join(sorted(out))))
    return out


def merge_update(out, table, head, rows):
    """Adds rows (row number -> {column: value}) to the mod's update patch of table, keyed by *row, merged with what
    is there: one patch file a table and stage, its columns the union, each row's cells from both."""
    import os
    path = os.path.join(out, 'patches', 'update', table + '.patch.txt')
    cols, data = ['*row', head], {}
    if os.path.isfile(path):
        with open(path, encoding='latin-1', newline='') as f:
            lines = [l.rstrip('\r\n').split('\t') for l in f if l.strip('\r\n')]
        if lines[0][0] != '*row':
            raise SystemExit('%s: an update patch not keyed by *row' % path)
        cols = lines[0]
        for l in lines[1:]:
            data[int(l[0])] = {cols[i]: (l[i] if i < len(l) else '') for i in range(1, len(cols))}
    for n, cells in rows.items():
        row = data.setdefault(n, {})
        for c, v in cells.items():
            if c not in cols:
                cols.append(c)
            row[c] = v
    with open(path, 'w', encoding='latin-1', newline='') as f:
        f.write('\t'.join(cols) + '\r\n')
        for n in sorted(data):
            f.write('\t'.join([str(n)] + [data[n].get(c, '') for c in cols[1:]]) + '\r\n')


def item_changes(load, column, a, plans, fix, new_properties):
    """D2R's changes to the rows 1.14d's item tables have: each changed field that 1.14d's code reads, as an update
    patch by row. A property slot naming what the game lacks (a property code, a skill) keeps 1.14d's slot whole; a
    field naming an item type or item the game lacks keeps 1.14d's value. Returns (written, kept): the counts by table
    and what was kept as 1.14d has it, for the report."""
    cell = lambda r, i: r[i] if 0 <= i < len(r) else ''
    norm = lambda v: v.strip().strip('"').strip()
    same = lambda x, y: norm(x).lower() == norm(y).lower() or {norm(x), norm(y)} <= {'', '0'}
    # what the game will have: 1.14d's rows and the mod's new ones
    known_props = {r[0].lower() for r in load(a.base, 'properties')[1] if r} | {p.lower() for p in new_properties}
    sh, sr = load(a.base, 'skills')
    known_skills = {cell(r, column(sh, 'skill')).lower() for r in sr}
    known_skills |= {cell(r, plans['skills'][3]).lower() for r in plans['skills'][4]}
    th, tr = load(a.base, 'itemtypes')
    known_types = {cell(r, column(th, 'Code')).lower() for r in tr} | {cell(r, plans['itemtypes'][3]).lower() for r in plans['itemtypes'][4]}
    known_items = set()
    for t in ('weapons', 'armor', 'misc'):
        h, rows = load(a.base, t)
        known_items |= {cell(r, column(h, 'code')).lower() for r in rows}
    for t in ('armor', 'misc'):
        known_items |= {cell(r, plans[t][3]).lower() for r in plans[t][4]}
    type_cols = re.compile(r'^(itype\d|etype\d|equiv\d|type2?|code|item)$')
    written, kept = {}, []
    for table, key in ITEM_TABLES.items():
        bh, br = load(a.base, table)
        dh, dr = load(a.d2r, table)
        bk, dk = column(bh, key), column(dh, key)
        dlow = [c.lower() for c in dh]
        # D2R's row for each 1.14d row: the same key, the same occurrence of it
        seen, by_key = {}, {}
        for r in dr:
            k = norm(cell(r, dk)).lower()
            by_key.setdefault(k, []).append(r)
        bslots = slots(bh)
        in_slot = {i for s in bslots for i in s}
        changes = {}
        for n, rb in enumerate(br):
            k = norm(cell(rb, bk)).lower()
            if not k or k == 'expansion':
                continue
            occ = seen.get(k, 0)
            seen[k] = occ + 1
            if occ >= len(by_key.get(k, [])):
                continue
            rd = by_key[k][occ]
            def d(i):
                name = bh[i].lower()
                for was, now in COLUMN_ALIASES:
                    if name not in dlow and name.startswith(was):
                        name = now + name[len(was):]
                return cell(rd, dlow.index(name)) if name in dlow else None
            cells = {}
            for s in bslots:
                new = [d(i) for i in s]
                old = [cell(rb, i) for i in s]
                if norm(old[0]).startswith('*') and not norm(new[0] or ''):
                    continue   # a slot 1.14d's table has commented out (*mana): already empty in the game
                if any(v is None for v in new) or all(same(x, y) for x, y in zip(old, new)):
                    continue
                code, par = norm(new[0]).lower(), norm(new[1])
                if code and code not in known_props:
                    kept.append('%s %s: %s (property %s)' % (table, cell(rb, bk), bh[s[0]], new[0]))
                    continue
                if par and not re.match(r'^-?\d+$', par) and par.lower() not in known_skills and not par.lower().startswith(('"', 'stat(')):
                    kept.append('%s %s: %s (parameter %s)' % (table, cell(rb, bk), bh[s[0]], par))
                    continue
                for i, v in zip(s, new):
                    if not same(cell(rb, i), v) or norm(cell(rb, i)) != norm(v):
                        cells[bh[i]] = fix(v) if v else '*clear' if cell(rb, i).strip() else ''
            for i, c in enumerate(bh):
                cl = c.lower()
                if i == bk or i in in_slot or not c or c.startswith('*') or cl in SKIP:
                    continue
                v = d(i)
                if v is None or same(cell(rb, i), v):
                    continue
                if type_cols.match(cl) and norm(v) and norm(v).lower() not in known_types | known_items:
                    kept.append('%s %s: %s (%s)' % (table, cell(rb, bk), c, v))
                    continue
                cells[c] = fix(v) if norm(v) else '*clear'
            # D2R's spawnable (engine/patches/0147): a 1.14d unique D2R no longer rolls at random (Azurewrath)
            if table == 'uniqueitems' and 'spawnable' in dlow and norm(cell(rb, column(bh, 'enabled'))) == '1' \
                    and norm(cell(rd, dlow.index('spawnable'))) != '1':
                cells['spawnable'] = '0'
            # a slot whose cells are all left alone is dropped; '' means leave alone
            cells = {c: v for c, v in cells.items() if v != ''}
            if cells:
                changes[n + 1] = cells
        if changes:
            merge_update(a.out, table, bh[bk], {n: dict({bh[bk]: cell(br[n - 1], bk)}, **c) for n, c in changes.items()})
            written[table] = len(changes)
    return written, kept


# D2R's changes to 1.14d's skill rows (docs/RESURRECTED.md, R3). The columns whose meaning is the same for every
# skill, read by the engine's generic code: mana, damage and elemental damage with their synergies, to-hit, the
# passive and aura stats with their formulas, the aura's length and range, the AI's use, and the delays. A param or
# calc means what the skill's own functions make of it, so a row is taken only when all of its changes are in these
# columns; the rest wait for their functions to be checked (R3's next steps).
SKILL_GENERIC = re.compile(r'^(mana|minmana|manashift|lvlmana|tohit|levtohit|srcdam|hitshift|mindam|maxdam|minlevdam\d|'
                           r'maxlevdam\d|dmgsympercalc|etype|emin|emax|eminlev\d|emaxlev\d|edmgsympercalc|elen|elevlen\d|'
                           r'elensympercalc|passivestat\d|passivecalc\d|aurastat\d|aurastatcalc\d|auralencalc|aurarangecalc|'
                           r'aitype|aibonus|delay|localdelay|globaldelay)$')
# presentation and client-only columns: left as 1.14d has them (R6 and the client steps take them)
SKILL_SKIP = {'leftskill', 'cltcalc1', 'cltcalc2', 'cltcalc3', 'cltmissile', 'cltmissilea', 'cltmissileb', 'cltmissilec',
              'cltmissiled', 'cltoverlaya', 'cltoverlayb', 'stsound', 'stsoundclass', 'dosound', 'dosound a', 'dosound b',
              'weaponsnd', 'castoverlay', 'tgtoverlay', 'tgtsound', 'prgoverlay', 'prgsound', 'cltprgoverlay',
              'cltprgsound', 'itemcltcheckstart', 'itemcastsound', 'itemcastoverlay', 'sumoverlay', 'skilldesc', 'iconcel',
              # the client's functions: the client steps take them with their code
              'cltstfunc', 'cltdofunc'}


# R3's checked rows: skills whose other changes (params, calcs) were checked against the functions that read them,
# 1.14d's and D2R's; every change of theirs is taken, D2R's Param9-Param20 and calc5-calc10 with them (engine columns,
# engine/platform/Mods.cpp). The reason for each, from the check (docs/RESURRECTED.md, R3).
SKILL_CHECKED = {
    # Amazon (2026-12-09)
    'Inner Sight': 'param5 is the aura range (aurarangecalc ln56); server do 6 reads only the formulas',
    'Dodge': 'param8 is read by no formula or function: inert, as in D2R\'s tables',
    'Avoid': 'param8 is read by no formula or function: inert, as in D2R\'s tables',
    'Power Strike': 'param8 is the synergy (edmgsympercalc); Lightning Fury leaves the synergy',
    'Charged Strike': 'param8 is the synergy (edmgsympercalc); Lightning Fury leaves the synergy',
    'Lightning Strike': 'param8 is the synergy (edmgsympercalc); Lightning Fury leaves the synergy (cltdofunc stays 1.14d\'s)',
    'Exploding Arrow': 'param8 is the synergy (edmgsympercalc); mana and damage',
    'Plague Javelin': 'param8 is the synergy (edmgsympercalc); damage and length',
    'Guided Arrow': 'calc1 is the damage bonus in both (server do 10), with Multiple Shot\'s synergy (par8) added; param4 is ln34\'s',
    'Strafe': 'calc2 is the damage bonus in both (server do 12), with Guided Arrow\'s and Multiple Shot\'s synergies (par8, par9) added',
    'Fend': 'param2 is read by no formula or function (start 9 and do 13 read calc1, calc2, calc4): inert',
    # Sorceress (2026-12-09)
    'Frozen Armor': 'param3 is the duration (auralencalc ln34)',
    'Shiver Armor': 'param3 is the duration (auralencalc ln34); damage',
    'Chilling Armor': 'params 1 and 2 are the defense (aurastatcalc1 ln12), param4 the duration (ln34), param8 the synergy; damage',
    'Inferno': 'param1 is calc1\'s and the range\'s (ln12); param3 is read by no formula or function (start 11 and do 19 read calc1 and calc2); damage',
    'Telekinesis': 'calc1 (par2) is the knockback chance: 1.14d\'s do 21 reads param2 itself, D2R\'s calc1, the same number',
    'Frost Nova': 'params 1 and 2 are read by no formula or function (do 22 reads calc1, 0 in both); damage',
    'Nova': 'params 1 and 2 are read by no formula or function (do 22 reads calc1); param8 the new synergy',
    'Lightning': 'params 1-3 are read by no formula or function',
    'Blaze': 'param8 the synergy (Fire Wall\'s, param7, leaves it); its new speed (passivestat1) needs D2R\'s code: without a passive state the engine applies no passive stats, so it is inert',
    'Fire Ball': 'calc1 (par1) is read by no 1.14d function: inert until D2R\'s code that reads it is ported',
    'Fire Wall': 'calc1 is the wall limit (do 24, 0 for no limit as before: param1 stays 0)',
    'Chain Lightning': 'calc1 ln34/par5 with param5 5 is 1.14d\'s ln34 / 5',
    'Thunder Storm': 'params 1 and 2 are the duration (auralencalc ln12), param8 the new synergy',
    'Energy Shield': 'param2 is the duration (auralencalc ln12); petmax and itemeffect 1 are read by none of its functions (an item effect counts from 2): inert',
    'Hydra': 'petmax (par3) is the hydra limit do 144 reads; calc1 is read by no 1.14d function: inert',
    # Necromancer (2026-12-09)
    'Bone Armor': 'param2 is the absorption (aurastatcalc ln12), with the new synergies',
    'Raise Skeleton': 'calc2 (par1) is read by no 1.14d function (do 31 reads petmax): inert; the pet\'s pierce',
    'Raise Skeletal Mage': 'param2 is calc1\'s; sumsk1calc keeps its value at least 1; the pet\'s pierce',
    'Weaken': 'aurastatcalc1 ln56 with params 5 and 6 (-33, -1) is the same damage cut growing with the level',
    'Bone Wall': 'calc2 is read by do 60; 1.14d\'s "par34" names no param (0), D2R\'s ln34 is params 3 and 4',
    'Confuse': 'aurafilter is the generic aura target filter; calc1 is read by no 1.14d function (do 61 reads the length and range): inert',
    'Bone Spear': 'param8 is the synergy',
    'Bone Spirit': 'param8 is the synergy',
    'IronGolem': 'its aura stat is item_attackertakesdamage with elemental damage (generic stats); params 1 and 2 were the old ln12; the pet\'s pierce, passive stats 5-10',
    # Paladin (2026-12-09)
    'Sacrifice': 'calc2 is the life it costs (do 64 reads calc2 and param4): max(par6, par5-lvl/par3), from 8 falling to 1',
    'Smite': 'calc2 written the other way round',
    'Holy Bolt': 'param7 is Prayer\'s synergy in calc1 and calc2; Blessed Hammer leaves the damage synergy',
    'Holy Fire': 'params 7 and 8 the synergies; param6 is read by no formula or function (do 66 reads the range): inert; damage',
    'Holy Freeze': 'param6 is read by no formula or function: inert',
    'Holy Shock': 'param6 is read by no formula or function: inert',
    'Charge': 'calc2 (par1) and param5 are read by none of its functions (start 31, do 67: calc1, calc4): inert',
    'Blessed Hammer': 'calc1 (par1) is read by no 1.14d function (do 73): inert',
    'Conversion': 'param4 is calc1\'s chance (dm34)',
    'Fist of the Heavens': 'its aura filter, targetableonly and attacknomana: generic columns',
    'Conviction': 'itypea1 cleared (no melee weapon needed) and its AI use: generic columns',
    # Barbarian (2026-12-09)
    'Axe Mastery': "param1 is passivecalc1's base",
    'Mace Mastery': "param1 is passivecalc1's base",
    'Pole Arm Mastery': "param1 is passivecalc1's base",
    'Spear Mastery': "param1 is passivecalc1's base",
    'Howl': "calc1 (do 22) gives the same values written as ln12-par1; calc2 and calc3 are ln34 and ln56, which 1.14d's hit 17 reads directly as range and duration, as D2R's 0x14045E810 reads calc2 and calc3; both read param2 as the level margin (1 to 2)",
    'Leap': 'param1 is aurarangecalc (dm12); calc2 and param5 are read by none of start 40 and do 77 (calc1): inert; lineofsight generic',
    'Shout': "param3 is auralencalc's base",
    'Double Throw': "param1 and param2 are calc1's new base (do 74 reads calc1)",
    'Find Item': "param8 is calc1's synergy (do 72 reads calc1)",
    'Whirlwind': "params 1 and 2 are calc1's damage (do 76); param3 is read by no formula (do 76 uses the skill's runtime params): inert",
    'Berserk': "calc1's synergy and its AI use: generic columns",
    'War Cry': 'mana and damage; calc4 is read by no 1.14d function (do 68): inert',
    'Battle Command': "param1 is auralencalc's base, param3 aurastatcalc1",
    # Druid (2026-12-09)
    'Raven': 'its pierce passive goes to the ravens (D2GAME_SetSummonPassiveStats, the Sunder code); calc3 is read by no 1.14d function (do 114 reads calc2): inert; damage',
    'Plague Poppy': 'params 1 and 2 are read by no formula or function (do 115 reads calc2): cleared; pierce passive and poison damage',
    'Oak Sage': "calc1 gives the same values from par3 (30) as 1.14d's from par1 (30)",
    'Summon Spirit Wolf': "cold damage as passive stats (edmn, edmx, edln) and calc1's synergy; the skill('x'.par2) form is the parser's",
    'Wearbear': "numbers; aurastat4 skill_concentration is read by 1.14d only from Concentration's state (PlrModes.cpp), and param12 by no function: inert",
    'Molten Boulder': "param7 is dmgsympercalc's",
    'Cycle of Life': 'params 1, 5 and 6 are read by no formula or function (do 115 reads calc2): inert',
    'Maul': "aurastat3's attack rate and its numbers",
    'Cyclone Armor': 'restrict: a generic column',
    'Summon Fenris': "synergies from Spirit Wolf's params; params 4 and 5 are read by no formula or function: cleared",
    'Rabies': "param8 is edmgsympercalc's",
    'Twister': "calc2 is read by no 1.14d function (do 118 reads calc1): inert; damage",
    'Vines': 'params 1, 2, 5 and 6 are read by no formula or function (do 115 reads calc2): inert',
    'Shock Wave': "calc4 is read by no 1.14d function (do 8 reads calc1 to calc3): inert; param8 is dmgsympercalc's",
    'Volcano': "param7 is dmgsympercalc's",
    'Summon Grizzly': "passive stats reordered, synergies from Spirit Wolf's params, pierce passive",
    'Fury': 'param2 is the frame do 13 rewinds the attack to (SKILLDESC_GetSkillParamTwo), 100 to 70',
    'Armageddon': 'param4 is the frames between its meteors (do 124), 8 to 6; damage and synergies; reqskill2 a generic column',
    'Hurricane': 'restrict: a generic column',
    # Assassin (2026-12-09)
    'Fire Trauma': "param8 and the synergy without Death Sentry",
    'Dragon Talon': 'interrupt a generic column; param8 is read by no formula or function: inert',
    'Shock Field': "param8 and the synergy without Death Sentry",
    'Blade Sentinel': 'pierce and mastery passives go to the sentinel (SKILLS_SummonSkillMonster); params 3 and 4 are read by no formula or function: cleared; srcdam and synergy',
    'Quickness': 'itemeffect is read by no 1.14d function: inert',
    'Fists of Fire': 'param5 is the freeze divisor, read only for cold (SKILLS_ApplyProgressiveElementalConversion): inert here; to-hit',
    'Claws of Thunder': 'param5 is the freeze divisor, read only for cold (SKILLS_ApplyProgressiveElementalConversion): inert here; to-hit',
    'Dragon Claw': "calc1's synergy per par7; param2",
    'Charged Bolt Sentry': 'pierce and mastery passives go to the trap (SKILLS_SummonSkillMonster); calc4 per par7 and the synergy',
    'Wake of Fire Sentry': 'pierce and mastery passives go to the trap; param8',
    'Cobra Strike': "calc1 is ln12, which 1.14d's progressive leech reads directly (SKILLDESC_GetSkillParamByLevel): same values; to-hit",
    'Blade Fury': 'tohitcalc and the synergy: generic columns',
    'Dragon Tail': "param2 is calc1's (do 50); interrupt a generic column; param8 is read by no function: inert",
    'Lightning Sentry': 'pierce and mastery passives go to the trap; param8 and the synergy',
    'Inferno Sentry': 'pierce and mastery passives go to the trap; the synergy now per par8; param3 is read by no 1.14d function: inert',
    'Mind Blast': "calc1 and calc2 are read by no 1.14d function (do 51 reads params 3 and 4 directly, unchanged): inert, so Psychic Hammer's synergy waits for code",
    'Dragon Flight': "param2 is do 52's damage (ln12, which D2R writes as calc1); param7 its range",
    'Blade Shield': 'its duration (auralencalc ln12), srcdam and synergy',
    'Venom': "param2 is auralencalc's",
    # Monster skills (2026-12-09)
    'Kick': 'restrict: a generic column',
    'Unsummon': 'stsuccessonly: a generic column',
    'Left Hand Swing': 'finishing: a generic column',
    'Fire Hit': 'params 1 to 4 are read by none of start 42 and do 83: cleared',
    'VampireFirewall': "calc1 is do 24's wall limit, par1 (0): no limit, as before",
    'PrimeFirewall': "calc1 is do 24's wall limit, par1 (0): no limit, as before",
    'CountessFirewall': "calc1 is do 24's wall limit, par1 (0): no limit, as before",
    'SpiderLay': "srvmissilea is read by no 1.14d function (do 23 reads auralencalc; hit 16 calc4): inert",
    'ZakarumHeal': 'params 1 to 3 are read by no formula or function (do 96 reads calc1 and calc2): cleared',
    'Bestow': 'calc1 and calc2 are do 96\'s heal, as ZakarumHeal has them',
    'PrimePoisonball': 'calc1 and calc2 give the same values from params 1 and 3',
    'Wake Of Destruction Sentry': 'params 1, 2 and 4 are read by no formula or function (do 125): cleared',
    'Imp Inferno': 'param2 is read by no formula or function (start 59 calc1, do 126 calc2): cleared',
    'Baal Corpse Explode': 'params 1 and 2 are read by no formula or function (do 141 reads params 5 and 6): cleared',
    'Catapult Charged Ball': "calc4 is hit 38's count, which 1.14d raises from 0 to 1: the same; param1 is read by no function",
    'Vine Attack': 'calc1 written the other way round',
    'Imp Fire Missile': 'calc1 is read by no 1.14d function (do 132): cleared',
    'BoltSentry': "synergy divisors from Charged Bolt Sentry's params 6 and 7 (3 and 4, as before)",
    'CorpseCycler': "calc1 is do 29's life percent, now ln12; calc2 its mana percent in D2R's mode (0193), dm34 of empty params: 0",
    'mon death sentry': 'calc3 from param5, the same 50',
    'sentry lightning': 'params 1 to 3 are read by no formula or function: cleared',
    'MephFrostNova': 'params 1 and 2 are read by no formula or function (do 22 reads calc1): cleared',
    'SerpentCharge': "calc1 is Charge's damage (start 31, do 67), ln34",
    'Trap Nova': 'params 1 and 2 are read by no formula or function (do 22 reads calc1): cleared',
    # D2R's start 67 and do 9 (engine/patches/0177, 2026-12-09)
    'Frenzy': "start 67 and D2R's do 9 (0177); auralencalc's synergy and its AI use",
    'MonFrenzy': "start 67 and do 9 in place of 1.14d's 64 and 109, as D2R has them (0177)",
    'BloodLordFrenzy': "start 67 and do 9 in place of 1.14d's 37 and 109, as D2R has them (0177)",
    'Multiple Shot': "calc5, Guided Arrow's synergy, is every arrow's damage percent in do 8 (0189); param4 its base; calc1 written the other way round; its AI use",
    'VineCycler': "calc2, which D2R's do 33 reads (0193); calc1 cleared; calc4 read by no function: inert",
    'Slow Missiles': "aurastat2 skill_missile_damage_scale (stat 360): the cursed unit's missiles get it and their damage is scaled by it (0196); numbers",
    'Impale': "its slow on the target is do 2's auratargetstate, as in 1.14d; param9 the attack rate start 7 gives in D2R's mode (0199); tohit and interrupt generic",
    'Grim Ward': "its ward (missile do 14) runs the skill's do 30 every param1 frames: 1.14d's curse, which applies the row's aura stats with auratargetstate (terror) to the monsters in aurarangecalc, so D2R's slow and damage resist are data; calc1 1000 equals 1.14d's ln34 (1000 + 0); calc2 ln12 is the scare's distance, which 1.14d's hit 28 reads as ln12 directly and D2R's (0x14045F920) as calc2",
    'Sanctuary': "D2R moves its undead bonuses from aura stats to passive stats 1-3, which 1.14d's do 66 already gives the caster's aura state (SKILLS_ApplyAuraToSelf with the first five passive stats); param7 is read by no 1.14d function (D2R's proximity damage): inert",
    'Barbs Aura': "D2R swaps thorns_percent (ln34) for item_attackertakesdamage evaluated as edmn, as it does for Thorns, which is taken: 1.14d's edmn (skillcalc 17) is EMin plus the level steps shifted by HitShift 8 and back, so it is flat; params 3-4 were ln34's and are read by nothing else",
    'Spirit of Barbs': "do 119 reads PetMax and calc2 only; params 3, 4 and 7 were Barbs Aura's percent for the description, and mindam's columns are read by no 1.14d function for a summon (the damage now comes from Barbs Aura's edmn): description only (R6)",
    'BloodGolem': "calc1 is do 56's life percent (SetSummonPassiveStats), so D2R's per-level life is data; calc2 and calc3 are the drain's percent and the owner's share, which D2R's event 23 evaluates (engine/patches/0201); param4 and param7 are read by its formulas",
    'FireGolem': "lvlmana, param5 and passive stat 4 are numbers do 56 and its formulas read; calc2-4 and srvmissilea (monstercorpseexplode) are read by no 1.14d function for do 56, and no D2R server reader was found either (do 56 at 0x14055C080, its pet setters 0x14055B040, 0x14055EF80, 0x14055FB50 and 0x14055EC60, the event table): inert",
    'Throwing Mastery': "passive stats 1-3 and skill_pierce are the throw masteries and pierce 1.14d and 0183 read with the thrown-weapon layer; passive_mastery_noconsume is D2R's no-consume chance, which 0202 reads (mastery type 4); passive_mastery_replenish_oncrit (type 5) needs D2R's launch-time crits, not yet ported: inert",
    'Leap Attack': "start 41 and do 78 (engine/patches/0203): D2R's landing ring of srvmissilea (leapattack, its shock wave, which takes the skill's damage and calc4's stun, 0) and the player's velocity at the start; its new damage columns are the skill's own, read by the landing hit and the missile; calc2 (par7) is read by no server function found",
    'Double Swing': "start 68, Cleave's (0045, timed again in 0179): the server takes calc3's attack rate, as client start 27 already gave the client",
}


# R5 (2026-12-09): missiles.txt's changed 1.14d rows. Columns any missile's code reads the same way (its range, speed,
# damage and the like) go as D2R has them; a row whose server function columns or params change is held until its
# functions are checked (MISSILE_CHECKED). Range may be a formula: the engine compiles a Range that isn't a plain
# number (D2Common/DATATBLS/MissileTbls.cpp) in place of Range + LevRange times the level, which D2R's "N + (lvl * M)"
# rows equal.
MISSILE_GENERIC = re.compile(r'^(range|vel|maxvel|accel|velev|levrange|etype|emin|emax|minelev\d|maxelev\d|edmgsympercalc|'
                             r'elen|elevlen\d|mindamage|maxdamage|minlevdam\d|maxlevdam\d|dmgsympercalc|srcdamage|'
                             r'srcmissdmg|applymastery|hitshift|explosionmissile|subloop|substart|substop|lastcollide|'
                             r'collidetype|collidekill|collidefriend|collision|pierce|canslow|tohit|skill)$')
# the client's columns (its functions, params and sounds) wait for the client steps, as skills' do
MISSILE_SKIP = re.compile(r'^(pcltdofunc|pclthitfunc|cltparam\d|chitpar\d|cltcalc\d|chitcalc\d|clthitsubmissile\d|'
                          r'cltsubmissile\d|clientcol|clientsend|travelsound|hitsound|progsound|progoverlay|explosion|'
                          r'collidesound|holdanim|light|flicker|red|green|blue|initsteps|activate|loopanim|celfile|'
                          r'animrate|animlen|animspeed|randstart|subloopsound|trans|qualified|nouniqmod|nomultishot)$')
# R5 rows checked (2026-12-09): name -> reason
MISSILE_CHECKED = {
    'magicarrow': "dparam1/dparam2: 1.14d's dmg 1 reads only dmgcalc: inert in the engine (D2R's own use of them is a gap)",
    'andarielspray': 'params 1 and 2 are read by no 1.14d server function (do 1)',
    'rancidgasepotion': "param1: hit 2 reads the cloud's params (its hit submissile's), not the potion's",
    'chokinggaspoition': "param1: hit 2 reads the cloud's params (its hit submissile's), not the potion's",
    'stranglinggaspotion': "param1: hit 2 reads the cloud's params (its hit submissile's), not the potion's",
    'explosivepotionexp': 'param1: no server function',
    'infernoflame1': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'infernoflame2': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'infernoflame3': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'fireball': "shitpar1 is hit 1's first hit param in both (D2R 0x14045BC40 reads +0x70): data",
    'catapult cold ball': "shitpar1 is hit 1's first hit param in both (D2R 0x14045BC40 reads +0x70): data",
    'blaze': 'shitpar1: hit 8 reads no params',
    'immolationarrow': 'param1: hit 9 reads its hit params and hitcalc, not param1',
    'iceblast': 'param1: do 1 and dmg 4 read no params',
    'meteorexplode': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'vampiremeteorexp': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'royalstrikemeteorexplode': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'shout': 'param1: hit 18 reads no params',
    'pantherpotgreen': "param1: hit 25 reads it in both (D2R 0x14045F4C0 reads +0x5C): D2R's value",
    'grimwardsmall': 'shitpar1: hit 27 reads no params',
    'grimwardmedium': 'shitpar1: hit 27 reads no params',
    'monbonespirit': 'param2: do 7 reads only param1: inert',
    'acidspray': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'impinfernoflame1': 'param1: do 126 reads param2 only',
    'impinfernoflame2': 'param1: do 126 reads param2 only',
    'catapult meteor ball': "shitpar2 is hit 14's second hit param in both (D2R 0x14045E0B0 reads +0x74): data",
    'moltenboulder': 'param1: do 6, hit 47 and dmg 14 read no params',
    'moltenboulderemerge': 'param1: hit 48 reads no params',
    'arcticblast1': "params 1 and 2: Arctic Blast's start 11 and do 19 read no missile params",
    'arcticblast2': "params 1 and 2: Arctic Blast's start 11 and do 19 read no missile params",
    'frozenhorror arcticblast1': 'param1: do 95 reads only param2 (kept), as its fallback length',
    'frozenhorror arcticblast2': 'param1: do 95 reads only param2 (kept)',
    'recycler vine': "params 1 and 2: no function reads them (do 1; do 95 is not its skill's)",
    'tigerfury': "param1: do 32 reads it in both (D2R 0x14045B530 reads +0x5C): D2R's value",
    'inferno sentry 1': "params 1 and 2: do 95 reads param2 only when calc1 is 0, and mon inferno sentry's calc1 is not",
    'inferno sentry 2': "params 1 and 2: do 95 reads param2 only when calc1 is 0, and mon inferno sentry's calc1 is not",
    'baal taunt lightning': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'armageddonexplosion': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'sentrylightninghit2': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'diablogeddonexplosion': 'param1 is read by no 1.14d server function (do 1 reads no params): client-side or unused',
    'royalstrikechainlightning': "1.14d's hit function '*12' reads as none: the same",
    'holybolt': "damage function 15 and hit 7's D2R form in D2R's mode (0200): hit param 2 is 3, undead or demon; etype mag",
    'fistoftheheavensbolt': "damage function 15 and hit 7's D2R form in D2R's mode (0200): hit param 2 is 3, undead or demon",
    'armageddoncontrol': "shitpar1 is hit 56's first hit param in both (D2R 0x140452CA0 reads +0x70): data",
}


def missile_changes(load, column, a, plans, fix, report):
    """D2R's changes to 1.14d's missiles.txt rows, as an update patch by row (R5): the rows whose every changed
    server-side column is in MISSILE_GENERIC, or that MISSILE_CHECKED names. Returns the rows written and the rows
    held (name: their other columns)."""
    cell = lambda r, i: r[i] if 0 <= i < len(r) else ''
    norm = lambda v: v.strip().strip('"').strip()
    same = lambda x, y: norm(x).replace(' ', '').lower() == norm(y).replace(' ', '').lower() or {norm(x), norm(y)} <= {'', '0'}
    bh, br = load(a.base, 'missiles')
    dh, dr = load(a.d2r, 'missiles')
    bk, dk = column(bh, 'missile'), column(dh, 'missile')
    dlow = [c.lower() for c in dh]
    known = {cell(r, bk).lower() for r in br} | {cell(r, plans['missiles'][3]).lower() for r in plans['missiles'][4]}
    by_name = {cell(r, dk).lower(): r for r in dr}
    changes, held = {}, {}
    for n, rb in enumerate(br):
        name = cell(rb, bk)
        if not name:
            continue
        rd = by_name.get(name.lower())
        if rd is None:
            continue
        cells, other = {}, []
        for i, c in enumerate(bh):
            cl = c.lower()
            if i == bk or not c or c.startswith('*') or MISSILE_SKIP.match(cl) or cl not in dlow:
                continue
            v = cell(rd, dlow.index(cl))
            if same(cell(rb, i), v):
                continue
            if not MISSILE_GENERIC.match(cl) and name not in MISSILE_CHECKED:
                other.append(cl)
                continue
            v = fix(norm(v))
            if cl == 'explosionmissile' and v and v.lower() not in known:
                other.append('%s (%s)' % (cl, v))
                continue
            cells[c] = v if v else '*clear'
        # D2R folded LevRange into a Range formula: clear LevRange where the row's Range became one
        if 'range' in [k.lower() for k in cells] and not re.fullmatch(r'-?\d+', cells.get(bh[column(bh, 'range')], '0')):
            lr = column(bh, 'levrange')
            if lr >= 0 and norm(cell(rb, lr)) not in ('', '0'):
                cells[bh[lr]] = '*clear'
        if other:
            held[name] = other
        elif cells:
            changes[n + 1] = dict({bh[bk]: name}, **cells)
    if changes:
        merge_update(a.out, 'missiles', bh[bk], changes)
    report.append('%-13s %3d of 1.14d\'s rows changed as D2R has them (R5: generic columns)' % ('missiles', len(changes)))
    report.append('missiles      %d changed rows held for R5\'s function checks' % len(held))
    return changes, held


def skill_changes(load, column, a, plans, fix, report):
    """D2R's changes to the seven classes' 1.14d skill rows whose every change is in SKILL_GENERIC, as an update
    patch by row. A formula or stat naming what the game lacks keeps the row as 1.14d has it. Returns the rows
    written and the changed rows held back (name: the columns that need their functions checked)."""
    cell = lambda r, i: r[i] if 0 <= i < len(r) else ''
    norm = lambda v: v.strip().strip('"').strip()
    same = lambda x, y: norm(x).replace(' ', '').lower() == norm(y).replace(' ', '').lower() or {norm(x), norm(y)} <= {'', '0'}
    bh, br = load(a.base, 'skills')
    dh, dr = load(a.d2r, 'skills')
    bk, dk = column(bh, 'skill'), column(dh, 'skill')
    dlow = [c.lower() for c in dh]
    known_skills = {cell(r, bk).lower() for r in br} | {cell(r, plans['skills'][3]).lower() for r in plans['skills'][4]}
    sh, sr = load(a.base, 'itemstatcost')
    known_stats = {cell(r, column(sh, 'Stat')).lower() for r in sr} | {cell(r, plans['itemstatcost'][3]).lower() for r in plans['itemstatcost'][4]}
    # and the stats D2R renamed in place (item_pierce_fire_immunity and the rest), which the mod applies
    known_stats |= {cell(r, plans['itemstatcost'][3]).lower() for r in plans['itemstatcost'][5].values()}
    by_name = {cell(r, dk).lower(): r for r in dr}
    by_name.update({cell(r, dk).lower(): r for r in plans['skills'][5].values()})
    cls = column(bh, 'charclass')
    changes, held, monster_rows = {}, {}, set()
    for n, rb in enumerate(br):
        name = cell(rb, bk)
        # monster rows (no charclass) too, by the same rule (2026-12-09)
        if not name:
            continue
        rd = by_name.get(name.lower())
        if rd is None:
            continue
        cells, other = {}, []
        for i, c in enumerate(bh):
            cl = c.lower()
            if i == bk or not c or c.startswith('*') or cl in SKILL_SKIP or cl not in dlow:
                continue
            v = cell(rd, dlow.index(cl))
            if same(cell(rb, i), v):
                continue
            if not SKILL_GENERIC.match(cl) and name not in SKILL_CHECKED:
                other.append(cl)
                continue
            v = fix(norm(v))
            refs = re.findall(r"'([^'.]*)(?:\.[a-z0-9]+)?'", v)
            if cl.startswith(('passivestat', 'aurastat')) and not cl.endswith(('calc',)) and 'calc' not in cl:
                refs.append(v)
            missing = [x for x in refs if x and x.lower() not in known_skills | known_stats]
            if missing:
                other.append('%s (%s)' % (cl, ', '.join(missing)))
                continue
            cells[c] = v if v else '*clear'
        if name in SKILL_CHECKED and not other:
            # D2R's Param9-Param20 and calc5-calc10, which 1.14d's table lacks: the engine keeps them beside it
            for c in dh:
                cl = c.lower()
                if re.match(r'^(param(9|1\d|20)|calc(5|6|7|8|9|10)|passive(stat|calc)([6-9]|1[0-4]))$', cl) and norm(cell(rd, dlow.index(cl))):
                    cells[c] = fix(norm(cell(rd, dlow.index(cl))))
        if other:
            held[name] = other
        elif cells:
            changes[n + 1] = dict({bh[bk]: name}, **cells)
            if not cell(rb, cls).strip():
                monster_rows.add(n + 1)
    if changes:
        merge_update(a.out, 'skills', bh[bk], changes)
    report.append('%-13s %3d of 1.14d\'s player skills and %d monster skills changed as D2R has them (R3: numbers only)'
                  % ('skills', len(changes) - len(monster_rows), len(monster_rows)))
    report.append('skills        %d changed skills held for R3\'s function checks: %s' % (len(held), ', '.join(sorted(held))))
    return changes, held


# D2R's changes to 1.14d's world, monster and mercenary rows (docs/RESURRECTED.md, R4) and skill descriptions (R6), as
# update patches by row. table -> (key column, columns left as 1.14d has them, rows left as 1.14d has them)
WORLD_TABLES = {
    'monstats': ('Id', set(), set()),
    'monstats2': ('Id', set(), set()),
    'levels': ('Name', set(), set()),
    'lvlprest': ('Name', set(), set()),
    'npc': ('npc', set(), set()),
    'superuniques': ('Superunique', set(), set()),
    # skilldelay: D2R drops its set and remove functions, which 1.14d's skill delays still run on
    'states': ('state', set(), {'skilldelay'}),
    # the hireable pet's icon and class (D2R's new UI art) and the Shadow's name key (D2R's ui strings)
    'pettype': ('pet type', {'micon1', 'micon2', 'micon3', 'micon4', 'mclass1', 'mclass2', 'mclass3', 'mclass4', 'name'}, set()),
    'monumod': ('uniquemod', set(), set()),
    'monsounds': ('Id', set(), set()),
}
# string keys: written only where D2R's string files (--strings) have them
WORLD_STRINGS = {'namestr', 'descstr', 'str name', 'str short', 'str long', 'str alt'}


class LookupText(dict):
    """D2R's copied strings, which also answers for a key of its other string files and records it as used."""
    def __init__(self, text, lookup):
        dict.__init__(self, text)
        self.lookup = lookup
        self.used = set()

    def __contains__(self, k):
        if dict.__contains__(self, k):
            return True
        if k in self.lookup:
            self.used.add(k)
            return True
        return False


def world_changes(load, column, a, plans, fix, report, d2r_text):
    """D2R's changes to 1.14d's rows of WORLD_TABLES, the mercenaries (hireling.txt, whole) and, with D2R's string
    files, skilldesc. A cell naming a skill, monster, state or sound the game lacks keeps 1.14d's value."""
    import collections
    cell = lambda r, i: r[i] if 0 <= i < len(r) else ''
    norm = lambda v: v.strip().strip('"').strip()

    def names(table, key):
        h, rows = load(a.base, table)
        k = column(h, key)
        out = {norm(cell(r, k)).lower() for r in rows}
        if table in plans:
            out |= {norm(cell(r, plans[table][3])).lower() for r in plans[table][4]}
        return out - {''}
    skills, monsters, states = names('skills', 'skill'), names('monstats', 'Id'), names('states', 'state')
    sounds = names('sounds', 'Sound')
    refs = {}
    for i in range(1, 9):
        refs['skill%d' % i] = skills
    for c in ('nextinclass', 'baseid', 'class', 'minion1', 'minion2', 'spawn'):
        refs[c] = monsters
    for c in ('init', 'footstep', 'attack1', 'attack2', 'weapon1', 'weapon2', 'hit', 'death', 'skill1', 'neutral'):
        pass
    sound_cols = {'attack1', 'att1del', 'weapon1', 'attack2', 'weapon2', 'hit', 'death', 'init', 'neutral', 'footstep',
                  'footsteplayer', 'skill1', 'skill2', 'skill3', 'skill4', 'skill5', 'deathsound', 'helpsound'}
    kept = []

    def row_update(table, key, skip_cols, skip_rows, extra_strings=()):
        bh, br = load(a.base, table)
        dh, dr = load(a.d2r, table)
        bk, dk = column(bh, key), column(dh, key)
        dlow = [c.lower() for c in dh]
        occ, by_key = collections.Counter(), {}
        for r in dr:
            k = norm(cell(r, dk)).lower()
            if k:
                by_key[(k, occ[k])] = r
                occ[k] += 1
        occ, changes = collections.Counter(), {}
        for n, rb in enumerate(br):
            k = norm(cell(rb, bk)).lower()
            if not k:
                continue
            rd = by_key.get((k, occ[k]))
            occ[k] += 1
            if rd is None or k in skip_rows:
                continue
            cells = {}
            for i, c in enumerate(bh):
                cl = c.lower()
                if i == bk or not c or c.startswith('*') or cl in skip_cols or cl not in dlow:
                    continue
                old, v = norm(cell(rb, i)), norm(cell(rd, dlow.index(cl)))
                if old == v:
                    continue
                if v and table == 'monsounds' and cl in sound_cols and v.lower() not in sounds:
                    kept.append('%s %s %s: %s' % (table, k, c, v))
                    continue
                if v and table != 'monsounds' and cl in refs and v.lower() not in refs[cl]:
                    kept.append('%s %s %s: %s' % (table, k, c, v))
                    continue
                if v and (cl in WORLD_STRINGS or cl in extra_strings or re.match(r'^(desctext|dsc2text|dsc3text)', cl)) \
                        and not re.fullmatch(r'-?\d+', v) \
                        and not (v in d2r_text if cl in WORLD_STRINGS or cl in extra_strings else dict.__contains__(d2r_text, v)):
                    # a description line's key must be one of the copied files' (D2R's scroll lines name ui.json's
                    # scrollbooktext, a string where 1.14d's description function 56 reads an item code)
                    kept.append('%s %s %s: %s (no string)' % (table, k, c, v))
                    continue
                cells[c] = fix(v) if v else '*clear'
            if cells:
                changes[n + 1] = dict({bh[bk]: norm(cell(rb, bk))}, **cells)
        if changes:
            merge_update(a.out, table, bh[bk], changes)
        report.append('%-13s %3d of 1.14d\'s rows changed as D2R has them' % (table, len(changes)))

    for table, (key, skip_cols, skip_rows) in WORLD_TABLES.items():
        row_update(table, key, skip_cols, skip_rows)

    # The mercenaries: D2R's hireling.txt whole (its new rows: the Act 2 auras in every difficulty, Ids 30-35, and
    # the Frenzy Barbarian, Ids 36-38), in 1.14d's columns. HireDesc is 1.14d's code (hiredesc.txt): the row's own
    # where 1.14d has the row, else the code 1.14d gives that mercenary's aura or skill.
    bh, br = load(a.base, 'hireling')
    dh, dr = load(a.d2r, 'hireling')
    bi = {c.lower(): i for i, c in enumerate(bh)}
    di = {c.lower(): i for i, c in enumerate(dh)}
    hkey = lambda r, ix: tuple(norm(cell(r, ix[c])) for c in ('version', 'id', 'difficulty', 'level'))
    desc_of_row = {hkey(r, bi): norm(cell(r, bi['hiredesc'])) for r in br}
    desc_of_skill = {}
    for r in br:
        for c in ('skill2', 'skill1'):
            desc_of_skill.setdefault((norm(cell(r, bi['hireling'])), norm(cell(r, bi[c]))), norm(cell(r, bi['hiredesc'])))
    # 1.14d's columns D2R renamed or dropped: SubType (D2R's *SubType comment), Resist and Resist/Lvl (D2R gives each
    # element its own, all four alike: ResistFire), and the art and sharing columns (Share, WType1-2, Head, Torso,
    # Weapon, Shield), which D2R keeps elsewhere: 1.14d's, from the same row or that mercenary type's
    renamed = {'subtype': '*subtype', 'resist': 'resistfire', 'resist/lvl': 'resistfire/lvl'}
    kept_cols = ('share', 'wtype1', 'wtype2', 'head', 'torso', 'weapon', 'shield')
    row_of = {hkey(r, bi): r for r in br}
    type_row = {}
    for r in br:
        type_row.setdefault((norm(cell(r, bi['hireling'])), norm(cell(r, bi['version']))), r)
        type_row.setdefault((norm(cell(r, bi['hireling'])), None), r)
    out_rows, bad, extra = [], [], []
    for r in dr:
        if not norm(cell(r, di['hireling'])):
            continue
        old_row = row_of.get(hkey(r, di)) or type_row.get((norm(cell(r, di['hireling'])), norm(cell(r, di['version'])))) \
            or type_row.get((norm(cell(r, di['hireling'])), None))
        extra.append({'HiringMaxLevelDifference': norm(cell(r, di.get('hiringmaxleveldifference', -1))),
                      'equivalentcharclass': norm(cell(r, di.get('equivalentcharclass', -1)))})
        row = []
        for c in bh:
            cl = c.lower()
            v = norm(cell(r, di[cl])) if cl in di else ''
            if cl in renamed and cl not in di:
                v = norm(cell(r, di.get(renamed[cl], -1)))
            if cl in kept_cols and cl not in di:
                v = norm(cell(old_row, bi[cl])) if old_row else ''
            if cl == 'hiredesc':
                v = desc_of_row.get(hkey(r, di)) or desc_of_skill.get((norm(cell(r, di['hireling'])), norm(cell(r, di['skill2'])))) \
                    or desc_of_skill.get((norm(cell(r, di['hireling'])), norm(cell(r, di['skill1'])))) or ''
            if re.match(r'^skill\d$', cl) and v and v.lower() not in skills:
                bad.append(norm(cell(r, di['*subtype'])) + ' ' + v)
            row.append(v)
        out_rows.append(row)
    if bad:
        kept.append('hireling left as 1.14d has it: skills the game lacks: ' + ', '.join(bad))
    else:
        import os
        path = os.path.join(a.out, 'data', 'global', 'excel')
        os.makedirs(path, exist_ok=True)
        with open(os.path.join(path, 'hireling.txt'), 'w', encoding='latin-1', newline='') as f:
            f.write('\t'.join(bh) + '\r\n')
            for row in out_rows:
                f.write('\t'.join(row) + '\r\n')
        report.append('hireling      %d rows, D2R\'s whole table (whole table in data\\global\\excel)' % len(out_rows))
        # D2R's level window and equivalent class, as the engine's columns (engine/patches/0205)
        cols = {n + 1: dict({bh[0]: row[0]}, **{k: v for k, v in e.items() if v}) for n, (row, e) in enumerate(zip(out_rows, extra))
                if any(e.values())}
        if cols:
            merge_update(a.out, 'hireling', bh[0], cols)

    # Skill descriptions (R6): only with D2R's string files, whose keys D2R's rows name
    if d2r_text:
        row_update('skilldesc', 'skilldesc', set(), set())
    else:
        report.append('skilldesc       0 of 1.14d\'s rows changed: without D2R\'s string files (--strings) they keep 1.14d\'s')
    if kept:
        report.append('world         %d cells kept as 1.14d has them (what they name is not in the game):' % len(kept))
        report += ['  ' + k for k in kept]


# The client's numbers for skill and missile functions the engine has: 1.14d's, and D2R's past them that a port filled
# (D2Client SKILLS_RegisterCltDoFunction, gpfnClientSkillStartFuncs, gpfnCltDoFuncs)
CLIENT_SKILL_STARTS = set(range(0, 54)) | {54, 55, 56}
CLIENT_SKILL_DOS = set(range(0, 97)) | {97, 99, 100, 101, 102, 105, 108, 109}
CLIENT_MISSILE_DOS = set(range(0, 69)) | {71, 73}


def client_changes(load, column, a, plans, report):
    """D2R's client columns of 1.14d's skill and missile rows (the rows the server passes took), each where what it
    names is in the game: a client function the engine has, a missile, sound or overlay row. The server columns were
    written before (skill_changes, missile_changes); this pass writes what still differs after them."""
    import os
    cell = lambda r, i: r[i] if 0 <= i < len(r) else ''
    norm = lambda v: v.strip().strip('"').strip()

    def names(table, key):
        h, rows = load(a.base, table)
        k = column(h, key)
        out = {norm(cell(r, k)).lower() for r in rows}
        if table in plans:
            out |= {norm(cell(r, plans[table][3])).lower() for r in plans[table][4]}
        return out - {''}
    missiles, sounds, overlays = names('missiles', 'Missile'), names('sounds', 'Sound'), names('overlay', 'overlay')
    kept = []
    for table, key in (('skills', 'skill'), ('missiles', 'Missile')):
        bh, br = load(a.base, table)
        dh, dr = load(a.d2r, table)
        bk, dk = column(bh, key), column(dh, key)
        dlow = [c.lower() for c in dh]
        by_name = {norm(cell(r, dk)).lower(): r for r in dr}
        # what the earlier passes wrote
        done = {}
        path = os.path.join(a.out, 'patches', 'update', table + '.patch.txt')
        if os.path.isfile(path):
            with open(path, encoding='latin-1') as f:
                lines = [l.rstrip('\r\n').split('\t') for l in f if l.strip('\r\n')]
            for l in lines[1:]:
                done[int(l[0])] = {lines[0][i].lower(): l[i] for i in range(2, min(len(l), len(lines[0]))) if l[i]}
        changes = {}
        for n, rb in enumerate(br):
            name = norm(cell(rb, bk))
            rd = by_name.get(name.lower())
            if not name or rd is None:
                continue
            cells = {}
            for i, c in enumerate(bh):
                cl = c.lower()
                if i == bk or not c or c.startswith('*') or cl not in dlow or cl in done.get(n + 1, {}):
                    continue
                old, v = norm(cell(rb, i)), norm(cell(rd, dlow.index(cl)))
                if old.replace(' ', '') == v.replace(' ', '') or {old, v} <= {'', '0'}:
                    continue
                bad = False
                if v and cl == 'cltstfunc':
                    bad = int(v) not in CLIENT_SKILL_STARTS
                elif v and cl in ('cltdofunc', 'cltprgfunc1', 'cltprgfunc2', 'cltprgfunc3'):
                    bad = int(v) not in CLIENT_SKILL_DOS
                elif v and cl == 'pcltdofunc':
                    bad = int(v) not in CLIENT_MISSILE_DOS
                elif v and cl == 'pclthitfunc':
                    bad = int(v) > 60
                elif v and re.match(r'^(cltmissile|cltsubmissile|clthitsubmissile|explosionmissile|submissile|hitsubmissile)', cl):
                    bad = v.lower() not in missiles
                elif v and ('sound' in cl or cl == 'stsoundclass'):
                    bad = v.lower() not in sounds
                elif v and 'overlay' in cl:
                    bad = v.lower() not in overlays
                elif cl == 'progoverlay' and v:
                    bad = v.lower() not in overlays
                if bad:
                    kept.append('%s %s %s: %s' % (table, name, c, v))
                    continue
                cells[c] = v if v else '*clear'
            if cells:
                changes[n + 1] = dict({bh[bk]: name}, **cells)
        if changes:
            merge_update(a.out, table, bh[bk], changes)
        report.append('%-13s %3d of 1.14d\'s rows with D2R\'s client columns' % (table, len(changes)))
    if kept:
        report.append('client        %d cells kept as 1.14d has them (no such client function, missile, sound or overlay):' % len(kept))
        report += ['  ' + k for k in kept]


def chronicle(load, column, a, report):
    """D2R's Chronicle for the manifest's "chronicle" (docs/RESURRECTED.md, R5; engine/patches/0215, 0216; 2026-12-10,
    Claude): the set items and uniques D2R's tables leave out of it (their disableChronicle), by index name; the names
    of the item categories its Uniques list is grouped by (itemuicategories.txt's, D2R's item-names.json strings);
    and its Runewords list's categories (runeworduicategories.txt) with each runeword's: those of its item types
    (itemtypes.txt's RunewordCategory1 and 2), or for a type with none, those of the types under it."""
    norm = lambda v: v.strip().strip('"').strip()
    cell = lambda r, i: r[i] if 0 <= i < len(r) else ''
    exclude = {}
    for table, key in (('setitems', 'sets'), ('uniqueitems', 'uniques')):
        h, rows = load(a.d2r, table)
        ic, id_ = column(h, 'index'), column(h, 'disableChronicle')
        exclude[key] = [norm(cell(r, ic)) for r in rows if norm(cell(r, id_)) not in ('', '0') and norm(cell(r, ic))]
    text = {}
    if a.strings:
        for name in os.listdir(a.strings):
            if name.lower() == 'item-names.json':
                with open(os.path.join(a.strings, name), encoding='utf-8-sig') as f:
                    text = {e['Key']: e.get('enUS', '') for e in json.load(f) if 'Key' in e}
    ch, cr = load(a.d2r, 'itemuicategories')
    names = {}
    for r in cr:
        code = norm(cell(r, column(ch, 'Name')))
        if code and code not in ('Null', 'dns'):
            names[code] = text.get(code) or code
    rh, rr = load(a.d2r, 'runeworduicategories')
    rw_cats = [[norm(cell(r, 0)), text.get(norm(cell(r, 0))) or norm(cell(r, 1))] for r in rr if norm(cell(r, 0))]
    th, tr = load(a.d2r, 'itemtypes')
    tc, te1, te2 = column(th, 'Code'), column(th, 'Equiv1'), column(th, 'Equiv2')
    tr1, tr2 = column(th, 'RunewordCategory1'), column(th, 'RunewordCategory2')
    parents, own = {}, {}
    for r in tr:
        code = norm(cell(r, tc))
        if not code:
            continue
        parents[code] = [p for p in (norm(cell(r, te1)), norm(cell(r, te2))) if p]
        own[code] = [c for c in (norm(cell(r, tr1)), norm(cell(r, tr2))) if c]
    def ancestors(code, seen=None):
        seen = seen if seen is not None else set()
        for p in parents.get(code, []):
            if p not in seen:
                seen.add(p)
                ancestors(p, seen)
        return seen
    under = {}
    for code in parents:
        for anc in ancestors(code):
            under.setdefault(anc, set()).add(code)
    runewords = {}
    uh, ur = load(a.d2r, 'runes')
    un, uc = column(uh, 'Name'), column(uh, 'complete')
    itypes = [column(uh, 'itype%d' % i) for i in range(1, 7)]
    for r in ur:
        if norm(cell(r, uc)) != '1':
            continue
        cats = []
        for i in itypes:
            t = norm(cell(r, i))
            # the type's own category; a type with none (weap, mele) takes those of the types under it
            for x in ([t] if own.get(t) else sorted(under.get(t, ()))):
                for c in own.get(x, []):
                    if c not in cats:
                        cats.append(c)
        runewords[norm(cell(r, un))] = sorted(cats, key=lambda c: [x[0] for x in rw_cats].index(c) if c in [x[0] for x in rw_cats] else 99)
    report.append('chronicle     %d set items and %d uniques left out (disableChronicle); %d categories, %d runewords placed'
                  % (len(exclude['sets']), len(exclude['uniques']), len(names), len(runewords)))
    return {'exclude': exclude, 'categoryNames': names, 'runewordCategories': rw_cats, 'runewords': runewords}


# The mod's preset loot filter profiles (engine/patches/0248; the owner asked for ready-made ones, 2026-12-11; their
# contents are Claude's). In D2R's profile code, the names its export uses; a show rule wins over a hide rule.
LOOT_PRESETS = [
    {'name': 'Iblis: Hide Junk', 'rules': [
        {'name': 'Socketed and ethereal bases', 'enabled': True, 'ruleType': 'show', 'filterEtherealSocketed': True},
        {'name': 'Jewelry and charms', 'enabled': True, 'ruleType': 'show', 'equipmentCategory': ['acce']},
        {'name': 'Inferior gear', 'enabled': True, 'ruleType': 'hide', 'equipmentRarity': ['lowQuality']},
        {'name': 'Small gold', 'enabled': True, 'ruleType': 'hide', 'goldFilterValue': 100}]},
    {'name': 'Iblis: Midgame', 'rules': [
        {'name': 'Socketed and ethereal bases', 'enabled': True, 'ruleType': 'show', 'filterEtherealSocketed': True},
        {'name': 'Jewelry and charms', 'enabled': True, 'ruleType': 'show', 'equipmentCategory': ['acce']},
        {'name': 'Rares, sets and uniques', 'enabled': True, 'ruleType': 'show', 'equipmentRarity': ['rare', 'set', 'unique']},
        {'name': 'Plain gear', 'enabled': True, 'ruleType': 'hide', 'equipmentRarity': ['lowQuality', 'normal', 'hiQuality']},
        {'name': 'Small gold', 'enabled': True, 'ruleType': 'hide', 'goldFilterValue': 1000}]},
    {'name': 'Iblis: Endgame', 'rules': [
        {'name': 'Elite socketed and ethereal bases', 'enabled': True, 'ruleType': 'show', 'filterEtherealSocketed': True,
         'equipmentQuality': ['elite']},
        {'name': 'Jewelry and charms', 'enabled': True, 'ruleType': 'show', 'equipmentCategory': ['acce'],
         'equipmentRarity': ['magic', 'rare', 'set', 'unique']},
        {'name': 'Sets and uniques', 'enabled': True, 'ruleType': 'show', 'equipmentRarity': ['set', 'unique']},
        {'name': 'Other gear', 'enabled': True, 'ruleType': 'hide', 'equipmentRarity': ['lowQuality', 'normal', 'hiQuality', 'magic', 'rare']},
        {'name': 'Potions, scrolls and ammunition', 'enabled': True, 'ruleType': 'hide', 'itemCategory': ['potis', 'scrlt', 'ammo']},
        {'name': 'Small gold', 'enabled': True, 'ruleType': 'hide', 'goldFilterValue': 5000}]},
]


def loot_filter(load, column, a, report):
    """D2R's loot filter categories for the manifest's "lootFilter" (docs/RESURRECTED.md, R5; engine/patches/0214;
    2026-12-10, Claude). D2R's itemuicategories.txt names the categories its loot filter rules choose from (each with
    its parent, whether it is equipment and whether rules may test its items' quality), itemtypes.txt's UICategory
    places an item type in one, and an item's UICatOverride (armor, weapons, misc) places that item elsewhere. An
    override of dns, D2R's row 46, counts as none, as D2R's lookup has it (0x140372D70)."""
    norm = lambda v: v.strip().strip('"').strip()
    cell = lambda r, i: r[i] if 0 <= i < len(r) else ''
    ch, cr = load(a.d2r, 'itemuicategories')
    k = {c.lower(): i for i, c in enumerate(ch)}
    names = [norm(cell(r, k['name'])) for r in cr]
    categories = []
    for r, name in zip(cr, names):
        parent = norm(cell(r, k['parentcategory']))
        categories.append([name, int(norm(cell(r, k['isequipment'])) or 0), names.index(parent) if parent in names else 0,
                           int(norm(cell(r, k['qualityfilter'])) or 0)])
    th, tr = load(a.d2r, 'itemtypes')
    tc, tu = column(th, 'Code'), column(th, 'UICategory')
    types = {}
    for r in tr:
        code, cat = norm(cell(r, tc)), norm(cell(r, tu))
        if code and cat in names:
            types[code] = cat
    items = {}
    for table in ('weapons', 'armor', 'misc'):
        h, rows = load(a.d2r, table)
        ic, io = column(h, 'code'), column(h, 'UICatOverride')
        for r in rows:
            code, cat = norm(cell(r, ic)), norm(cell(r, io))
            if code and cat in names and names.index(cat) != 46:
                items[code] = cat
    report.append('loot filter   %d categories, %d item types and %d items placed' % (len(categories), len(types), len(items)))
    known = set(names)
    for preset in LOOT_PRESETS:   # every category a preset names is one of D2R's
        for rule in preset['rules']:
            for key in ('equipmentCategory', 'itemCategory'):
                assert all(c in known for c in rule.get(key, [])), (preset['name'], rule['name'])
    report.append('loot filter   %d preset profiles' % len(LOOT_PRESETS))
    return {'categories': categories, 'types': types, 'items': items, 'presets': LOOT_PRESETS}


def stat_changes(load, column, a, report):
    """D2R's changes to 1.14d's itemstatcost rows (2026-12-10, Claude). Taken: the description order (descpriority),
    the item events (item_attackertakesdamage answers being attacked in melee, not damaged) and the wider send
    params (16 bits: skill ids past 255). Kept as 1.14d has them:
    - descfunc and descval: D2R writes nearly every line as function 19, its own string printed with the value, and
      moves the number into the string ("%+d to Strength"). The engine keeps 1.14d's text for a stock key whose
      arguments differ (engine/patches/0020), so function 19 on a stock key would print the text without its number.
      1.14d's function and value give the same line.
    - damageresist's function 29 and percent strings: 1.14d has no function 29, and the line would vanish.
    - damagepercent's new description: 1.14d shows enhanced damage from the item's own min and max percent, and a
      second line would show it twice.
    - Save Bits and Save Add of the five resistances (9 and 200 in D2R, 8 and 50 in 1.14d): characters and items
      saved before would load with the wrong values."""
    cell = lambda r, i: r[i] if 0 <= i < len(r) else ''
    norm = lambda v: v.strip().strip('"').strip()
    taken = ('descpriority', 'itemevent1', 'itemeventfunc1', 'itemevent2', 'itemeventfunc2', 'send param bits')
    bh, br = load(a.base, 'itemstatcost')
    dh, dr = load(a.d2r, 'itemstatcost')
    bk, dk = column(bh, 'Stat'), column(dh, 'Stat')
    dlow = [c.lower() for c in dh]
    by_name = {norm(cell(r, dk)).lower(): r for r in dr}
    _, er = load(a.base, 'events')
    events = {norm(cell(r, 0)).lower() for r in er} - {''}
    changes, kept = {}, []
    for n, rb in enumerate(br):
        name = norm(cell(rb, bk))
        rd = by_name.get(name.lower())
        if not name or rd is None:
            continue
        cells = {}
        for i, c in enumerate(bh):
            cl = c.lower()
            if cl not in taken or cl not in dlow:
                continue
            old, v = norm(cell(rb, i)), norm(cell(rd, dlow.index(cl)))
            if old == v:
                continue
            if v and cl in ('itemevent1', 'itemevent2') and v.lower() not in events:
                kept.append('itemstatcost %s %s: %s' % (name, c, v))
                continue
            cells[c] = v if v else '*clear'
        # D2R's advdisplay, an engine column: the stats its Advanced Stats page lists (engine/patches/0212)
        if 'advdisplay' in dlow and norm(cell(rd, dlow.index('advdisplay'))):
            cells['advdisplay'] = norm(cell(rd, dlow.index('advdisplay')))
        if cells:
            changes[n + 1] = dict({bh[bk]: name}, **cells)
    if changes:
        merge_update(a.out, 'itemstatcost', bh[bk], changes)
    report.append('itemstatcost %3d of 1.14d\'s rows changed as D2R has them (order, events, send bits, advdisplay)' % len(changes))
    if kept:
        report.append('itemstatcost  %d cells kept as 1.14d has them (no such event):' % len(kept))
        report += ['  ' + k for k in kept]


def advanced_stash_art(a, plans, report):
    """D2R's gem, material and rune stash tabs from the IblisRoW mod's ui folder (--row-ui): its art copied into the mod
    (advstashtabs, advstashgems, advstashmats, advstashrunes and advstashcubecover as AdvStashTabs, AdvStashGems,
    AdvStashMats, AdvStashRunes and AdvStashCube) and its layout's slots as the manifest's "advancedStash": each slot's
    item code, tab (0 gems, 1 materials, 2 runes) and square on the panel; the cube cover's place; D2R's limit, 99
    (d2rloader's set_materials_limit). A slot naming an item the game lacks is left out. None without the art."""
    import os
    art = {'advstashtabs.dc6': 'AdvStashTabs.dc6', 'advstashgems.dc6': 'AdvStashGems.dc6', 'advstashmats.dc6': 'AdvStashMats.dc6',
           'advstashrunes.dc6': 'AdvStashRunes.dc6', 'advstashcubecover.dc6': 'AdvStashCube.dc6'}
    layout = os.path.join(a.row_ui, 'layouts', 'bankexpansionlayout.json')
    if not os.path.isfile(layout) or not all(os.path.isfile(os.path.join(a.row_ui, 'panel', n)) for n in art):
        report.append('stash         no gem, material or rune tabs: --row-ui lacks their art or layout')
        return None
    with open(layout, encoding='utf-8-sig') as f:
        text = f.read()
    text = re.sub(r'//[^\n]*', '', text)
    text = re.sub(r',(\s*[}\]])', r'\1', text)
    root = json.loads(text)
    known = item_known(a, plans)['items']
    slots, cube, missing = [], None, []
    for tab, name in enumerate(('advancedstash_gems', 'advancedstash_materials', 'advancedstash_runes')):
        widget = next((w for w in root.get('children', []) if w.get('name') == name), None)
        for w in (widget or {}).get('children', []):
            if w.get('type') != 'AdvancedStashSlotWidget':
                continue
            f = w.get('fields', {})
            code, r = f.get('itemCode', w.get('name', '')), f.get('rect', {})
            if code.lower() not in known:
                missing.append(code)
                continue
            slots.append([code, tab, r.get('x', 0), r.get('y', 0), r.get('width', 29), r.get('height', 29)])
    for w in root.get('children', []):
        for c in w.get('children', []):
            if c.get('name') == 'horadriccube_cover':
                r = c.get('fields', {}).get('rect', {})
                cube = [r.get('x', 0), r.get('y', 0)]
    dst = os.path.join(a.out, 'data', 'global', 'ui', 'panel')
    os.makedirs(dst, exist_ok=True)
    for n, m in art.items():
        with open(os.path.join(a.row_ui, 'panel', n), 'rb') as src, open(os.path.join(dst, m), 'wb') as out:
            out.write(src.read())
    # the cube's Transmute button on these tabs (engine/patches/0211): D2R's legacy miniconvert, from --legacy-ui
    convert = os.path.join(a.legacy_ui or '', 'panel', 'miniconvert.dc6')
    if a.legacy_ui and os.path.isfile(convert):
        with open(convert, 'rb') as src, open(os.path.join(dst, 'MiniConvert.dc6'), 'wb') as out:
            out.write(src.read())
    report.append('stash         D2R\'s gem, material and rune tabs: %d slots (IblisRoW\'s art and layout, --row-ui)' % len(slots))
    if missing:
        report.append('stash         %d slots left out (no such item in the game): %s' % (len(missing), ', '.join(missing)))
    out = {'limit': 99, 'slots': slots}
    if cube:
        out['cube'] = cube
    return out


ITEM_ART = ('invfile', 'flippyfile', 'uniqueinvfile', 'setinvfile')
# the columns that say how a missile's or an overlay's art is drawn (2026-12-11, Claude: the IblisRoW mod's Warlock effects
# are drawn as it draws them, its frame counts, loops, directions, blend, light, delay before showing and the client-only
# explosion art; not Size, speed, range or params, which play)
MISSILE_DRAW = ('CelFile', 'AnimLen', 'AnimRate', 'LoopAnim', 'SubLoop', 'SubStart', 'SubStop', 'Trans', 'NumDirections',
                'InitSteps', 'Red', 'Green', 'Blue', 'Light', 'Flicker', 'ExplosionMissile')
OVERLAY_DRAW = ('Filename', '*Frames', 'PreDraw', 'Xoffset', 'Yoffset', 'Height1', 'Height2', 'Height3', 'Height4',
                'AnimRate', 'Trans', 'InitRadius', 'Radius', 'Red', 'Green', 'Blue', 'NumDirections')
ROW_ART_TABLES = {'weapons': ITEM_ART, 'armor': ITEM_ART, 'misc': ITEM_ART, 'uniqueitems': ITEM_ART, 'setitems': ITEM_ART,
                  'missiles': MISSILE_DRAW, 'overlay': OVERLAY_DRAW,
                  'skills': ('castoverlay',), 'states': ('castoverlay',)}   # --row-excel (R6): each table's art columns
ROW_ART_SKIP = {('overlay', 'Trans'): {'8'}}   # a draw mode 1.14d's renderer doesn't have (D2R's demon ground smoke)
ROW_NEW_ROWS = ('overlay',)   # tables whose rows --row-excel adds (its per-hex casts and enchants, the Cleave cast)
ROW_ENGINE_COLUMNS = {'overlay': ('IblisPair', 'IblisVariants'), 'missiles': ('IblisUnder', 'IblisBeam', 'IblisFloor', 'IblisVariants')}   # engine columns --row-excel may set, which D2R's tables lack (0271, 0272, 0273, 0274, 0275)
ROW_ENGINE_CELLS = {}   # table -> {key (lower case): (key, {column: value})}, written by engine_int_columns


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--d2r', required=True)
    ap.add_argument('--base', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--token', default='NE')
    ap.add_argument('--strings')
    ap.add_argument('--armor')
    ap.add_argument('--row-excel', action='append', default=[],
                    help="a classic mod's data/global/excel folder (the IblisRoW mod's): its weapons, armor, misc, "
                    "uniqueitems and setitems rows' art cells (invfile, flippyfile, uniqueinvfile, setinvfile), missiles' "
                    "draw columns and overlay's, by key, over D2R's (R6). May be given again: a later folder's cells win "
                    "(the rebuilt Warlock effects, whose excel/overlay.txt holds only the key and the columns it changes)")
    ap.add_argument('--legacy-ui', help="D2R's data/global/ui folder: the 10x10 stash's art and grid")
    ap.add_argument('--row-ui', help="the IblisRoW mod's data/global/ui folder: D2R's gem, material and rune stash tabs "
                    "in classic art, with their slots from its bankexpansionlayout.json (engine/patches/0210)")
    ap.add_argument('--desecrated', help="D2R's data/hd/global/excel/desecratedzones.json, copied into the mod at that path "
                    "for the engine's -terrorzones (engine/patches/0054)")
    a = ap.parse_args()

    # D2R's property groups (propertygroups.txt; engine/patches/0135): each group whose entries name properties the
    # game will have becomes a property of its own (a properties.txt row with function 25, the group's row as val1),
    # so the items naming one (Eternity's eternity-update, Piercerib's, the crafted affixes) can carry it
    global NEW_PROPERTIES
    groups = property_groups(a)
    NEW_PROPERTIES = tuple(NEW_PROPERTIES) + tuple(groups)

    private_strings = set()   # D2R's string keys the new description lines name (D2R_FILLED_LINES)
    left_out, affix_names = [], {}   # R2: new item rows left out (why), and the affixes' keys of their own -> the name
    plans, renamed = {}, {}   # renamed: D2R's name (lower case) -> the 1.14d name, for rows renamed in place
    for table, key in TABLES.items():
        bh, br = load(a.base, table)
        dh, dr = load(a.d2r, table)
        if table == 'armor' and a.armor:   # the classic Warlock's armor.txt: the grimoires' rows name his own art
            with open(a.armor, encoding='latin-1', newline='') as f:
                rows = [line.rstrip('\r\n').split('\t') for line in f if line.strip('\r\n')]
            dh, dr = rows[0], rows[1:]
        for row_dir in a.row_excel:   # in order: a later folder's cells win
            row_art = os.path.join(row_dir, table + '.txt')
            if table not in ROW_ART_TABLES or not os.path.exists(row_art):
                continue
            # R6 (2026-12-10, Claude): a classic mod's tables (IblisRoW's) give D2R's new items and missiles classic art
            # where D2R's rows name art its legacy files lack (invbbb, invmsk, Miasma Chains' ChainLightning): its art
            # cells, by key, over D2R's; every other cell stays D2R's
            with open(row_art, encoding='latin-1', newline='') as f:
                rrows = [line.rstrip('\r\n').split('\t') for line in f if line.strip('\r\n')]
            maybe = lambda h, n: [c.lower() for c in h].index(n.lower()) if n.lower() in [c.lower() for c in h] else -1
            rh, rk, dk_ = rrows[0], maybe(rrows[0], key), maybe(dh, key)
            byk = {}
            for r in rrows[1:]:
                byk.setdefault((r[rk] if rk < len(r) else '').lower(), r)
            for col in ROW_ART_TABLES[table]:
                ri, di = maybe(rh, col), maybe(dh, col)
                if ri < 0 or di < 0 or rk < 0 or dk_ < 0:
                    continue
                for r in dr:
                    src = byk.get((r[dk_] if dk_ < len(r) else '').lower())
                    v = src[ri].strip() if src and ri < len(src) else ''
                    if v in ROW_ART_SKIP.get((table, col), ()):
                        continue
                    if v and di < len(r) and r[di].strip().lower() != v.lower():
                        r[di] = v
            dlow = [c.lower() for c in dh]
            # the engine's own columns (2026-12-17, Claude: overlay's IblisPair, engine/patches/0271): by key, into the
            # table's update patch beside D2R's engine columns (engine_int_columns), not into D2R's rows
            eng = [(i, c) for i, c in enumerate(rh) if c and c.lower() in [e.lower() for e in ROW_ENGINE_COLUMNS.get(table, ())]]
            for r in rrows[1:]:
                k = r[rk] if 0 <= rk < len(r) else ''
                cells = {c: r[i].strip() for i, c in eng if i < len(r) and r[i].strip()}
                if k and cells:
                    ROW_ENGINE_CELLS.setdefault(table, {}).setdefault(k.lower(), (k, {}))[1].update(cells)
            rh = [('' if (i, c) in eng else c) for i, c in enumerate(rh)]
            if table in ROW_NEW_ROWS and all(c.lower() in dlow for c in rh if c):
                # its own rows, which neither D2R nor 1.14d has, as D2R's new rows (2026-12-11, Claude). A folder with
                # only some of D2R's columns (the rebuilt effects' excel/overlay.txt) gives a row with those columns
                # set and the rest empty (2026-12-17, Claude)
                have = {(r[dk_] if dk_ < len(r) else '').lower() for r in dr} | {k.lower() for k in (cell_ for cell_ in
                        (r[column(bh, key)] if column(bh, key) < len(r) else '' for r in br))}
                place = [dlow.index(c.lower()) if c else None for c in rh]
                def widen(r):
                    row = [''] * len(dh)
                    for i, v in enumerate(r):
                        if i < len(place) and place[i] is not None:
                            row[place[i]] = v
                    return row
                added = [widen(r) for r in rrows[1:] if rk < len(r) and r[rk] and r[rk].lower() not in have]
                dr = dr + added
                if added:
                    print('%s: %d rows from --row-excel (%s)' % (table, len(added), ', '.join(r[rk] for r in added)))
        bk, dk = column(bh, key), column(dh, key)
        cell = lambda r, i: r[i] if i < len(r) else ''
        bkeys = [cell(r, bk) for r in br]
        dkeys = [cell(r, dk) for r in dr]
        bset, dset = {k.lower() for k in bkeys}, {k.lower() for k in dkeys}
        lows = [k.lower() for k in bkeys]
        inplace = {}   # row number (from 0) -> D2R's row, for rows renamed in place
        # (not in the tables of NEW_ROWS, whose new rows don't take a 1.14d row's place)
        for i in range(min(len(bkeys), len(dkeys)) if table not in NEW_ROWS else 0):
            # the same place under a name 1.14d doesn't have: renamed, not new (1.14d's second cr_lancer8 is D2R's cr_lancer9)
            if bkeys[i].lower() != dkeys[i].lower() and dkeys[i].lower() not in bset and (bkeys[i].lower() not in dset or lows.count(bkeys[i].lower()) > 1):
                inplace[i] = dr[i]
                if table not in RENAME_IN_PLACE and bkeys[i]:
                    renamed[dkeys[i].lower()] = bkeys[i]
        if table == 'itemstatcost':
            # a stat both have that 1.14d left without a description and D2R describes (passive_mag_mastery,
            # passive_mag_pierce, which the Warlock's items give): D2R's description columns on 1.14d's row, every other
            # column (save bits and the rest) kept as 1.14d has it
            dlow_ = [c.lower() for c in dh]
            desc = [c for c in bh if c.lower().startswith('desc')]
            byname = {cell(r, dk).lower(): r for r in dr}
            for i, br_ in enumerate(br):
                d = byname.get(cell(br_, bk).lower())
                fi, dfi = column(bh, 'descfunc'), column(dh, 'descfunc')
                if i in inplace or not d or not cell(br_, bk).lower().startswith('passive_') or cell(br_, fi).strip() or not cell(d, dfi).strip():
                    continue
                row = list(d) + [''] * (len(dh) - len(d))
                for j, c in enumerate(bh):
                    if c and c.lower() in dlow_ and not c.lower().startswith('desc'):
                        row[dlow_.index(c.lower())] = cell(br_, j)
                inplace[i] = row
        skip = {cell(r, dk).lower() for r in inplace.values()}
        added, seen = [], set()
        for n_row, r in enumerate(dr):
            k = cell(r, dk)
            if not k or k.lower() == 'expansion' or k.lower() in bset or k.lower() in skip:
                continue
            if table == 'cubemain' and n_row < len(br):
                continue   # D2R keeps 1.14d's recipes first, reworded: its new ones are the rows after them
            if table in NEW_ROWS and not NEW_ROWS[table](k, r):
                continue
            if table in NEW_ITEM_TABLES or (table == 'cubemain' and 'Colossal Summit' not in k):
                why = item_row_problem(table, dh, r, item_known(a, plans))
                if why:
                    left_out.append('%s %s: %s' % (table, k, why))
                    continue
            if k.lower() in seen and table in DUPLICATE_NAMES:
                # the affix's next level: a key of its own (the patch adds a row by key), named as D2R names it
                n = 2
                while ('%s#%d' % (k, n)).lower() in seen | bset:
                    n += 1
                affix_names['%s#%d' % (k, n)] = k
                k = '%s#%d' % (k, n)
                r = list(r)
                r[dk] = k
            if k.lower() in seen:
                sys.exit('%s: D2R has two new rows named %r' % (table, k))
            seen.add(k.lower())
            added.append(r)
        plans[table] = (bh, dh, bk, dk, added, inplace if table in RENAME_IN_PLACE else {})

    def fix(value):
        if value.lower() in renamed:
            return renamed[value.lower()]
        if "'" in value:   # a calc: skill('Blade Mastery'.blvl)
            # D2R's sksrc (the skill of the missile's source) is 1.14d's skill for a missile its caster owns
            value = re.sub(r"\bsksrc\(", "skill(", value)
            return re.sub(r"'([^']*)'", lambda m: "'%s'" % renamed.get(m.group(1).lower(), m.group(1)), value)
        return value

    os.makedirs(os.path.join(a.out, 'patches', 'base'), exist_ok=True)
    os.makedirs(os.path.join(a.out, 'patches', 'update'), exist_ok=True)
    report = []
    # the new item rows left out: one line each where something is missing; D2R's own switched-off rows counted
    off = [l for l in left_out if l.endswith(('not enabled', 'not spawnable', 'not complete'))]
    report += ['left out      ' + line for line in left_out if line not in off]
    if off:
        report.append('left out      %d rows D2R itself has switched off (disabled recipes, unspawnable affixes, an incomplete runeword)' % len(off))
    for table, (bh, dh, bk, dk, added, inplace) in plans.items():
        dlow = [c.lower() for c in dh]
        # the columns both tables have, key first, spelled as 1.14d spells them; comment columns (*name) left out
        cols = [(bh[bk], dk)]
        for i, c in enumerate(bh):
            if i == bk or not c or c.startswith('*'):
                continue
            if table == 'states' and c.lower() == 'hide' and 'hidedead' in dlow:
                # D2R's new hidedead flag (its hidedead state, the summons' corpses) goes to 1.14d's hide, which does the
                # same when the unit dies: it isn't drawn, selected or targeted (STATEMASK_HIDE, MonsterMode.cpp and the
                # client's Monster.cpp); a row takes 1 when either is set
                cols.append((c, -6))
            elif c.lower() in dlow:
                cols.append((c, dlow.index(c.lower())))
            elif '*' + c.lower() in dlow:   # a column the game reads that D2R keeps as a comment: Id, hcIdx, eol
                cols.append((c, dlow.index('*' + c.lower())))
            elif c.lower() == 'idx':        # the row's number, which D2R dropped (pettype)
                cols.append((c, -1))
            elif c.lower() == 'eol':
                cols.append((c, -2))
            elif table == 'uniqueitems' and c.lower() == 'enabled':   # D2R's has a disabled column instead
                cols.append((c, -4))
            elif table == 'monstats' and re.match(r'(?i)^treasureclass[1-4](\(n\)|\(h\))?$', c):
                # D2R names 1.14d's TreasureClass1-4 by kind: TreasureClass, ...Champ, ...Unique, ...Quest
                m = re.match(r'(?i)^treasureclass([1-4])(.*)$', c)
                d2r = 'treasureclass' + ('', 'champ', 'unique', 'quest')[int(m.group(1)) - 1] + m.group(2).lower()
                if d2r in dlow:
                    cols.append((c, dlow.index(d2r)))
            elif table == 'lvlprest' and c.lower() == 'expansion':   # D2R's has none: an expansion map, as the Arreat Summit's
                cols.append((c, -3))
        # columns 1.14d's table lacks that the engine keeps beside it (engine/platform/Mods.cpp): skills' Param9-Param20 and calc5-calc10, missiles' Radius
        if table == 'skills':
            for n in range(9, 21):
                if f'param{n}' in dlow:
                    cols.append((f'Param{n}', dlow.index(f'param{n}')))
        # and skills' ItemUseRestrict: an item's cast keeps the skill's shape restriction (engine/patches/0133)
        if table == 'skills' and 'itemuserestrict' in dlow:
            cols.append(('ItemUseRestrict', dlow.index('itemuserestrict')))
        # and requiresweapon and requirespettype: a weapon in hand, a pet of the skill's pettype (engine/patches/0153)
        # and passivereqweaponcount: one weapon or two for the passive stats (engine/patches/0157)
        # and periodicClearAura: a periodic skill whose runs stop takes its aura state off (engine/patches/0163)
        for c in ('requiresweapon', 'requirespettype', 'passivereqweaponcount', 'periodicclearaura'):
            if table == 'skills' and c in dlow:
                cols.append((c, dlow.index(c)))
        # and missiles' Radius, a formula (engine/patches/0044)
        if table == 'skills':
            for n in range(5, 11):
                if f'calc{n}' in dlow:
                    cols.append((f'calc{n}', dlow.index(f'calc{n}')))
        # and passivestat6-passivestat14 with their passivecalcs: D2R's nine more passive stats (engine/patches/0159)
        if table == 'skills':
            for n in range(6, 15):
                for c in ('passivestat%d' % n, 'passivecalc%d' % n):
                    if c in dlow:
                        cols.append((c, dlow.index(c)))
        # and auraevent4 with its function: D2R's fourth aura event, Sigil Death's install (engine/patches/0160)
        if table == 'skills':
            for c in ('auraevent4', 'auraeventfunc4'):
                if c in dlow:
                    cols.append((c, dlow.index(c)))
        if table == 'missiles' and 'radius' in dlow:
            cols.append(('Radius', dlow.index('radius')))
        # and itemstatcost's advdisplay: the stats D2R's Advanced Stats page lists (engine/patches/0212)
        if table == 'itemstatcost' and 'advdisplay' in dlow:
            cols.append(('advdisplay', dlow.index('advdisplay')))
        # and uniqueitems' spawnable, 0 written out: a unique only a treasure class or a recipe names (engine/patches/0147)
        if table == 'uniqueitems' and 'spawnable' in dlow:
            cols.append(('spawnable', -5))
        # and states' sunderfull and sunder-res-reduce, the Sunder charms' flags (engine/patches/0052)
        if table == 'states':
            for c in ('sunderfull', 'sunder-res-reduce'):
                if c in dlow:
                    cols.append((c, dlow.index(c)))
        base_rows = len(load(a.base, table)[1])
        def line(first, r, number=''):
            if table == 'skilldesc' and 'dsc2line5' in dlow:
                # D2R's fifth dsc2 line, which 1.14d's skilldesc lacks, takes the fourth's place when the row leaves it
                # blank (Miasma Chains); a row using all four keeps four (Decrepify, Iron Golem, Werewolf)
                k5 = dlow.index('dsc2line5')
                if k5 < len(r) and r[k5].strip() and r[k5].strip() != '0':
                    k4 = dlow.index('dsc2line4')
                    if not (k4 < len(r) and r[k4].strip() and r[k4].strip() != '0'):
                        r = list(r) + [''] * max(0, len(dlow) - len(r))
                        for c in ('dsc2line', 'dsc2texta', 'dsc2textb', 'dsc2calca', 'dsc2calcb'):
                            if c + '5' in dlow and c + '4' in dlow:
                                r[dlow.index(c + '4')] = r[dlow.index(c + '5')]
            out = [first]
            for name, i in cols[1:]:
                value = str(number) if i == -1 else '0' if i == -2 else '1' if i == -3 else fix(r[i]) if i < len(r) else ''
                if i == -4:   # enabled: D2R's disabled
                    value = '0' if 'disabled' in dlow and dlow.index('disabled') < len(r) and r[dlow.index('disabled')].strip() == '1' else '1'
                elif i == -5:
                    value = '1' if dlow.index('spawnable') < len(r) and r[dlow.index('spawnable')].strip() == '1' else '0'
                elif i == -6:
                    value = '1' if any(dlow.index(c) < len(r) and r[dlow.index(c)].strip() == '1' for c in ('hide', 'hidedead')) else ''
                if table == 'skills' and name.lower().startswith('calc') and name[4:].isdigit() and int(name[4:]) >= 5:
                    # 1.14d's clc reads calc1-calc4 only: a calc5-calc10 naming another of them gets that formula
                    # written in (engine/patches/0047)
                    def inline(m, depth=[0]):
                        n = int(m.group(1))
                        k = dlow.index('calc%d' % n) if 'calc%d' % n in dlow else -1
                        if n < 4 or k < 0 or k >= len(r) or not r[k]:
                            return m.group(0)
                        return '(' + fix(r[k]) + ')'
                    for _ in range(3):
                        value = re.sub(r'(?<![\w.])clc(\d+)', inline, value)
                out.append(value)
            return '\t'.join(out)
        if table == 'uniqueitems':
            # a property neither 1.14d's properties.txt nor the new rows have (D2R's own Wraithstep and Opalvein name
            # two, skilltab-war and magdam-rand, that D2R's properties.txt lacks too) is left out with its numbers
            known = {r[0].lower() for r in load(a.base, 'properties')[1] if r} | set(NEW_PROPERTIES)
            fixed = []
            for r in added:
                r = list(r)
                for n in range(1, 13):
                    pi = dlow.index('prop%d' % n) if 'prop%d' % n in dlow else None
                    if pi is not None and pi < len(r) and r[pi].strip() and r[pi].strip().lower() not in known:
                        for c in ('prop', 'par', 'min', 'max'):
                            ci = dlow.index('%s%d' % (c, n))
                            if ci < len(r):
                                r[ci] = ''
                fixed.append(r)
            added = fixed
        if added:
            rows = []
            for r in added:
                key = r[dk]
                if table == 'plrtype' and key.lower() == 'warlock':
                    r = list(r)
                    r[column(dh, 'Token')] = a.token
                if table == 'monstats' and cell(r, column(dh, 'AI')) in AI_STAND_INS:
                    # an AI D2R added (monai.txt rows 1.14d lacks): the nearest 1.14d one, or the monster calls an
                    # empty slot of the AI table and the game crashes when it first thinks
                    r = list(r)
                    r[column(dh, 'AI')] = AI_STAND_INS[cell(r, column(dh, 'AI'))]
                if table == 'skilldesc':
                    # D2R's description line 36 (its value divided by calcb, into its string's own %d) is another line in
                    # 1.14d; the engine has D2R's as 136 (engine/patches/0020). A 74 with a calcb divides too: 136 as well.
                    r = list(r)
                    for pre, count in (('desc', 6), ('dsc2', 5), ('dsc3', 7)):
                        for i in range(1, count + 1):
                            li = column(dh, f'{pre}line{i}')
                            if li is None or li >= len(r):
                                continue
                            calcb = column(dh, f'{pre}calcb{i}')
                            if r[li] == '36' or (r[li] == '74' and calcb is not None and calcb < len(r) and r[calcb].strip()):
                                r[li] = '136'
                            # A line D2R fills from its string's own codes needs D2R's wording, where 1.14d's (which
                            # the game keeps for its own keys, engine/patches/0020) has no codes: the row names a copy
                            # of D2R's string under a key of its own (written with the strings below).
                            if r[li] in D2R_FILLED_LINES:
                                for t in ('texta', 'textb'):
                                    ti = column(dh, f'{pre}{t}{i}')
                                    if ti < len(r) and r[ti].strip():
                                        private_strings.add(r[ti].strip())
                                        r[ti] = PRIVATE_PREFIX + r[ti].strip()
                if table == 'levels':
                    # numbered by the engine after 1.14d's 136 (docs/MODDING.md "Places outside the acts")
                    r = list(r)
                    r[column(dh, 'Id')] = ''
                    if cell(r, column(dh, 'Name')) == COLOSSAL_LEVEL:
                        # D2R's map has the tile its Position 1 enters by; the Arreat Summit's is entered as that level
                        # is (Position 0: its first warp's room)
                        r[column(dh, 'Position')] = '0'
                if table == 'lvlprest':
                    # the level by its Name, Def numbered by the engine, and the Arreat Summit's map
                    r = list(r)
                    r[column(dh, 'LevelId')] = COLOSSAL_LEVEL
                    r[column(dh, 'Def')] = ''
                    r[column(dh, 'File1')] = COLOSSAL_MAP
                if table == 'cubemain':
                    # the red portal's lvl= is the level's number in the mod: 137 while it is the only level added
                    r = list(r)
                    oi = column(dh, 'output')
                    lh, ladded = plans['levels'][1], plans['levels'][4]
                    level = 137 + [x[column(lh, 'Name')] for x in ladded].index(COLOSSAL_LEVEL)
                    r[oi] = re.sub(r'lvl=\d+', 'lvl=%d' % level, r[oi])
                if table == 'armor' and cell(r, column(dh, 'component')) == '10':
                    # D2R gives the grimoires a component of their own; 1.14d draws an off-hand item as the shield
                    # component, which is also where the classic Warlock's art has them
                    r = list(r)
                    r[column(dh, 'component')] = '7'
                rows.append(line(key, r, base_rows + len(rows)))
            with open(os.path.join(a.out, 'patches', 'base', table + '.patch.txt'), 'w', encoding='latin-1', newline='') as f:
                f.write('\t'.join(c for c, _ in cols) + '\r\n' + '\r\n'.join(rows) + '\r\n')
        if inplace:
            head = ['*row', bh[bk]] + [c for c, _ in cols[1:]]
            rows = ['\t'.join([str(i + 1), r[dk]] + line('', r).split('\t')[1:]) for i, r in sorted(inplace.items())]
            with open(os.path.join(a.out, 'patches', 'update', table + '.patch.txt'), 'w', encoding='latin-1', newline='') as f:
                f.write('\t'.join(head) + '\r\n' + '\r\n'.join(rows) + '\r\n')
        report.append('%-13s %3d new rows, %2d renamed in place, %3d of D2R\'s %3d columns' % (table, len(added), len(inplace), len(cols), len(dh)))

    # D2R's states.txt sunderfull and sunder-res-reduce on states 1.14d has (Amplify Damage, Decrepify, Cold Mastery), by
    # row number, as the engine's states columns of the same names (engine/patches/0052)
    sh_b, srows_b = load(a.base, 'states')
    sh_d, srows_d = load(a.d2r, 'states')
    sdl = [c.lower() for c in sh_d]
    if 'sunderfull' in sdl and 'sunder-res-reduce' in sdl:
        row_of = {r[0].lower(): i + 1 for i, r in enumerate(srows_b) if r and r[0]}
        flags = []
        for r in srows_d:
            vals = [r[sdl.index(c)] if sdl.index(c) < len(r) else '' for c in ('sunderfull', 'sunder-res-reduce')]
            if r and r[0].lower() in row_of and any(v.strip() not in ('', '0') for v in vals):
                flags.append('%d\t%s\t%s\t%s' % (row_of[r[0].lower()], r[0], vals[0], vals[1]))
        if flags:
            with open(os.path.join(a.out, 'patches', 'update', 'states.patch.txt'), 'w', encoding='latin-1', newline='') as f:
                f.write('*row\tstate\tsunderfull\tsunder-res-reduce\r\n' + '\r\n'.join(flags) + '\r\n')
            report.append('%-13s %3d states with a Sunder flag' % ('states', len(flags)))

    # Terror Zone treasure (engine/patches/0057, with -terrorzones): D2R's monstats.txt TreasureClassDesecrated,
    # ...Champ, ...Unique (and their (N), (H)) and superuniques.txt "TC Desecrated" (and (N), (H)) name the treasure
    # classes a monster dropping in the terrorized zone uses instead of its own. They go to the engine's columns of the
    # same names (update patches by row), and the treasure classes they reach that 1.14d lacks go to the base patch,
    # each entry whose item neither 1.14d nor the mod has (D2R's Worldstone shards xa1-xa5) left out, a class left
    # with nothing dropped too. D2R's ConditionCalc column isn't carried; the classes that use it only lead to those
    # materials.
    # A Herald (engine/patches/0147) drops by TreasureClassHerald (and (N), (H); D2R's tables fill only (H)), which
    # reach D2R 3.4's Sunder charms.
    TC_MON = [f'TreasureClassDesecrated{k}{d}' for d in ('', '(N)', '(H)') for k in ('', 'Champ', 'Unique')] + \
             [f'TreasureClassHerald{d}' for d in ('', '(N)', '(H)')]
    TC_SU = ['TC Desecrated', 'TC(N) Desecrated', 'TC(H) Desecrated']
    th_d, tr_d = load(a.d2r, 'treasureclassex')
    th_b, tr_b = load(a.base, 'treasureclassex')
    tcol_d = {c.lower(): i for i, c in enumerate(th_d)}
    tcs_d = {r[0]: r for r in tr_d if r and r[0]}
    tcs_b = {r[0].lower() for r in tr_b if r and r[0]}
    mh_d, mr_d = load(a.d2r, 'monstats')
    mh_b, mr_b = load(a.base, 'monstats')
    sh_d, sr_d = load(a.d2r, 'superuniques')
    sh_b, sr_b = load(a.base, 'superuniques')
    known = set()
    for t in ('armor', 'weapons', 'misc'):
        h, rows = load(a.base, t)
        known |= {r[h.index('code')] for r in rows if len(r) > h.index('code')}
    for t, k in (('uniqueitems', 'index'), ('setitems', 'index')):
        h, rows = load(a.base, t)
        known |= {r[column(h, k)].lower() for r in rows if r}
    known |= {r[0].lower() for r in plans['uniqueitems'][4]}
    known |= {r[plans['misc'][3]] for r in plans['misc'][4]}   # the misc items the mod adds (the Colossal statues ua1-ua5)
    def item_slots(r):
        return [(r[tcol_d['item%d' % n]], r[tcol_d['prob%d' % n]] if tcol_d['prob%d' % n] < len(r) else '')
                for n in range(1, 11) if tcol_d['item%d' % n] < len(r) and r[tcol_d['item%d' % n]].strip()]
    alive = {}
    def live(name, depth=0):
        base_name = name.strip().strip('"').split(',')[0].strip()   # "gld,mul=1280": quoted, as the table has it
        low = base_name.lower()
        if low in tcs_b:
            return True
        if base_name in tcs_d:
            if base_name in alive:
                return alive[base_name]
            alive[base_name] = False   # a loop is dead
            alive[base_name] = any(live(i, depth + 1) for i, _ in item_slots(tcs_d[base_name]))
            return alive[base_name]
        if base_name in known or low in known or low == 'gld' or re.match(r'^(weap|armo|mele|bow|tsc|tsk)\d+$', low):
            return True
        return False
    roots = set()
    for c in TC_MON:
        if c.lower() in [x.lower() for x in mh_d]:
            i = [x.lower() for x in mh_d].index(c.lower())
            roots |= {r[i] for r in mr_d if i < len(r) and r[i]}
    for c in TC_SU:
        if c.lower() in [x.lower() for x in sh_d]:
            i = [x.lower() for x in sh_d].index(c.lower())
            roots |= {r[i] for r in sr_d if i < len(r) and r[i]}
    # and the treasure classes of the monsters the mod adds (the Colossal Ancients' Uber Talic, Uber Madawc, Uber Korlic)
    mhd_low = [x.lower() for x in plans['monstats'][1]]
    for r in plans['monstats'][4]:
        for i, c in enumerate(mhd_low):
            if c.startswith('treasureclass') and 'desecrated' not in c and 'herald' not in c and i < len(r) and r[i]:
                roots.add(r[i])
    need, stack = set(), [r for r in roots if live(r)]
    while stack:
        n = stack.pop().split(',')[0].strip()
        if n in need or n.lower() in tcs_b or n not in tcs_d:
            continue
        need.add(n)
        stack += [i for i, _ in item_slots(tcs_d[n]) if live(i)]

    # D2R's own changes to 1.14d's treasure classes (its rates, and the Hell act bosses' Colossal statues), by row. A
    # class the mod adds comes after every 1.14d row, and a class may only name one before it, so an entry naming
    # one of those (Ancient Statue 1-5: one pick of three statues) is written out in place: its items, each with the
    # entry's chance times its own, and the row's other chances and NoDrop scaled to match, the same odds.
    from math import gcd
    bcols_u = [th_b[0]] + [c for c in th_b if re.match(r'(?i)^(group|level|picks|unique|set|rare|magic|nodrop|item\d+|prob\d+)$', c)]
    bcol = {c.lower(): i for i, c in enumerate(th_b)}
    upd, dropped, extra_need = [], set(), set()
    for ri, rb in enumerate(tr_b):
        if not rb or not rb[0] or rb[0] not in tcs_d:
            continue
        rd = tcs_d[rb[0]]
        entries, scale, ok = [], 1, True
        for it, pr in item_slots(rd):
            n = it.strip().strip('"').split(',')[0].strip()
            if not live(it):
                continue
            if n in tcs_d and n.lower() not in tcs_b:
                sd = tcs_d[n]
                sub = [(i2, p2) for i2, p2 in item_slots(sd) if live(i2)]
                pk = sd[tcol_d['picks']] if tcol_d['picks'] < len(sd) else ''
                nd = sd[tcol_d['nodrop']] if tcol_d['nodrop'] < len(sd) else ''
                cond = sd[tcol_d['conditioncalc']] if 'conditioncalc' in tcol_d and tcol_d['conditioncalc'] < len(sd) else ''
                if not sub or cond.strip() or (pk.strip() not in ('', '1')) or (nd.strip() not in ('', '0')) or any(
                        x.split(',')[0].strip() in tcs_d and x.split(',')[0].strip().lower() not in tcs_b for x, _ in sub):
                    # a class that can't be written out in place (D2R's Worldstone Shard classes: picks -2, classes
                    # of their own, conditions): named as D2R names it, and added after 1.14d's rows (the engine reads
                    # a class named before it is defined, engine/patches/0106)
                    extra_need.add(n)
                    entries.append((it, int(pr or 0), None, 1))
                    continue
                total = sum(int(p2 or 0) for _, p2 in sub)
                entries.append((None, int(pr or 0), sub, total))
                scale = scale * total // gcd(scale, total)
            else:
                entries.append((it, int(pr or 0), None, 1))
        if not ok:
            sys.exit('treasureclassex: %r names a class that cannot be written out in place' % rb[0])
        slots = []
        for it, pr, sub, total in entries:
            if sub is None:
                slots.append((it, str(pr * scale)))
            else:
                slots += [(i2, str(pr * int(p2 or 0) * scale // total)) for i2, p2 in sub]
        if len(slots) > 10:
            sys.exit('treasureclassex: %r would need %d entries' % (rb[0], len(slots)))
        vals = []
        for c in bcols_u:
            m = re.match(r'(?i)^(item|prob)(\d+)$', c)
            if m:
                k = int(m.group(2)) - 1
                vals.append((slots[k][0] if m.group(1).lower() == 'item' else slots[k][1]) if k < len(slots) else '')
            elif c.lower() == 'nodrop':
                v = rd[tcol_d['nodrop']] if tcol_d['nodrop'] < len(rd) else ''
                vals.append(str(int(v) * scale) if v.strip() else '')
            elif c.lower() in tcol_d and tcol_d[c.lower()] < len(rd):
                vals.append(rd[tcol_d[c.lower()]])
            else:
                vals.append('')
        norm = lambda v: v.strip().strip('"')
        base_vals = [norm(rb[bcol[c.lower()]]) if bcol[c.lower()] < len(rb) else '' for c in bcols_u]
        if [norm(v) for v in vals] != base_vals:
            upd.append('%d\t%s' % (ri + 1, '\t'.join(vals)))
    if upd:
        with open(os.path.join(a.out, 'patches', 'update', 'treasureclassex.patch.txt'), 'w', encoding='latin-1', newline='') as f:
            f.write('*row\t' + '\t'.join(bcols_u) + '\r\n' + '\r\n'.join(upd) + '\r\n')
        report.append('%-13s %3d of 1.14d\'s treasure classes as D2R has them (without %d chains: %s)' % ('treasurecl.', len(upd), len(dropped), ', '.join(sorted(dropped)[:3]) + '...' if dropped else 'none'))
    # the classes the update rows name that 1.14d lacks (the Worldstone Shards'), with the classes they name
    stack = list(extra_need)
    while stack:
        n = stack.pop().split(',')[0].strip()
        if n in need or n.lower() in tcs_b or n not in tcs_d:
            continue
        need.add(n)
        stack += [i for i, _ in item_slots(tcs_d[n]) if live(i)]
    if need:
        bcols = [c for c in th_b if c and not c.startswith('*')] + (['ConditionCalc'] if 'conditioncalc' in tcol_d else [])
        bcols += ['noAlwaysSpawn'] if 'noalwaysspawn' in tcol_d else []   # engine/patches/0229
        out_rows, done = [], set()
        for r in tr_d:   # D2R's order, a class after those it names (checked below)
            if not r or r[0] not in need:
                continue
            slots = [(i, pr) for i, pr in item_slots(r) if live(i)]
            vals = []
            for c in bcols:
                m = re.match(r'(?i)^(item|prob)(\d+)$', c)
                if m:
                    k = int(m.group(2)) - 1
                    vals.append((slots[k][0] if m.group(1).lower() == 'item' else slots[k][1]) if k < len(slots) else '')
                elif c.lower() in tcol_d and tcol_d[c.lower()] < len(r):
                    vals.append(r[tcol_d[c.lower()]])
                else:
                    vals.append('')
            # D2R's QuestFlagEx (the Terrorize Act classes: 40, Eve of Destruction): the class drops only in a game whose
            # quest record has that quest done (its 0x140444920), joined to the condition (engine/patches/0229)
            qf = r[tcol_d['questflagex']].strip() if 'questflagex' in tcol_d and tcol_d['questflagex'] < len(r) else ''
            if qf and qf != '0' and 'ConditionCalc' in bcols:
                k = bcols.index('ConditionCalc')
                old = vals[k].strip().strip('"')
                vals[k] = ("(%s)*cond('QuestFlag',%s)" % (old, qf)) if old else "cond('QuestFlag',%s)" % qf
            out_rows.append('\t'.join(vals))
            done.add(r[0])
        with open(os.path.join(a.out, 'patches', 'base', 'treasureclassex.patch.txt'), 'w', encoding='latin-1', newline='') as f:
            f.write('\t'.join(bcols) + '\r\n' + '\r\n'.join(out_rows) + '\r\n')
        report.append('%-13s %3d Terror Zone treasure classes 1.14d lacks' % ('treasurecl.', len(out_rows)))
    terror_monsters = {}   # monstats row number -> the TreasureClassDesecrated and TreasureClassHerald cells
    mlow = [x.lower() for x in mh_d]
    for r in mr_d:
        cells = [r[mlow.index(c.lower())] if c.lower() in mlow and mlow.index(c.lower()) < len(r) else '' for c in TC_MON]
        if r and r[0] and any(cells):
            terror_monsters[r[0].lower()] = [c if not c or live(c) else '' for c in cells]
    slow = [x.lower() for x in sh_d]
    terror_su = []
    su_row = {r[0].lower(): i + 1 for i, r in enumerate(sr_b) if r and r[0]}
    for r in sr_d:
        cells = [r[slow.index(c.lower())] if c.lower() in slow and slow.index(c.lower()) < len(r) else '' for c in TC_SU]
        cells = [c if not c or live(c) else '' for c in cells]
        if r and r[0].lower() in su_row and any(cells):
            terror_su.append('%d\t%s\t%s' % (su_row[r[0].lower()], r[0], '\t'.join(cells)))
    if terror_su:
        with open(os.path.join(a.out, 'patches', 'update', 'superuniques.patch.txt'), 'w', encoding='latin-1', newline='') as f:
            f.write('*row\tSuperunique\t' + '\t'.join(TC_SU) + '\r\n' + '\r\n'.join(terror_su) + '\r\n')
        report.append('%-13s %3d superuniques with Terror Zone treasure' % ('superuniques', len(terror_su)))

    # monpet.txt (a table D2R added): each monster Bind Demon can take and the life percent below which it can, the
    # one number its bindchancecalc varies by, as the engine's monstats column bindhp (engine/patches/0049)
    try:
        mh, mrows = load(a.d2r, 'monpet')
    except SystemExit:
        mh, mrows = None, []
    if mh and 'bindchancecalc' in mh:
        bi = mh.index('bindchancecalc')
        # by row number (*row): a few Ids are in monstats.txt twice; the first is the one D2R's monpet names
        bh_m, brows_m = load(a.base, 'monstats')
        row_of = {}
        for i, r in enumerate(brows_m):
            if r and r[0]:
                row_of.setdefault(r[0].lower(), i + 1)
        mplan = plans['monstats']
        for i, r in enumerate(mplan[4]):
            row_of.setdefault(r[mplan[3]].lower(), len(brows_m) + i + 1)
        bindhp = {}
        # BoundStat1 maxhp with BoundCalc1 "(pcl5>CAP)?(min(pcl5,CAP+(STEP*(stat('monster_playercount'.accr)-1)))):pcl5":
        # the bound demon's life cap and what each player past the first adds (engine/patches/0074)
        bs = mh.index('BoundStat1') if 'BoundStat1' in mh else -1
        bc = mh.index('BoundCalc1') if 'BoundCalc1' in mh else -1
        bound = {}
        for r in mrows:
            m = re.search(r'hpct\s*<\s*(\d+)', r[bi]) if bi < len(r) else None
            if r and r[0] and m and r[0].lower() in row_of:
                bindhp[r[0].lower()] = (r[0], m.group(1))
            if r and r[0] and 0 <= bs < len(r) and r[bs] == 'maxhp' and 0 <= bc < len(r):
                mc = re.search(r'pcl5>(\d+)\).*\+\((\d+)\*\(stat\(\'monster_playercount', r[bc])
                if mc and r[0].lower() in row_of:
                    bound[r[0].lower()] = (mc.group(1), mc.group(2))
        # one update patch for monstats: bindhp and the Terror Zone treasure columns (above), by row
        lines = {}
        for k, (name, hp) in bindhp.items():
            lines[row_of[k]] = [name, hp, '', ''] + [''] * len(TC_MON)
        for k, (cap, step) in bound.items():
            lines.setdefault(row_of[k], [k, '', '', ''] + [''] * len(TC_MON))[2:4] = [cap, step]
        for k, cells in terror_monsters.items():
            if k in row_of:
                lines.setdefault(row_of[k], [k, '', '', ''] + [''] * len(TC_MON))[4:] = cells
        if lines:
            with open(os.path.join(a.out, 'patches', 'update', 'monstats.patch.txt'), 'w', encoding='latin-1', newline='') as f:
                f.write('*row\tId\tbindhp\tboundmaxhp\tboundmaxhpplayer\t' + '\t'.join(TC_MON) + '\r\n' + '\r\n'.join('%d\t%s' % (n, '\t'.join(v)) for n, v in sorted(lines.items())) + '\r\n')
            report.append('%-13s %3d monsters Bind Demon can take (bindhp)' % ('monpet', len(bindhp)))
            report.append('%-13s %3d bound demons with a life cap (boundmaxhp)' % ('monpet', len(bound)))
            report.append('%-13s %3d monsters with Terror Zone treasure' % ('monstats', len([k for k in terror_monsters if k in row_of])))

    # D2R's diablocloneweight (uniqueitems, weapons, armor, misc): what selling such an item to a vendor brings Diablo's
    # clone (D2R's tables: The Stone of Jordan, 1), as the engine's column of the same name, by row (engine/patches/0105)
    clone_rows = 0
    for table, key in (('uniqueitems', 'index'), ('weapons', 'code'), ('armor', 'code'), ('misc', 'code')):
        dh_c, dr_c = load(a.d2r, table)
        bh_c, br_c = load(a.base, table)
        if 'diablocloneweight' not in [c.lower() for c in dh_c]:
            continue
        wi, dki, bki = column(dh_c, 'diablocloneweight'), column(dh_c, key), column(bh_c, key)
        row_of = {}
        for i, r in enumerate(br_c):
            if r and bki < len(r) and r[bki]:
                row_of.setdefault(r[bki].lower(), i + 1)
        lines = ['%d\t%s\t%s' % (row_of[r[dki].lower()], r[dki], r[wi]) for r in dr_c
                 if r and dki < len(r) and wi < len(r) and r[wi] not in ('', '0') and r[dki].lower() in row_of]
        if lines:
            with open(os.path.join(a.out, 'patches', 'update', table + '.patch.txt'), 'w', encoding='latin-1', newline='') as f:
                f.write('*row\t%s\tdiablocloneweight\r\n' % key + '\r\n'.join(lines) + '\r\n')
            clone_rows += len(lines)
    report.append('%-13s %3d items that bring Diablo\'s clone (diablocloneweight)' % ('uniqueitems', clone_rows))

    # Text. The new skills' names, from the tables themselves, so they read right without D2R's string files; then
    # D2R's own legacy strings (--strings), which sort after and so win, with the descriptions too.
    os.makedirs(os.path.join(a.out, 'strings'), exist_ok=True)
    bh, dh, bk, dk, added, _ = plans['skills']
    desc_of = {r[dk]: r[column(dh, 'skilldesc')] for r in added if r[column(dh, 'skilldesc')]}
    bh, dh, bk, dk, added, _ = plans['skilldesc']
    name_key = {r[dk].lower(): r[column(dh, 'str name')] for r in added}
    names = {name_key[d.lower()]: skill for skill, d in desc_of.items() if name_key.get(d.lower())}
    # the skill pages' names, for the skill tree's tabs (D2R's skills.json has the same keys)
    names.update({'SkillCategoryWa1': 'Demon', 'SkillCategoryWa2': 'Eldritch', 'SkillCategoryWa3': 'Chaos'})
    # the Colossal Summit's level and statues (D2R's English names: the statues as the act bosses drop them)
    names.update({'ColossalSummit': 'Colossal Summit', 'ToTheColossalSummit': 'To The Colossal Summit',
                  'EnteringTheColossalSummit': 'Entering The Colossal Summit',
                  'ua1': "Talic's Anguish", 'ua2': "Korlic's Pain", 'ua3': "Madawc's Ire",
                  'ua4': "Bul-Kathos' Nightmare", 'ua5': "Worusk's End"})
    # the Worldstone Shards (misc.txt's names) and their use, for want of D2R's own string files (its keys)
    names.update({'xa1': 'Western Worldstone Shard', 'xa2': 'Eastern Worldstone Shard', 'xa3': 'Southern Worldstone Shard',
                  'xa4': 'Deep Worldstone Shard', 'xa5': 'Northern Worldstone Shard'})
    names.update({'UseTerrorTokenAct%d' % n: 'Right Click to terrorize Act %d' % n for n in range(1, 6)})
    # what D2R's offline game says when Diablo's clone item is sold (its ui.json, which the mod doesn't take whole)
    names['DiabloCloneItemSold'] = 'An item has been sacrificed to the Lord of Terror.'
    # the stash's Personal and Shared tabs and its shared pages (D2R's ui.json, engine/patches/0113)
    names.update({'personal': 'Personal', 'shared': 'Shared', 'SharedStashPage': 'Page %u / %u'})
    names.update({'SharedStashCantInsertItem': 'This item cannot be placed in the shared stash.',
                  'SharedStashCantUseItem': 'This item cannot be used in the shared stash.',
                  'SharedStashCantSocketItem': 'This item cannot be socketed in the shared stash.'})
    # the Chronicle's notice and announcement (D2R's ui.json, engine/patches/0215)
    names.update({'ChronicleEligibilityNotice': 'Eligible for Chronicle', 'ChronicleItemFoundPrefix': 'Chronicle Item Discovered'})
    # R2's new items' names, for want of D2R's string files (whose keys they are; --strings copies them, and they win):
    # set and set item names (their keys are their English names), the affixes' (Virulent#2, the level's key of its
    # own, is "Virulent") and the runewords' (runes.txt names them Runeword171; its Rune Name is the English)
    for t in ('sets', 'setitems'):
        for r in plans[t][4]:
            names.setdefault(r[plans[t][3]], r[plans[t][3]])
    # (an affix's key is its English name, or with "Affix" after it where it would clash: TaintedAffix)
    for t in ('magicprefix', 'magicsuffix', 'automagic'):
        for r in plans[t][4]:
            k = r[plans[t][3]]
            names.setdefault(k, re.sub(r'Affix$', '', affix_names.get(k, k)))
    for t, col in (('runes', '*Rune Name'),):
        h, rows = plans[t][1], plans[t][4]
        for r in rows:
            names.setdefault(r[plans[t][3]], re.sub(r'\s*\((armor|weapon)\)$', '', r[column(h, col)]))
    with open(os.path.join(a.out, 'strings', '00-names.json'), 'w', encoding='utf-8') as f:
        json.dump(names, f, indent=1)
    copied = 0
    d2r_text = {}
    if a.strings:
        for name in sorted(os.listdir(a.strings)):
            if name.lower() in STRING_FILES:
                with open(os.path.join(a.strings, name), 'rb') as src, open(os.path.join(a.out, 'strings', name.lower()), 'wb') as dst:
                    data = src.read()
                    dst.write(data)
                copied += 1
                for e in json.loads(data.decode('utf-8-sig')):
                    if isinstance(e, dict) and e.get('Key'):
                        d2r_text[e['Key']] = e.get('enUS', '')
        d2r_lookup = {}
        for name in sorted(os.listdir(a.strings)):
            if name.lower() in LOOKUP_STRING_FILES:
                with open(os.path.join(a.strings, name), 'rb') as src:
                    for e in json.loads(src.read().decode('utf-8-sig')):
                        if isinstance(e, dict) and e.get('Key') and e['Key'] not in d2r_text:
                            d2r_lookup[e['Key']] = e.get('enUS', '')
        # the copies the new skills' description lines name (above), in D2R's wording
        private = {PRIVATE_PREFIX + k: d2r_text[k] for k in sorted(private_strings) if k in d2r_text}
        # a new class's "+# to [Class] Skills" (charstats StrAllSkills): 1.14d writes the number itself and wants the
        # text after it ("to Amazon Skill Levels"), so D2R's leading "+%d " is left out; this file sorts last and wins
        cd = plans['charstats'][1]
        ci = column(cd, 'StrAllSkills')
        for r in plans['charstats'][4]:
            k = r[ci] if ci < len(r) else ''
            if k in d2r_text:
                private[k] = re.sub(r'^\s*%\+?d\s*|^\s*\+%d\s*', '', d2r_text[k])
        d2r_lines = private
        report.append('strings       %d of D2R\'s strings copied for the new description lines' % len(private))
    report.append('strings       %d skill names from the tables, %d of D2R\'s string files' % (len(names), copied))

    # objects.txt: D2R's rows past 1.14d's (the placeholder rows of the preset spawners, 573 to 582, then the
    # Colossal Summit's altar and three statues), in 1.14d's columns, keyed by 1.14d's unread description column,
    # which takes D2R's Class (1.14d's Name is the display string, which D2R's statues share with Arreat Summit's),
    # and its *ID as the Id. The engine spawns rows past the spawners as objects and runs the new
    # object functions (engine/patches/0081, 0082).
    bh, br = load(a.base, 'objects')
    dh, dr = load(a.d2r, 'objects')
    dr = [r for r in dr if r and r[0].lower() != 'expansion']
    br = [r for r in br if r and r[0].lower() != 'expansion']
    dlow = [c.lower() for c in dh]
    alias = {'description - not loaded': 'class', 'id': '*id'}
    cols = [('description - not loaded', dlow.index('class'))]
    for c in bh:
        if c == 'description - not loaded':
            continue
        if not c or c.startswith('*'):
            continue
        src = alias.get(c.lower(), c.lower())
        if src in dlow:
            cols.append((c, dlow.index(src)))
    new_objects = dr[len(br):]
    if new_objects:
        with open(os.path.join(a.out, 'patches', 'base', 'objects.patch.txt'), 'w', encoding='latin-1', newline='') as f:
            f.write('\t'.join(c for c, _ in cols) + '\r\n')
            for r in new_objects:
                f.write('\t'.join(r[i] if i < len(r) else '' for _, i in cols) + '\r\n')
        report.append('%-13s %3d new rows (%s)' % ('objects', len(new_objects), ', '.join(r[0] for r in new_objects[-4:])))

    # objtype.txt gives each object row its art token, by row: D2R's rows past 1.14d's appended. Its keys repeat
    # (dummy, statue), so the mod carries the whole table (data\\global\\excel\\objtype.txt replaces 1.14d's).
    oh, orows = load(a.base, 'objtype')
    _, odr = load(a.d2r, 'objtype')
    if len(odr) > len(orows):
        dst = os.path.join(a.out, 'data', 'global', 'excel')
        os.makedirs(dst, exist_ok=True)
        with open(os.path.join(dst, 'objtype.txt'), 'w', encoding='latin-1', newline='') as f:
            f.write('\t'.join(oh) + '\r\n')
            for r in orows:
                f.write('\t'.join(r) + '\r\n')
            for r in odr[len(orows):]:
                f.write('\t'.join([r[0], r[1] if len(r) > 1 else ''] + ['0'] * (len(oh) - 2)) + '\r\n')
        report.append('%-13s %3d new rows (whole table in data\\global\\excel)' % ('objtype', len(odr) - len(orows)))

    # monseq.txt: D2R's new sequences (seq_genericspawner, the Colossal Ancients' summoning) appended to 1.14d's
    # rows, whose order fixes the sequence numbers. Its key repeats (one row a frame), so the whole table, as objtype.
    mh, mrows = load(a.base, 'monseq')
    _, mdr = load(a.d2r, 'monseq')
    known = {r[0] for r in mrows if r and r[0]}
    new_frames = [r for r in mdr if r and r[0] and r[0] not in known]
    if new_frames:
        dst = os.path.join(a.out, 'data', 'global', 'excel')
        os.makedirs(dst, exist_ok=True)
        with open(os.path.join(dst, 'monseq.txt'), 'w', encoding='latin-1', newline='') as f:
            f.write('\t'.join(mh) + '\r\n')
            for r in mrows + new_frames:
                f.write('\t'.join((list(r) + [''] * len(mh))[:len(mh)]) + '\r\n')
        report.append('%-13s %3d new sequences (whole table in data\\global\\excel)' % ('monseq', len({r[0] for r in new_frames})))

    # D2R's 10x10 stash (its legacy layout, bankexpansionlayout.json: the grid at 15,63, 29-pixel cells; the 800x600
    # rows 80 right and 60 down, as 1.14d's), with D2R's legacy panel art for it (engine/patches/0110)
    shared_stash = False
    if a.legacy_ui:
        art = os.path.join(a.legacy_ui, 'panel', 'expandedstash.dc6')
        if os.path.isfile(art):
            dst = os.path.join(a.out, 'data', 'global', 'ui', 'panel')
            os.makedirs(dst, exist_ok=True)
            with open(art, 'rb') as src, open(os.path.join(dst, 'TradeStash.dc6'), 'wb') as out:
                out.write(src.read())
            with open(os.path.join(a.out, 'patches', 'update', 'inventory.patch.txt'), 'w', encoding='latin-1', newline='') as f:
                f.write('class\tgridX\tgridY\tgridLeft\tgridRight\tgridTop\tgridBottom\r\n'
                        'Big Bank Page 1\t10\t10\t15\t305\t63\t353\r\nBig Bank Page2\t10\t10\t95\t385\t123\t413\r\n')
            report.append('stash         D2R\'s 10x10 stash (its legacy art, --legacy-ui)')
        # D2R's Personal and Shared tabs, the shared page's panel and its page arrows (engine/patches/0113)
        shared_art = {'buyselltabs.dc6': 'StashTabs.dc6', 'additionalstash.dc6': 'SharedStash.dc6', 'buysellbtn.dc6': 'StashNav.dc6'}
        if all(os.path.isfile(os.path.join(a.legacy_ui, 'panel', n)) for n in shared_art):
            dst = os.path.join(a.out, 'data', 'global', 'ui', 'panel')
            os.makedirs(dst, exist_ok=True)
            for n, m in shared_art.items():
                with open(os.path.join(a.legacy_ui, 'panel', n), 'rb') as src, open(os.path.join(dst, m), 'wb') as out:
                    out.write(src.read())
            shared_stash = True
            report.append('stash         D2R\'s shared stash: %d pages (its legacy tabs and art, --legacy-ui)' % SHARED_STASH_PAGES)

    # D2R's gem, material and rune tabs (engine/patches/0210): the owner's IblisRoW mod has them in classic art, with
    # D2R's legacy layout for them (bankexpansionlayout.json: the tabs, each tab's slots, the cube cover)
    advanced_stash = None
    if a.row_ui and shared_stash:
        advanced_stash = advanced_stash_art(a, plans, report)

    if a.desecrated:
        dst = os.path.join(a.out, 'data', 'hd', 'global', 'excel')
        os.makedirs(dst, exist_ok=True)
        with open(a.desecrated, 'rb') as src, open(os.path.join(dst, 'desecratedzones.json'), 'wb') as out:
            out.write(src.read())
        report.append('terror zones  D2R\'s desecratedzones.json copied, Terror Zones on (manifest terrorZones)')

    # the property groups: D2R's file copied into the mod for the engine, and a properties.txt row each
    groups = property_groups(a)
    if groups:
        src = [n for n in os.listdir(a.d2r) if n.lower() == 'propertygroups.txt'][0]
        dst = os.path.join(a.out, 'data', 'global', 'excel')
        os.makedirs(dst, exist_ok=True)
        with open(os.path.join(a.d2r, src), 'rb') as f, open(os.path.join(dst, 'propertygroups.txt'), 'wb') as o:
            o.write(f.read())
        path = os.path.join(a.out, 'patches', 'base', 'properties.patch.txt')
        with open(path, encoding='latin-1', newline='') as f:
            lines = [l.rstrip('\r\n') for l in f if l.strip('\r\n')]
        head = lines[0].split('\t')
        hl = [c.lower() for c in head]
        for code, i in sorted(groups.items(), key=lambda kv: kv[1]):
            row = [''] * len(head)
            row[0] = code
            row[hl.index('func1')] = '25'
            row[hl.index('val1')] = str(i)
            lines.append('\t'.join(row))
        with open(path, 'w', encoding='latin-1', newline='') as f:
            f.write('\r\n'.join(lines) + '\r\n')
        report.append('%-13s %3d of D2R\'s property groups, as properties (function 25)' % ('properties', len(groups)))

    # D2R's changes to 1.14d's skill rows (docs/RESURRECTED.md, R3): the rows whose changes are all numbers
    skill_changes(load, column, a, plans, fix, report)
    missile_changes(load, column, a, plans, fix, report)
    if a.strings:
        # a cell may name a key from D2R's other string files: take those keys, and write them with the lines above
        looked_up = LookupText(d2r_text, d2r_lookup)
        world_changes(load, column, a, plans, fix, report, looked_up)
        for k in sorted(looked_up.used):
            d2r_lines.setdefault(k, d2r_lookup[k])
        d2r_lines.update(item_proc_text(load, column, a, d2r_text, report))   # engine/patches/0250
        for k in ENGINE_STRING_KEYS:   # strings the engine shows by key
            if k in d2r_lookup:
                d2r_lines.setdefault(k, d2r_lookup[k])
        with open(os.path.join(a.out, 'strings', 'zz-d2r-lines.json'), 'w', encoding='utf-8') as f:
            json.dump(d2r_lines, f, indent=1, ensure_ascii=False)
        if looked_up.used:
            report.append('strings       %d keys from D2R\'s other string files (%s)' % (len(looked_up.used), ', '.join(sorted(looked_up.used))))
    else:
        world_changes(load, column, a, plans, fix, report, d2r_text)
    client_changes(load, column, a, plans, report)
    stat_changes(load, column, a, report)

    # D2R's changes to 1.14d's item rows (docs/RESURRECTED.md, R1)
    written, kept = item_changes(load, column, a, plans, fix, NEW_PROPERTIES)
    for table, n in written.items():
        report.append('%-13s %3d of 1.14d\'s rows changed as D2R has them' % (table, n))
    if kept:
        report.append('items         %d fields kept as 1.14d has them (what they name is not in the game):' % len(kept))
        report += ['  ' + k for k in kept]

    manifest = {
        'id': os.path.basename(os.path.normpath(a.out)), 'name': 'Iblis: Resurrected', 'version': '0.2.0',
        # for the Mods screen and the loader (docs/MODDING.md; 2026-12-16, the owner: the one exe and its Mods screen)
        'engine': '>=0.1 <0.2', 'kind': 'gameplay', 'author': 'Iblis Engine',
        'description': "Diablo II Resurrected's patch 3.4 and Reign of the Warlock on 1.14d: the Warlock, D2R's balance, "
                       'Terror Zones, the Chronicle, the loot filter, the shared and advanced stash, offline Pandemonium '
                       'and the other D2R additions.\nBuilt from your own D2R install: keep it to yourself.',
        'classes': [dict({'name': 'Warlock', 'base': 'necromancer',
                          'description': 'A wielder of forbidden magic who binds demons to his will.',
                          'skillTabs': ['SkillCategoryWa1', 'SkillCategoryWa2', 'SkillCategoryWa3'],
                          'soundPrefix': 'warlock', 'figure': True},
                         **({'art': {'createScreen': 'data\\global\\ui\\FrontEnd\\warlock\\wk', 'skillIcons': 'Spells\\WaSkillicon',
                                     'skillTree': 'Spells\\skltree_w_back', 'token': 'WK'},
                             # D2R colours his weapon outline by the active hex (engine/patches/0280): the classic art's
                             # three outline colours (ACT1 139, 143, 155) become each hex's band of
                             # FX_T_gradientMap_Eldritch_hexAll_01 (IBLIS_WARLOCK_RENDER/HEX_OUTLINE.md, 2026-11-23)
                             'hexOutline': {'indices': [139, 143, 155], 'hexbane': [63, 81, 85],
                                            'hexsiphon': [146, 216, 161], 'hexpurge': [126, 131, 133]}}
                            if a.token.upper() == 'WK' else {}))],
    }
    manifest['events'] = ['pandemonium']   # D2R's offline Pandemonium portals (engine/patches/0105)
    manifest['d2rMode'] = 'rotw'   # the owner's ruling (2026-12-08): the mod plays as D2R's Reign of the Warlock mode
    # the conveniences' item level and socket display (docs/RESURRECTED.md, R5; engine/patches/0209)
    manifest['showItemLevel'] = True
    manifest['showMaxSockets'] = True
    engine_int_columns(a, plans, renamed, report)   # D2R's number columns the engine keeps (engine/patches/0218)
    belt_defaults(a, plans, report)   # D2R's belts' default columns (engine/patches/0249)
    sound_environ_rows(a, report)   # a terrorized area's music (engine/patches/0253)
    spawn_unique_states(a, plans, report)   # D2R's SpawnUniqueMod as the state it turns on (engine/patches/0230)
    consume_bonuses(a, plans, report)   # monpet.txt's Consume bonuses as monstats.txt columns (engine/patches/0225)
    manifest['lootFilter'] = loot_filter(load, column, a, report)   # D2R's loot filter (engine/patches/0214)
    manifest['chronicle'] = chronicle(load, column, a, report)   # D2R's Chronicle (engine/patches/0215)
    if a.desecrated:
        manifest['terrorZones'] = True   # D2R's Terror Zones work offline (the owner); -noterrorzones turns them off
    if shared_stash:
        manifest['sharedStashPages'] = SHARED_STASH_PAGES   # D2R's shared stash (engine/patches/0113)
    if advanced_stash:
        manifest['advancedStash'] = advanced_stash   # D2R's gem, material and rune tabs (engine/patches/0210)
    close = skill_tree_close(os.path.join(a.out, 'data', 'global', 'ui', 'spells', 'skltree_w_back.dc6'))
    if close and a.token.upper() == 'WK':
        manifest['classes'][0]['skillTreeClose'] = close
        report.append('skill tree    close button squares: ' + ', '.join(close))
    with open(os.path.join(a.out, 'manifest.json'), 'w') as f:
        json.dump(manifest, f, indent=2)
    # the mod's edits of its own added rows by name, not row number, so it loads the same after other mods
    # (tools/mod_fold_rows.py; loaded after iblis-scions, its monstats edits had renamed Scions' monsters)
    from mod_fold_rows import fold
    fold(a.out, a.base, report)
    print('\n'.join(report))
    if renamed:
        print('kept 1.14d names for:', ', '.join(sorted(set(renamed.values()))))


if __name__ == '__main__':
    main()
