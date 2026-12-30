#!/usr/bin/env python3
"""seasonal_page_script.py: GT Mode's Seasonal Events page without the game's servers, for a game without the GT5 Master
Mod (whose own page reads the same folder already). seasonal_page.py setup uses this; by hand:

    seasonal_page_script.py <gtmode.adc of your own game> <the changed gtmode.adc to write>

Three small changes in the page's script, made on the player's own copy (nothing of the game is in this file, and the
changed script stays on the player's PC: it is the game's):
  1. the flag in GT Mode opens the page without a sign-in,
  2. the list of events is USRDIR/event/gt5/event_list.xml,
  3. an event's races are USRDIR/event/gt5/event_<id>.xml.
The number of steps in each function stays the same, so every jump in it still goes where it went. A script that is not
as expected (another release, a mod of its own) is refused and nothing is written. Tried on North America 2.11 only.
"""
import re
import struct
import sys

LIST = "/APP_DATA_RAW/event/gt5/event_list.xml"
ONE = "/APP_DATA_RAW/event/gt5/event_"


class Fail(Exception):
    pass


def number(b, i):
    v = b[i]
    if v < 0x80: return v, i + 1
    if v < 0xC0: return (v & 0x3F) << 8 | b[i + 1], i + 2
    if v < 0xE0: return (v & 0x1F) << 16 | b[i + 1] << 8 | b[i + 2], i + 3
    raise Fail("a number in the script is too large")


def packed(v):
    if v < 0x80: return bytes([v])
    if v < 0x4000: return bytes([0x80 | v >> 8, v & 255])
    return bytes([0xC0 | v >> 16, v >> 8 & 255, v & 255])


class Script:
    def __init__(self, data):
        if data[:8] != b"ADCH012\0": raise Fail("not a script of GT5 2.x")
        try:
            n, i = number(data, 8)
            self.names = []
            for _ in range(n):
                size, i = number(data, i)
                self.names.append(data[i:i + size]); i += size
        except IndexError:
            raise Fail("the script is not whole")
        self.code = data[i:]
        self.at = {}
        for k, x in enumerate(self.names): self.at.setdefault(x, k)

    def name(self, text, new=False):
        t = text.encode()
        if t not in self.at:
            if not new: raise Fail("the script has no '%s'" % text)
            self.at[t] = len(self.names); self.names.append(t)
        return packed(self.at[t])

    def bytes(self):
        return b"ADCH012\0" + packed(len(self.names)) + b"".join(packed(len(x)) + x for x in self.names) + self.code

    # the steps, without the line number in front of each
    def var(self, slot, *parts): return b"\x26" + struct.pack("<I", len(parts)) + b"".join(map(self.name, parts)) + struct.pack("<I", slot)
    def to(self, slot, part): return b"\x24" + struct.pack("<I", 1) + self.name(part) + struct.pack("<I", slot)
    def attr(self, part): return b"\x25" + struct.pack("<I", 1) + self.name(part)
    def attr_to(self, part): return b"\x03" + struct.pack("<I", 1) + self.name(part)
    def text(self, t, new=False): return b"\x1d" + self.name(t, new)
    def op(self, o): return b"\x05" + self.name(o)
    def un(self, o): return b"\x22" + self.name(o)


def u(op, v): return bytes([op]) + struct.pack("<I", v)
CALL = lambda n: u(0x06, n)
JF = lambda n: u(0x0F, n)
JMP = lambda n: u(0x0D, n)
NIL, POP, SET, AT, FALSE = b"\x16", b"\x36", b"\x39", b"\x3e", b"\x41\0"
ANON = None      # the empty function handed to a request


def find(s, steps, what):
    pat = b"".join(b"(.{4})" + (rb"\x28.{50}" if x is ANON else re.escape(x)) for x in steps)
    m = list(re.finditer(pat, s.code, re.S))
    if len(m) != 1: raise Fail("%s: found %d times instead of once" % (what, len(m)))
    return m[0]


def put(s, old, new, what):
    if len(old) != len(new): raise Fail("%s: %d steps for %d" % (what, len(new), len(old)))
    m = find(s, old, what)
    s.code = s.code[:m.start()] + b"".join(m.group(k + 1) + x for k, x in enumerate(new)) + s.code[m.end():]


