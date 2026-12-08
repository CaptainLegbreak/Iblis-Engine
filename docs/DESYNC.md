# Desync detection (F2)

docs/ARCHITECTURE.md's F2: the server's game state and what each client holds of it are compared, and a difference
is reported where it happens. It has two parts.

## In the replays: the `state` case

Iblis-64's replay case `state` (docs/REPLAY.md there) runs a server game for 500 ticks: two players at the Blood
Moor's entrance, six monsters, attacks, Fire Bolts, walking and running. After every tick it hashes every unit of
the game: class, GUID, mode, position, random seed, animation frame, owner, flags, base and full stats, item data.
A unit's line is printed when it appears, changes or goes, and each tick's line holds the game's seed and the hash
of every unit. Run against stock 1.14d (the oracle), the first line that differs names the tick and the unit where
a build's game state left 1.14d's: a port bug, a platform's arithmetic, a mod or engine change that touches the
game. It is identical on the 32-bit port, on x64 Windows and on Linux.

## Online: the checkpoints

1.14d's client is not a copy of the server's game. It is told about the world, predicts its own movement, and
regenerates life and mana between updates, so the two can't be hashed whole and compared each tick. What a client
does hold exactly is its own player as the server has told it: its stats and the place of every item it owns. A
difference there is a real desync: an item the client shows where the server has none, gold the server doesn't
count, a duplicated or lost item.

Every 5 seconds (125 frames), after the frame's updates have gone to the clients, an engine game server sends each
engine client (and, with `-desynccheck`, single player's own client) a **checkpoint** (packet 0x2D, unused in 1.14d): the game frame and hashes of

- **the stats** the server sends a client of its player: strength, energy, dexterity, vitality, stat points, skill
  points, level, experience, gold and stashed gold (base values);
- **the items** it owns: each item's GUID, class, mode, inventory page, body location and position, in the
  inventory's own order (equipment, belt, inventory, stash, cube), then the cursor's item; and their count.

Packets reach a client in the order they were sent, and the stat and item packets are applied on arrival, so when
a checkpoint arrives the client has applied everything the server sent before it. The client hashes its own player
the same way (one header, `Include/IblisDesync.h`, does it for both, from the same D2Common calls) and compares.

On a difference:

- the client appends a line to `IblisDesync.txt` beside its exe, with the server's hashes, its own, and its own
  values (each stat; each item's GUID:class, mode, page, body location and position);
- it sends a **report** (packet 0x64, unused in 1.14d) with its hashes;
- the server appends a line to its own `IblisDesync.txt` naming the client, with the values it hashed for that
  checkpoint. Comparing the two lines shows which stat or item differs. A report from a client the server sent no checkpoint is ignored.

At most 200 lines are written a run on each side.

### Who takes part

An engine client marks itself in the join packet's product constant (`nKey1`), which 1.14d's server never reads
(it sends `IBL` and a version, `0x49424C01`, in place of 1.14d's `0xED5DCC50`). The server sends checkpoints only
to clients that marked themselves, and a client only reports after receiving a checkpoint, which only an engine
server sends. So 1.14d's clients and hosts never see either packet: a 1.14d client on an engine host, or an engine
client on a 1.14d host, plays as 1.14d.

| Setting | Effect |
|---|---|
| (default) | The server sends checkpoints where it takes packets from the network: a TCP/IP game's host, a Crossroads game server. Off in single player, so it and the replays stay 1.14d's. Clients mark themselves |
| `-desynccheck` | On everywhere, single player too |
| `-nodesynccheck` | Off: the client sends 1.14d's join packet, and the server sends no checkpoints |

The flags can also be in `IblisEngine.ini` (engine/platform/Desync.cpp).

### Not covered

- Other units (monsters, other players, missiles): the client shows them as the server last told it, moved by its
  own prediction, so their positions differ from the server's by design.
- Life, mana and stamina, which the client regenerates itself.
- A merged-table hash for mods (docs/MODDING.md): the multiplayer lock already makes equal tables; a hash in the
  checkpoint is a possible later step.
