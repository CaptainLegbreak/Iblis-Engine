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
