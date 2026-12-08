#!/usr/bin/env python3
"""Crossroads' C2 to C4 checks (docs/CROSSROADS.md): two scripted clients speak 1.14d's client protocol to a
crossroads server started on a free local port. No game files.

    python3 tests/crossroads/lobby_test.py SERVER_EXE

Each client sends what 1.14d's client sends (Source/D2BNClient/BnSend.cpp): the protocol byte, SID_AUTH_INFO,
SID_AUTH_CHECK, SID_CREATEACCOUNT2, SID_LOGONRESPONSE2 with the broken SHA-1 proof, SID_ENTERCHAT,
SID_JOINCHANNEL, chat, whispers, friends, SID_STARTADVEX3 and SID_GETADVLISTEX. The broken SHA-1 here is written
apart from the server's, so the logon checks both.
"""
import os, socket, struct, subprocess, sys, tempfile, time


def rol(n, s):
    s &= 31
    return ((n << s) | (n >> (32 - s))) & 0xFFFFFFFF if s else n


def broken_sha1(data):
    h = [0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0]
    for at in range(0, len(data), 64):
        block = data[:min(64, len(data) - at)].ljust(64, b"\0")   # as the client: always from the start
        w = list(struct.unpack("<16I", block)) + [0] * 64
        for i in range(16, 80):
            w[i] = rol(1, w[i - 3] ^ w[i - 8] ^ w[i - 16] ^ w[i - 14])
        a, b, c, d, e = h
        for n in range(80):
            if n < 20:
                f, k = (~b & d) | (c & b), 0x5A827999
            elif n < 40:
                f, k = d ^ c ^ b, 0x6ED9EBA1
            elif n < 60:
                f, k = ((c | b) & d) | (c & b), 0x8F1BBCDC
            else:
                f, k = d ^ c ^ b, 0xCA62C1D6
            t = (rol(a, 5) + (f & 0xFFFFFFFF) + w[n] + e + k) & 0xFFFFFFFF
            a, b, c, d, e = t, a, rol(b, 30), c, d
        h = [(x + y) & 0xFFFFFFFF for x, y in zip(h, (a, b, c, d, e))]
    return struct.pack("<5I", *h)


def cstr(s):
    return s.encode() + b"\0"


class Client:
    def __init__(self, port, name):
        self.name = name
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=5)
        self.sock.sendall(b"\x01")
        self.buf = b""
        self.token = 0

    def send(self, mid, body=b""):
        self.sock.sendall(struct.pack("<BBH", 0xFF, mid, len(body) + 4) + body)

    def recv(self, want, timeout=5.0):
        """The body of the next message `want`, answering pings; other messages are kept in self.seen."""
        end = time.time() + timeout
        while time.time() < end:
            while len(self.buf) >= 4:
                _, mid, n = struct.unpack("<BBH", self.buf[:4])
                if len(self.buf) < n:
                    break
                body, self.buf = self.buf[4:n], self.buf[n:]
                if mid == 0x25:
                    self.send(0x25, body)
                if mid == want:
                    return body
                if mid == 0x0F:
                    self.events.append(self.parse_event(body))
            self.sock.settimeout(max(0.05, end - time.time()))
            try:
                data = self.sock.recv(4096)
            except socket.timeout:
                continue
            if not data:
                raise RuntimeError(self.name + ": the server closed the connection")
            self.buf += data
        raise RuntimeError("%s: no message 0x%02X" % (self.name, want))

    events = None

    @staticmethod
    def parse_event(body):
        eid, flags, ping = struct.unpack("<3I", body[:12])
        rest = body[24:].split(b"\0")
        return (eid, rest[0].decode(), rest[1].decode())

    def wait_event(self, eid, text=None, user=None, timeout=5.0):
        end = time.time() + timeout
        while time.time() < end:
            for i, ev in enumerate(self.events):
                if ev[0] == eid and (text is None or text in ev[2]) and (user is None or ev[1] == user):
                    del self.events[: i + 1]
                    return ev
            try:
                self.events.append(self.parse_event(self.recv(0x0F, max(0.05, end - time.time()))))
            except RuntimeError:
                pass
        raise RuntimeError("%s: no chat event 0x%02X %r (have %r)" % (self.name, eid, text, self.events))

    def connect(self):
        self.events = []
        self.send(0x50, struct.pack("<9I", 0, 0x49583836, 0x44325850, 0xE, 0, 0x0100007F, 480, 0x409, 0x409) + cstr("USA") + cstr("United States"))
        info = self.recv(0x50)
        logon_type, self.token = struct.unpack("<2I", info[:8])
        check(logon_type == 0, "logon type 0 (SID_LOGONRESPONSE2)")
        self.send(0x51, struct.pack("<5I", 1234, 0, 0, 0, 0) + cstr("Game.exe") + cstr(""))
        check(struct.unpack("<I", self.recv(0x51)[:4])[0] == 0, "SID_AUTH_CHECK accepted")

    def create(self, account, password):
        self.send(0x3D, broken_sha1(password.lower().encode()) + cstr(account))
        return struct.unpack("<I", self.recv(0x3D)[:4])[0]

    def logon(self, account, password):
        client_token = 0x1234ABCD
        proof = broken_sha1(struct.pack("<2I", client_token, self.token) + broken_sha1(password.lower().encode()))
        self.send(0x3A, struct.pack("<2I", client_token, self.token) + proof + cstr(account))
        return struct.unpack("<I", self.recv(0x3A)[:4])[0]

    def enter_chat(self):
        self.send(0x0A, cstr("") + cstr(""))
        return self.recv(0x0A).split(b"\0")[0].decode()

    def say(self, text):
        self.send(0x0E, cstr(text))

    def games(self, name="", password=""):
        self.send(0x09, struct.pack("<HHIII", 0, 0, 0, 0, 20) + cstr(name) + cstr(password) + cstr(""))
        body = self.recv(0x09)
        count = struct.unpack("<I", body[:4])[0]
        if not count:
            return [], struct.unpack("<I", body[4:8])[0]
        out, at = [], 4
        for _ in range(count):
            gtype, sub, lang, fam = struct.unpack("<HHIH", body[at:at + 10])
            port = struct.unpack(">H", body[at + 10:at + 12])[0]
            addr = socket.inet_ntoa(body[at + 12:at + 16])
            status, elapsed = struct.unpack("<2I", body[at + 24:at + 32])
            strs = body[at + 32:].split(b"\0", 3)
            out.append({"name": strs[0].decode(), "password": strs[1].decode(), "stat": strs[2].decode(), "addr": addr, "port": port})
            at += 32 + len(strs[0]) + len(strs[1]) + len(strs[2]) + 3
        return out, 0

    def create_game(self, name, password=""):
        self.send(0x1C, struct.pack("<2IHH2I", 0, 0, 0, 0, 0, 0) + cstr(name) + cstr(password) + cstr(",,,"))
        return struct.unpack("<I", self.recv(0x1C)[:4])[0]


