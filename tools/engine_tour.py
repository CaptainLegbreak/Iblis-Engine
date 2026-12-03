#!/usr/bin/env python3
"""A scripted tour of the game's screens at 1920x1080 under Wine (docs/ENGINE_TOUR.md).

    python3 tools/engine_tour.py GAMEDIR [OUTDIR]

GAMEDIR holds the player's own 1.14d MPQs and at least two characters in the second slot's place (nothing from it
is committed); build/Game.exe is copied in as Game64.exe. The game runs with `-sdl -seed 1234` on a fresh Xvfb
display (:91, 1920x1080), so the window is fullscreen and Rogue Encampment's layout is the same every run. Every
step's screenshot goes to OUTDIR (default /tmp/engine_tour), with a contact sheet (tour.png). The report lists
the faults in the Wine log and the IblisCrash.txt entries of the run; it fails if the game faulted or exited early.
Needs Xvfb, python-xlib and ImageMagick.
"""
import os, re, shutil, subprocess, sys, time
from Xlib import X, XK, display
from Xlib.ext import xtest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAMEDIR = sys.argv[1]
OUT = sys.argv[2] if len(sys.argv) > 2 else '/tmp/engine_tour'
DPY = ':91'
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith('.png'):
        os.remove(os.path.join(OUT, f))
shutil.copy(os.path.join(ROOT, 'build', 'Game.exe'), os.path.join(GAMEDIR, 'Game64.exe'))
crashlog = os.path.join(GAMEDIR, 'IblisCrash.txt')
if os.path.exists(crashlog):
    os.remove(crashlog)

subprocess.run(['pkill', '-f', 'Xvfb %s ' % DPY])
time.sleep(1)
xvfb = subprocess.Popen(['Xvfb', DPY, '-screen', '0', '1920x1080x24'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(2)
env = dict(os.environ, DISPLAY=DPY, WINEDEBUG='-all,+seh')
log = open(os.path.join(OUT, 'wine.log'), 'w')
game = subprocess.Popen(['wine', 'Game64.exe', '-sdl', '-seed', '1234'], cwd=GAMEDIR, env=env, stdout=log, stderr=subprocess.STDOUT)
d = display.Display(DPY)
shots = []

def alive():
    return game.poll() is None

def wait(s):
    time.sleep(s)

def key(name):
    c = d.keysym_to_keycode(XK.string_to_keysym(name))
    xtest.fake_input(d, X.KeyPress, c); d.sync(); time.sleep(0.08)
    xtest.fake_input(d, X.KeyRelease, c); d.sync(); time.sleep(0.25)

def click(x, y):
    xtest.fake_input(d, X.MotionNotify, x=x, y=y); d.sync(); time.sleep(0.3)
    xtest.fake_input(d, X.ButtonPress, 1); d.sync(); time.sleep(0.12)
    xtest.fake_input(d, X.ButtonRelease, 1); d.sync(); time.sleep(0.3)

def move(x, y):
    xtest.fake_input(d, X.MotionNotify, x=x, y=y); d.sync(); time.sleep(0.3)

def shot(name):
    if not alive():
        return
    p = os.path.join(OUT, '%02d_%s.png' % (len(shots), name))
    subprocess.run(['import', '-window', 'root', p], env=env)
    shots.append(p)

# (step name, actions). Coordinates are for the fullscreen 1920x1080 window and seed 1234.
tour = [
    ('menu', lambda: wait(40)),
    ('char_select', lambda: (click(960, 553), wait(6))),
    ('class_screen', lambda: (click(450, 896), wait(6))),
    ('back_to_select', lambda: (key('Escape'), wait(4))),
    ('town', lambda: (click(1000, 220), wait(1), click(1482, 998), wait(30))),
    ('inventory', lambda: (key('i'), wait(1))),
    ('inventory_character', lambda: (key('c'), wait(1))),
    ('character_skilltree', lambda: (key('i'), key('t'), wait(1))),
    ('skilltree_only', lambda: (key('c'), wait(1))),
    ('quests', lambda: (key('t'), key('q'), wait(1))),
    ('party', lambda: (key('q'), key('p'), wait(1))),
    ('help', lambda: (key('p'), key('h'), wait(1))),
    ('automap', lambda: (key('h'), key('Tab'), wait(1))),
    ('automap_inventory', lambda: (key('i'), wait(1))),
    ('message_log', lambda: (key('i'), key('Tab'), key('m'), wait(1))),
    ('skill_select', lambda: (key('m'), key('s'), wait(1))),
    ('stash', lambda: (key('s'), click(828, 462), wait(4))),
    ('stash_item_held', lambda: (click(1890, 628), wait(1), move(120, 400), wait(1))),
    ('stash_item_placed', lambda: (click(122, 402), wait(1), move(1300, 900), wait(1))),
    ('stash_item_back', lambda: (click(122, 402), wait(1), click(1890, 628), wait(1))),
    ('esc_menu', lambda: (key('Escape'), wait(1), key('Escape'), wait(1))),
    ('saved_and_exited', lambda: (click(960, 497), wait(10))),
]

for name, act in tour:
    if not alive():
        print('game exited before step', name)
        break
    act()
    shot(name)

ok = alive()
subprocess.run(['pkill', '-f', 'Game64.exe'])
time.sleep(2)
xvfb.terminate()
log.close()

faults = [l.strip() for l in open(os.path.join(OUT, 'wine.log'), errors='replace')
          if ('dispatch_exception code=c' in l or 'handle_syscall_fault code=c' in l)]
entries = []
if os.path.exists(crashlog):
    entries = [l.rstrip() for l in open(crashlog, errors='replace') if re.match(r'^\d{4}-', l)]
if shots:
    subprocess.run(['montage'] + shots + ['-tile', '4x', '-geometry', '480x270+3+3', '-title', 'engine tour',
                                          os.path.join(OUT, 'tour.png')])
print('%d of %d steps, %s' % (len(shots), len(tour), 'game ran to the end' if ok else 'GAME EXITED EARLY'))
print('faults in the Wine log: %d' % len(faults))
for f in faults[:10]:
    print('  ' + f)
print('IblisCrash.txt entries: %d' % len(entries))
for e in entries[:10]:
    print('  ' + e)
print('screenshots and tour.png in', OUT)
sys.exit(0 if ok and len(shots) == len(tour) and not faults else 1)