def change(data):
    s = Script(data)
    if LIST.encode() in s.at: raise Fail("this game's page reads the folder already (the GT5 Master Mod): nothing to do")
    online = s.var(1, "LoginUtil", "isOnline", "LoginUtil::isOnline")
    join = lambda k: s.var(k, "Grim2Util", "__deprecated__join__", "Grim2Util::__deprecated__join__")
    race = lambda k: s.var(k, "EventRace2", "EventRace2")
    read = lambda k: s.var(k, "main", "pdistd", "ReadFile", "main::pdistd::ReadFile")
    context = s.var(1, "context")

    # 1. the flag: "not signed in?" -> no. It is the one of the pages' flags that opens SeasonalEventsRoot.
    page = find(s, [s.var(15, "SeasonalEventsRoot", "SeasonalEventsRoot"), s.attr("open"), context, CALL(1)], "the flag").start()
    gate = [online, CALL(0), s.un("__not__"), JF(68)]
    pat = b"".join(b"(.{4})" + re.escape(x) for x in gate)
    near = [m for m in re.finditer(pat, s.code, re.S) if 0 < page - m.start() < 0x600]
    if len(near) != 1: raise Fail("the flag's sign-in check: found %d times" % len(near))
    m = near[0]
    s.code = s.code[:m.start()] + b"".join(m.group(k + 1) + x for k, x in enumerate([FALSE, s.un("__not__"), s.un("__not__"), JF(68)])) + s.code[m.end():]

    # 2. the list
    put(s, [race(2), s.attr("requestOnlineEventList"), NIL, ANON, CALL(1), s.to(5, "request"), SET,
            join(3), context, s.var(5, "request"), CALL(2), JF(54),
            race(2), s.attr("getOnlineEventList"), CALL(0), s.to(6, "xml"), SET,
            s.var(4, "OnlineEventUtil", "parse", "OnlineEventUtil::parse"), s.var(6, "xml"), CALL(1), s.to(4, "event_list"), SET],
           [read(2), s.text(LIST, True), CALL(1), s.to(5, "request"), SET,
            s.var(5, "request"), s.text("buffer"), AT, s.to(6, "xml"), SET,
            NIL, s.var(6, "xml"), s.op("__ne__"), JF(54),
            s.var(4, "OnlineEventUtil", "parse", "OnlineEventUtil::parse"), s.var(6, "xml"), CALL(1), s.to(4, "event_list"), SET,
            JMP(53), NIL, POP], "the list of events")

    # 3. one event's races
    me = s.var(0, "self")
    put(s, [race(1), s.attr("requestGameParameterList"), s.var(3, "online_event_id"), NIL, ANON, CALL(2), s.to(4, "request"), SET,
            join(2), context, s.var(4, "request"), CALL(2), JF(61),
            race(1), s.attr("getGameParameterList"), s.var(3, "online_event_id"), CALL(1), s.to(5, "xml"), SET,
            s.var(3, "GameParameterUtil", "parseXML", "GameParameterUtil::parseXML"), s.var(5, "xml"), CALL(1), s.to(6, "gp_list"), SET,
            s.var(6, "gp_list"), me, s.attr_to("gp_list"), SET],
           [read(1), s.text(ONE, True), s.var(3, "online_event_id"), s.text(".xml", True), u(0x1E, 3), CALL(1), s.to(4, "request"), SET,
            s.var(4, "request"), s.text("buffer"), AT, s.to(5, "xml"), SET,
            NIL, s.var(5, "xml"), s.op("__ne__"), JF(61),
            s.var(3, "GameParameterUtil", "parseXML", "GameParameterUtil::parseXML"), s.var(5, "xml"), CALL(1), s.to(6, "gp_list"), SET,
            s.var(6, "gp_list"), me, s.attr_to("gp_list"), SET, NIL, POP], "an event's races")
    return s.bytes()


if __name__ == "__main__":
    try:
        with open(sys.argv[1], "rb") as f: old = f.read()
        new = change(old)
        with open(sys.argv[2], "wb") as f: f.write(new)
        print("ok: %d -> %d bytes" % (len(old), len(new)))
    except Fail as e:
        print("not changed: %s" % e); sys.exit(1)
