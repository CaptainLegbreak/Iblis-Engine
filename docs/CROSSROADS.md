# Crossroads

Crossroads takes Battle.net's place (milestone M6, docs/ROADMAP.md). A player keeps a list of servers, joins one,
and lands in its lobby: chat, friends, and the list of games to browse, create and join. Anyone can run a
server, headless or from the game. The owner's decisions: OD-ENG-25 and Q-31 (IBLIS_ENGINE_OPEN_DECISIONS r2.10,
2026-11-19): Battle.net's buttons and every mention of it are renamed Crossroads; a server is built from
Diablo II's own client side of the protocol; Iblis: Unearthed adds a Guild Hall button to the game browser later.
Recorded 2026-12-07, before code.

## The approach: realms on the server (revised 2026-12-07)

The first plan reused 1.14d's open Battle.net client, with player-hosted games and characters kept on the
player's machine. Running 1.14d's client against the C2 server showed that 1.14d has no open Battle.net any more:
after a logon, character select asks for the realm list and, with none, shows "No Realms are available" and
disconnects (`CHARSEL_InitCharSelectScreen`, Source/D2Launch/Src/CharSel_0042FFE0.cpp); and every Battle.net game
is created and joined through the realm (`WINMAIN_SendMcpCreateGame`, `WINMAIN_SendMcpJoinGame`). The owner's
decision (2026-12-07): **realms on the server**. A Crossroads server keeps its players' characters and runs their
games, as Battle.net's closed realms did; TCP/IP games stay the way to play characters kept on the player's own
machine.

So a Crossroads server is three parts, all written from 1.14d's client side in Iblis Codex and none of
Blizzard's code (the owner asked; the answer stands: no Blizzard server code, leaked or not):

- **The lobby** (built: C2 to C4): accounts, chat, friends, file transfers, and the realm list.
  `SID_QUERYREALMS2` names the server's realm and `SID_LOGONREALMEX` hands the client to it.
- **The realm** (MCP, the client's `D2MCPClient`): the account's characters (list, create, delete, upgrade to the
  expansion), the game list, creating a game, joining one (the realm names the game server and a join token).
- **The game server**: a headless build of the engine's own game code running the games. D2Game already has the
  interface Battle.net's game servers drove (`D2ServerCallbackFunctions`, Source/Include/D2GameServer.h: load,
  save and unlock a character, check a join token, enter, leave, close a game); the game server implements it,
  with characters kept as `.d2s` files in the server's folder, one folder per account.

Rules for the realm part, besides those below:

- **Local characters too** (the owner, 2026-12-07; made an "open" setting the same day). A server chooses whether
  its realm keeps characters or is open: its games play the characters the players keep on their own machines, as
  TCP/IP games do (C11). A local character's `.d2s` is the player's file, so an open realm trusts what the player
  sends; the realm list says which kind a realm is, so players know which realms keep characters out of anyone's
  reach.

