"""test_chat_link.py <test_chat_link program> [more arguments for it]: a chat server on this PC for linux/test_chat_link.cpp.

It speaks as much of a chat server's language as the port hears, over TLS with a certificate made here and signed by nobody, and does what
the program's lines ask ("DO ..."). It looks at what the port sends too, and that no name is in the port's log. Needs openssl.
"""
import os
import re
import socket
import ssl
import subprocess
import sys
import tempfile
import threading

bad = []


def check(ok, what):
    print("PASS" if ok else "FAIL", what)
    if not ok:
        bad.append(what)


class Server:
    def __init__(self, folder):
        cert, key = os.path.join(folder, "c.pem"), os.path.join(folder, "k.pem")
        subprocess.run([os.environ.get("OPENSSL", "openssl"), "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=localhost",
                        "-addext", "subjectAltName=DNS:localhost", "-keyout", key, "-out", cert], check=True, capture_output=True,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        self.tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        self.tls.load_cert_chain(cert, key)
        self.s = socket.create_server(("127.0.0.1", 0))
        self.port = self.s.getsockname()[1]
        self.now, self.refused, self.hellos, self.versions, self.pongs, self.left = None, 0, [], set(), 0, 0
        self.other = []
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            c, _ = self.s.accept()
            try:
                c.settimeout(20)
                t = self.tls.wrap_socket(c, server_side=True)
                t.settimeout(None)
            except OSError:                      # the port didn't want the certificate
                self.refused += 1
                c.close()
                continue
            self.versions.add(t.version())
            threading.Thread(target=self.talk, args=(t,), daemon=True).start()

    def talk(self, t):
        text, nick = b"", ""
        while True:
            try:
                d = t.recv(4096)
            except OSError:
                d = b""
            if not d:
                self.left += 1
                return
            text += d
            while b"\r\n" in text:
                line, text = text.split(b"\r\n", 1)
                line = line.decode()
                w = line.split()
                if w[0] == "NICK":
                    nick = w[1]
                    self.send(t, ":tmi.twitch.tv 001 %s :Welcome, GLHF!\r\n" % nick)
                elif w[0] == "JOIN":
                    self.hellos.append((nick, w[1]))
                    self.send(t, ":%s!%s@%s.tmi.twitch.tv JOIN %s\r\n:x.tmi.twitch.tv 353 %s = %s :%s\r\n:x.tmi.twitch.tv 366 %s %s :End of /NAMES list\r\n"
                              % (nick, nick, nick, w[1], nick, w[1], nick, nick, w[1]))
                    self.now, self.channel = t, w[1]
                elif w[0] == "PING":
                    self.send(t, ":tmi.twitch.tv PONG tmi.twitch.tv %s\r\n" % " ".join(w[1:]))
                elif w[0] == "PONG":
                    self.pongs += line == "PONG :tmi.twitch.tv"
                else:
                    self.other.append(line)

    @staticmethod
    def send(t, s):
        t.sendall(s.encode())

    def line(self, who, what):
        return ":%s!%s@%s.tmi.twitch.tv PRIVMSG %s :%s\r\n" % (who, who, who, self.channel, what)

    def do(self, what):
        w = what.split()
        t = self.now
        if w[0] in ("vote", "word"):
            self.send(t, self.line(w[1], w[2]))
        elif w[0] == "say":
            self.send(t, self.line(w[1], " ".join(w[2:])))
        elif w[0] == "pieces":
            for c in self.line(w[1], w[2]):
                self.send(t, c)
        elif w[0] == "me":
            self.send(t, self.line(w[1], "\x01ACTION %s\x01" % w[2]))
        elif w[0] == "tags":
            self.send(t, "@badge-info=;color=#1E90FF;display-name=Gus " + self.line(w[1], w[2]))
        elif w[0] == "junk":
            self.send(t, self.line("hal", "x" * 40000) + "\r\n\r\n:\r\n" + "\x00\xff\r\n")
        elif w[0] == "many":
            self.send(t, "".join(self.line("viewer%d" % i, w[2]) for i in range(int(w[1]))))
        elif w[0] == "ping":
            self.send(t, "PING :tmi.twitch.tv\r\n")
        elif w[0] == "again":
            self.send(t, ":tmi.twitch.tv RECONNECT\r\n")
        elif w[0] == "bye":
            t.shutdown(socket.SHUT_RDWR)
            t.close()


def main():
    with tempfile.TemporaryDirectory() as folder:
        s = Server(folder)
        p = subprocess.Popen([sys.argv[1], str(s.port)] + sys.argv[2:], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding="utf-8",
                             errors="replace", creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        log = []
        reader = threading.Thread(target=lambda: log.append(p.stderr.read()), daemon=True)
        reader.start()
        for line in p.stdout:
            line = line.rstrip()
            if line.startswith("DO "):
                if line != "DO end":
                    s.do(line[3:])
            elif line:
                print(line)
                if line.startswith("FAIL"):
                    bad.append(line)
        p.wait(30)
        reader.join(10)
    log = "".join(log)
    check(p.returncode == 0, "the program ended well")
    check(s.refused >= 1, "it hung up on the certificate nobody signed (%d times)" % s.refused)
    check(len(s.hellos) == 3 and all(re.fullmatch(r"justinfan[0-9]{5}", n) and c == "#test_channel" for n, c in s.hellos),
          "nobody's name, the right channel, %d times" % len(s.hellos))
    check(s.versions <= {"TLSv1.2", "TLSv1.3"} and s.versions, "encrypted with %s" % ", ".join(sorted(s.versions)))
    check(s.pongs == 1, "the ping was answered")
    check(not s.other, "nothing else was ever sent to the chat")
    check(log and not re.search(r"\b(ann|bob|cid|fay|gus)\b|viewer|justinfan|test_channel", log, re.I), "no viewer's name and no channel's in the log")
    print("".join("    " + x + "\n" for x in log.splitlines()[:40]))
    print("%d failed" % len(bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
