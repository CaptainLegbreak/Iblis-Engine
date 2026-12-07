# Crossroads

Crossroads takes Battle.net's place (milestone M6, docs/ROADMAP.md). A player keeps a list of servers, joins one,
and lands in its lobby: chat, friends, and the list of games to browse, create and join. Anyone can run a
server, headless or from the game. The owner's decisions: OD-ENG-25 and Q-31 (IBLIS_ENGINE_OPEN_DECISIONS r2.10,
2026-11-19): Battle.net's buttons and every mention of it are renamed Crossroads; a server is built from
Diablo II's own client side of the protocol; Iblis: Unearthed adds a Guild Hall button to the game browser later.
Recorded 2026-12-07, before code.

## The approach: 1.14d's open Battle.net client, and a server of our own

1.14d still has the whole client of open Battle.net, where characters are kept on the player's own machine, the
game's creator hosts it, and the Battle.net server only runs the chat and the game list:

- the gateway list and the connection (D2BNClient, `BNetGW.cpp`), the login and account screens, SRP logins (SRP);
- chat, channels, whispers, friends, the game list and game creation (D2Multi, `ChatDlg.cpp`, `ComCallback.cpp`);
- open characters on the character screen, and joining a game by the host's address once the server names it.

So the client is kept as 1.14d has it, renamed, and Crossroads is mostly a server: a lobby server that answers that
client. It is written from the client's side of the protocol in Iblis Codex and the public protocol notes
(BNETDocs). It contains no Blizzard code and never stands in for Blizzard's service: it answers to no Blizzard
address, the renamed client never contacts one, and the server says it is Crossroads (OD-SEC-03). The legal review
of a compatible server (the bnetd case, Davidson & Associates v. Jung) is Q-13's; nothing is released before it.

Closed realms (server-side characters, the realm and the game servers) aren't part of it: Crossroads games are
hosted by a player, like TCP/IP games, so the engine's own game code is the game server.

## Rules every piece follows

- **Off until it's used.** With every option at its default the game is 1.14d's (CLAUDE.md): the rename and the
  server list replace Battle.net's entry only in the engine's own builds, and TCP/IP games are unchanged. The
  replay cases stay identical after every step.
- **The server is its own program.** `crossroads` builds on Windows and Linux with no game files, no SDL and none
  of the game source; the game can also start it in-process ("Host a server"). It keeps its accounts and friends
  in its own folder.
- **The content lock (E6) applies.** A game's creator lists it with its lock; the game list shows each game's mods
  and greys out the games a player can't join, naming the mods that differ: this is where E6 names them.
- **One PR per step,** each with "What was checked".

## The pieces, in build order

| # | Piece | What it does | Check |
|---|---|---|---|
| C1 | The plan | This page | The owner's read |
| C2 | The lobby server, protocol core | `engine/crossroads/`: a portable C++ server answering the client's connection (protocol byte, version and key checks answered as accepted, as an open server needs no CD key), accounts (create, log in with SRP as the client does, change password), channels and chat, whispers, emotes, the channel list | A scripted client (`tests/crossroads/`) makes an account, logs in, enters a channel and chats with a second; runs on Linux with no game files |
| C3 | Games | Game creation (name, password, difficulty, the creator's address), the game list, joining (the server tells the joiner the host's address), a game leaving the list when it ends or fills | The scripted client lists, creates and joins; the list follows the games |
| C4 | Friends and the rest of the lobby | The friends list and its status (in chat, in a game), the profile, the news screen and ad requests answered with the server's own text or none | The scripted client adds a friend and sees him move from chat to a game |
| C5 | The client: Crossroads | Battle.net's buttons, titles and messages renamed Crossroads; the gateway list replaced by the player's server list (`Crossroads.txt` next to the exe: name and address), with Add, Edit and Delete, and each server's name, status, ping and player count from a small status query the server answers | In the game under Wine: a server added by address stays in the list with its status and ping, is edited and deleted; Battle.net's name appears nowhere |
| C6 | Playing on a server | An open character joins a server: login or a new account, the lobby, chat with a second player, create a game, the second joins it and they play; the content lock in the game list (C2's games carry the lock; a game with other mods is greyed out with the mods named) | Two games under Wine (`tools/x64_pair.py`) and a server on Linux: both in one game in the Rogue Encampment, chat in the lobby before; a different mod set greyed out with its mods named; all 14 replay cases identical |
| C7 | Hosting from the game | "Host a server" in the Crossroads menu starts the server in the game's process and adds it to the list as this machine | Under Wine: hosting, a second game joins that server and plays |
| C8 | Across systems | The roadmap's check: a server on Linux, players on Windows and Linux, a scripted session with no desync | Waits on M7's Linux build of the game |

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
  - **The status query** for C5's server list: a connection that sends `CROSSROADS?` and a newline gets one line,
    `CROSSROADS 1<TAB>name<TAB>users<TAB>games<TAB>message of the day`, and is closed.
  - **The content lock (E6) in the game list,** with two messages of Crossroads' own that 1.14d's client never
    sends: `0xA0` (client to server: the lock's token, then its text, one `id version hash` line per gameplay
    mod) is kept with the player and given to the game he lists; `0xA1` (a game's name in; its name, whether
    it's listed, its lock's token and text out) lets the engine's client name the mods that differ before
    joining (C6).
  - Not yet: profiles (`SID_READUSERDATA` answers every key empty), ads, the news beyond the message of the day.
- **Check:** `python3 tests/crossroads/lobby_test.py PATH_TO_crossroads` runs two scripted clients that send
  what 1.14d's client sends, with a broken SHA-1 written apart from the server's (39 checks: accounts and their
  rules, logons, channels, talk, whispers, emotes, friends, games by list and by name, a game's mod lock, a host leaving, accounts
  and friends kept across a restart). It passes with the Linux build and with the Windows build under Wine.

- **C5, first step (the client)** (engine/platform/CrossroadsClient.cpp, engine/patches/0095-crossroads-client.patch):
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

## What the server is not

- Not Blizzard's: no CD key or product checks against Blizzard, no ladder or realm, no warden, no Blizzard
  addresses. A player can't reach Blizzard's Battle.net from the engine (TCP/IP games still work as 1.14d).
- Not a game server: it never runs the game. The game's creator hosts it, so a player hosting a game needs the
  game's port (4000, 1.14d's) reachable by the others, as for TCP/IP. A server that relays games is a later
  question, not part of M6.

## Open, for the owner

- **Accounts.** The plan keeps 1.14d's login screens: each server has its own accounts (a name and password, kept
  by the server, checked with SRP). The other choice is no accounts at all (a name per session), which would mean
  changing the client's screens.
- **Ladder.** Open Battle.net had no ladder; Crossroads games are non-ladder unless a later step adds a server rule.