- **The server's mods are the realm's.** A realm's games run the server's own profile (E6's lock); a player's
  client needs the same gameplay mods, checked when he joins the realm, and the realm's characters are kept under
  that profile.
- **Characters stay the player's.** A server keeps the characters made on it; a tool exports a character to the
  player as a `.d2s` file (and, later, imports one where the server's rules allow it).

The legal review of a compatible server (the bnetd case, Davidson & Associates v. Jung) stays Q-13's; nothing is
released before it.

## Rules every piece follows

- **Off until it's used.** With every option at its default the game is 1.14d's (CLAUDE.md): the rename and the
  server list replace Battle.net's entry only in the engine's own builds, and TCP/IP games are unchanged. The
  replay cases stay identical after every step.
- **The lobby and realm are their own program.** `crossroads` builds on Windows and Linux with no game files, no
  SDL and none of the game source, and keeps its accounts, friends and characters in its own folder.
- **The game server needs the game.** It is the engine's own game code, headless, and reads the server owner's own
  1.14d MPQs as the game does; nothing of them is ever committed or sent to players.
- **The content lock (E6) applies.** A realm runs one profile; a player's client is checked against it, and told
  which mods differ.
- **One PR per step,** each with "What was checked".

## The pieces, in build order

| # | Piece | What it does | Check |
|---|---|---|---|
| C1 | The plan | This page | The owner's read |
| C2-C4 | The lobby (built) | Accounts, chat, friends, the game list, file transfers | `tests/crossroads/lobby_test.py` (43 checks) |
| C5 | The client: Crossroads (in review, #251) | The server list in place of Battle.net's gateways, the rename, no version check or CD key sent | `tests/crossroads/client_test.sh`; in the game, the server's logon, terms and account screens (done) |
| C6 | The realm list | `SID_QUERYREALMS2` names the realm, `SID_LOGONREALMEX` gives its address and the logon's cookie | In the game: past the logon to an empty character list |
| C7 | The realm: characters (built) | MCP startup, the character list, create, delete, expansion upgrade, logon; the realm keeps each character's select record | In the game: make a character on the server, see it listed again after a restart (done) |
| C8 | The game server (built) | A headless engine program running the realm's games with the server callbacks: characters loaded from and saved to the realm's store, join tokens from the realm | Under Wine, a game created and a character saved (done) |
| C9 | Games through the realm (built) | Create, list and join games; the realm sends the joiner to the game server with a token | Two clients under Wine in one game on a server, each party screen listing the other; both characters saved on the server (done) |
| C10 | Mods on a realm (built) | The server's profile runs the games; a client whose gameplay mods differ is told which, before joining | Two clients, one with other mods: refused, the mods named (done) |
| C11 | Local characters on a realm: open realms (built) | A server setting: an open realm keeps no characters; the players' own (kept on their machines, under their profiles) are listed in character select, and its games take and give saves as TCP/IP games do; the realm list says which kind a realm is | Under Wine: a local character plays on a realm and its save comes back to the player's folder (done) |
| C12 | Across systems | The server on Linux, players on Windows and Linux | Waits on M7's Linux build |

## The game server (C8): its design

1.14d's `Game.exe` still has the slot Battle.net's game server plugged into: its mode table
(`gaModeTable`, Source/Main/Unknown_004059D0.cpp) has an empty entry for the "server" module, chosen with
`-server` (`MAIN_SelectModule`), and in that mode `GameStart` opens no window and starts no sound. Blizzard's
D2Server.dll filled it; Crossroads fills it with the engine's own module (engine/platform/GameServer.cpp), built
from what Iblis Codex shows D2Game asks of it:

- **Start:** the networking as the TCP/IP host starts it (`SERVER_Initialize` on the game port, 4000), the data
  tables as the game loads them, `GAME_InitGameDataTable`, the callbacks (`GAME_SetServerCallbackFunctions`),
  `GAME_Initialize`; then a loop of `GAME_ProcessNetworkMessages` and `GAME_UpdateGamesProgress`, and the link to
  the realm.
- **The link to the realm:** a TCP connection from the game server to the realm (`-crossroads-realm ADDRESS`).
  The realm asks it to create a game (`SrvCreateNewEmptyGame`: name, password, description, difficulty and
  expansion flags, level difference, players) and to expect a player (his character, account and a join token);
  the game server tells the realm when a game closes, when a player leaves, and each character's new select
  record.
- **The callbacks** (`D2ServerCallbackFunctions`): `pfFindPlayerToken` checks a joining client's token against
  what the realm sent; `pfGetDatabaseCharacter` asks the realm for the character's `.d2s` and hands it to
  `SrvRecvDatabaseCharacter`; `pfSaveDatabaseCharacter` sends the realm the new `.d2s`, which the realm writes (to
  a new file, then renamed); `pfEnterGame`, `pfLeaveGame` (with the select record,
  `CLIENTS_FillCharacterPreviewInfo`) and `pfCloseGame` keep the realm's list right. As built, the game server
  keeps nothing: the realm holds every save.
- **The client** joins as 1.14d's does on Battle.net: the realm's `MCP_JOINGAME` reply names the game server and
  the token, and the client logs on to the game port with them (the join packet, 0x68, with its game id and
  token).
- **Mods:** the game server runs the realm's profile (`-profile`), so the realm's games are played with its mods;
  E6's TCP/IP check isn't used on a realm (D2Game skips it when the callbacks are set), so C10 checks a player's
  mods when he logs on to the realm.

## Built so far

- **C2 to C4, the server** (`engine/crossroads/`, built as `crossroads` with the engine or alone:
  `cmake -S engine/crossroads -B build-crossroads && cmake --build build-crossroads`):

      crossroads [--port 6112] [--data FOLDER] [--name "Server name"] [--motd "text"] [--log] [--local]

  - **The connection,** as 1.14d's client makes it (Source/D2BNClient/BnSend.cpp, `BattleConnectFastest`): the
    protocol byte 1, `SID_AUTH_INFO` answered with a ping and logon type 0 (the client's older logons, which it
    still sends), `SID_AUTH_CHECK` accepted with no CD key or version check.
  - **Accounts:** `SID_CREATEACCOUNT2` with Battle.net's name rules (2 to 15 characters, its punctuation, no two
    marks together), `SID_LOGONRESPONSE2` checked against the stored hash with the client's proof. The hash is
    Battle.net's broken SHA-1, checked against the client's own function compiled from Source/
    (`tests/crossroads/hash_check.sh`: 600 inputs, all equal). Accounts and friends are kept in
    `FOLDER/accounts.txt`.
  - **The lobby:** `SID_ENTERCHAT`, the channel list, channels (the first join lands in "Crossroads"), talk,
    whispers (`/w`, `/m`, `/msg`, `/r`), emotes (`/me`), `/join`, `/who`, `/whoami`, `/whois`, `/where`,
    `/users`, `/time`, `/help`, and friends (`/f add`, `remove`, `list` with where each is, `msg`).
  - **Games:** `SID_STARTADVEX3` lists a game under its creator with his address and 1.14d's port 4000 (a name
    in use by another is refused; one game per player); `SID_GETADVLISTEX` lists the games without a password,
    or answers a request for one by name and password with its address (how 1.14d's client finds the host it
    joins), "no such game" or "wrong password"; `SID_NOTIFYJOIN` records who is in which game; a game leaves the
    list when its creator stops it or goes.
  - **File transfers (BNFTP, protocol byte 2):** 1.14d's client fetches the terms of use before an account is
    made (`tos-unicode_USA.txt`, UTF-16). The server serves files by plain name from `FOLDER/files/`, never a
    path, and its own terms when there's no file ("a Crossroads server run by a player, not by Blizzard
    Entertainment"), in UTF-16 when the name says unicode.
  - **The status query** for C5's server list: a connection that sends `CROSSROADS?` and a newline gets one line,
    `CROSSROADS 1<TAB>name<TAB>users<TAB>games<TAB>message of the day`, and is closed.
  - **The content lock (E6) in the game list,** with two messages of Crossroads' own that 1.14d's client never
    sends: `0xA0` (client to server: the lock's token, then its text, one `id version hash` line per gameplay
    mod) is kept with the player and given to the game he lists; `0xA1` (a game's name in; its name, whether
    it's listed, its lock's token and text out) lets the engine's client name the mods that differ before
    joining (C6).
  - Not yet: profiles (`SID_READUSERDATA` answers every key empty), ads, the news beyond the message of the day.
- **C6, the realm list** (`engine/crossroads/Server.cpp`; `--realm NAME`, `--realm-port PORT`, the lobby's
  port + 1 by default):
  - `SID_QUERYREALMS2` lists the server's one realm; `SID_LOGONREALMEX` checks the client's proof (the hash of its
    token, the server's and the hash of "password", which 1.14d's client always sends as the realm password) and
    answers with a one-use cookie, the realm's address and its port in network order (the client turns it round
    with `ntohs`, `BNSEND_SetRealmLogonReply`), and the unique name (the account's: 1.14d asks for the realm
    before it enters chat).
  - The realm's port speaks MCP (the protocol byte 1, a 3-byte header: a 16-bit length and the id).
    `MCP_STARTUP` takes the cookie once (two minutes at most) and answers 0, or "no Battle.net connection"
    (0x0C); `MCP_CHARLIST` and `MCP_CHARLIST2` answer with no characters (C7 keeps them); `MCP_MOTD` gives the
    message of the day.
  - **Checked in the game:** 1.14d's client, after logging on, lists the realm, logs on to it, connects to the
    realm's port and reaches character select with "Current Realm: Crossroads" and an empty list.