passed = 0


def save_checksum(data):
    n = 0
    for i, b in enumerate(data):
        n = ((n << 1) + (0 if 12 <= i < 16 else b) + (n >> 31)) & 0xFFFFFFFF
    return n


class Link:
    """A game server's side of the realm's link (C8, engine/platform/GameServer.cpp): lines of tab-separated fields."""
    def __init__(self, port):
        self.s = socket.create_connection(("127.0.0.1", port), timeout=5)
        self.buf = b""

    def send(self, *fields):
        self.s.sendall(("\t".join(str(f) for f in fields) + "\n").encode())

    def recv(self):
        while b"\n" not in self.buf:
            chunk = self.s.recv(65536)
            if not chunk:
                return None
            self.buf += chunk
        line, self.buf = self.buf.split(b"\n", 1)
        return line.decode().split("\t")


def realm_games(m, mcp_send, mcp_recv, link_port, data):
    """C8: games on the realm, with a scripted game server on the link; the MCP client is logged on as Realmbarb."""
    def create(req, name, password="", desc="", diff=0):
        mcp_send(m, 0x03, struct.pack("<HIBBB", req, diff, 1, 0xFF, 4) + cstr(name) + cstr(password) + cstr(desc))
    create(1, "Cow Run")
    check(mcp_recv(m) == (0x03, struct.pack("<HII", 1, 0, 0x20)), "MCP_CREATEGAME with no game server: servers down")
    g = Link(link_port)
    g.send("HELLO", "", "", "1")
    check(g.recv() == ["WELCOME"], "a game server on this computer is taken")
    create(2, "Cow Run", "", "moo", 0x1000)
    want = 0x1000 | 0x100000   # nightmare, and Realmbarb is an expansion character
    line = g.recv()
    check(line[0] == "CREATE" and line[2:] == [str(want), "Cow Run", "", "moo", "4", "255"], "the realm asks the game server for it: %r" % line)
    g.send("CREATED", line[1], 7)
    check(mcp_recv(m) == (0x03, struct.pack("<HHHI", 2, 7, 0, 0)), "MCP_CREATEGAME gives the game server's id")
    create(3, "cow run")
    check(mcp_recv(m)[1][-4:] == struct.pack("<I", 0x1F), "a game's name is taken, whatever its case")
    create(4, "\tbad")
    check(mcp_recv(m)[1][-4:] == struct.pack("<I", 0x1E), "a game name with a tab is refused")
    mcp_send(m, 0x05, struct.pack("<HI", 5, 0) + cstr(""))
    mid, body = mcp_recv(m)
    req, index, players, status = struct.unpack("<HIBI", body[:11])
    check(mid == 0x05 and req == 5 and players == 0 and body[11:] == b"Cow Run\0moo\0", "MCP_GAMELIST lists it")
    mid, body = mcp_recv(m)
    check(struct.unpack("<HIBI", body[:11]) == (5, 0, 0, 0xFFFFFFFE), "and ends the list")
    mcp_send(m, 0x04, struct.pack("<H", 6) + cstr("Cow Run") + cstr("wrong"))
    check(mcp_recv(m)[1][-4:] == struct.pack("<I", 0x29), "MCP_JOINGAME with a wrong password")
    mcp_send(m, 0x04, struct.pack("<H", 7) + cstr("Nowhere") + cstr(""))
    check(mcp_recv(m)[1][-4:] == struct.pack("<I", 0x2A), "MCP_JOINGAME to no such game")
    mcp_send(m, 0x04, struct.pack("<H", 8) + cstr("COW RUN") + cstr(""))
    mid, body = mcp_recv(m)
    req, token, _, ip, hsh, result = struct.unpack("<HHH4sII", body)
    expect = g.recv()
    check(result == 0 and token == 7 and socket.inet_ntoa(ip) == "127.0.0.1", "MCP_JOINGAME: the game's token and the game server's address")
    check(expect[:4] == ["EXPECT", "7", "Realmbarb", "Tyrael"] and int(expect[4]) == hsh and expect[6] == "0", "the game server is told who comes, with the join's hash: %r" % expect)
    g.send("LOAD", 7, "Realmbarb", "Someone")
    check(g.recv()[:3] == ["DATA", "Realmbarb", "1"], "another account's character isn't loaded")
    g.send("LOAD", 7, "Realmbarb", "Tyrael")
    line = g.recv()
    save = bytes.fromhex(line[3])
    check(line[:3] == ["DATA", "Realmbarb", "0"] and len(save) == 0x14F and struct.unpack("<IIII", save[:16])[:3] == (0xAA55AA55, 96, 0x14F)
          and save[0x14:0x1E] == b"Realmbarb\0" and struct.unpack("<I", save[0x24:0x28])[0] == 0x21 and save[0x28] == 4
          and struct.unpack("<I", save[12:16])[0] == save_checksum(save), "a new character's save: the header, version 96, new (0x01), its class, checksummed")
    g.send("ENTER", 7, "Realmbarb", 4, 1)
    time.sleep(0.3)   # the link and the realm are two connections
    mcp_send(m, 0x06, struct.pack("<H", 9) + cstr("Cow Run"))
    mid, body = mcp_recv(m)
    check(mid == 0x06 and struct.unpack("<HI", body[:6]) == (9, 0x00300004) and body[12] == 4 and body[13] == 1 and body[14] == 4
          and body[30] == 1 and body[46:] == b"\0Realmbarb\0", "MCP_GAMEINFO: the player, his class and level")
    played = bytearray(save)
    played[0x24:0x28] = struct.pack("<I", 0x20)
    played[0x2B] = 5
    played += b"Woo!" + bytes(294)
    played[8:12] = struct.pack("<I", len(played))
    played[12:16] = struct.pack("<I", save_checksum(bytes(played)))
    g.send("SAVE", "Realmbarb", "Tyrael", bytes(played).hex().upper())
    g.send("LOAD", 7, "Realmbarb", "Tyrael")
    check(bytes.fromhex(g.recv()[3]) == bytes(played), "the game server's save is the one loaded next")
    # A select record as the game server makes one: version, no gear, class + 1, no colours, level 5, the flags.
    preview = b"\x8e\x80" + b"\xff" * 11 + b"\x05" + b"\xff" * 11 + b"\x05" + b"\xa0\x80" + b"\x80\x80" + b"\xff\xff\xff"
    g.send("LEAVE", 7, "Realmbarb", "Tyrael", 5, 0x20, preview.hex())
    g.send("CLOSE", 7)
    time.sleep(0.3)
    mcp_send(m, 0x05, struct.pack("<HI", 10, 0) + cstr(""))
    check(struct.unpack("<HIBI", mcp_recv(m)[1][:11]) == (10, 0, 0, 0xFFFFFFFE), "the closed game is off the list")
    mcp_send(m, 0x19, struct.pack("<I", 8))
    mid, body = mcp_recv(m)
    check(preview in body, "the character's select record is the game server's (level 5)")
    # A character just made is the one played: the client sends no MCP_CHARLOGON after MCP_CHARCREATE.
    mcp_send(m, 0x02, struct.pack("<IH", 1, 0x20) + cstr("Freshsorc"))
    check(mcp_recv(m)[1] == struct.pack("<I", 0), "a new Sorceress")
    create(11, "Fresh")
    line = g.recv()
    check(line[0] == "CREATE" and line[3] == "Fresh", "her game is asked for at once, as her (no logon after the create)")
    g.send("CREATED", line[1], 0)
    check(mcp_recv(m)[1][-4:] == struct.pack("<I", 0x20), "a game server that can't make it: servers down")
    mcp_send(m, 0x07, cstr("realmbarb"))
    mcp_recv(m)
    g.s.close()
    # C10: the realm's games run its game servers' gameplay mods. This MCP client logged on with no lock (1.14d's
    # startup, as a client without a profile sends it).
    time.sleep(0.3)
    g2 = Link(link_port)
    g2.send("HELLO", "", "", "1", 0x12345678, b"lock-test 0.1.0 00000000000000ab\r\n".hex())
    check(g2.recv() == ["WELCOME"], "a game server with gameplay mods is taken")
    g3 = Link(link_port)
    g3.send("HELLO", "", "", "1", 0x1B115000, "")
    check(g3.recv() is None, "a second game server with other mods is refused")
    create(12, "Modded")
    check(mcp_recv(m)[1][-4:] == struct.pack("<I", 0x30), "a client without the realm's mods can't make a game: 0x30")
    return g2


