# The game server's security fixes (F5)

docs/ARCHITECTURE.md's F5 sorts 1.14d's bugs into two kinds. **Gameplay bugs stay**: they are part of playing like
1.14d. **Security bugs** get a server-side fix behind one setting. These are what a client can do to the server or
to other players: a crash it can trigger, duplication, the server trusting what it sends.

| Setting | Effect |
|---|---|
| (default) | The fixes are on wherever the server takes packets from the network: a TCP/IP game's host, or a Crossroads game server (`Game -server`). They are off in single player, so it and the replay cases stay 1.14d's. |
| `-securityfixes` | On everywhere, single player too |
| `-nosecurityfixes` | Off everywhere: 1.14d's server as it was |

The flags can also be in `IblisEngine.ini`. `engine/platform/Security.cpp` reads them (`IBLIS_SecurityFixes`). A
fix asks with D2Net's `NET_IsLocalConnection()`, which is true in single player.

## The fixes

| # | What a client could do | The fix | Patch |
|---|---|---|---|
| S1 | **Crash the server with one party packet.** 0x5D (squelch, hostile) and 0x5E (invite, accept, leave) let a command through up to 10, one past the last of the party command table's 10 entries. The server then called whatever pointer follows the table, with the sender and a player of the game. Here, a monster's death routine ran on the player and crashed in its free. | A command outside 0-9 is refused (0x5D drops the client, as for a command above 10) | engine/patches/0118-security-party-command.patch |
| S2 | **Halt the server, or write past a buffer, with a save file's parts.** 0x6C sends a character's save in parts, each saying the whole file's size. A size of 8 KB or more halted the server (`D2_ASSERT` in `CCMD_ProcessClientSystemMessage`). The buffer is allocated for the first part's size, so a later part saying a bigger size wrote past its end. A part going past its own size halted the server too (`CLIENTS_AttachSaveFile`). | A part saying 8 KB or more is ignored. The buffer holds the largest file a part may announce (8 KB), and a part going past its file's size is refused. | engine/patches/0119-security-save-parts.patch |

## Finding them: the packet fuzzer

`tools/fuzz/server_fuzz.cpp` is built with the Linux build (`engine/linux.sh` adds it to `TOOLS`; it comes out as
`fuzz_server`). It makes a server game as the replay cases do, has a player of each class in turn join it, and
spawns monsters beside the player. It then sends the packets a client may send:

- **In-game packets** (0x01-0x65), at the lengths D2Net lets through, to `D2GAME_PACKET_Handler`, with the game's
  frames run between them;
- **System packets** a joined client sends: 0x6B, 0x6C, 0x6D and 0x70.

Their fields are drawn from what the server's code looks at:

- the GUIDs of the player, its items and the monsters;
- unit types, positions near the player, skills and table rows;
- edge values.

A crash, an assertion or a halt is reported with the seed and the last 64 packets, and `--replay FILE` sends them
again. The fixes are on in the fuzzer, as online; `--stock` runs 1.14d's server.

```
fuzz_server --mpq PATH... [--seed N] [--packets N] [--only 0xNN] [--log FILE] [--replay FILE] [--stock] [--verbose]
```

Each fix is checked both ways. With `--stock` the fuzzer finds the bug; with the fixes on, the same packets are
handled and the fuzzer runs on. The replay cases stay identical against stock 1.14d, as single player has the
fixes off.