- **C7, the realm's characters** (`characters.txt` in the data folder, one a line: name, account, class, flags,
  the select record in hex, made, last played):
  - `MCP_CHARCREATE` (class, the save flags it asks for: hardcore, expansion, ladder; the name): Diablo II's name
    rules (2 to 15 letters, one `-` or `_` not first or last; 0x15), names unique on the realm whatever their case
    (0x14), 18 characters an account. A new character's select record is laid out as the game server's own
    (`CLIENTS_FillCharacterPreviewInfo`): its version, no gear, the class + 1, level 1, the save flags, no guild.
  - `MCP_CHARLIST`, `MCP_CHARLIST2` (the account's characters, last played first, each with its expiry, 90 days
    after it was last played: Crossroads deletes none), `MCP_CHARLOGON` (0x46 for a character not the account's),
    `MCP_CHARDELETE` (with its request id; 0x49), `MCP_CHARUPGRADE` (to the expansion).
  - **Checked in the game:** a Barbarian made on the realm; the client logs on with it and opens the Crossroads
    lobby (the news, the message of the day, "realmbarb, Level 1 Barbarian", Create, Join, Channel, Ladder); after
    the server and the game restart, character select lists it again with its expansion flag.
- **Check:** `python3 tests/crossroads/lobby_test.py PATH_TO_crossroads` runs two scripted clients that send
  what 1.14d's client sends, with a broken SHA-1 written apart from the server's (63 checks: the realm's characters, the realm list and logon, MCP startup, file transfers, accounts and their
  rules, logons, channels, talk, whispers, emotes, friends, games by list and by name, a game's mod lock, a host leaving, accounts
  and friends kept across a restart). It passes with the Linux build and with the Windows build under Wine.

- **C5, first step (the client)** (engine/platform/CrossroadsClient.cpp, engine/patches/0100-crossroads-client.patch):
  - **The server list is the gateway list.** `BNGatewayAccess::Load` builds 1.14d's gateway list from
    `Crossroads.txt` next to the exe (one server a line, `name<TAB>address`, `:port` when it isn't 6112, and
    `current N`), never from Battle.net's registry list, so the main menu's gateway picker shows the player's
    servers. It is written with one server, this computer (`localhost`), when it's missing. Each server's name
    carries its status from the server's query line, short enough for the menu's button: " (3 on, 45ms)" or
    " (offline)", all asked at once
    (at most about 1.5 seconds). The pick is written back to `Crossroads.txt`. `-crossroads ADDRESS` adds a server
    for one run and picks it.
  - **The connection** uses the server's own port; no version archive is fetched and nothing from one is run
    (`BNDOWNLOAD_RunCheckRevision` reports "Iblis Engine"); no CD key data is sent (the key slots are zero).
  - **The rename:** every string the game looks up says Crossroads where it said Battle.net, and Server where it
    said Gateway (any case form),
    replaced once per string (`D2LANG_GetStringFromTblIndex`).
  - **Check so far:** `tests/crossroads/client_test.sh` builds the client code for Windows and runs it under Wine
    against a server: the list's format, three servers (live, dead, unresolved), the current pick read and
    written back, ports, the rename (16 checks). In the game: waits on the build (C6 runs it).
  - Not yet: Add, Edit and Delete in the game (until then the list is edited in `Crossroads.txt` or given with
    `-crossroads`).

- **C8 and C9, the game server and the realm's games** (engine/platform/GameServer.cpp,
  engine/patches/0104-game-server.patch; the realm's side in engine/crossroads/Server.cpp):

      crossroads ... [--link-port PORT] [--link-key KEY]
      Game64.exe -server -crossroads-realm ADDRESS[:PORT] [-crossroads-key KEY] [-crossroads-address ADDRESS]

  - **The game server** is the game's own `-server` module: the patch puts it in `gaModeTable[2]`. It loads the
    archives, strings and tables as the client does, starts the TCP/IP host's server on port 4000 with the
    realm's callbacks, and runs the host's loop (`GAME_RunQServerThread`) with the link between passes. Every game
    it makes gets the "update clients" arena flag (0x04), which the client's own create packet always sets
    (`GAME_UpdateAllClients` asserts it).
  - **The link:** the game server connects to the realm's link port (the realm's port + 1, 6114 by default), from
    this computer only unless the realm has a `--link-key`. The protocol is text: one message a line, fields split
    by tabs, bytes in hex (`HELLO`, `CREATE`/`CREATED`, `EXPECT`, `LOAD`/`DATA`, `SAVE`, `ENTER`, `LEAVE`,
    `CLOSE`). A game server on the realm's computer is given to players at the address they reached the realm
    at; `-crossroads-address` names another.
  - **Saves:** the realm keeps `characters/NAME.d2s` in its data folder. A character never played gets a save
    that is only the header, version 96, with the save flag 0x01 (its class, hardcore, expansion and ladder
    flags). D2Game then makes a new player with the class's starting items, as 1.14d's realms did
    (`PLRSAVE2_CreateNewbiePlayer`). The game's save comes with its size in front (`D2GAME_SAVE_WriteFileOnRealm`);
    the realm keeps the `.d2s` itself and checks its header, name and account. An unchanged save isn't sent
    (`pfUpdate`), as on 1.14d's realms. A ladder character's creation time is given as still ahead, so ladder
    games take it.
  - **MCP:**
    - `MCP_CREATEGAME`: the difficulty from the request; hardcore, expansion and ladder from the character. It is
      answered once the game server has made the game, with the game server's id as the game's token. 0x1E for a
      bad name, 0x1F if the name is taken, 0x20 with no game server, 0x6E for a dead hardcore character.
    - `MCP_JOINGAME`: the token, the game server's address and a hash for the join. The realm sends the game
      server the hash and the character's save token (`EXPECT`); the client sends the hash back in its join
      packet (0x68) and `pfFindPlayerToken` checks it. Refused: 0x29 wrong password, 0x2A no such game, 0x2B
      full, 0x6E dead hardcore, 0x71 hardcore mismatch, 0x78/0x79 expansion or classic, 0x7D ladder.
    - `MCP_GAMELIST`: one answer a game the character may join, ended by status -2 (the client then shows the
      list).
    - `MCP_GAMEINFO`: uptime, most players, each player's name, class and level.
    - A character just made is the one played; the client sends no `MCP_CHARLOGON` after `MCP_CHARCREATE`.
  - **Checked in the game under Wine:**
    - A realm character creates a game on the realm. The game server makes it and loads his new save, and he
      starts in the Rogue Encampment with his class's kit.
    - Save & Exit stores his save on the realm (980 bytes) with his select record, and his next game loads it.
    - A second client lists the game with its player count and opens its game info (the player in it, his level
      and class). It joins, and each party screen lists the other. On leaving, both characters' saves are on the
      realm.
    - This needed four x64 fixes in the port (Iblis-64 #65, merged here in #286), all in code only Battle.net's
      screens and joins reach: the chat screens' button callbacks, their control index, the MCP reply record,
      the message queue's header size and the ignore list's link offsets.
  - **Check:** `tests/crossroads/lobby_test.py` also runs a scripted game server on the link (85 checks in all):
    create with and without a game server, names taken, the list, joins refused and given, the `EXPECT` sent,
    a new character's save and its checksum, another account's character refused, a save stored and loaded back,
    the select record from `LEAVE`, a closed game off the list, the new character played without a logon, and the
    save kept across a restart.

- **C10, mods on a realm** (engine/patches/0105-realm-mod-lock.patch; engine/platform/Mods.cpp; the realm and
  the game server):
  - **The game server's lock:** the game server runs under its own `-profile`, and its `HELLO` carries its
    multiplayer lock (E6): the token and one `id version hash` line per gameplay mod. Every game server of a realm
    runs the same gameplay mods; one with other mods is refused.
  - **The client's lock:** the engine's client adds its lock to `MCP_STARTUP`, after the unique name: the token,
    then the lines. Only Crossroads servers are reached, and they read it. The realm answers with its game
    servers' lines after the result (1.14d reads the result only), and the client keeps them.
  - **Refused before joining:** a client whose lock differs gets 0x30, Crossroads' own code, from
    `MCP_CREATEGAME` and `MCP_JOINGAME`. The engine's client shows it with the mods named. For each mod, it says
    "Missing: id version", "id: the realm's is X, yours Y" ("(other files)" when only the files differ), or "Not
    on the realm: id version". The game list still shows the realm's games.
  - **The game server checks too:** on a realm, D2Game's join (0x68) still runs the lock check
    (`IBLIS_ModLockCheck`), which E6's TCP/IP check skipped on a realm. A client that got past the realm is told
    "the gameplay mods differ" in the game's own loading screen.
  - 1.14d's rule holds: 1.14d's join constant (no profile) and the engine's "no gameplay mods" token are the same
    lock.
  - **Check:** `tests/crossroads/lobby_test.py`, 7 more checks (92 in all):
    - a game server with mods taken, and a second with other mods refused;
    - a client without the realm's mods refused (0x30) at create and at join;
    - a client with them gets the realm's lines back after the startup result, and makes his game.
  - **In the game under Wine:** the game server runs under `-profile lock`, with one gameplay mod (`lock-test`).
    - A client without the mod is refused at Create, and at Join of a game listed on the realm. Both times it
      shows "This realm's games run other gameplay mods than yours. Missing: lock-test 0.1.0."
    - A client with the same profile creates its game and plays in it; the game server's own check lets it in.

- **C11, open realms: the players' own characters** (engine/patches/0111-open-realm.patch;
  engine/platform/Mods.cpp, GameServer.cpp; the realm):

      crossroads ... [--characters realm|open] [--realm-description TEXT]

  - **The setting:** `realm` (the default) keeps characters on the server, as C7 to C9 do. `open` keeps none: the
    players play their own characters, kept on their computers, like Battle.net's old open games. The realm list's
    description says which ("Open: your own characters, kept on your computer"), unless `--realm-description`
    names its own.
  - **Character select:** the realm's `MCP_STARTUP` answer says, after the lock, whether it is open (a byte, 1).
    On an open realm the engine's client lists the characters of its save folder (the profile's under
    `-profile`), each in a Crossroads message of its own (0x50: the name, the size, its save's 0x14F-byte header),
    at most 18, before the character list is asked for. The realm lists them back with their class, level and
    flags, and lets the player log on, create and join with them. A name another player listed is refused, and an
    open realm makes no characters (they're made in single player or a TCP/IP game).
  - **In the game:** the game server is told the realm is open (`WELCOME open`) and makes its games as a TCP/IP
    game's kind (`nGameType` 1). The joining client sends its `.d2s` to the game server as to a TCP/IP host
    (`MSG_UploadSaveFile`, now also for an open realm's games), the game server lets it go on without asking the
    realm, and the game sends every save back to the client, which writes it to the save folder (1.14d's own
    TCP/IP path: `PLRSAVE_SaveToClient`, `GAME_SaveCharFile`). The realm never holds a save. Leaving the game, the
    client waits for its save as a TCP/IP joiner does (`INV_SendLeaveGame`): 1.14d's Battle.net client stops
    listening as it sends its leave, which would drop all but the first part of the save.
  - **Trust:** a player's own `.d2s` can be edited on his machine, as in any TCP/IP game; an open realm trusts its
    players (that is its host's choice).
  - **Check:** `tests/crossroads/lobby_test.py` runs a second server, open (16 checks, 108 in all): the realm list
    and the startup answer say so, no character is made, his own character is listed with its header's class and
    level, junk and another player's same name are refused, the game server is told the realm is open, the game is
    made with the save's flags, the realm gives no save and keeps none. Under Wine, in a game: a local level 1
    character (a 335-byte save) is listed, joins an open realm's game and spawns; after Save & Exit its save
    comes back in four parts and is written to its folder (980 bytes), and the client is back in the lobby.

- **The game server on Linux** (docs/LINUX.md, L5; `engine/linux.sh`): `tools/linux_build.sh` builds the engine's
  game with its mods, Crossroads client and game server code. Its `Game -server -crossroads-realm ADDRESS` runs
  headless and natively on Linux.
  - The engine's own code builds for both: on Linux, the game's wide text is held in `char16_t` strings
    (engine/platform/WideText.h), as the C++ library's `std::wstring` is 4-byte there. The game server's log goes
    through the Win32 file calls, which take its Windows path on Linux too.
  - **Checked:** a realm (`crossroads`) and the Linux game server, with two Windows clients (the x64 build under
    Wine). One client created a game on the realm, and the other joined it from the game list. Each saw the other
    in the Rogue Encampment; both saved and left, the server sent both saves to the realm, and the game closed. The
    14 replay cases stay identical against stock 1.14d, natively on Linux and on Windows.
  - **With the Linux client** (docs/LINUX.md, L6): the engine's own client, native on Linux under X11, logged on
    to the realm as realmbarb and created a game on the Linux game server. A Windows client (Wine) joined it as
    realmsorc. Each saw the other walk in the Rogue Encampment, both saved and left, and the game closed.

## What the server is not

- Not Blizzard's: no CD key or product checks against Blizzard, no ladder or realm, no warden, no Blizzard
  addresses. A player can't reach Blizzard's Battle.net from the engine (TCP/IP games still work as 1.14d).

## Open, for the owner

- **Importing characters.** The owner asked for local characters on a realm (2026-12-07): C11's open realms
  play them, kept on the players' computers. Still open: whether a player's own character may become a realm character for
  good (an import), and under which rules.

- **Accounts.** The plan keeps 1.14d's login screens: each server has its own accounts (a name and password, kept
  by the server, checked with SRP). The other choice is no accounts at all (a name per session), which would mean
  changing the client's screens.
- **Ladder.** Open Battle.net had no ladder; Crossroads games are non-ladder unless a later step adds a server rule.