def realm_session(port, account, password, create=False):
    """A client logged on to the lobby and the realm (MCP): the lobby client, the MCP socket and helpers."""
    c = Client(port, account)
    c.connect()
    if create:
        c.create(account, password)
    c.logon(account, password)
    c.send(0x40)
    c.recv(0x40)
    token = 0x5151
    proof = broken_sha1(struct.pack("<2I", token, c.token) + broken_sha1(b"password"))
    c.send(0x3E, struct.pack("<I", token) + proof + cstr("Crossroads"))
    logon = c.recv(0x3E)
    mport = struct.unpack(">H", logon[20:22])[0]
    m = socket.create_connection(("127.0.0.1", mport), timeout=5)
    m.sendall(b"\x01")
    return c, m, logon


def mcp_send(m, mid, body=b""):
    m.sendall(struct.pack("<HB", len(body) + 3, mid) + body)


def mcp_recv(m):
    hdr = b""
    while len(hdr) < 3:
        hdr += m.recv(3 - len(hdr))
    n, mid = struct.unpack("<HB", hdr)
    body = b""
    while len(body) < n - 3:
        body += m.recv(n - 3 - len(body))
    return mid, body


def played_save(name, cls, flags, level, extra=b""):
    """A character's .d2s as the game writes one (its header, then whatever follows), checksummed."""
    d = bytearray(0x14F)
    struct.pack_into("<III", d, 0, 0xAA55AA55, 96, 0)
    d[0x14:0x14 + len(name)] = name.encode()
    struct.pack_into("<I", d, 0x24, flags)
    d[0x28] = cls
    d[0x2B] = level
    d += extra
    struct.pack_into("<I", d, 8, len(d))
    struct.pack_into("<I", d, 12, save_checksum(bytes(d)))
    return bytes(d)


