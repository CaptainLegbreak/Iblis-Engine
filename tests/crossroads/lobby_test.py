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
    while True:   # a free port, and the next one free for the realm
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]
        try:
            with socket.socket() as s2:
                s2.bind(("127.0.0.1", port + 1))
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
        check(mcp_recv(m) == (0x01, struct.pack("<I", 0)), "MCP_STARTUP with the lobby's cookie is accepted")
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
        mcp_send(m, 0x0A, struct.pack("<H", 7) + cstr("Hard-core"))
        check(mcp_recv(m) == (0x0A, struct.pack("<HI", 7, 0)), "MCP_CHARDELETE with its request id")
        m.close()
        m = mcp_connect()
        mcp_send(m, 0x01, logon[0:16] + chunk2 + cstr(name))
        check(mcp_recv(m)[1] == struct.pack("<I", 0x0C), "a cookie is good once")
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
        print("%d checks passed" % passed)
    finally:
        server.terminate()
        server.wait()


if __name__ == "__main__":
    main()