def local_characters(launch):
    """C11: an open realm (--characters open): the players' own characters, kept on their computers."""
    data = tempfile.mkdtemp()
    while True:
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]
        try:
            with socket.socket() as s2, socket.socket() as s3:
                s2.bind(("127.0.0.1", port + 1))
                s3.bind(("127.0.0.1", port + 2))
            break
        except OSError:
            continue
    server = subprocess.Popen(launch + ["--port", str(port), "--data", data, "--local", "--characters", "open"], stdout=subprocess.PIPE)
    try:
        server.stdout.readline()
        c, m, logon = realm_session(port, "Cain", "stay", create=True)
        c.send(0x40)
        realms = c.recv(0x40)
        check(b"Open: your own characters" in realms, "the realm list says the realm is open")
        mcp_send(m, 0x01, logon[0:16] + logon[24:72] + cstr("Cain") + struct.pack("<I", 0x91A519B6) + cstr(""))
        check(mcp_recv(m) == (0x01, struct.pack("<I", 0) + b"\0\x01"), "MCP_STARTUP: accepted, no lock, open (1)")
        mcp_send(m, 0x02, struct.pack("<IH", 3, 0x20) + cstr("Kept"))
        check(mcp_recv(m)[1] == struct.pack("<I", 0x15), "an open realm makes no characters")
        own = played_save("Mine", 2, 0x20, 7)
        mcp_send(m, 0x50, cstr("Mine") + struct.pack("<I", len(own)) + own)
        mcp_send(m, 0x50, cstr("Other") + struct.pack("<I", 4) + b"junk")
        mcp_send(m, 0x19, struct.pack("<I", 8))
        mid, body = mcp_recv(m)
        names = []
        at = 8
        for _ in range(struct.unpack("<HIH", body[:8])[2]):
            nm, rest = body[at + 4:].split(b"\0", 1)
            stat = rest.split(b"\0", 1)[0]
            names.append((nm.decode(), stat))
            at += 4 + len(nm) + 1 + len(stat) + 1
        listed = dict(names)
        check(sorted(listed) == ["Mine"], "character select lists his own character (not junk): %r" % sorted(listed))
        check(listed["Mine"][13] == 3 and listed["Mine"][25] == 7, "its record: its class + 1 and level, from its header")
        c2, m2, logon2 = realm_session(port, "Akara", "rogue", create=True)
        mcp_send(m2, 0x01, logon2[0:16] + logon2[24:72] + cstr("Akara") + struct.pack("<I", 0x91A519B6) + cstr(""))
        mcp_recv(m2)
        mcp_send(m2, 0x50, cstr("Mine") + struct.pack("<I", len(own)) + own)
        mcp_send(m2, 0x07, cstr("Mine"))
        check(mcp_recv(m2)[1] == struct.pack("<I", 0x46), "another player's character of that name is refused")
        mcp_send(m, 0x07, cstr("Mine"))
        check(mcp_recv(m)[1] == struct.pack("<I", 0), "he logs on with his own character")
        g = Link(port + 2)
        g.send("HELLO", "", "", "1")
        check(g.recv() == ["WELCOME", "open"], "the game server is told the realm is open")
        mcp_send(m, 0x03, struct.pack("<HIBBB", 1, 0, 1, 0xFF, 4) + cstr("Own") + cstr("") + cstr(""))
        line = g.recv()
        check(line[0] == "CREATE" and line[2] == str(0x100000), "his game: expansion, from his save's flags")
        g.send("CREATED", line[1], 3)
        mcp_recv(m)
        mcp_send(m, 0x04, struct.pack("<H", 2) + cstr("Own") + cstr(""))
        mcp_recv(m)
        check(g.recv()[:3] == ["EXPECT", "3", "Mine"], "he joins it")
        g.send("LOAD", 3, "Mine", "Cain")
        check(g.recv()[:3] == ["DATA", "Mine", "1"], "the realm has no save to give (his client sends it to the game)")
        g.send("SAVE", "Mine", "Cain", played_save("Mine", 2, 0x20, 8).hex())
        time.sleep(0.3)
        check(not os.path.exists(os.path.join(data, "characters")), "and keeps none")
        m.close()
        m2.close()
        g.s.close()
    finally:
        server.terminate()
        server.wait()


def check(ok, what):
    global passed
    if not ok:
        raise SystemExit("FAIL: " + what)
    passed += 1
    print("  ok  " + what)


def main():
    exe = sys.argv[1]
    launch = ["wine", exe] if exe.lower().endswith(".exe") and os.name != "nt" else [exe]   # the Windows build, under Wine
    data = tempfile.mkdtemp()
    while True:   # a free port, and the next two free for the realm and its game servers
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]
        try:
            with socket.socket() as s2, socket.socket() as s3:
                s2.bind(("127.0.0.1", port + 1))
                s3.bind(("127.0.0.1", port + 2))
            break
        except OSError:
            continue
    server = subprocess.Popen(launch + ["--port", str(port), "--data", data, "--name", "Test Server", "--motd", "Hello.", "--local"], stdout=subprocess.PIPE)
    try:
        server.stdout.readline()
        # C5's status query.
        with socket.create_connection(("127.0.0.1", port), timeout=5) as q:
            q.sendall(b"CROSSROADS?\n")
            line = q.makefile().readline()
        check(line.startswith("CROSSROADS 1\tTest Server\t0\t0\tHello."), "the status query names the server: %r" % line.strip())

        # BNFTP (protocol 2): the terms the client shows before making an account, a file from files/, no paths.
        def bnftp(name):
            body = struct.pack("<HIIIII8s", 0x100, 0x49583836, 0x44325850, 0, 0, 0, b"\0" * 8) + cstr(name)
            with socket.create_connection(("127.0.0.1", port), timeout=5) as f:
                f.sendall(b"\x02" + struct.pack("<H", len(body) + 2) + body)
                data = b""
                while True:
                    chunk = f.recv(4096)
                    if not chunk:
                        break
                    data += chunk
            hlen, _, size = struct.unpack("<HHI", data[:8])
            return size, data[hlen:]
        size, text = bnftp("termsofuse-enu.txt")
        check(size == len(text) and b"Crossroads server run by a player" in text, "BNFTP: the server's own terms of use")
        os.makedirs(os.path.join(data, "files"), exist_ok=True)
        open(os.path.join(data, "files", "news.txt"), "wb").write(b"Patch notes.")
        size, text = bnftp("tos-unicode_USA.txt")
        check(text[:2] == b"\xff\xfe" and "run by a player" in text[2:].decode("utf-16-le"), "BNFTP: the UTF-16 terms 1.14d's client asks for")
        check(bnftp("news.txt") == (12, b"Patch notes."), "BNFTP: a file from the data folder's files/")
        check(bnftp("../accounts.txt")[0] == 0, "BNFTP: a path is never served")

        a, b = Client(port, "A"), Client(port, "B")
        a.connect(); b.connect()
        check(a.create("Tyrael", "Hope") == 0, "an account is created")
        check(a.create("tyrael", "x") == 4, "the same name, another case: taken")
        check(a.create("a", "x") == 1, "a one-letter name: too short")
        check(a.create("bad name", "x") == 2, "a space: not allowed")
        check(a.create("x--y", "x") == 7, "two punctuation marks together: not allowed")
        check(a.logon("Tyrael", "wrong") == 2, "a wrong password is refused")
        check(a.logon("Nobody", "x") == 1, "an unknown account is refused")
        check(a.logon("Tyrael", "HOPE") == 0, "the right password logs on (any case, as the client lowers it)")
        check(b.create("Deckard", "Stay awhile") == 0 and b.logon("Deckard", "stay awhile") == 0, "a second account logs on")
        check(a.enter_chat() == "Tyrael", "SID_ENTERCHAT gives the account's name")
        b.enter_chat()

        a.send(0x0C, struct.pack("<I", 1) + cstr("Diablo II"))
        a.wait_event(0x07, "Crossroads")
        check(True, "the first join lands in the channel Crossroads")
        b.send(0x0C, struct.pack("<I", 1) + cstr(""))
        b.wait_event(0x07, "Crossroads")
        a.wait_event(0x02, user="Deckard")
        check(True, "A sees B join")
        a.say("Stay a while and listen.")
        b.wait_event(0x05, "Stay a while", user="Tyrael")
        check(True, "B hears A talk")
        b.say("/w Tyrael quietly")
        a.wait_event(0x04, "quietly", user="Deckard")
        b.wait_event(0x0A, "quietly")
        check(True, "a whisper reaches A, and B sees it sent")
        a.say("/r back")
        b.wait_event(0x04, "back", user="Tyrael")
        check(True, "/r replies to the last whisper")
        a.say("/me nods")
        b.wait_event(0x17, "nods", user="Tyrael")
        check(True, "an emote")
        a.say("/f add Deckard")
        a.wait_event(0x12, "Added Deckard")
        a.say("/f list")
        a.wait_event(0x12, "Deckard, in the channel Crossroads")
        check(True, "a friend is added and listed with where he is")
        a.say("/nonsense")
        a.wait_event(0x13, "not a command")
        check(True, "an unknown command is an error")

        check(b.create_game("Tristram run", "") == 0, "B creates a game")
        check(a.create_game("tristram RUN", "") == 1, "a game name in use is refused")
        games, _ = a.games()
        check(len(games) == 1 and games[0]["name"] == "Tristram run" and games[0]["port"] == 4000 and games[0]["addr"] == "127.0.0.1", "A lists it, with its host's address and port 4000: %r" % games)
        lock = "iblis-unearthed 0.3.0 0123456789abcdef\r\n"
        b.send(0xA0, struct.pack("<I", 0x2468ACE1) + cstr(lock))
        b.say("/whoami")   # a round trip: the server has B's lock before A asks
        b.wait_event(0x12, "You are")
        a.send(0xA1, cstr("tristram run"))
        body = a.recv(0xA1)
        name, rest = body.split(b"\0", 1)
        found, token = struct.unpack("<2I", rest[:8])
        check(found == 1 and token == 0x2468ACE1 and rest[8:].split(b"\0")[0].decode() == lock, "a listed game's mod lock, asked by name (0xA1)")
        a.send(0xA1, cstr("no such game"))
        check(struct.unpack("<I", a.recv(0xA1).split(b"\0", 1)[1][:4])[0] == 0, "no lock for a game that isn't listed")
        check(b.create_game("Secret", "pw") == 0, "B renames it with a password")
        games, _ = a.games()
        check(games == [], "a game with a password isn't listed")
        check(a.games("Secret", "no")[1] == 2, "asked by name with the wrong password: refused")
        found, _ = a.games("secret", "pw")
        check(len(found) == 1 and found[0]["addr"] == "127.0.0.1", "asked by name with its password: its address")
        b.send(0x10)   # SID_LEAVECHAT: into the game
        a.wait_event(0x03, user="Deckard")
        b.send(0x22, struct.pack("<2I", 0x44325850, 0xE) + cstr("Secret") + cstr("pw"))
        time.sleep(0.2)
        a.say("/f list")
        a.wait_event(0x12, "Deckard, in the game Secret")
        check(True, "B leaves the channel for his game, and A's friends list says so")
        b.sock.close()
        time.sleep(0.3)
        check(a.games("Secret", "pw")[1] == 1, "the game leaves the list when its host goes")
        a.say("/f list")
        a.wait_event(0x12, "Deckard, offline")
        check(True, "and the friend shows offline")

        # C6: the realm list, the realm logon, and the realm's own port (MCP).
        a.send(0x40)
        realms = a.recv(0x40)
        _, count, _ = struct.unpack("<3I", realms[:12])
        check(count == 1 and realms[12:].split(b"\0")[0] == b"Crossroads", "SID_QUERYREALMS2 lists the server's realm")
        token = 0x5151
        bad = broken_sha1(struct.pack("<2I", token, a.token) + broken_sha1(b"wrong"))
        a.send(0x3E, struct.pack("<I", token) + bad + cstr("Crossroads"))
        check(struct.unpack("<2I", a.recv(0x3E)[:8])[1] == 0x80000002, "a wrong realm proof is refused")
        proof = broken_sha1(struct.pack("<2I", token, a.token) + broken_sha1(b"password"))
        a.send(0x3E, struct.pack("<I", token) + proof + cstr("Crossroads"))
        logon = a.recv(0x3E)
        words = struct.unpack("<4I", logon[:16])
        ip = socket.inet_ntoa(logon[16:20])
        mport = struct.unpack(">H", logon[20:22])[0]
        chunk2 = logon[24:72]
        name = logon[72:].split(b"\0")[0].decode()
        check(words[1] == 0 and ip == "127.0.0.1" and mport == port + 1 and name == "Tyrael", "SID_LOGONREALMEX: the realm's address, its port in network order, the unique name")
        def mcp_connect():
            m = socket.create_connection(("127.0.0.1", mport), timeout=5)
            m.sendall(b"\x01")
            return m
        def mcp_send(m, mid, body=b""):
            m.sendall(struct.pack("<HB", len(body) + 3, mid) + body)
        def mcp_recv(m):
            hdr = b""
            while len(hdr) < 3:
                hdr += m.recv(3 - len(hdr))
            n, mid = struct.unpack("<HB", hdr)
            body = b""
            while len(body) < n - 3:
                body += m.recv(n - 3 - len(body))
            return mid, body
        m = mcp_connect()
        mcp_send(m, 0x01, logon[0:16] + chunk2 + cstr(name))
        check(mcp_recv(m) == (0x01, struct.pack("<I", 0) + b"\0\0"), "MCP_STARTUP with the lobby's cookie is accepted (then no lock, and no players' own characters)")
        mcp_send(m, 0x19, struct.pack("<I", 8))
        mid, body = mcp_recv(m)
        check(mid == 0x19 and struct.unpack("<HIH", body[:8]) == (8, 0, 0), "MCP_CHARLIST2: no characters yet")
        # C7: the realm's characters.
        mcp_send(m, 0x02, struct.pack("<IH", 4, 0x20) + cstr("Realmbarb"))
        check(mcp_recv(m) == (0x02, struct.pack("<I", 0)), "MCP_CHARCREATE makes a Barbarian")
        mcp_send(m, 0x02, struct.pack("<IH", 1, 0x20) + cstr("realmBARB"))
        check(mcp_recv(m)[1] == struct.pack("<I", 0x14), "the same name in another case is taken")
        for bad in ("A", "Two--Marks", "-Lead", "Digits1"):
            mcp_send(m, 0x02, struct.pack("<IH", 1, 0) + cstr(bad))
            check(mcp_recv(m)[1] == struct.pack("<I", 0x15), "an invalid name is refused: %r" % bad)
        mcp_send(m, 0x02, struct.pack("<IH", 1, 0x04) + cstr("Hard-core"))
        check(mcp_recv(m)[1] == struct.pack("<I", 0), "a hardcore classic Sorceress with one hyphen")
        mcp_send(m, 0x19, struct.pack("<I", 8))
        mid, body = mcp_recv(m)
        asked, total, given = struct.unpack("<HIH", body[:8])
        entries, at = [], 8
        for _ in range(given):
            expire = struct.unpack("<I", body[at:at + 4])[0]
            nm, rest = body[at + 4:].split(b"\0", 1)
            stat = rest.split(b"\0", 1)[0]
            entries.append((nm.decode(), stat))
            at += 4 + len(nm) + 1 + len(stat) + 1
        names = sorted(e[0] for e in entries)
        check(total == 2 and given == 2 and names == ["Hard-core", "Realmbarb"], "MCP_CHARLIST2 lists both: %r" % names)
        barb = dict(entries)["Realmbarb"]
        check(barb[:2] == b"\x8e\x80" and barb[13] == 5 and barb[25] == 1 and (barb[26] & 0x7F) == 0x20, "the select record: version, class + 1, level 1, the expansion flag")
        mcp_send(m, 0x18, cstr("Hard-core"))
        check(mcp_recv(m)[1] == struct.pack("<I", 0), "MCP_CHARUPGRADE to the expansion")
        mcp_send(m, 0x07, cstr("realmbarb"))
        check(mcp_recv(m) == (0x07, struct.pack("<I", 0)), "MCP_CHARLOGON with the account's character")
        mcp_send(m, 0x07, cstr("Nobody"))
        check(mcp_recv(m)[1] == struct.pack("<I", 0x46), "MCP_CHARLOGON with no such character")
        g2 = realm_games(m, mcp_send, mcp_recv, port + 2, data)
        # C10: a client with the realm's lock logs on (its token and lines after the unique name) and is told the
        # realm's lock back, after the result.
        a.send(0x3E, struct.pack("<I", token) + proof + cstr("Crossroads"))
        logon2 = a.recv(0x3E)
        m2 = mcp_connect()
        mcp_send(m2, 0x01, logon2[0:16] + logon2[24:72] + cstr(name) + struct.pack("<I", 0x12345678) + cstr("lock-test 0.1.0 00000000000000ab\r\n"))
        mid, body = mcp_recv(m2)
        check(mid == 0x01 and body[:4] == struct.pack("<I", 0) and body[4:] == b"lock-test 0.1.0 00000000000000ab\r\n\0\0", "MCP_STARTUP with a lock: accepted, the realm's lock after the result")
        mcp_send(m2, 0x07, cstr("realmbarb"))
        mcp_recv(m2)
        mcp_send(m2, 0x03, struct.pack("<HIBBB", 13, 0, 1, 0xFF, 4) + cstr("Modded") + cstr("") + cstr(""))
        line = g2.recv()
        check(line[0] == "CREATE" and line[3] == "Modded", "with the realm's mods his game is asked for")
        g2.send("CREATED", line[1], 9)
        check(mcp_recv(m2)[1] == struct.pack("<HHHI", 13, 9, 0, 0), "and made")
        mcp_send(m, 0x04, struct.pack("<H", 14) + cstr("Modded") + cstr(""))
        check(mcp_recv(m)[1][-4:] == struct.pack("<I", 0x30), "the client without them can't join it: 0x30")
        m2.close()
        g2.s.close()
        mcp_send(m, 0x0A, struct.pack("<H", 7) + cstr("Hard-core"))
        check(mcp_recv(m) == (0x0A, struct.pack("<HI", 7, 0)), "MCP_CHARDELETE with its request id")
        m.close()
        m = mcp_connect()
        mcp_send(m, 0x01, logon[0:16] + chunk2 + cstr(name))
        check(mcp_recv(m)[1][:4] == struct.pack("<I", 0x0C), "a cookie is good once")
        m.close()

        server.terminate(); server.wait()
        server = subprocess.Popen(launch + ["--port", str(port), "--data", data, "--local"], stdout=subprocess.PIPE)
        server.stdout.readline()
        c = Client(port, "C")
        c.connect()
        check(c.logon("Tyrael", "hope") == 0, "after a restart the account is still there")
        c.enter_chat()
        c.send(0x0C, struct.pack("<I", 1) + cstr(""))
        c.say("/f list")
        c.wait_event(0x12, "Deckard")
        check(True, "and so is his friends list")
        chars = open(os.path.join(data, "characters.txt")).read()
        check("Realmbarb\tTyrael\t4\t32\t" in chars and "Hard-core" not in chars, "the realm's characters are kept, the deleted one gone")
        check(open(os.path.join(data, "characters", "realmbarb.d2s"), "rb").read()[0x2B] == 5, "and the game server's save of Realmbarb")
        local_characters(launch)
        print("%d checks passed" % passed)
    finally:
        server.terminate()
        server.wait()


if __name__ == "__main__":
    main()
