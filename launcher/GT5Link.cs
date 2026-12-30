// GT5Link.exe: GT5 Recomp online parties. It carries the game's LAN play between the PCs of one party of the
// lobby (https://gt5-lobby.lack-age-im.workers.dev), peer to peer, without a VPN. Design: lobby\PLAN.md.
//
// Slot N of a party plays as 127.77.0.N: the launcher starts the game with PS3_NET_BIND_IP=127.77.0.N and
// PS3_NET_PEERS=127.77.0.1..16. On each PC this program stands in for the other members: it binds their addresses
// at the ports their games listen on (each link announces its own game's ports to the others) and carries what the
// game sends them through one UDP socket to their link, which hands it to their game from this player's address.
// TCP connections travel as reliable streams over the same socket. Frames are signed and encrypted with the
// party's key, which the lobby gives to members only.
//
// A new key after a kick: this link says in its check-ins that it takes a new party key ("rekey": 1). When the host
// takes a member out and every remaining member's link said so, the lobby makes a new key and lists the old one as
// key_prev for about 30 s. Meanwhile frames under either key are taken (pass-through ones too); pings go under both
// to a member not yet heard under the new key, and everything else under the old one until it is. A frame from a
// member that matches neither key makes this link check in at once (that member may have the new key already).
// Released links (v0.1.160-0.1.162) read the key only when they join or resume: a party with one of them in it keeps
// its key, and they never see a frame under another key.
//
// Disconnects: every peer is pinged 4 times a second. When a path goes quiet the link punches again on both known
// addresses, asks STUN for its own public address again (posted to the lobby at once when it changes) and meanwhile
// sends through another member that still reaches both. When no member can (two players whose routers can't be
// punched through), the frames go through a relay once no direct path has answered for 1.5 s (relay first, since
// the online overhaul; it was 8 s): a relay server when one is known (--relay, or the host's, listed by the lobby:
// plain UDP, see RelayService), else the lobby relay (a WebSocket to the lobby, opened after 0.5 s so it is ready).
// Both forward the frames still encrypted; a direct path that starts working later takes over again. A member
// nothing reaches for about 30 s shows as "unreachable" with a plain sentence (it keeps trying). The game's
// addresses never change, so its sockets only see some loss; TCP data waits in the stream buffers (up to 30 s) and
// carries on where it stopped. The party (code, token, slot) is kept in a session file: --resume after a crash or
// restart gets the same slot back.
//
//   GT5Link.exe --host "Party name" --name Jess --game "EU 2.11 + MM" [--slots 8] [--password x] [--note text]
//               [--private] [--kind cruise]
//   GT5Link.exe --join CODE --name Jess [--game ...] [--password x]
//   GT5Link.exe --resume
//   common: [--lobby URL] [--session file] [--status file] [--subnet 127.77.0] [--bind 0.0.0.0] [--port 0]
//           [--no-stun] [--local-ip a.b.c.d] [--drop-file file] [--quit-file file] [--kick-file file] [--log file]
//           [--hide-name] [--no-relay] [--relay host:port[,host:port]] [--relay-after ms] [--check-file file]
//   GT5Link.exe --relay-server [ip:]port [--log file] [--quit-file file]
//   GT5Link.exe --selftest
// --private: the party is left out of public lists (joined by code). --hide-name: this player shows as "Hidden
// driver" in public lists. --no-relay: never use the lobby relay. --relay: relay servers this link may use (the
// host's are also given to the lobby, which lists them to the members). --relay-after: ms without a direct path
// before a relay carries the game (default 1500). --relay-server: run a relay server on that UDP port instead of
// joining a party (the port must be open to the internet; see RelayService). Test only: GT5_LINK_NO_DIRECT=1 in the
// environment blocks every direct path, so only the relays are left.
// Lines for the launcher start with "@" (@code, @slot, @address, @peers, @gone). "quit" on its input, or the quit
// file appearing (default: the session file's name with .quit), leaves the party and stops it. The status file's
// "state" is starting, running, stopped, gone, or refused / unreachable / error with a plain "error" sentence.
// A "gone" status also has "reason": kicked (the host took this player out), removed (the lobby's owner did),
// closed (the party closed), expired (this player's place was given up after 2 minutes away) or "" (not known).
// The host kicks a member by writing its slot number to the kick file (default: the session file's name with
// .kick); the answer shows in the status as "kick" {n, slot, name, ok, error}. The lobby relay's "reason" when it
// is refused: flood (paused 10 minutes for this player), party / address (that share is used up for the UTC day),
// day (everyone's limit), busy (no reason given), member, windows. The status's "key" {changes, old_ms}: how often
// the party key changed since this link started, and how long the old one is still taken (0: not at all).
// --kind cruise (65 wants): the party is listed as a cruise (driving together, no race); the status's "kind" is the
// party's. The host check: the check file appearing (--check-file, default: the session file's name with .hostcheck)
// starts one for the whole party. Each member in turn sends a short burst (about 3 s at 60 frames a second, like a
// host sending the race to everyone at once) straight to every member it reaches directly; the others measure how
// unevenly it arrived (jitter: the 95th percentile of the extra delay) and how much was lost, and post that with
// their check-ins ("upq"). The host advice then counts a shaky upload next to the ping (2 ms per ms of jitter, 5 ms
// per % lost). Older links ignore the burst frames: their upload stays unknown and counts as nothing. The status's
// "hostcheck" {state, ago_s, left_s}: "" (never run), running, done. Each member's "play", read off the ports its game has
// open: 0 not in the game, 1 in it, 2 in LAN Battle (TCP 20000), 3 in a race room (UDP 20123), -1 not known. This PC's own goes
// to the lobby with every check-in, so the list of parties can say which ones have a room to race in. Test only: --test-jitter port:ms (each frame
// to that tunnel port waits 0..ms more) and --test-loss port:% (drops that share).
using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Net.WebSockets;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;

namespace GT5Link
{
    static class Util
    {
        static readonly System.Diagnostics.Stopwatch Clock = System.Diagnostics.Stopwatch.StartNew();
        // Output goes through a queue: a launcher that reads our output slowly must never hold up the link.
        static readonly System.Collections.Concurrent.BlockingCollection<string> Lines = new System.Collections.Concurrent.BlockingCollection<string>();
        static StreamWriter logFile;
        static string logPath;
        static Util()
        {
            new Thread(() =>
            {
                foreach (string s in Lines.GetConsumingEnumerable())
                {
                    try { Console.WriteLine(s); } catch { }
                    if (logFile != null) try { logFile.WriteLine(s); logFile.Flush(); if (logFile.BaseStream.Length > 4 << 20) OpenLog(true); } catch { }
                }
            }) { IsBackground = true, Name = "output" }.Start();
        }
        // --log: the same lines in a file the launcher can read while we write (a big one is set aside as .old).
        public static void OpenLog(string path) { logPath = path; OpenLog(false); }
        static void OpenLog(bool roll)
        {
            if (logFile != null) { try { logFile.Dispose(); } catch { } logFile = null; }
            try
            {
                if (roll || (File.Exists(logPath) && new FileInfo(logPath).Length > 4 << 20))
                {
                    if (File.Exists(logPath + ".old")) File.Delete(logPath + ".old");
                    File.Move(logPath, logPath + ".old");
                }
                var fs = new FileStream(logPath, FileMode.Append, FileAccess.Write, FileShare.ReadWrite | FileShare.Delete);
                logFile = new StreamWriter(fs, new UTF8Encoding(false));
            }
            catch { }
        }
        public static long Ms { get { return Clock.ElapsedMilliseconds; } }
        public static long Us { get { return (long)(Clock.ElapsedTicks * (1000000.0 / System.Diagnostics.Stopwatch.Frequency)); } }
        public static void Log(string fmt, params object[] a)
        {
            Lines.Add(DateTime.Now.ToString("HH:mm:ss.fff") + " " + (a.Length > 0 ? string.Format(fmt, a) : fmt));
        }
        public static void Out(string s) { Lines.Add(s); }
        public static void Flush() { for (int i = 0; i < 100 && Lines.Count > 0; i++) Thread.Sleep(10); Thread.Sleep(20); }
        // Windows reports an ICMP "port unreachable" as a reset on the next UDP receive: not wanted here.
        public static void NoConnReset(Socket s) { try { s.IOControl(-1744830452, new byte[] { 0, 0, 0, 0 }, null); } catch { } }
        public static IPEndPoint ParseEp(object o)
        {
            string s = o as string;
            if (string.IsNullOrEmpty(s)) return null;
            int c = s.LastIndexOf(':');
            IPAddress a; int port;
            if (c <= 0 || !IPAddress.TryParse(s.Substring(0, c), out a) || !int.TryParse(s.Substring(c + 1), out port)) return null;
            return new IPEndPoint(a, port);
        }
        public static string Str(IPEndPoint e) { return e == null ? "" : e.Address + ":" + e.Port; }
        public static void U16(List<byte> b, int v) { b.Add((byte)(v >> 8)); b.Add((byte)v); }
        public static void U32(List<byte> b, uint v) { for (int i = 3; i >= 0; i--) b.Add((byte)(v >> (8 * i))); }
        public static void U64(List<byte> b, ulong v) { for (int i = 7; i >= 0; i--) b.Add((byte)(v >> (8 * i))); }
        public static int R16(byte[] b, int o) { return (b[o] << 8) | b[o + 1]; }
        public static uint R32(byte[] b, int o) { return ((uint)b[o] << 24) | ((uint)b[o + 1] << 16) | ((uint)b[o + 2] << 8) | b[o + 3]; }
        public static ulong R64(byte[] b, int o) { return ((ulong)R32(b, o) << 32) | R32(b, o + 4); }
        public static byte[] Hex(string h)
        {
            if (h == null || h.Length % 2 != 0) return null;
            var b = new byte[h.Length / 2];
            for (int i = 0; i < b.Length; i++) b[i] = Convert.ToByte(h.Substring(2 * i, 2), 16);
            return b;
        }
    }

    // Frame: "G5L1", type, src slot, dst slot, hop, seq (8), payload (AES-CTR), tag (16, HMAC-SHA256 over all but
    // the tag, with the hop byte as 0: a relay sets hop to 1 when it passes a frame on, so the receiver doesn't take
    // the relay's address for the sender's).
    sealed class Crypt
    {
        readonly ICryptoTransform ecb;
        readonly HMACSHA256 mac;
        public Crypt(byte[] partyKey)
        {
            byte[] ek, mk;
            using (var h = SHA256.Create())
            {
                ek = h.ComputeHash(Cat(Encoding.ASCII.GetBytes("gt5link enc "), partyKey));
                mk = h.ComputeHash(Cat(Encoding.ASCII.GetBytes("gt5link mac "), partyKey));
            }
            var aes = new AesManaged { Key = ek, Mode = CipherMode.ECB, Padding = PaddingMode.None };
            ecb = aes.CreateEncryptor();
            mac = new HMACSHA256(mk);
        }
        static byte[] Cat(byte[] a, byte[] b) { var r = new byte[a.Length + b.Length]; Buffer.BlockCopy(a, 0, r, 0, a.Length); Buffer.BlockCopy(b, 0, r, a.Length, b.Length); return r; }
        void Ctr(byte[] buf, int off, int len, byte src, ulong seq)
        {
            byte[] ctr = new byte[16], ks = new byte[16];
            ctr[0] = src;
            for (int i = 0; i < 8; i++) ctr[1 + i] = (byte)(seq >> (8 * i));
            for (int block = 0, pos = 0; pos < len; block++, pos += 16)
            {
                ctr[12] = (byte)block; ctr[13] = (byte)(block >> 8); ctr[14] = (byte)(block >> 16); ctr[15] = (byte)(block >> 24);
                ecb.TransformBlock(ctr, 0, 16, ks, 0);
                int n = Math.Min(16, len - pos);
                for (int i = 0; i < n; i++) buf[off + pos + i] ^= ks[i];
            }
        }
        byte[] Tag(byte[] f, int len) { byte hop = f[7]; f[7] = 0; byte[] t = mac.ComputeHash(f, 0, len); f[7] = hop; return t; }
        public byte[] Make(byte type, int src, int dst, ulong seq, byte[] payload)
        {
            int plen = payload == null ? 0 : payload.Length;
            var f = new byte[32 + plen];
            f[0] = (byte)'G'; f[1] = (byte)'5'; f[2] = (byte)'L'; f[3] = (byte)'1';
            f[4] = type; f[5] = (byte)src; f[6] = (byte)dst; f[7] = 0;
            for (int i = 0; i < 8; i++) f[8 + i] = (byte)(seq >> (56 - 8 * i));
            if (plen > 0) Buffer.BlockCopy(payload, 0, f, 16, plen);
            Ctr(f, 16, plen, (byte)src, seq);
            Buffer.BlockCopy(Tag(f, 16 + plen), 0, f, 16 + plen, 16);
            return f;
        }
        public static bool Looks(byte[] f, int len) { return len >= 32 && f[0] == 'G' && f[1] == '5' && f[2] == 'L' && f[3] == '1'; }
        public bool Verify(byte[] f, int len)
        {
            if (!Looks(f, len)) return false;
            byte[] t = Tag(f, len - 16);
            int d = 0;
            for (int i = 0; i < 16; i++) d |= t[i] ^ f[len - 16 + i];
            return d == 0;
        }
        public byte[] Open(byte[] f, int len)
        {
            var p = new byte[len - 32];
            Buffer.BlockCopy(f, 16, p, 0, p.Length);
            Ctr(p, 0, p.Length, f[5], Util.R64(f, 8));
            return p;
        }
    }

    sealed class Peer
    {
        public int Slot; public string Name = "";
        public IPEndPoint Pub, Loc, Active;
        public long LastRecv = -100000, LastRelayRecv = -100000, LastPunch, LastPing, LastRelayPing, LastPortsSent = -100000;
        public double Rtt = -1;   // the median of the last pings: one slow answer doesn't move it
        readonly List<double> samples = new List<double>();
        public int Samples { get { return samples.Count; } }
        public void AddSample(double ms)
        {
            samples.Add(ms);
            if (samples.Count > 20) samples.RemoveAt(0);
            var s = new List<double>(samples);
            s.Sort();
            Rtt = s[s.Count / 2];
        }
        public uint Bitmap;   // the slots this peer reaches directly (from its pings)
        public ulong MaxSeq, Window; public bool AnySeq;
        public string State = "connecting"; public bool Ever; public int Via;
        public int SmartVia;   // a direct peer reached faster through another member
        // Lobby relay: used when neither a direct path nor a member works for a while.
        public bool Lobby, OnRelay;   // we send through the lobby relay / the lobby says this peer is on it
        public long LastLobbyRecv = -100000, LastLobbyPing, DownSince = Util.Ms, LastUp = Util.Ms;
        public string Route = "none", Error = "";
        // After a key change: this member may still have only the old key (not heard under the new one yet).
        public bool OldKey;
        // A relay server (G5R1): the one this member is on, whether we send through it, when a frame last came that
        // way, when we last pinged that way, and since when it is wanted (-1: not).
        public RelayServer Server; public bool UseServer;
        public long LastServerRecv = -100000, LastServerPing, ServerSince = -1;
        // Diagnosis (the log): when it joined, since when no direct path answers (-1: one does), the pings sent to its
        // addresses meanwhile, whether the 5 s line was written; frames per path since the last counters line
        // (Sent: direct, member, relay server, lobby relay, no path; Got: direct, member, relay server, lobby relay);
        // game datagrams out and in, and in for a port this game doesn't listen on; the ports its game listens on.
        public long Joined = Util.Ms, NoDirectSince = Util.Ms; public int Punches; public bool PunchLogged;
        public readonly long[] Sent = new long[5], Got = new long[4]; public long GameOut, GameIn, GameNoPort;
        public string PortsSig = ""; public bool EverDirect; public int Play = -1;
        public bool Direct(long now) { return Active != null && now - LastRecv < 1500; }
        public bool Accept(ulong seq)
        {
            if (!AnySeq) { AnySeq = true; MaxSeq = seq; Window = 1; return true; }
            if (seq > MaxSeq) { ulong d = seq - MaxSeq; Window = d >= 64 ? 1UL : (Window << (int)d) | 1UL; MaxSeq = seq; return true; }
            ulong back = MaxSeq - seq;
            if (back >= 64) return false;
            ulong bit = 1UL << (int)back;
            if ((Window & bit) != 0) return false;
            Window |= bit;
            return true;
        }
    }

    // A relay server as this link sees it (under the link's lock). Name: as given (host:port); Ep: its address once
    // looked up; FromLobby: listed by the lobby (then only a public address is used); Cookie: what it last asked us to
    // send back (it proves to the server that this address is really ours); Present: the slots it has in our room.
    sealed class RelayServer
    {
        public string Name; public IPEndPoint Ep; public bool FromLobby;
        public readonly byte[] Cookie = new byte[8];
        public long LastHello = -100000, LastWelcome = -100000, FirstHello = -1, LookedUp = -100000;
        public uint Present; public string State = "looking up", Why = "";
    }

    sealed class Seg { public uint Off; public byte[] Data; public bool Fin; public long SentAt; public int Tries; public uint End { get { return Off + (uint)Data.Length + (Fin ? 1u : 0u); } } }

    sealed class Stream
    {
        public uint Sid; public int Peer; public Socket Sock; public int SrcPort, DstPort;
        public uint SendNext; public readonly List<Seg> Unacked = new List<Seg>(); public int InFlight;
        public uint RecvNext; public readonly SortedDictionary<uint, Seg> Ooo = new SortedDictionary<uint, Seg>(); public int OooBytes;
        public bool FinSent, FinRecv, Closed; public long LastProgress;
        // To this PC's game: written by the stream's own writer thread, never under the link's lock.
        public readonly Queue<byte[]> ToGame = new Queue<byte[]>(); public int ToGameBytes; public bool ShutdownAfter;
    }

    sealed class Link
    {
        const byte T_PING = 1, T_PONG = 2, T_UDP = 3, T_PORTS = 4, T_DATA = 5, T_ACK = 6, T_RST = 7;
        // The host check (65 wants): a burst piece, and "start a check" (older links ignore both).
        const byte T_PROBE = 8, T_PROBE_ASK = 9;
        const int PROBE_COUNT = 180, PROBE_EVERY_MS = 16, PROBE_BYTES = 240, PROBE_TURN_MS = 3800, PROBE_AGAIN_MS = 20000;
        const int SEG = 1100, WINDOW = 256 * 1024, STREAM_GIVE_UP_MS = 30000, MAX_SLOT = 16;
        static readonly string[] StunServers = { "stun.cloudflare.com:3478", "stun.l.google.com:19302" };

        readonly Options o;
        readonly object L = new object();
        readonly Dictionary<int, Peer> peers = new Dictionary<int, Peer>();
        readonly Dictionary<long, Socket> udpIn = new Dictionary<long, Socket>();
        readonly Dictionary<long, TcpListener> tcpIn = new Dictionary<long, TcpListener>();
        readonly Dictionary<long, long> bindFailed = new Dictionary<long, long>();
        readonly Dictionary<uint, Stream> streams = new Dictionary<uint, Stream>();
        readonly Dictionary<uint, KeyValuePair<uint, long>> closed = new Dictionary<uint, KeyValuePair<uint, long>>();   // sid -> (recvNext, until)
        readonly AutoResetEvent beatNow = new AutoResetEvent(false);
        readonly ManualResetEvent done = new ManualResetEvent(false);
        Socket tun;
        Crypt crypt;
        // The party key (hex, to see a change) and, for a while after a change, the old one (accepted until prevUntil).
        string keyHex; Crypt cryptPrev; string keyPrevHex; long prevUntil; int keyChanges; long lastBadKey = -100000, lastBadKeyLog = -100000;
        int slot; string code, token, partyName = "";
        IPAddress self;
        IPEndPoint publicEp, localEp;
        ulong seq = (ulong)(DateTime.UtcNow - new DateTime(2026, 1, 1, 0, 0, 0, DateTimeKind.Utc)).Ticks;   // higher after every restart
        uint sidNext;
        HashSet<int> myUdp = new HashSet<int>(), myTcp = new HashSet<int>();
        IPEndPoint[] stun = new IPEndPoint[0]; int stunTurn; long nextStun, lastStunAsk;
        byte[] stunTx;
        string lobbyState = "starting";
        // Each member's pings to the others (from the lobby): the whole party's table, for host advice and routing.
        readonly Dictionary<int, Dictionary<int, int>> views = new Dictionary<int, Dictionary<int, int>>();
        int hostSlot; string myName = "", suggestion = ""; Dictionary<string, object> advice;
        readonly List<KeyValuePair<long, KeyValuePair<byte[], IPEndPoint>>> delayed = new List<KeyValuePair<long, KeyValuePair<byte[], IPEndPoint>>>();
        long dropUntil;
        volatile bool stopping, gone;
        int exitCode;
        string visibility = "public";
        // Lobby relay (under L): one WebSocket to the lobby, frames for each member batched for about one game frame.
        const int RELAY_BATCH = 8192, RELAY_MAX = 32 * 1024 - 3, RELAY_QUEUE_MAX = 1 << 20;
        // Relay first (online overhaul): a relay carries the game once no direct path (or member) has answered for
        // relayAfter ms (--relay-after, default 1500; was 8000); the lobby relay's connection is opened after
        // RELAY_WARM_MS of that, so it is ready by then.
        const long UNREACHABLE_MS = 30000, RELAY_KEEP_MS = 60000, RELAY_WARM_MS = 500;
        long relayAfter = 1500;
        // Relay servers (G5R1, see RelayService), under L: ours (--relay) and the ones the lobby lists (the host's).
        // room: the party's room number on them (from the party key, so it changes with the key).
        readonly List<RelayServer> servers = new List<RelayServer>();
        byte[] room;
        const int SERVERS_MAX = 4;
        // NAT check: what each STUN server saw (address, when), and the verdict from two answers close in time.
        readonly Dictionary<string, KeyValuePair<IPEndPoint, long>> stunSeen = new Dictionary<string, KeyValuePair<IPEndPoint, long>>();
        string nat = "";
        long lastCounts = Util.Ms;
        ClientWebSocket relayWs;
        string relayState = "off", relayError = "";
        bool relayWanted; long relayLastNeeded = -100000, relayRetryAt;
        readonly Dictionary<int, List<byte[]>> relayOut = new Dictionary<int, List<byte[]>>();
        int relayOutBytes; long relayFirstAt, relaySentMsgs, relaySentFrames, relayLastFlush = -100000;
        const int RELAY_COALESCE_MS = 2;
        readonly AutoResetEvent relayKick = new AutoResetEvent(false);
        // Why the relay is refused (relayState "refused") and until when (UTC; MinValue: not known).
        string relayReason = ""; DateTime relayUntil = DateTime.MinValue;
        // Why this player is out of the party (the lobby's 404 "reason", or the 4004 close of the relay connection).
        string goneReason = "", goneHint = "";
        // Slots the lobby no longer lists (a member that left or was kicked): their frames are ignored until the lobby
        // lists that slot again, so a link that lingers can't come back as a "new" member.
        readonly Dictionary<int, long> departed = new Dictionary<int, long>();
        long departedBeat = -100000;
        // The host's kick: the last answer, for the launcher.
        Dictionary<string, object> kickResult; int kickN;
        // The host check (under L): the round now or last (0: none), when it started and ends here, when this PC's own
        // burst is due (-1: not); what this PC measured of each member's burst (slot -> {jitter ms, loss %}, posted as
        // "upq"); what the others measured (from the lobby: receiver -> sender -> {jitter, loss}); the party's kind.
        uint checkRound; long checkAt = -100000, checkUntil = -100000, burstAt = -1; uint burstRound; bool checkDone;
        // Since 17 Dec evening: this PC's burst runs one at a time (bursting), a member's "start a check" is taken at most
        // once per PROBE_AGAIN_MS like the launcher's own, and what a check measured goes to the lobby with at most one
        // extra check-in per 2 s (upqNew). Before, any member of a public party could make every other member start a new
        // burst thread per frame it sent, and every burst piece with a new round number set off a check-in at once (an
        // upload flood, and the lobby's daily request budget used up for everyone).
        bool bursting, upqNew; long upqBeatAt = -100000, askLogAt = -100000;
        sealed class ProbeRx { public uint Round; public int Count, Got; public long LastAt; public readonly List<long> Transit = new List<long>(); }
        readonly Dictionary<int, ProbeRx> probeRx = new Dictionary<int, ProbeRx>();
        readonly Dictionary<int, int[]> upFrom = new Dictionary<int, int[]>();
        readonly Dictionary<int, Dictionary<int, int[]>> upViews = new Dictionary<int, Dictionary<int, int[]>>();
        string partyKind = "race";
        readonly Random testRnd = new Random();

        public Link(Options opts) { o = opts; }
        IPAddress VAddr(int s) { return IPAddress.Parse(o.Subnet + "." + s); }

        // ---- Start, lobby -------------------------------------------------------------------------------------------
        public int Run()
        {
            try { if (File.Exists(o.QuitFile)) File.Delete(o.QuitFile); } catch { }   // a stale one from an earlier run
            try { if (File.Exists(o.KickFile)) File.Delete(o.KickFile); } catch { }
            try { if (File.Exists(o.CheckFile)) File.Delete(o.CheckFile); } catch { }
            WriteStatus(new JavaScriptSerializer().Serialize(new Dictionary<string, object> {
                { "time", DateTime.UtcNow.ToString("o") }, { "state", "starting" }, { "code", o.Join ?? "" } }));
            tun = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
            Util.NoConnReset(tun);
            tun.ReceiveBufferSize = 4 << 20;   // room for a burst of resent stream pieces after a dropout
            tun.SendBufferSize = 1 << 20;
            tun.Bind(new IPEndPoint(IPAddress.Parse(o.Bind), o.Port));
            Util.Log("tunnel on {0}", Util.Str((IPEndPoint)tun.LocalEndPoint));
            localEp = LocalEndpoint();
            if (o.RelayAfter >= 0) relayAfter = o.RelayAfter;
            lock (L) foreach (string s in o.Relays) AddServer(s, false);
            new Thread(TunnelThread) { IsBackground = true, Name = "tunnel" }.Start();
            if (o.TestDelay.Count > 0 || o.TestJitter.Count > 0) new Thread(DelayThread) { IsBackground = true, Name = "delay" }.Start();
            if (!o.NoStun)
            {
                ResolveStun();
                AskStun(Util.Ms, true);   // both servers at once: the NAT check compares their answers
                for (int i = 0; i < 15 && publicEp == null; i++) Thread.Sleep(100);
                if (publicEp == null) Util.Log("no answer from STUN yet: joining without a public address (it is posted when it comes)");
            }
            if (!Enter()) return exitCode;
            Util.Out("@code " + code);
            Util.Out("@slot " + slot);
            Util.Out("@address " + self);
            var all = new List<string>();
            for (int s = 1; s <= MAX_SLOT; s++) all.Add(VAddr(s).ToString());
            Util.Out("@peers " + string.Join(",", all.ToArray()));
            new Thread(TickThread) { IsBackground = true, Name = "tick" }.Start();
            new Thread(PortsThread) { IsBackground = true, Name = "ports" }.Start();
            new Thread(LobbyThread) { IsBackground = true, Name = "lobby" }.Start();
            new Thread(RelayThread) { IsBackground = true, Name = "relay" }.Start();
            new Thread(ServersThread) { IsBackground = true, Name = "servers" }.Start();
            new Thread(InputThread) { IsBackground = true, Name = "input" }.Start();
            if (o.NoDirect) Util.Log("test: GT5_LINK_NO_DIRECT is set, so no direct path is used");
            Console.CancelKeyPress += delegate (object sender, ConsoleCancelEventArgs e) { e.Cancel = true; Stop(0); };
            done.WaitOne();
            Util.Flush();
            return exitCode;
        }

        IPEndPoint LocalEndpoint()
        {
            int port = ((IPEndPoint)tun.LocalEndPoint).Port;
            IPAddress a = null;
            if (o.LocalIp != null) IPAddress.TryParse(o.LocalIp, out a);
            else if (o.Bind != "0.0.0.0") a = IPAddress.Parse(o.Bind);
            else
            {
                try
                {   // a UDP "connect" sends nothing: it only picks the adapter with the default route
                    using (var s = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp)) { s.Connect("8.8.8.8", 53); a = ((IPEndPoint)s.LocalEndPoint).Address; }
                }
                catch { }
            }
            return a == null ? null : new IPEndPoint(a, port);
        }

        bool Enter()
        {
            Dictionary<string, object> r; int status;
            try
            {
                if (o.Resume)
                {
                    var js = new JavaScriptSerializer();
                    var sess = (Dictionary<string, object>)js.DeserializeObject(File.ReadAllText(o.Session));
                    code = (string)sess["code"]; token = (string)sess["token"];
                    if (sess.ContainsKey("lobby") && o.LobbyGiven == false) o.Lobby = (string)sess["lobby"];
                    if (sess.ContainsKey("hide_name") && sess["hide_name"] is bool && (bool)sess["hide_name"]) o.HideName = true;
                    if (sess.ContainsKey("no_relay") && sess["no_relay"] is bool && (bool)sess["no_relay"]) o.NoRelay = true;
                    r = Http.Post(o.Lobby + "/api/beat", BeatBody(), out status);
                    if (status == 404)
                    {
                        goneReason = OutReason(r);
                        Util.Out("@gone");
                        Util.Log("that party is gone for this player: {0}", GoneText());
                        try { File.Delete(o.Session); } catch { }
                        WriteStatus(new JavaScriptSerializer().Serialize(new Dictionary<string, object> {
                            { "time", DateTime.UtcNow.ToString("o") }, { "state", "gone" }, { "reason", goneReason }, { "error", GoneText() }, { "code", code ?? "" } }));
                        exitCode = 3;
                        return false;
                    }
                    if (status == 200) Util.Log("back in party {0}", code);
                }
                else if (o.Host != null)
                {
                    var b = new Dictionary<string, object> { { "name", o.Host }, { "host", o.Name }, { "game", o.Game }, { "region", o.Region },
                                                             { "slots", o.Slots }, { "password", o.Password }, { "note", o.Note },
                                                             { "visibility", o.Private ? "private" : "public" }, { "show_name", !o.HideName },
                                                             { "rekey", 1 }, { "kind", o.Kind } };
                    // The host's relay servers: the lobby lists them to the members (a lobby from before the online
                    // overhaul ignores the field).
                    if (o.Relays.Count > 0) b["relays"] = o.Relays.ToArray();
                    AddEndpoints(b);
                    r = Http.Post(o.Lobby + "/api/host", b, out status);
                }
                else
                {
                    var b = new Dictionary<string, object> { { "code", o.Join }, { "name", o.Name }, { "game", o.Game }, { "password", o.Password },
                                                             { "show_name", !o.HideName }, { "rekey", 1 } };
                    AddEndpoints(b);
                    r = Http.Post(o.Lobby + "/api/join", b, out status);
                }
            }
            catch (Exception e)
            {
                Util.Log("the lobby can't be reached: {0}", e.Message);
                Ended("unreachable", "The party list can't be reached right now. Check the internet connection and try again.");
                exitCode = 2;
                return false;
            }
            if (status != 200)
            {
                string why = r != null && r.ContainsKey("error") ? Convert.ToString(r["error"]) : ("HTTP " + status);
                Util.Log("the lobby said no: {0}", why);
                Ended(status >= 500 ? "unreachable" : "refused", why);
                exitCode = 2;
                return false;
            }
            lock (L)
            {
                if (r.ContainsKey("code")) code = (string)r["code"];
                if (r.ContainsKey("token")) token = (string)r["token"];
                slot = Convert.ToInt32(r["slot"]);
                self = VAddr(slot);
                byte[] key = KeyOf(r, "key");
                if (key == null) { Util.Log("the lobby gave no party key"); Ended("refused", "The party list answered without a party key."); exitCode = 2; return false; }
                Apply(r);   // takes the key (and the old one, if the key changed a moment ago)
            }
            var js2 = new JavaScriptSerializer();
            File.WriteAllText(o.Session, js2.Serialize(new Dictionary<string, object> { { "lobby", o.Lobby }, { "code", code }, { "token", token }, { "slot", slot },
                                                                                        { "hide_name", o.HideName }, { "no_relay", o.NoRelay } }));
            Util.Log("in party {0} \"{1}\" as slot {2} ({3})", code, partyName, slot, self);
            return true;
        }

        void AddEndpoints(Dictionary<string, object> b)
        {
            lock (L)
            {
                if (publicEp != null) b["endpoint"] = Util.Str(publicEp);
                if (localEp != null) b["local"] = Util.Str(localEp);
            }
        }
        Dictionary<string, object> BeatBody()
        {
            var b = new Dictionary<string, object> { { "code", code }, { "token", token }, { "show_name", !o.HideName }, { "rekey", 1 } };
            AddEndpoints(b);
            lock (L)
            {
                var rt = new Dictionary<string, object>();
                foreach (var p in peers.Values)
                    if (p.Samples >= 3 && (p.State == "direct" || p.State == "relayed")) rt[p.Slot.ToString()] = (int)Math.Round(p.Rtt);
                b["rtts"] = rt;
                b["play"] = PlayOf(myUdp, myTcp);
                // The host check: what this PC measured of each member's burst (only once a check ran here).
                if (upFrom.Count > 0 || checkRound != 0)
                {
                    var uq = new Dictionary<string, object>();
                    foreach (var kv in upFrom) uq[kv.Key.ToString()] = new[] { kv.Value[0], kv.Value[1] };
                    b["upq"] = uq;
                }
            }
            return b;
        }

        // A 32-byte key in hex from a lobby answer, or null.
        static byte[] KeyOf(Dictionary<string, object> r, string name)
        {
            try
            {
                byte[] k = Util.Hex(r != null && r.ContainsKey(name) ? r[name] as string : null);
                return k != null && k.Length == 32 ? k : null;
            }
            catch (FormatException) { return null; }
        }
        bool PrevKeyOn(long now) { return cryptPrev != null && now < prevUntil; }

        // Under L: the party key from a lobby answer (join, resume, every check-in, the host's kick). A new one means a
        // member was taken out: the members known now may still have only the old one, which the lobby lists as
        // key_prev for a while (key_prev_ms); it is taken that long and used for them until they are heard under the
        // new one.
        void SetKeys(Dictionary<string, object> r)
        {
            byte[] k = KeyOf(r, "key");
            if (k == null) return;
            string hex = ((string)r["key"]).ToLowerInvariant();
            long now = Util.Ms;
            if (hex != keyHex)
            {
                bool change = crypt != null;
                crypt = new Crypt(k);
                keyHex = hex;
                room = RoomOf(k);   // a new room on the relay servers: register there at once
                foreach (var s in servers) { s.LastHello = -100000; s.Present = 0; }
                if (change)
                {
                    keyChanges++;
                    foreach (var p in peers.Values) p.OldKey = true;
                    Util.Log("the party key changed (a member was taken out of the party)");
                }
            }
            byte[] kp = KeyOf(r, "key_prev");
            long left = 0;
            try { if (r.ContainsKey("key_prev_ms")) left = Convert.ToInt64(r["key_prev_ms"]); } catch { }
            if (kp != null && left > 0)
            {
                string phex = ((string)r["key_prev"]).ToLowerInvariant();
                if (phex != keyHex)
                {
                    prevUntil = now + Math.Min(left, 120000);
                    if (phex != keyPrevHex || cryptPrev == null)
                    {
                        if (phex != keyPrevHex) Util.Log("the old party key is still taken for {0:0} s", left / 1000.0);
                        cryptPrev = new Crypt(kp); keyPrevHex = phex;
                    }
                }
            }
            else if (cryptPrev != null) prevUntil = Math.Min(prevUntil, now);   // the lobby no longer lists it: dropped at the next tick
        }

        // Under L: the party and its members from a lobby answer.
        void Apply(Dictionary<string, object> r)
        {
            SetKeys(r);
            var party = r.ContainsKey("party") ? r["party"] as Dictionary<string, object> : null;
            if (party != null && party.ContainsKey("name")) partyName = (string)party["name"];
            if (party != null && party.ContainsKey("kind")) partyKind = Convert.ToString(party["kind"]) == "cruise" ? "cruise" : "race";
            // Why the lobby relay is closed to this player now (lobby since 4 Dec): the plain reason while it is refused.
            var rb = r.ContainsKey("relay_block") ? r["relay_block"] as Dictionary<string, object> : null;
            if (rb != null && relayState == "refused")
            {
                string why = rb.ContainsKey("reason") ? Convert.ToString(rb["reason"]) : "";
                if (why == "day" || why == "flood" || why == "party" || why == "address")
                {
                    long ms = 0;
                    try { ms = Convert.ToInt64(rb["until"]); } catch { }
                    if (why != relayReason) Util.Log("lobby relay: the lobby says {0}", RelayText(why));
                    relayReason = why; relayError = RelayText(why);
                    if (ms > 0) relayUntil = new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc).AddMilliseconds(ms);
                }
            }
            if (r.ContainsKey("visibility") && r["visibility"] is string) visibility = (string)r["visibility"];
            // The relay servers the lobby lists (the host's, and any the lobby's owner runs): taken next to ours.
            var rl = r.ContainsKey("relays") ? r["relays"] as object[] : null;
            if (rl != null) foreach (object x in rl) if (x is string) AddServer((string)x, true);
            var seen = new HashSet<int>();
            var list = r.ContainsKey("members") ? r["members"] as object[] : null;
            if (list == null) return;
            long now = Util.Ms;
            foreach (object x in list)
            {
                var m = x as Dictionary<string, object>;
                if (m == null) continue;
                int s = Convert.ToInt32(m["slot"]);
                if (s < 1 || s > MAX_SLOT) continue;
                if (m.ContainsKey("host") && m["host"] is bool && (bool)m["host"]) hostSlot = s;
                var rt = m.ContainsKey("rtts") ? m["rtts"] as Dictionary<string, object> : null;
                if (rt != null)
                {
                    var v = new Dictionary<int, int>();
                    foreach (var kv in rt) { int k; if (int.TryParse(kv.Key, out k)) v[k] = Convert.ToInt32(kv.Value); }
                    views[s] = v;
                }
                var uq = m.ContainsKey("upq") ? m["upq"] as Dictionary<string, object> : null;
                if (uq != null)
                {
                    var v = new Dictionary<int, int[]>();
                    foreach (var kv in uq)
                    {
                        int k; var a = kv.Value as object[];
                        if (int.TryParse(kv.Key, out k) && a != null && a.Length >= 2)
                            try { v[k] = new[] { Convert.ToInt32(a[0]), Convert.ToInt32(a[1]) }; } catch { }
                    }
                    upViews[s] = v;
                }
                if (s == slot) { if (m.ContainsKey("name")) myName = (string)m["name"]; continue; }
                seen.Add(s);
                departed.Remove(s);
                Peer p;
                if (!peers.TryGetValue(s, out p)) { p = new Peer { Slot = s, OldKey = PrevKeyOn(now) }; peers[s] = p; Util.Log("slot {0} joined", s); }
                p.Name = m.ContainsKey("name") ? (string)m["name"] : "";
                p.OnRelay = m.ContainsKey("relay") && m["relay"] is bool && (bool)m["relay"];
                var pub = Util.ParseEp(m.ContainsKey("endpoint") ? m["endpoint"] : null);
                var loc = Util.ParseEp(m.ContainsKey("local") ? m["local"] : null);
                if (pub != null && !pub.Equals(p.Pub)) { p.Pub = pub; p.LastPunch = 0; }
                if (loc != null && !loc.Equals(p.Loc)) { p.Loc = loc; p.LastPunch = 0; }
            }
            var goneSlots = new List<int>();
            foreach (int s in peers.Keys) if (!seen.Contains(s)) goneSlots.Add(s);
            foreach (int s in goneSlots)
            {
                Util.Log("slot {0} ({1}) left the party", s, peers[s].Name);
                peers.Remove(s);
                departed[s] = now;
                views.Remove(s);
                upViews.Remove(s); upFrom.Remove(s); probeRx.Remove(s);
                var drop = new List<Stream>();
                foreach (var st in streams.Values) if (st.Peer == s) drop.Add(st);
                foreach (var st in drop) Abort(st, false);
            }
        }

        void LobbyThread()
        {
            int wait = 5000;
            while (!stopping)
            {
                beatNow.WaitOne(wait);
                if (stopping) break;
                int status; Dictionary<string, object> r;
                try { r = Http.Post(o.Lobby + "/api/beat", BeatBody(), out status); }
                catch (Exception e) { lock (L) lobbyState = "retrying (" + e.Message + ")"; wait = 2000; continue; }
                if (status == 404)
                {
                    lock (L) { lobbyState = "gone"; goneReason = OutReason(r); }
                    gone = true;
                    Util.Out("@gone");
                    Util.Log("the party is gone for this player: {0}", GoneText());
                    try { File.Delete(o.Session); } catch { }
                    Stop(3);
                    return;
                }
                if (status != 200) { lock (L) lobbyState = "retrying (HTTP " + status + ")"; wait = 2000; continue; }
                lock (L) { lobbyState = "ok"; Apply(r); }
                wait = 5000;
            }
        }

        void InputThread()
        {
            string line;
            while ((line = Console.ReadLine()) != null)   // the launcher may close our input when it exits: that is not "quit"
                if (line.Trim() == "quit") { Stop(0); return; }
        }

        void Stop(int code)
        {
            if (stopping) return;
            stopping = true;
            exitCode = code;
            if (!gone)
            {
                int status;
                try { Http.Post(o.Lobby + "/api/leave", new Dictionary<string, object> { { "code", this.code }, { "token", token } }, out status); Util.Log("left the party"); }
                catch (Exception e) { Util.Log("couldn't tell the lobby we left ({0}): the slot frees itself in 2 minutes", e.Message); }
                try { File.Delete(o.Session); } catch { }
            }
            RelayClose("leaving");
            string json;
            lock (L) { json = StatusJson(gone ? "gone" : "stopped"); foreach (var st in new List<Stream>(streams.Values)) Abort(st, true); }
            WriteStatus(json, true);
            done.Set();
        }

        public void Failed(string why) { Ended("error", why); }

        // Status for a start that didn't get into the party: state refused / unreachable / gone, and a plain reason.
        void Ended(string state, string error)
        {
            WriteStatus(new JavaScriptSerializer().Serialize(new Dictionary<string, object> {
                { "time", DateTime.UtcNow.ToString("o") }, { "state", state }, { "error", error }, { "code", code ?? o.Join ?? "" } }));
        }

        // Why the lobby says this player is out (its 404's "reason"; an older lobby gives none: then what the relay's
        // 4004 close said, if it came first).
        string OutReason(Dictionary<string, object> r)
        {
            string why = r != null && r.ContainsKey("reason") ? Convert.ToString(r["reason"]) : "";
            if (why == "") why = goneHint;
            return why == "kicked" || why == "removed" || why == "closed" || why == "expired" ? why : "";
        }
        string GoneText()
        {
            switch (goneReason)
            {
                case "kicked": return "The host removed you from the party.";
                case "removed": return "You were removed from the party.";
                case "closed": return "This party was closed.";
                case "expired": return "Your place in the party was given up after 2 minutes without contact.";
                default: return "The party is gone: it was closed, or this player's place in it was given up.";
            }
        }
        // The lobby relay's refusals, in plain words: what happens and when it works again.
        static string RelayText(string why)
        {
            switch (why)
            {
                case "flood": return "Too much was sent through the lobby relay at once, so it is paused for this player for 10 minutes. Direct connections still work.";
                case "party": return "This party has used its share of the lobby relay for today. It works again at 00:00 UTC. Direct connections still work.";
                case "address": return "This internet connection has used its share of the lobby relay for today. It works again at 00:00 UTC. Direct connections still work.";
                case "day": return "The lobby relay has reached today's limit. It works again at 00:00 UTC. Direct connections still work.";
                case "member": return "The lobby relay doesn't know this party member.";
                case "windows": return "The lobby relay needs Windows 8 or newer.";
                default: return "The lobby relay isn't available right now. The link tries again by itself.";
            }
        }
        static string RelayShort(string why)
        {
            switch (why)
            {
                case "flood": return "the lobby relay is paused for this player for 10 minutes";
                case "party": return "this party has used its lobby relay share for today";
                case "address": return "this internet connection has used its lobby relay share for today";
                case "day": return "the lobby relay has reached today's limit";
                case "windows": return "the lobby relay needs Windows 8 or newer";
                default: return "the lobby relay isn't available right now";
            }
        }
        static DateTime NextUtcMidnight() { return DateTime.UtcNow.Date.AddDays(1); }

        // The host's kick (the launcher writes the member's slot to the kick file): on its own thread, like a check-in.
        void Kick(int target)
        {
            string name; bool host; int n;
            lock (L) { name = NameOf(target); host = hostSlot == slot && slot != 0; n = ++kickN; }
            var res = new Dictionary<string, object> { { "n", n }, { "slot", target }, { "name", name }, { "ok", false }, { "error", "" } };
            if (!host) res["error"] = "Only the host can kick a player.";
            else if (target == slot) res["error"] = "The host can't kick itself: leave the party instead.";
            else
            {
                try
                {
                    int status;
                    var r = Http.Post(o.Lobby + "/api/kick", new Dictionary<string, object> { { "code", code }, { "token", token }, { "slot", target } }, out status);
                    if (status == 200 && r != null)
                    {
                        res["ok"] = true;
                        lock (L) Apply(r);
                        Util.Log("kicked slot {0} ({1}) from the party", target, name);
                    }
                    else
                    {
                        res["error"] = r != null && r.ContainsKey("error") ? Convert.ToString(r["error"]) : "HTTP " + status;
                        Util.Log("couldn't kick slot {0} ({1}): {2}", target, name, res["error"]);
                    }
                }
                catch (Exception e) { res["error"] = "The party list can't be reached right now."; Util.Log("couldn't kick slot {0}: {1}", target, e.Message); }
            }
            lock (L) kickResult = res;
        }

        // ---- STUN ---------------------------------------------------------------------------------------------------
        void ResolveStun()
        {
            var list = new List<IPEndPoint>();
            foreach (string s in StunServers)
            {
                try
                {
                    int c = s.LastIndexOf(':');
                    foreach (var a in Dns.GetHostAddresses(s.Substring(0, c)))
                        if (a.AddressFamily == AddressFamily.InterNetwork) { list.Add(new IPEndPoint(a, int.Parse(s.Substring(c + 1)))); break; }
                }
                catch { }
            }
            lock (L) stun = list.ToArray();
            if (list.Count == 0) Util.Log("STUN servers can't be found right now");
        }
        // all: ask every STUN server (one request id, so each answer is taken), not just the next in turn.
        void AskStun(long now, bool all = false)
        {
            var to = new List<IPEndPoint>();
            var b = new byte[20];
            lock (L)
            {
                if (stun.Length == 0) return;
                if (all) to.AddRange(stun); else to.Add(stun[stunTurn++ % stun.Length]);
                stunTx = new byte[12];
                new Random().NextBytes(stunTx);
                lastStunAsk = now;
                b[1] = 0x01;                                  // binding request, no attributes
                b[4] = 0x21; b[5] = 0x12; b[6] = 0xA4; b[7] = 0x42;
                Buffer.BlockCopy(stunTx, 0, b, 8, 12);
            }
            foreach (var ep in to) RawSend(b, ep);
        }

        // Under L: the NAT check, from what two STUN servers saw within 5 s of each other: "same" (one public port
        // for every destination: punching can work), "port" (a new port per destination: a direct path needs the other
        // player's router to be open), "address" (two public addresses), "" (not known yet). Logged when it changes.
        void NatCheck(string server, IPEndPoint me, long now)
        {
            stunSeen[server] = new KeyValuePair<IPEndPoint, long>(me, now);
            KeyValuePair<IPEndPoint, long> other = default(KeyValuePair<IPEndPoint, long>);
            bool found = false;
            foreach (var kv in stunSeen)
                if (kv.Key != server && Math.Abs(kv.Value.Value - now) <= 5000) { other = kv.Value; found = true; break; }
            if (!found) return;
            var a = me; var b = other.Key;
            string v = a.Equals(b) ? "same" : a.Address.Equals(b.Address) ? "port" : "address";
            if (v == nat) return;
            nat = v;
            int own = ((IPEndPoint)tun.LocalEndPoint).Port;
            if (v == "same")
                Util.Log("NAT check: both STUN servers see this PC at {0}: its router keeps one port for every destination, so direct paths can work{1}",
                         Util.Str(a), a.Port == own ? " (it even kept this PC's own port)" : "");
            else if (v == "port")
                Util.Log("NAT check: the STUN servers see this PC at {0} and {1}: its router gives each destination its own port, so a direct path works only when the other player's router is open; otherwise a relay carries the game",
                         Util.Str(a), Util.Str(b));
            else
                Util.Log("NAT check: the STUN servers see this PC at two public addresses ({0} and {1}): direct paths may not work; a relay carries the game then",
                         Util.Str(a), Util.Str(b));
        }
        // A binding success answer: the address this socket has on the internet.
        public static IPEndPoint ParseStun(byte[] b, int n, byte[] tx)
        {
            if (n < 20 || b[0] != 0x01 || b[1] != 0x01 || b[4] != 0x21 || b[5] != 0x12 || b[6] != 0xA4 || b[7] != 0x42) return null;
            if (tx != null) for (int i = 0; i < 12; i++) if (b[8 + i] != tx[i]) return null;
            int at = 20, end = Math.Min(n, 20 + Util.R16(b, 2));
            IPEndPoint plain = null;
            while (at + 4 <= end)
            {
                int type = Util.R16(b, at), len = Util.R16(b, at + 2), v = at + 4;
                if (v + len > end) break;
                if ((type == 0x0020 || type == 0x0001) && len >= 8 && b[v + 1] == 0x01)
                {
                    int port = Util.R16(b, v + 2);
                    var a = new byte[] { b[v + 4], b[v + 5], b[v + 6], b[v + 7] };
                    if (type == 0x0020)
                    {
                        port ^= 0x2112;
                        a[0] ^= 0x21; a[1] ^= 0x12; a[2] ^= 0xA4; a[3] ^= 0x42;
                        return new IPEndPoint(new IPAddress(a), port);
                    }
                    plain = new IPEndPoint(new IPAddress(a), port);
                }
                at = v + ((len + 3) & ~3);
            }
            return plain;
        }

        // ---- The tunnel socket --------------------------------------------------------------------------------------
        void RawSend(byte[] b, IPEndPoint to)
        {
            if (to == null || Util.Ms < dropUntil || o.NoDirect) return;
            int ms, jit, loss;
            if (o.TestLoss.TryGetValue(to.Port, out loss))
                lock (testRnd) if (testRnd.Next(100) < loss) return;   // test only: a line that loses some
            bool slow = o.TestDelay.TryGetValue(to.Port, out ms);
            if (o.TestJitter.TryGetValue(to.Port, out jit)) { slow = true; lock (testRnd) ms += testRnd.Next(jit + 1); }   // test only: an uneven line
            if (slow)
            {   // test only: a slow line to that tunnel port
                lock (delayed) delayed.Add(new KeyValuePair<long, KeyValuePair<byte[], IPEndPoint>>(Util.Ms + ms, new KeyValuePair<byte[], IPEndPoint>(b, to)));
                return;
            }
            try { tun.SendTo(b, to); } catch (Exception) { }
        }
        void DelayThread()
        {
            while (!stopping)
            {
                Thread.Sleep(2);
                var due = new List<KeyValuePair<byte[], IPEndPoint>>();
                long now = Util.Ms;
                lock (delayed)
                {
                    for (int i = 0; i < delayed.Count; i++) if (delayed[i].Key <= now) { due.Add(delayed[i].Value); delayed.RemoveAt(i--); }
                }
                foreach (var d in due) try { tun.SendTo(d.Key, d.Value); } catch { }
            }
        }

        void TunnelThread()
        {
            var buf = new byte[65536];
            while (!stopping)
            {
                EndPoint from = new IPEndPoint(IPAddress.Any, 0);
                int n;
                try { n = tun.ReceiveFrom(buf, ref from); }
                catch (ObjectDisposedException) { return; }
                catch (SocketException) { Thread.Sleep(50); continue; }
                // A relay server's packet ("G5R1") still comes in under the test switch GT5_LINK_NO_DIRECT.
                bool fromServer = n >= 5 && buf[0] == 'G' && buf[1] == '5' && buf[2] == 'R' && buf[3] == '1';
                if (Util.Ms < dropUntil || (o.NoDirect && !fromServer)) continue;
                var x = (IPEndPoint)from;
                if (fromServer)
                {
                    lock (L) { try { ServerPacket(buf, n, x); } catch (Exception e) { Util.Log("bad relay server packet: {0}", e.Message); } }
                    continue;
                }
                if (n >= 20 && buf[0] == 0x01 && buf[1] == 0x01)
                {
                    IPEndPoint me;
                    lock (L) me = ParseStun(buf, n, stunTx);
                    if (me != null)
                    {
                        bool changed;
                        lock (L) { changed = !me.Equals(publicEp); if (changed) publicEp = me; NatCheck(Util.Str(x), me, Util.Ms); }
                        if (changed) { Util.Log("public address {0}", Util.Str(me)); beatNow.Set(); }
                    }
                    continue;
                }
                lock (L) { try { Frame(buf, n, x); } catch (Exception e) { Util.Log("bad frame from {0}: {1}", Util.Str(x), e.Message); } }
            }
        }

        // Under L. lobbySrc: the slot the lobby relay says it came from (0 for the tunnel socket); serverSrc: the slot
        // relay server via says it came from.
        void Frame(byte[] buf, int n, IPEndPoint from, int lobbySrc = 0, int serverSrc = 0, RelayServer via = null)
        {
            if (crypt == null || !Crypt.Looks(buf, n)) return;
            long now = Util.Ms;
            // The party key, or for a while after a key change the old one (k: the one it was made with).
            Crypt k = crypt;
            if (!crypt.Verify(buf, n))
            {
                if (PrevKeyOn(now) && cryptPrev.Verify(buf, n)) k = cryptPrev;
                else { BadKey(buf[5], now); return; }
            }
            byte type = buf[4]; int src = buf[5], dst = buf[6]; bool relayed = buf[7] != 0 || lobbySrc != 0 || serverSrc != 0;
            if (src == slot || src < 1 || src > MAX_SLOT) return;
            if (lobbySrc != 0 && (src != lobbySrc || dst != slot)) return;
            if (serverSrc != 0 && (src != serverSrc || dst != slot)) return;
            Peer p;
            if (!peers.TryGetValue(src, out p))
            {
                if (departed.ContainsKey(src))
                {   // the lobby took that slot out: ignored until the lobby lists it again (a new member who got the slot
                    // shows up at the next check-in, asked for here at most every 2 s)
                    if (now - departedBeat >= 2000) { departedBeat = now; beatNow.Set(); }
                    return;
                }
                p = new Peer { Slot = src, OldKey = k != crypt }; peers[src] = p; beatNow.Set();   // a check-in now fills in the name
            }
            if (k == crypt) p.OldKey = false;   // it has the new key: everything to it goes under that one now
            if (dst != slot)
            {   // pass it on: a member that can't reach dst directly sends through us. Its number is not checked
                // here (dst does that), so it only counts as heard from the address we know; it never moves it.
                if (!relayed && p.Active != null && p.Active.Equals(from)) p.LastRecv = now;
                Peer d;
                if (!relayed && peers.TryGetValue(dst, out d) && d.Direct(now))
                {
                    var copy = new byte[n];
                    Buffer.BlockCopy(buf, 0, copy, 0, n);
                    copy[7] = 1;
                    RawSend(copy, d.Active);
                }
                return;
            }
            if (!p.Accept(Util.R64(buf, 8))) return;   // a copy, or replayed
            // Only a new frame moves the member's address: a copy sent again from elsewhere can't redirect them.
            if (!relayed) { if (p.Active == null || !p.Active.Equals(from)) p.Active = from; p.LastRecv = now; p.Got[0]++; }
            if (serverSrc != 0)
            {   // answer the same way; it is on that server, whatever the server said last
                p.LastServerRecv = now; p.Server = via; p.UseServer = true; via.Present |= 1u << src; p.Got[2]++;
            }
            else if (lobbySrc != 0) { p.LastLobbyRecv = now; if (!o.NoRelay) p.Lobby = true; p.Got[3]++; }   // answer the same way
            else if (relayed) { p.LastRelayRecv = now; p.Got[1]++; }
            byte[] pl = k.Open(buf, n);
            switch (type)
            {
                case T_PING:
                    if (pl.Length >= 12) p.Bitmap = Util.R32(pl, 8);
                    {
                        var b = new List<byte>(12);
                        Util.U64(b, Util.R64(pl, 0));
                        Util.U32(b, MyBitmap(now));
                        byte[] f = k.Make(T_PONG, slot, src, ++seq, b.ToArray());   // under the key the ping came with
                        if (relayed) Send(p, f, now); else RawSend(f, from);
                    }
                    break;
                case T_PONG:
                    if (pl.Length >= 12)
                    {
                        double sample = now - (long)Util.R64(pl, 0);
                        if (sample >= 0 && sample < 10000) p.AddSample(sample);
                        p.Bitmap = Util.R32(pl, 8);
                    }
                    break;
                case T_UDP: GameUdp(p, pl); break;
                case T_PORTS: Ports(p, pl); break;
                case T_DATA: Data(p, pl, now); break;
                case T_ACK: Ack(p, pl, now); break;
                case T_RST:
                    {
                        Stream st;
                        if (pl.Length >= 4 && streams.TryGetValue(Util.R32(pl, 0), out st) && st.Peer == p.Slot) Abort(st, false);
                    }
                    break;
                case T_PROBE: if (!relayed) ProbeIn(p, pl, now); break;   // only a straight burst says how the sender's upload is
                case T_PROBE_ASK: ProbeAsk(p, pl, now); break;
            }
        }

        // ---- The host check (65 wants) -----------------------------------------------------------------------------
        // Under L: start one for the whole party (the launcher's check file): each member gets its turn, one after the
        // other, so the bursts don't load each other's lines; this PC tells the others theirs.
        void StartCheck(long now)
        {
            if (crypt == null) return;
            if (now - checkAt < PROBE_AGAIN_MS) { Util.Log("host check: one ran {0:0} s ago; wait a little", (now - checkAt) / 1000.0); return; }
            var order = new List<int> { slot };
            foreach (var p in peers.Values) if (p.State == "direct" || p.State == "relayed") order.Add(p.Slot);
            if (order.Count < 2) { Util.Log("host check: nobody else is connected yet"); return; }
            order.Sort();
            uint round = (uint)(now & 0xFFFFFF) | ((uint)slot << 24);
            if (round == 0) round = 1;
            long total = 600 + order.Count * PROBE_TURN_MS + 1500;
            BeginCheck(round, now, total);
            for (int i = 0; i < order.Count; i++)
            {
                long at = 600 + i * PROBE_TURN_MS;
                if (order[i] == slot) { burstAt = now + at; burstRound = round; continue; }
                var b = new List<byte>(12);
                Util.U32(b, round); Util.U32(b, (uint)at); Util.U32(b, (uint)total);
                SendTo(order[i], T_PROBE_ASK, b.ToArray());
            }
            Util.Log("host check started: {0} members, about {1:0} s", order.Count, total / 1000.0);
        }
        void BeginCheck(uint round, long now, long total)
        {
            checkRound = round; checkAt = now; checkUntil = now + total; checkDone = false;
            upFrom.Clear(); probeRx.Clear();   // a new check: only what it measures counts (posted empty until then)
        }
        // Under L: another member started a check: this PC's burst is due in the given time.
        void ProbeAsk(Peer p, byte[] pl, long now)
        {
            if (pl.Length < 12) return;
            uint round = Util.R32(pl, 0); long at = Util.R32(pl, 4), total = Util.R32(pl, 8);
            if (round == 0 || round == checkRound || at > 120000 || total > 120000) return;
            if (now - checkAt < PROBE_AGAIN_MS || bursting)
            {
                if (now - askLogAt >= 5000) { askLogAt = now; Util.Log("host check asked by slot {0}: one ran {1:0} s ago here, not again yet", p.Slot, (now - checkAt) / 1000.0); }
                return;
            }
            BeginCheck(round, now, total);
            burstAt = now + at; burstRound = round;
            Util.Log("host check started by slot {0}: this PC's turn in {1:0.0} s", p.Slot, at / 1000.0);
        }
        // This PC's burst, on its own thread: PROBE_COUNT pieces, one every PROBE_EVERY_MS, to every member reached
        // straight (not through a member or a relay: that would measure them, and load the relays). Each piece has the
        // round, its number, how many there are, and when it left (us, this PC's clock: only differences count).
        void Burst(object roundObj)
        {
            uint round = (uint)roundObj;
            long start = Util.Ms;
            int sentTo = 0;
            try
            {
                for (int i = 0; i < PROBE_COUNT && !stopping; i++)
                {
                    lock (L)
                    {
                        long now = Util.Ms;
                        foreach (var p in peers.Values)
                        {
                            if (!p.Direct(now)) continue;
                            var b = new List<byte>(PROBE_BYTES);
                            Util.U32(b, round); Util.U16(b, i); Util.U16(b, PROBE_COUNT); Util.U64(b, (ulong)Util.Us);
                            while (b.Count < PROBE_BYTES) b.Add(0);
                            RawSend(CryptFor(p, now).Make(T_PROBE, slot, p.Slot, ++seq, b.ToArray()), p.Active);
                            if (i == 0) sentTo++;
                        }
                    }
                    long next = start + (i + 1) * PROBE_EVERY_MS, wait = next - Util.Ms;
                    if (wait > 0) Thread.Sleep((int)wait);
                }
            }
            finally { lock (L) bursting = false; }
            Util.Log("host check: this PC's burst went to {0} member(s) in {1:0.0} s", sentTo, (Util.Ms - start) / 1000.0);
        }
        // Under L: a piece of a member's burst.
        void ProbeIn(Peer p, byte[] pl, long now)
        {
            if (pl.Length < 16) return;
            uint round = Util.R32(pl, 0);
            int count = Util.R16(pl, 6);
            long sent = (long)Util.R64(pl, 8);
            if (count < 1 || count > 1000) return;
            ProbeRx rx;
            if (!probeRx.TryGetValue(p.Slot, out rx) || rx.Round != round)
            {
                if (rx != null && rx.Got > 0) ProbeDone(p.Slot, rx);
                rx = new ProbeRx { Round = round, Count = count };
                probeRx[p.Slot] = rx;
            }
            rx.Got++; rx.LastAt = now;
            rx.Transit.Add(Util.Us - sent);
            if (rx.Got >= rx.Count) { ProbeDone(p.Slot, rx); probeRx.Remove(p.Slot); }
        }
        // Under L: a burst is over (all came, or nothing more for 1.5 s): how unevenly it came and how much was lost.
        void ProbeDone(int from, ProbeRx rx)
        {
            var t = new List<long>(rx.Transit);
            t.Sort();
            int jitter = 0;
            if (t.Count >= 2) jitter = (int)Math.Round((t[Math.Min(t.Count - 1, (int)Math.Ceiling(t.Count * 0.95) - 1)] - t[0]) / 1000.0);
            int lost = (int)Math.Round(100.0 * Math.Max(0, rx.Count - rx.Got) / rx.Count);
            upFrom[from] = new[] { Math.Max(0, Math.Min(10000, jitter)), Math.Max(0, Math.Min(100, lost)) };
            Util.Log("host check: slot {0}'s upload to this PC: {1} of {2} arrived, up to {3} ms uneven", from, rx.Got, rx.Count, jitter);
            upqNew = true;   // the others see it with the next check-in (CheckTick: soon, at most one extra every 2 s)
        }
        // Under L, every tick: the burst when it is due, bursts that went quiet, the end of the check.
        void CheckTick(long now)
        {
            if (burstAt >= 0 && now >= burstAt)
            {
                burstAt = -1;
                if (!bursting) { bursting = true; new Thread(Burst) { IsBackground = true, Name = "burst" }.Start(burstRound); }
            }
            if (upqNew && now - upqBeatAt >= 2000) { upqNew = false; upqBeatAt = now; beatNow.Set(); }
            var quiet = new List<int>();
            foreach (var kv in probeRx) if (now - kv.Value.LastAt > 1500) quiet.Add(kv.Key);
            foreach (int s in quiet) { ProbeDone(s, probeRx[s]); probeRx.Remove(s); }
            if (!checkDone && checkRound != 0 && now >= checkUntil && probeRx.Count == 0) { checkDone = true; Util.Log("host check done"); }
        }
        // Under L: how the upload of member 'sender' reached member 'receiver' in the last check, or null.
        int[] UpOf(int receiver, int sender)
        {
            if (receiver == slot) { int[] q; return upFrom.TryGetValue(sender, out q) ? q : null; }
            Dictionary<int, int[]> v; int[] r;
            return upViews.TryGetValue(receiver, out v) && v.TryGetValue(sender, out r) ? r : null;
        }

        // Under L: a frame that looks like ours but matches neither key. From a member we know, it most likely means
        // the key changed and that member heard it first: check in now (at most every 3 s) to get the new one.
        void BadKey(int src, long now)
        {
            if (!peers.ContainsKey(src) || now - lastBadKey < 3000) return;
            lastBadKey = now;
            beatNow.Set();
            if (now - lastBadKeyLog >= 60000) { lastBadKeyLog = now; Util.Log("a frame from slot {0} doesn't match the party key: checking in with the lobby", src); }
        }
        // Under L: the key for what goes to peer p: the old one while p may have only that (for a while after a change).
        Crypt CryptFor(Peer p, long now) { return p.OldKey && PrevKeyOn(now) ? cryptPrev : crypt; }

        uint MyBitmap(long now)
        {
            uint m = 0;
            foreach (var q in peers.Values) if (q.Direct(now)) m |= 1u << q.Slot;
            return m;
        }

        // Under L: the best way to peer p now: direct, or through a member that reaches it directly.
        Peer RelayFor(Peer p, long now)
        {
            Peer best = null;
            foreach (var r in peers.Values)
                if (r != p && r.Direct(now) && (r.Bitmap & (1u << p.Slot)) != 0 && (best == null || r.Rtt < best.Rtt)) best = r;
            return best;
        }
        // Under L. A direct peer can still be faster through another member (A-C slow, A-B and B-C quick): the
        // game's traffic then goes that way while the pings keep measuring the straight line.
        void Send(Peer p, byte[] f, long now)
        {
            if (p.Direct(now))
            {
                Peer via = null;
                double best = p.Rtt < 0 ? -1 : 0.8 * p.Rtt - 10;
                if (p.SmartVia != 0 && p.Rtt >= 0) best = 0.9 * p.Rtt;   // easier to stay on a detour than to take one
                foreach (var r in peers.Values)
                {
                    if (best < 0 || r == p || !r.Direct(now) || r.Rtt < 0 || (r.Bitmap & (1u << p.Slot)) == 0) continue;
                    double leg = PairRtt(r.Slot, p.Slot);
                    if (leg >= 0 && r.Rtt + leg < best) { best = r.Rtt + leg; via = r; }
                }
                int v = via == null ? 0 : via.Slot;
                if (v != p.SmartVia)
                {
                    if (v == 0) Util.Log("slot {0}: straight there again ({1} ms)", p.Slot, (int)p.Rtt);
                    else Util.Log("slot {0}: faster through slot {1} ({2} ms instead of {3} ms)", p.Slot, v, (int)best, (int)p.Rtt);
                    p.SmartVia = v;
                }
                p.Sent[via == null ? 0 : 1]++;
                RawSend(f, via == null ? p.Active : via.Active);
                return;
            }
            // Then a member that reaches it, a relay server it is on, the lobby relay; else nothing carries it now.
            var rr = RelayFor(p, now);
            if (rr != null) { p.Sent[1]++; RawSend(f, rr.Active); }
            else if (p.UseServer && p.Server != null && p.Server.Ep != null) { p.Sent[2]++; ServerData(p.Server, p.Slot, f); }
            else if (p.Lobby) { p.Sent[3]++; RelayQueue(p.Slot, f); }
            else p.Sent[4]++;
        }

        // Under L: the ping between two members in ms, or -1 when nobody has measured it yet.
        double PairRtt(int i, int j)
        {
            if (i == j) return 0;
            if (i == slot || j == slot)
            {
                Peer p;
                if (peers.TryGetValue(i == slot ? j : i, out p) && p.Samples >= 3 && (p.State == "direct" || p.State == "relayed")) return p.Rtt;
            }
            int a = View(i, j), b = View(j, i);
            if (a >= 0 && b >= 0) return (a + b) / 2.0;
            return a >= 0 ? a : b;
        }
        int View(int from, int to)
        {
            Dictionary<int, int> v; int ms;
            return views.TryGetValue(from, out v) && v.TryGetValue(to, out ms) ? ms : -1;
        }
        string NameOf(int s)
        {
            if (s == slot) return myName != "" ? myName : o.Name != "" ? o.Name : "slot " + s;
            Peer p;
            return peers.TryGetValue(s, out p) && p.Name != "" ? p.Name : "slot " + s;
        }

        // Under L: everyone's ping to the host now, and what it would be with each other member hosting.
        void Advise()
        {
            var slots = new List<int> { slot };
            slots.AddRange(peers.Keys);
            slots.Sort();
            if (slots.Count < 2 || hostSlot == 0) { advice = null; return; }
            var options = new List<object>();
            int best = 0;
            double bestWorst = 0, bestAvg = 0, curWorst = -1, bestScore = 0, curScore = -1;
            int curJit = -1, curLoss = -1;
            foreach (int h in slots)
            {
                double worst = 0, sum = 0;
                bool known = true;
                int jit = -1, loss = -1;   // the host check: h's upload as the others got it (-1: not measured)
                foreach (int m in slots)
                {
                    if (m == h) continue;
                    double r = PairRtt(m, h);
                    if (r < 0) { known = false; break; }
                    worst = Math.Max(worst, r);
                    sum += r;
                    int[] q = UpOf(m, h);
                    if (q != null) { jit = Math.Max(jit, q[0]); loss = Math.Max(loss, q[1]); }
                }
                if (!known) continue;
                double avg = sum / (slots.Count - 1);
                // A shaky upload counts next to the ping: hosting sends the race to everyone at once. Not measured: 0.
                double score = worst + 2.0 * Math.Max(0, jit) + 5.0 * Math.Max(0, loss);
                options.Add(new Dictionary<string, object> { { "slot", h }, { "name", NameOf(h) }, { "worst_ms", (int)Math.Round(worst) },
                                                             { "avg_ms", (int)Math.Round(avg) }, { "current", h == hostSlot },
                                                             { "up_jitter_ms", jit }, { "up_loss_pct", loss }, { "score", (int)Math.Round(score) } });
                if (h == hostSlot) { curWorst = worst; curScore = score; curJit = jit; curLoss = loss; }
                if (best == 0 || score < bestScore - 0.5 || (Math.Abs(score - bestScore) <= 0.5 && avg < bestAvg)) { best = h; bestWorst = worst; bestAvg = avg; bestScore = score; }
            }
            options.Sort((a, b) => ((int)((Dictionary<string, object>)a)["score"]).CompareTo((int)((Dictionary<string, object>)b)["score"]));
            string text = "", reason = "";
            if (best != 0 && best != hostSlot && curScore >= 0 && bestScore + 15 < curScore && bestScore < 0.85 * curScore)
            {
                // Mostly the upload (the host check) or mostly the ping: said the way it is.
                bool upload = curScore - curWorst > (curScore - bestScore) / 2;
                reason = upload ? "upload" : "ping";
                text = upload
                    ? string.Format("{0} would be a better host: in the host check {1}'s upload reached the others up to {2} ms uneven{3}.",
                                    NameOf(best), NameOf(hostSlot), Math.Max(0, curJit), curLoss > 0 ? " with " + curLoss + " % lost" : "")
                    : string.Format("{0} would be a better host: the highest ping in the party would be {1} ms instead of {2} ms.",
                                    NameOf(best), (int)Math.Round(bestWorst), (int)Math.Round(curWorst));
            }
            double mine = hostSlot == slot ? 0 : PairRtt(slot, hostSlot);
            advice = new Dictionary<string, object> { { "host", hostSlot }, { "host_name", NameOf(hostSlot) }, { "your_ping_to_host_ms", mine < 0 ? -1 : (int)Math.Round(mine) },
                                                      { "best", best }, { "suggestion", text }, { "reason", reason }, { "options", options } };
            if (text != suggestion) { suggestion = text; if (text != "") Util.Log("advice: {0}", text); }
        }
        void SendTo(int dst, byte type, byte[] payload)
        {
            Peer p;
            if (crypt == null || !peers.TryGetValue(dst, out p)) return;
            long now = Util.Ms;
            Send(p, CryptFor(p, now).Make(type, slot, dst, ++seq, payload), now);
        }

        // ---- Health: punching, pings, state ------------------------------------------------------------------------
        void TickThread()
        {
            long lastStatus = 0, lastLocal = Util.Ms, lastDrop = 0, lastAdvice = 0, lastTick = Util.Ms;
            while (!stopping)
            {
                Thread.Sleep(50);
                long now = Util.Ms;
                long paused = now - lastTick - 50;
                lastTick = now;
                if (paused > 1000)
                {   // the whole PC stood still (sleep, a freeze): that time doesn't count as trying, or every member
                    // would flash "unreachable" on the first tick after it
                    lock (L)
                    {
                        foreach (var p in peers.Values)
                        {
                            p.LastRecv += paused; p.LastRelayRecv += paused; p.LastLobbyRecv += paused; p.LastUp += paused;
                            p.LastServerRecv += paused;
                            if (p.DownSince >= 0) p.DownSince += paused;
                            if (p.NoDirectSince >= 0) p.NoDirectSince += paused;
                            if (p.ServerSince >= 0) p.ServerSince += paused;
                        }
                        foreach (var st in streams.Values) st.LastProgress += paused;
                    }
                    Util.Log("this PC paused for {0:0.0} s: the members' timers carry on from where they were", paused / 1000.0);
                }
                if (now - lastDrop > 200)
                {
                    lastDrop = now;
                    bool quit = false;
                    try { quit = File.Exists(o.QuitFile); } catch { }
                    if (quit)
                    {   // the launcher's Leave: the link is started hidden, with no input to write "quit" to
                        try { File.Delete(o.QuitFile); } catch { }
                        Util.Log("asked to leave");
                        new Thread(() => Stop(0)) { IsBackground = true }.Start();
                        break;
                    }
                    try
                    {
                        if (File.Exists(o.KickFile))
                        {   // the launcher's Kick: the member's slot number
                            string t = File.ReadAllText(o.KickFile).Trim();
                            File.Delete(o.KickFile);
                            int target;
                            if (int.TryParse(t, out target) && target >= 1 && target <= MAX_SLOT)
                                new Thread(() => Kick(target)) { IsBackground = true, Name = "kick" }.Start();
                        }
                    }
                    catch { }
                    try
                    {
                        if (File.Exists(o.CheckFile))
                        {   // the launcher's "Who should host?": a host check for the whole party
                            File.Delete(o.CheckFile);
                            lock (L) StartCheck(now);
                        }
                    }
                    catch { }
                    if (o.DropFile != null) try
                    {
                        if (File.Exists(o.DropFile))
                        {
                            int ms = int.Parse(File.ReadAllText(o.DropFile).Trim());
                            File.Delete(o.DropFile);
                            dropUntil = now + ms;
                            Util.Log("test: dropping all tunnel traffic for {0} ms", ms);
                        }
                    }
                    catch { }
                }
                if (now - lastLocal >= 10000)
                {
                    lastLocal = now;
                    var l = LocalEndpoint();
                    bool changed;
                    lock (L) { changed = l != null && !l.Equals(localEp); if (changed) localEp = l; }
                    if (changed) { Util.Log("local address {0}", Util.Str(l)); beatNow.Set(); }
                }
                bool anyDown = false;
                string status = null;
                lock (L)
                {
                    if (cryptPrev != null && now >= prevUntil)
                    {
                        cryptPrev = null;
                        foreach (var p in peers.Values) p.OldKey = false;
                        Util.Log("the old party key is no longer taken");
                    }
                    uint mine = MyBitmap(now);
                    bool wantRelay = false, fastHello = false;
                    foreach (var p in peers.Values)
                    {
                        bool direct = p.Direct(now);
                        bool member = !direct && now - p.LastRelayRecv < 1500;
                        if (direct || member) p.DownSince = -1;
                        else if (p.DownSince < 0) p.DownSince = now;
                        long down = p.DownSince < 0 ? 0 : now - p.DownSince;
                        if (direct) { p.NoDirectSince = -1; p.Punches = 0; p.PunchLogged = false; }
                        else if (p.NoDirectSince < 0) p.NoDirectSince = now;
                        if (!direct)
                        {
                            if (now - p.LastPunch >= (down > UNREACHABLE_MS ? 1000 : 200))
                            {
                                p.LastPunch = now;
                                var tried = new List<IPEndPoint>();
                                foreach (var ep in new[] { p.Pub, p.Loc, p.Active })
                                    if (ep != null && !tried.Contains(ep)) { tried.Add(ep); p.Punches++; foreach (var f in Pings(p, mine, now)) RawSend(f, ep); }
                            }
                            var r = RelayFor(p, now);
                            if (r != null && now - p.LastRelayPing >= 250) { p.LastRelayPing = now; foreach (var f in Pings(p, mine, now)) RawSend(f, r.Active); }
                            if (!p.PunchLogged && now - p.NoDirectSince >= 5000) { p.PunchLogged = true; Util.Log("{0}", NoDirectText(p)); }
                        }
                        else if (now - p.LastPing >= 250) { p.LastPing = now; foreach (var f in Pings(p, mine, now)) RawSend(f, p.Active); }
                        // Relay first: once no direct path or member has answered for relayAfter ms, a relay server this
                        // member is on carries the game (at once when frames already come that way); when that brings
                        // nothing back for 3 s after 4 s of trying, or there is no server, the lobby relay does (at once
                        // too when it already reaches us that way). Pings keep trying the server meanwhile.
                        var srv = ServerFor(p, now);
                        bool wantServer = srv != null && !direct && !member && (down >= relayAfter || now - p.LastServerRecv < 3000);
                        if (!wantServer) p.ServerSince = -1;
                        else if (p.ServerSince < 0) p.ServerSince = now;
                        bool serverDead = wantServer && now - p.ServerSince >= 4000 && now - p.LastServerRecv >= 3000;
                        p.UseServer = wantServer && !serverDead;
                        if (srv != null) p.Server = srv;
                        if (wantServer && now - p.LastServerPing >= (serverDead ? 2000 : 500))
                        {
                            p.LastServerPing = now;
                            foreach (var f in Pings(p, mine, now)) { p.Sent[2]++; ServerData(srv, p.Slot, f); }
                        }
                        if (!direct && !member && srv == null && servers.Count > 0 && down >= RELAY_WARM_MS) fastHello = true;   // is it on a server yet?
                        p.Lobby = !o.NoRelay && !direct && !member && !p.UseServer &&
                                  (down >= relayAfter || (p.OnRelay && down >= 1000) || now - p.LastLobbyRecv < 3000);
                        if (p.Lobby)
                        {
                            wantRelay = true;
                            if (relayState == "on" && now - p.LastLobbyPing >= 1000) { p.LastLobbyPing = now; foreach (var f in Pings(p, mine, now)) RelayQueue(p.Slot, f); }
                        }
                        // The lobby relay's connection opens a little before it is needed, so it is there by then.
                        else if (!o.NoRelay && !direct && !member && (srv == null || serverDead) && down >= RELAY_WARM_MS) wantRelay = true;
                        bool viaServer = !direct && !member && now - p.LastServerRecv < 3000;
                        bool lobby = !direct && !member && !viaServer && now - p.LastLobbyRecv < 3000;
                        string route = direct ? "direct" : member ? "member" : viaServer ? "server" : lobby ? "lobby" : "none";
                        string state = direct ? "direct" : member || viaServer || lobby ? "relayed" : p.Ever ? "reconnecting" : "connecting";
                        if (route != "none") p.LastUp = now;
                        else if (now - p.LastUp >= UNREACHABLE_MS) state = "unreachable";
                        if (member) { var r = RelayFor(p, now); p.Via = r == null ? 0 : r.Slot; }
                        else if (lobby || viaServer) p.Via = 0;
                        p.Error = state == "unreachable" ? Unreachable(p) : "";
                        if (state != p.State || route != p.Route)
                        {
                            string how = state == "direct" ? " at " + Util.Str(p.Active) + (p.EverDirect ? "" : FirstContactText(p, now))
                                       : route == "member" ? " through slot " + p.Via
                                       : route == "server" ? " through the relay server " + (p.Server == null ? "" : p.Server.Name)
                                       : route == "lobby" ? " through the lobby relay" : state == "unreachable" ? " (" + p.Error + ")" : "";
                            if ((route == "server" || route == "lobby") && p.Route == "none")
                                how += string.Format(" ({0:0.0} s without a direct path)", down / 1000.0);
                            Util.Log("slot {0} ({1}): {2}{3}", p.Slot, p.Name, state, how);
                            if ((state == "direct" || state == "relayed") && p.State != "direct" && p.State != "relayed")
                                foreach (var st in streams.Values)   // back: resend what waited at once, not at the end of a long back-off
                                    if (st.Peer == p.Slot) foreach (var g in st.Unacked) { g.SentAt = 0; g.Tries = 1; }
                            bool up = route != "none" && p.Route == "none";
                            p.State = state;
                            p.Route = route;
                            if (state == "direct" || state == "relayed") p.Ever = true;
                            if (state == "direct") p.EverDirect = true;
                            // A path just came up: this game's ports go now, not at the next repeat (up to 3 s, or 10 s
                            // through the lobby relay, later), so the other game's stand-ins (TCP 20000 for joining a
                            // room, UDP 20123 for finding it) are there when its game looks.
                            if (up) SendPorts(p, now, true);
                        }
                        if (state == "reconnecting" || ((state == "connecting" || state == "unreachable") && down < 60000)) anyDown = true;
                    }
                    if (wantRelay) relayLastNeeded = now;
                    relayWanted = wantRelay;
                    ServerHellos(now, fastHello);
                    if (now - lastCounts >= 60000) { LogCounts(now - lastCounts); lastCounts = now; }
                    Retransmit(now);
                    CheckTick(now);
                    if (now - lastAdvice >= 2000) { lastAdvice = now; Advise(); }
                    if (now - lastStatus >= 1000) { lastStatus = now; status = StatusJson(null); }
                }
                WriteStatus(status);
                status = null;
                if (!o.NoStun && (now >= nextStun || (anyDown && now - lastStunAsk >= 3000)))
                {
                    nextStun = now + 20000;
                    if (stun.Length == 0) ResolveStun();
                    AskStun(now);
                }
            }
        }

        // Under L: a ping for peer p; for a while after a key change, to a peer not yet heard under the new key, one under
        // each key (the one it answers tells which key it has).
        List<byte[]> Pings(Peer p, uint mine, long now)
        {
            var b = new List<byte>(12);
            Util.U64(b, (ulong)Util.Ms);
            Util.U32(b, mine);
            byte[] pl = b.ToArray();
            var fs = new List<byte[]>(2) { crypt.Make(T_PING, slot, p.Slot, ++seq, pl) };
            if (p.OldKey && PrevKeyOn(now)) fs.Add(cryptPrev.Make(T_PING, slot, p.Slot, ++seq, pl));
            return fs;
        }

        // Under L: the status as text; written to the file after L is let go (a slow disk must not hold up pings).
        string StatusJson(string over)
        {
            var members = new List<object>();
            members.Add(new Dictionary<string, object> { { "slot", slot }, { "name", NameOf(slot) }, { "state", "you" }, { "host", slot == hostSlot },
                                                         { "play", PlayOf(myUdp, myTcp) } });
            foreach (var p in peers.Values)
                members.Add(new Dictionary<string, object> { { "slot", p.Slot }, { "name", p.Name }, { "state", p.State }, { "host", p.Slot == hostSlot },
                                                             { "play", p.State == "direct" || p.State == "relayed" ? p.Play : -1 },
                                                             { "rtt_ms", p.Rtt < 0 ? -1 : (int)Math.Round(p.Rtt) },
                                                             { "via", p.State == "relayed" ? p.Via : p.State == "direct" ? p.SmartVia : 0 },
                                                             { "route", p.Route }, { "route_text", RouteText(p) }, { "error", p.Error },
                                                             { "up_jitter_ms", upFrom.ContainsKey(p.Slot) ? upFrom[p.Slot][0] : -1 },
                                                             { "up_loss_pct", upFrom.ContainsKey(p.Slot) ? upFrom[p.Slot][1] : -1 } });
            members.Sort((a, b) => ((int)((Dictionary<string, object>)a)["slot"]).CompareTo((int)((Dictionary<string, object>)b)["slot"]));
            var st = new Dictionary<string, object> { { "time", DateTime.UtcNow.ToString("o") }, { "state", over ?? "running" }, { "code", code },
                                                      { "party", partyName }, { "slot", slot }, { "address", self == null ? "" : self.ToString() },
                                                      { "lobby", lobbyState }, { "streams", streams.Count }, { "members", members }, { "advice", advice },
                                                      { "api", 2 }, { "visibility", visibility }, { "show_name", !o.HideName },
                                                      { "relay", new Dictionary<string, object> { { "state", relayState }, { "error", relayError },
                                                                                                  { "sent_msgs", relaySentMsgs }, { "sent_frames", relaySentFrames },
                                                                                                  { "reason", relayState == "refused" ? relayReason : "" },
                                                                                                  { "until", relayState == "refused" && relayUntil != DateTime.MinValue ? relayUntil.ToString("o") : "" } } },
                                                      { "servers", ServersJson() }, { "nat", nat },
                                                      { "can_kick", slot != 0 && slot == hostSlot }, { "kick", kickResult },
                                                      { "key", new Dictionary<string, object> { { "changes", keyChanges },
                                                                                                { "old_ms", PrevKeyOn(Util.Ms) ? prevUntil - Util.Ms : 0 } } } };
            if (over == "gone") { st["reason"] = goneReason; st["error"] = GoneText(); }
            // 65 wants: the party's kind, and the host check (state, how long ago it started, how long it still runs).
            long t = Util.Ms;
            st["kind"] = partyKind;
            st["hostcheck"] = new Dictionary<string, object> {
                { "state", checkRound == 0 ? "" : checkDone ? "done" : "running" },
                { "ago_s", checkRound == 0 ? -1 : (int)((t - checkAt) / 1000) },
                { "left_s", checkRound == 0 || checkDone ? 0 : (int)Math.Max(0, (checkUntil - t + 999) / 1000) } };
            return new JavaScriptSerializer().Serialize(st);
        }
        string RouteText(Peer p)
        {
            if (p.State == "direct") return p.SmartVia != 0 ? "through " + NameOf(p.SmartVia) : "direct";
            if (p.Route == "member") return "through " + NameOf(p.Via);
            if (p.Route == "server") return "through the relay server";
            if (p.Route == "lobby") return "through the lobby relay";
            return p.State == "unreachable" ? "can't be reached" : p.State;
        }
        // Under L: why peer p can't be reached, in one plain sentence.
        string Unreachable(Peer p)
        {
            string n = p.Name != "" ? p.Name : "slot " + p.Slot;
            string why = o.NoRelay ? "the lobby relay is turned off on this PC"
                       : relayState == "refused" ? RelayShort(relayReason)
                       : relayState == "on" && !p.OnRelay ? n + " isn't on the lobby relay"
                       : relayState == "on" ? "nothing has come through the lobby relay"
                       : "the lobby relay can't be reached right now";
            string srv = "";
            if (servers.Count > 0)
            {
                bool anyOn = false;
                foreach (var s in servers) if (s.State == "on") anyOn = true;
                srv = !anyOn ? "the relay server doesn't answer, "
                    : p.Server != null && (p.Server.Present & (1u << p.Slot)) != 0 ? "nothing has come through the relay server, "
                    : n + " isn't on the relay server, ";
            }
            return "Can't reach " + n + " yet: no direct path, " + srv + "and " + why + ". Still trying.";
        }

        // ---- Diagnosis lines (the log the launcher's Save logs takes; addresses there become <ip>) -------------------
        // Under L: no direct answer from p for 5 s: what was tried, and this PC's NAT check.
        string NoDirectText(Peer p)
        {
            var to = new List<string>();
            if (p.Pub != null) to.Add("its public address " + Util.Str(p.Pub));
            if (p.Loc != null && !p.Loc.Equals(p.Pub)) to.Add("its local address " + Util.Str(p.Loc));
            if (p.Active != null && !p.Active.Equals(p.Pub) && !p.Active.Equals(p.Loc)) to.Add("the address it last answered from " + Util.Str(p.Active));
            string where = to.Count == 0 ? "nowhere: the lobby has no address for it yet (no STUN answer on its side?)" : string.Join(" and ", to.ToArray());
            string mine = nat == "port" ? "; this PC's router gives each destination its own port (NAT check), so its pings may never fit"
                        : nat == "address" ? "; this PC goes out through two public addresses (NAT check)"
                        : nat == "same" ? "; this PC's router keeps one port (NAT check), so the other side's router or firewall is the likelier stop"
                        : publicEp == null && !o.NoStun ? "; this PC has no public address from STUN yet" : "";
            return string.Format("slot {0} ({1}): no direct answer for 5 s: {2} pings sent to {3}{4}", p.Slot, p.Name, p.Punches, where, mine);
        }
        // Under L: p's first direct answer: how long after it joined, and from where compared with what the lobby listed.
        string FirstContactText(Peer p, long now)
        {
            string listed = p.Pub == null && p.Loc == null ? "no address" : Util.Str(p.Pub) + (p.Loc != null ? " / local " + Util.Str(p.Loc) : "");
            bool other = p.Active != null && !p.Active.Equals(p.Pub) && !p.Active.Equals(p.Loc);
            return string.Format(" (first answer {0:0.0} s after it joined; the lobby listed {1}{2})", (now - p.Joined) / 1000.0, listed,
                                 other ? "; it answered from another address: its router changes ports, ours let it in" : "");
        }
        // Under L: one line per member every minute: frames per path both ways, the game's datagrams, the ping. Sent
        // with nothing got means one-way traffic (a firewall); "no path" counts what waited for a path and was lost.
        void LogCounts(long ms)
        {
            string[] sn = { "direct", "member", "relay server", "lobby relay", "no path" };
            foreach (var p in peers.Values)
            {
                long sent = 0, got = 0;
                foreach (long x in p.Sent) sent += x;
                foreach (long x in p.Got) got += x;
                if (sent == 0 && got == 0 && p.GameOut == 0 && p.GameIn == 0) continue;
                Func<long[], string> parts = a =>
                {
                    var l = new List<string>();
                    for (int i = 0; i < a.Length; i++) if (a[i] > 0) l.Add(sn[i] + " " + a[i]);
                    return l.Count == 0 ? "" : " (" + string.Join(", ", l.ToArray()) + ")";
                };
                Util.Log("slot {0}: last {1:0} s: sent {2} frames{3}, got {4}{5}; game datagrams {6} out, {7} in{8}{9}",
                         p.Slot, ms / 1000.0, sent, parts(p.Sent), got, parts(p.Got), p.GameOut, p.GameIn,
                         p.GameNoPort > 0 ? " (" + p.GameNoPort + " of them for a port this game doesn't listen on)" : "",
                         p.Rtt >= 0 ? "; ping " + (int)Math.Round(p.Rtt) + " ms" : "");
                Array.Clear(p.Sent, 0, p.Sent.Length); Array.Clear(p.Got, 0, p.Got.Length);
                p.GameOut = p.GameIn = p.GameNoPort = 0;
            }
        }
        // Under L: this game's ports to member p. now: a path to it just came up (logged).
        void SendPorts(Peer p, long now, bool pathUp)
        {
            p.LastPortsSent = now;
            var b = new List<byte>();
            Util.U16(b, myUdp.Count + myTcp.Count);
            foreach (int x in myUdp) { b.Add(17); Util.U16(b, x); }
            foreach (int x in myTcp) { b.Add(6); Util.U16(b, x); }
            SendTo(p.Slot, T_PORTS, b.ToArray());
            if (pathUp) Util.Log("slot {0}: told it this game's ports at once on the new path (UDP {1}, TCP {2})", p.Slot, Join(myUdp), Join(myTcp));
        }

        // ---- Relay servers (G5R1; the server side is RelayService) -------------------------------------------------
        // The party's room number on a relay server: the same for every member (it comes from the party key), and it
        // tells the server nothing about the party.
        public static byte[] RoomOf(byte[] partyKey)
        {
            using (var h = new HMACSHA256(partyKey))
            {
                byte[] r = h.ComputeHash(Encoding.ASCII.GetBytes("gt5link relay room"));
                Array.Resize(ref r, 16);
                return r;
            }
        }
        // Under L: a relay server named host:port (ours, or listed by the lobby); at most SERVERS_MAX.
        void AddServer(string name, bool fromLobby)
        {
            name = (name ?? "").Trim();
            if (name.Length == 0 || name.Length > 100) return;
            foreach (var s in servers) if (string.Equals(s.Name, name, StringComparison.OrdinalIgnoreCase)) return;
            if (servers.Count >= SERVERS_MAX) return;
            servers.Add(new RelayServer { Name = name, FromLobby = fromLobby });
            Util.Log("relay server {0}: {1}", name, fromLobby ? "listed by the lobby" : "given to this link");
        }
        // Not public: private, loopback, link-local, shared (CGNAT), multicast and reserved IPv4. A server the lobby
        // lists must be public, so a party's host can't point the members' links at their own home network.
        public static bool IsPublic(IPAddress a)
        {
            byte[] b = a.GetAddressBytes();
            if (b.Length != 4) return false;
            if (b[0] == 0 || b[0] == 10 || b[0] == 127 || b[0] >= 224) return false;
            if (b[0] == 169 && b[1] == 254) return false;
            if (b[0] == 172 && (b[1] & 0xF0) == 16) return false;
            if (b[0] == 192 && b[1] == 168) return false;
            if (b[0] == 100 && (b[1] & 0xC0) == 64) return false;
            return true;
        }
        // Looks the servers' names up (DNS can take seconds: its own thread, never under L or in the tick).
        void ServersThread()
        {
            while (!stopping)
            {
                long now = Util.Ms;
                var todo = new List<RelayServer>();
                lock (L) foreach (var s in servers) if (s.Ep == null && now - s.LookedUp >= 30000) { s.LookedUp = now; todo.Add(s); }
                foreach (var s in todo)
                {
                    IPEndPoint ep = null; string why = ""; bool final = false;
                    try
                    {
                        int c = s.Name.LastIndexOf(':'), port;
                        if (c <= 0 || !int.TryParse(s.Name.Substring(c + 1), out port) || port < 1 || port > 65535) { why = "it isn't host:port"; final = true; }
                        else
                        {
                            IPAddress a;
                            if (!IPAddress.TryParse(s.Name.Substring(0, c), out a))
                            {
                                a = null;
                                foreach (var x in Dns.GetHostAddresses(s.Name.Substring(0, c))) if (x.AddressFamily == AddressFamily.InterNetwork) { a = x; break; }
                            }
                            if (a == null || a.AddressFamily != AddressFamily.InterNetwork) why = "no IPv4 address for it";
                            else if (s.FromLobby && !IsPublic(a)) { why = "the lobby listed it, and it isn't a public address"; final = true; }
                            else ep = new IPEndPoint(a, port);
                        }
                    }
                    catch (Exception e) { why = e.Message; }
                    lock (L)
                    {
                        if (ep != null) { s.Ep = ep; s.State = "asking"; s.Why = ""; }
                        else { s.State = "not used"; s.Why = why; if (final) s.LookedUp = long.MaxValue / 2; }
                    }
                    if (ep == null) Util.Log("relay server {0}: not used now ({1})", s.Name, why);
                    else Util.Log("relay server {0}: asking to join the party's room there{1}", s.Name, s.Name.StartsWith(ep.Address + ":") ? "" : " (" + Util.Str(ep) + ")");
                }
                Thread.Sleep(1000);
            }
        }
        bool ServerHas(RelayServer s, int sl, long now)
        {
            return s.Ep != null && s.State == "on" && now - s.LastWelcome < 20000 && (s.Present & (1u << sl)) != 0;
        }
        // Under L: a relay server member p is on (the one it was on first), or null.
        RelayServer ServerFor(Peer p, long now)
        {
            if (p.Server != null && ServerHas(p.Server, p.Slot, now)) return p.Server;
            foreach (var s in servers) if (ServerHas(s, p.Slot, now)) return s;
            return null;
        }
        void ServerSend(byte[] b, IPEndPoint to)
        {
            if (to == null || Util.Ms < dropUntil) return;   // the test switch GT5_LINK_NO_DIRECT doesn't stop it
            try { tun.SendTo(b, to); } catch (Exception) { }
        }
        static byte[] ServerHead(int type, int len)
        {
            var b = new byte[len];
            b[0] = (byte)'G'; b[1] = (byte)'5'; b[2] = (byte)'R'; b[3] = (byte)'1'; b[4] = (byte)type;
            return b;
        }
        // Under L: frame f for member dst through server s ("G5R1" 4 dst frame).
        void ServerData(RelayServer s, int dst, byte[] f)
        {
            if (s == null || s.Ep == null) return;
            var b = ServerHead(4, 6 + f.Length);
            b[5] = (byte)dst;
            Buffer.BlockCopy(f, 0, b, 6, f.Length);
            ServerSend(b, s.Ep);
        }
        // Under L: "here I am" to each server ("G5R1" 1 room slot cookie, padded to 64 bytes so no answer is ever bigger
        // than what asked for it): every 5 s on a server that answers (it keeps our place and our router's mapping),
        // every second while it hasn't answered yet or a member that needs a relay isn't seen there yet, every 5 s on one
        // that doesn't answer, every 30 s on one that said no.
        void ServerHellos(long now, bool fast)
        {
            if (room == null || slot == 0) return;
            foreach (var s in servers)
            {
                if (s.Ep == null) continue;
                long every = s.State == "refused" ? 30000 : s.State == "no answer" ? 5000 : s.State == "on" && !fast ? 5000 : 1000;
                if (now - s.LastHello >= every)
                {
                    s.LastHello = now;
                    if (s.FirstHello < 0) s.FirstHello = now;
                    var b = ServerHead(1, 64);
                    Buffer.BlockCopy(room, 0, b, 5, 16);
                    b[21] = (byte)slot;
                    Buffer.BlockCopy(s.Cookie, 0, b, 22, 8);
                    ServerSend(b, s.Ep);
                }
                if (s.State != "no answer" && s.State != "refused" && s.FirstHello >= 0 && now - s.FirstHello > 10000 && now - s.LastWelcome > 15000)
                {
                    s.State = "no answer"; s.Present = 0;
                    Util.Log("relay server {0}: no answer (it isn't running, or its port isn't open to the internet)", s.Name);
                }
            }
        }
        // Under L: a packet from a relay server: 2 = "send this cookie back", 3 = "you're in; these slots are here",
        // 5 = a member's frame, 7 = "no" (1: full, 2: too many from your address, 3: too much from you).
        void ServerPacket(byte[] b, int n, IPEndPoint from)
        {
            RelayServer s = null;
            foreach (var q in servers) if (q.Ep != null && q.Ep.Equals(from)) { s = q; break; }
            if (s == null) return;
            long now = Util.Ms;
            switch (b[4])
            {
                case 2:
                    if (n < 13) return;
                    Buffer.BlockCopy(b, 5, s.Cookie, 0, 8);
                    s.LastHello = -100000;   // "here I am" again with it, at the next tick
                    break;
                case 3:
                    {
                        if (n < 9) return;
                        uint was = s.Present;
                        s.Present = Util.R32(b, 5) & ~(1u << slot);
                        bool first = s.State != "on";
                        s.LastWelcome = now; s.State = "on"; s.Why = "";
                        if (first || was != s.Present)
                            Util.Log("relay server {0}: {1}; members there: {2}", s.Name, first ? "in the party's room" : "the room changed", Slots(s.Present));
                    }
                    break;
                case 5:
                    {
                        if (n < 6 + 32) return;
                        var f = new byte[n - 6];
                        Buffer.BlockCopy(b, 6, f, 0, f.Length);
                        Frame(f, f.Length, null, 0, b[5], s);
                    }
                    break;
                case 7:
                    {
                        string why = n > 5 && b[5] == 1 ? "it is full" : n > 5 && b[5] == 2 ? "too many players from this address are on it"
                                   : n > 5 && b[5] == 3 ? "this PC sent it too much" : "it said no";
                        if (s.State != "refused" || s.Why != why) Util.Log("relay server {0}: not used for now ({1})", s.Name, why);
                        s.State = "refused"; s.Why = why; s.Present = 0;
                    }
                    break;
            }
        }
        static string Slots(uint bits)
        {
            var l = new List<string>();
            for (int i = 1; i <= MAX_SLOT; i++) if ((bits & (1u << i)) != 0) l.Add(i.ToString());
            return l.Count == 0 ? "nobody else yet" : "slot " + string.Join(", ", l.ToArray());
        }
        // Under L: the relay servers for the status file.
        List<object> ServersJson()
        {
            var l = new List<object>();
            foreach (var s in servers)
            {
                var sl = new List<int>();
                for (int i = 1; i <= MAX_SLOT; i++) if ((s.Present & (1u << i)) != 0) sl.Add(i);
                l.Add(new Dictionary<string, object> { { "name", s.Name }, { "state", s.State }, { "why", s.Why }, { "from_lobby", s.FromLobby }, { "slots", sl } });
            }
            return l;
        }

        // ---- Lobby relay -------------------------------------------------------------------------------------------
        // Under L: a frame for member dst through the lobby relay. Frames of a burst go in one WebSocket message (the
        // lobby's free plan counts incoming messages); a lone frame is not held back.
        void RelayQueue(int dst, byte[] f)
        {
            if (relayWs == null || relayState != "on" || f.Length > RELAY_MAX || relayOutBytes + f.Length > RELAY_QUEUE_MAX) return;
            List<byte[]> q;
            if (!relayOut.TryGetValue(dst, out q)) { q = new List<byte[]>(); relayOut[dst] = q; }
            if (relayOutBytes == 0) relayFirstAt = Util.Ms;
            q.Add(f);
            relayOutBytes += f.Length + 2;
            relayKick.Set();   // a lone frame goes at once; the relay thread holds it back only inside a burst
        }

        // Under L: what waits, as messages [dst][u16 length][frame]... of up to 8 KB (a bigger frame goes alone).
        List<byte[]> RelayTake()
        {
            var msgs = new List<byte[]>();
            foreach (var kv in relayOut)
            {
                var cur = new List<byte>(RELAY_BATCH);
                foreach (var f in kv.Value)
                {
                    if (cur.Count > 1 && cur.Count + 2 + f.Length > RELAY_BATCH) { msgs.Add(cur.ToArray()); cur = new List<byte>(RELAY_BATCH); }
                    if (cur.Count == 0) cur.Add((byte)kv.Key);
                    Util.U16(cur, f.Length);
                    cur.AddRange(f);
                    relaySentFrames++;
                }
                if (cur.Count > 1) msgs.Add(cur.ToArray());
            }
            relayOut.Clear();
            relayOutBytes = 0;
            return msgs;
        }

        [System.Runtime.InteropServices.DllImport("winmm.dll")] static extern uint timeBeginPeriod(uint ms);
        [System.Runtime.InteropServices.DllImport("winmm.dll")] static extern uint timeEndPeriod(uint ms);

        // Connects when a peer needs the relay, sends, and closes a minute after nobody needs it. A frame goes out at
        // once when nothing was sent in the last 2 ms; inside a burst the frames for the next 2 ms (up to 8 KB) go
        // together. While the relay is on, Windows' timer runs at 1 ms so that wait is 2 ms, not 15.6.
        void RelayThread()
        {
            int backoff = 2000;
            bool fineTimer = false;
            while (!stopping)
            {
                bool on; int wait;
                lock (L)
                {
                    on = relayState == "on";
                    wait = !on ? 200 : relayOutBytes == 0 ? 100 : (int)Math.Max(0, relayLastFlush + RELAY_COALESCE_MS - Util.Ms);
                }
                if (on != fineTimer) { try { if (on) timeBeginPeriod(1); else timeEndPeriod(1); } catch { } fineTimer = on; }
                if (wait > 0) relayKick.WaitOne(wait);
                if (stopping) break;
                long now = Util.Ms;
                bool want, busy; long retryAt; ClientWebSocket c; List<byte[]> msgs = null;
                lock (L)
                {
                    want = relayWanted; busy = relayWs != null; retryAt = relayRetryAt;
                    c = relayState == "on" ? relayWs : null;
                    if (c != null && relayOutBytes > 0 && (now - relayLastFlush >= RELAY_COALESCE_MS || relayOutBytes >= RELAY_BATCH))
                    {
                        msgs = RelayTake();
                        relayLastFlush = now;
                    }
                }
                if (c == null)
                {
                    if (want && !busy && !o.NoRelay && now >= retryAt)
                    {
                        if (RelayConnect()) backoff = 2000;
                        else { lock (L) relayRetryAt = Math.Max(relayRetryAt, Util.Ms + backoff); backoff = Math.Min(backoff * 2, 30000); }
                    }
                    continue;
                }
                if (!want && now - relayLastNeeded > RELAY_KEEP_MS) { RelayClose("not needed any more"); continue; }
                if (msgs == null) continue;
                try
                {
                    foreach (var m in msgs)
                        if (!c.SendAsync(new ArraySegment<byte>(m), WebSocketMessageType.Binary, true, CancellationToken.None).Wait(10000))
                            throw new TimeoutException("sending took more than 10 s");
                    lock (L) relaySentMsgs += msgs.Count;
                }
                catch (Exception e) { RelayLost(c, "the connection to the lobby relay was lost (" + Msg(e) + ")", 0); }
            }
            RelayClose("leaving");
        }

        bool RelayConnect()
        {
            string url = o.Lobby.Replace("https://", "wss://").Replace("http://", "ws://") + "/api/relay";
            string before;
            lock (L) { before = relayState == "refused" ? relayReason : ""; relayState = "connecting"; }
            ClientWebSocket c = null;
            try
            {
                c = new ClientWebSocket();
                c.Options.SetRequestHeader("X-Party-Code", code);
                c.Options.SetRequestHeader("X-Party-Token", token);
                c.Options.KeepAliveInterval = TimeSpan.FromSeconds(30);
                if (!c.ConnectAsync(new Uri(url), CancellationToken.None).Wait(10000)) throw new TimeoutException("no answer in 10 s");
            }
            catch (Exception e)
            {
                if (c != null) try { c.Abort(); c.Dispose(); } catch { }
                string m = Msg(e);
                var sm = System.Text.RegularExpressions.Regex.Match(m, "[('](\\d{3})[)']");
                int status = sm.Success ? int.Parse(sm.Groups[1].Value) : 0;
                bool old = e is PlatformNotSupportedException || e.InnerException is PlatformNotSupportedException;
                // A 503 doesn't say which limit (a WebSocket refusal has no readable body): the reason the lobby gave
                // before (a 4003/4005 close) stays, else the next check-in's relay_block fills it in (asked for at once).
                string why;
                lock (L)
                {
                    string reason = status == 503 ? (before == "flood" || before == "party" || before == "address" || before == "day" ? before : "busy")
                                  : status == 404 ? "member" : old ? "windows" : "";
                    why = reason == "" ? "The lobby relay can't be reached right now." : RelayText(reason);
                    relayState = status == 503 || status == 404 || old ? "refused" : "off";
                    relayReason = relayState == "refused" ? reason : "";
                    relayError = why;
                    if (status == 503) relayRetryAt = Util.Ms + 600000;
                    if (old) relayRetryAt = long.MaxValue;
                }
                if (status == 503 || status == 404) beatNow.Set();   // 404: maybe kicked; the check-in says
                Util.Log("lobby relay: {0} ({1})", why, m);
                return false;
            }
            lock (L) { relayWs = c; relayState = "on"; relayError = ""; relayReason = ""; relayUntil = DateTime.MinValue; relayOut.Clear(); relayOutBytes = 0; }
            Util.Log("lobby relay: connected");
            new Thread(() => RelayReceive(c)) { IsBackground = true, Name = "relay in" }.Start();
            return true;
        }

        void RelayReceive(ClientWebSocket c)
        {
            var buf = new byte[65536];
            var msg = new MemoryStream();
            string why = "the lobby relay closed the connection", desc = "";
            int closeCode = 0;
            try
            {
                while (!stopping)
                {
                    var r = c.ReceiveAsync(new ArraySegment<byte>(buf), CancellationToken.None).Result;
                    if (r.MessageType == WebSocketMessageType.Close)
                    {
                        closeCode = r.CloseStatus.HasValue ? (int)r.CloseStatus.Value : 0;
                        desc = r.CloseStatusDescription ?? "";
                        if (desc != "") why = "the lobby relay closed the connection: " + desc;
                        break;
                    }
                    if (msg.Length + r.Count <= 65536) msg.Write(buf, 0, r.Count);
                    if (!r.EndOfMessage) continue;
                    byte[] m = msg.ToArray();
                    msg.SetLength(0);
                    if (r.MessageType != WebSocketMessageType.Binary || m.Length < 3) continue;
                    int src = m[0];
                    lock (L)
                    {
                        for (int at = 1; at + 2 <= m.Length; )
                        {
                            int len = Util.R16(m, at); at += 2;
                            if (len < 32 || at + len > m.Length) break;
                            var f = new byte[len];
                            Buffer.BlockCopy(m, at, f, 0, len);
                            at += len;
                            try { Frame(f, len, null, src); } catch (Exception e) { Util.Log("bad relayed frame from slot {0}: {1}", src, e.Message); }
                        }
                    }
                }
            }
            catch (Exception e) { why = "the connection to the lobby relay was lost (" + Msg(e) + ")"; }
            RelayLost(c, why, closeCode, desc);
        }

        // 4003: a daily share is used up (the text says whose); 4005: this player sent far too much, no relay for 10
        // minutes; 4004: this player is out of the party (the lobby's check-in answer says why, asked for at once).
        void RelayLost(ClientWebSocket c, string why, int closeCode, string desc = "")
        {
            bool mine;
            lock (L)
            {
                mine = relayWs == c;
                if (mine)
                {
                    relayWs = null; relayOut.Clear(); relayOutBytes = 0;
                    if (closeCode == 4003 || closeCode == 4005)
                    {
                        relayState = "refused";
                        relayReason = closeCode == 4005 ? "flood" : desc.StartsWith("This party") ? "party" : desc.StartsWith("This address") ? "address" : "day";
                        relayError = RelayText(relayReason);
                        relayUntil = closeCode == 4005 ? DateTime.UtcNow.AddMinutes(10) : NextUtcMidnight();
                        relayRetryAt = Util.Ms + (closeCode == 4005 ? 605000 : 600000);
                    }
                    else { relayState = "off"; relayError = ""; relayReason = ""; relayRetryAt = Util.Ms + 1000; }
                    if (closeCode == 4004)
                    {
                        var hm = System.Text.RegularExpressions.Regex.Match(desc, "\\((kicked|removed|closed|expired)\\)");
                        if (hm.Success) goneHint = hm.Groups[1].Value;
                        relayRetryAt = Util.Ms + 5000;
                    }
                }
            }
            try { c.Abort(); c.Dispose(); } catch { }
            if (mine && (closeCode == 4004 || closeCode == 4005 || closeCode == 4003)) beatNow.Set();
            if (mine && !stopping) Util.Log("lobby relay: {0}", why);
        }

        void RelayClose(string why)
        {
            ClientWebSocket c;
            lock (L) { c = relayWs; relayWs = null; relayState = "off"; relayError = ""; relayOut.Clear(); relayOutBytes = 0; }
            if (c == null) return;
            try { c.CloseOutputAsync(WebSocketCloseStatus.NormalClosure, why, CancellationToken.None).Wait(2000); } catch { }
            try { c.Abort(); c.Dispose(); } catch { }
            Util.Log("lobby relay: closed ({0})", why);
        }

        static string Msg(Exception e)
        {
            var parts = new List<string>();
            for (; e != null && parts.Count < 4; e = e.InnerException) if (!(e is AggregateException)) parts.Add(e.Message);
            return parts.Count == 0 ? "unknown" : string.Join(" / ", parts.ToArray());
        }
        // One writer at a time (they share the .tmp name), and nothing after the final "gone"/"stopped" status: a tick
        // that was already under way could otherwise delete the final file or write an older state over it.
        readonly object statusLock = new object();
        bool statusFinal;
        void WriteStatus(string json) { WriteStatus(json, false); }
        void WriteStatus(string json, bool final)
        {
            if (json == null) return;
            lock (statusLock)
            {
                if (statusFinal) return;
                if (final) statusFinal = true;
                // The final one is tried a few times: a reader (the launcher) holding the file open for a moment makes
                // the delete fail, and nothing comes after it. A periodic one is simply written again next tick.
                for (int tries = final ? 10 : 1; tries > 0; tries--)
                {
                    try
                    {
                        string tmp = o.Status + ".tmp";
                        File.WriteAllText(tmp, json);
                        if (File.Exists(o.Status)) File.Delete(o.Status);
                        File.Move(tmp, o.Status);
                        return;
                    }
                    catch { if (tries > 1) Thread.Sleep(20); }
                }
            }
        }

        // ---- What this PC's game listens on, and stand-ins for the others ------------------------------------------
        // Its own thread: Windows' list of every open port can take seconds on a busy PC, and pings must not wait.
        void PortsThread()
        {
            bool saidSlow = false;
            while (!stopping)
            {
                long t0 = Util.Ms;
                ScanPorts();
                long took = Util.Ms - t0;
                if (took > 500 && !saidSlow) { saidSlow = true; Util.Log("listing this PC's open ports took {0} ms (a busy PC): the game's ports are found a little later", took); }
                Thread.Sleep(1000);
            }
        }

        // What a game with these ports open is doing ("play" at the top). Seen in players' logs: the first few ports come with the
        // game itself, TCP 20000, UDP 20124 and 20125 with LAN Battle, UDP 20123 with a room.
        static int PlayOf(HashSet<int> udp, HashSet<int> tcp) { return udp.Contains(20123) ? 3 : tcp.Contains(20000) ? 2 : udp.Count > 0 || tcp.Count > 0 ? 1 : 0; }

        void ScanPorts()
        {
            if (self == null) return;
            var udp = new HashSet<int>(); var tcp = new HashSet<int>();
            try
            {
                var props = IPGlobalProperties.GetIPGlobalProperties();
                foreach (var e in props.GetActiveUdpListeners()) if (e.Address.Equals(self)) udp.Add(e.Port);
                foreach (var e in props.GetActiveTcpListeners()) if (e.Address.Equals(self)) tcp.Add(e.Port);
            }
            catch { return; }
            long now = Util.Ms;
            lock (L)
            {
                bool changed = !udp.SetEquals(myUdp) || !tcp.SetEquals(myTcp);
                if (changed) Util.Log("this game listens on UDP {0} and TCP {1}", Join(udp), Join(tcp));
                myUdp = udp; myTcp = tcp;
                foreach (var p in peers.Values)
                {
                    // repeated every 3 s (every 10 s through the lobby relay, where each message counts)
                    // (sent at once too when a path to a member comes up: TickThread)
                    if (!changed && now - p.LastPortsSent < (p.Route == "lobby" ? 10000 : 3000)) continue;
                    SendPorts(p, now, false);
                }
            }
        }
        static string Join(HashSet<int> s) { if (s.Count == 0) return "-"; var l = new List<int>(s); l.Sort(); return string.Join(",", l.ConvertAll(x => x.ToString()).ToArray()); }

        // Under L.
        void Ports(Peer p, byte[] pl)
        {
            if (pl.Length < 2) return;
            int n = Util.R16(pl, 0);
            var udp = new HashSet<int>(); var tcp = new HashSet<int>();
            for (int i = 0; i < n && 2 + 3 * i + 3 <= pl.Length; i++)
            {
                int proto = pl[2 + 3 * i], port = Util.R16(pl, 3 + 3 * i);
                if (proto == 17) { udp.Add(port); StandInUdp(p.Slot, port); }
                else if (proto == 6) { tcp.Add(port); StandInTcp(p.Slot, port); }
            }
            // Logged when its list changes: the proof that this PC's game can now find and join a room there.
            p.Play = PlayOf(udp, tcp);
            string sig = Join(udp) + "/" + Join(tcp);
            if (sig != p.PortsSig)
            {
                p.PortsSig = sig;
                Util.Log("slot {0}'s game listens on UDP {1} and TCP {2}: stood in for here", p.Slot, Join(udp), Join(tcp));
            }
        }

        bool BindFailedRecently(long key)
        {
            long t;
            return bindFailed.TryGetValue(key, out t) && Util.Ms - t < 10000;
        }

        // Under L: a socket at the other member's address on this PC, so this game can send to it, and so what it
        // sends this game arrives from its address and port.
        Socket StandInUdp(int s, int port)
        {
            long key = ((long)s << 16) | (uint)port;
            Socket k;
            if (udpIn.TryGetValue(key, out k)) return k;
            if (BindFailedRecently(key)) return null;
            try
            {
                k = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
                Util.NoConnReset(k);
                k.Bind(new IPEndPoint(VAddr(s), port));
            }
            catch (Exception e)
            {
                bindFailed[key] = Util.Ms;
                Util.Log("can't stand in for slot {0} at UDP {1}: {2}", s, port, e.Message);
                return null;
            }
            udpIn[key] = k;
            UdpReceive(k, s, port, new byte[65536]);
            return k;
        }

        void UdpReceive(Socket k, int s, int port, byte[] buf)   // one receive at a time per socket, so one buffer each
        {
            EndPoint from = new IPEndPoint(IPAddress.Any, 0);
            try
            {
                k.BeginReceiveFrom(buf, 0, buf.Length, SocketFlags.None, ref from, ar =>
                {
                    EndPoint f = new IPEndPoint(IPAddress.Any, 0);
                    int n;
                    try { n = k.EndReceiveFrom(ar, ref f); }
                    catch (ObjectDisposedException) { return; }
                    catch (SocketException) { UdpReceive(k, s, port, buf); return; }
                    var fe = (IPEndPoint)f;
                    lock (L)
                    {
                        if (self != null && fe.Address.Equals(self))
                        {
                            Peer q;
                            if (peers.TryGetValue(s, out q)) q.GameOut++;
                            var b = new List<byte>(n + 4);
                            Util.U16(b, fe.Port);
                            Util.U16(b, port);
                            for (int i = 0; i < n; i++) b.Add(buf[i]);
                            SendTo(s, T_UDP, b.ToArray());
                        }
                    }
                    UdpReceive(k, s, port, buf);
                }, null);
            }
            catch (ObjectDisposedException) { }
        }

        // Under L: a datagram from peer p's game for this game.
        void GameUdp(Peer p, byte[] pl)
        {
            if (pl.Length < 4 || self == null) return;
            int sp = Util.R16(pl, 0), dp = Util.R16(pl, 2);
            p.GameIn++;
            if (!myUdp.Contains(dp)) p.GameNoPort++;
            var k = StandInUdp(p.Slot, sp);
            if (k == null) return;
            try { k.SendTo(pl, 4, pl.Length - 4, SocketFlags.None, new IPEndPoint(self, dp)); } catch { }
        }

        // Under L.
        void StandInTcp(int s, int port)
        {
            long key = ((long)s << 16) | (uint)port;
            if (tcpIn.ContainsKey(key) || BindFailedRecently(key)) return;
            TcpListener t;
            try { t = new TcpListener(VAddr(s), port); t.Start(); }
            catch (Exception e)
            {
                bindFailed[key] = Util.Ms;
                Util.Log("can't stand in for slot {0} at TCP {1}: {2}", s, port, e.Message);
                return;
            }
            tcpIn[key] = t;
            TcpAccept(t, s, port);
        }

        void TcpAccept(TcpListener t, int s, int port)
        {
            try
            {
                t.BeginAcceptSocket(ar =>
                {
                    Socket c;
                    try { c = t.EndAcceptSocket(ar); } catch { return; }
                    TcpAccept(t, s, port);
                    var rem = (IPEndPoint)c.RemoteEndPoint;
                    lock (L)
                    {
                        if (self == null || !rem.Address.Equals(self) || !peers.ContainsKey(s))
                        {
                            Util.Log("TCP to slot {0} port {1} from {2} not carried: only this game's address ({3}) is", s, port, rem, self);
                            c.Close();
                            return;
                        }
                        var st = new Stream { Sid = ((uint)slot << 24) | (++sidNext & 0xFFFFFF), Peer = s, Sock = c, SrcPort = rem.Port, DstPort = port, LastProgress = Util.Ms };
                        streams[st.Sid] = st;
                        Util.Log("TCP to slot {0} port {1}: stream {2:X8}", s, port, st.Sid);
                        Queue(st, new byte[0], false);   // opens it on the other side even if this end says nothing first
                        StartReader(st);
                    }
                }, null);
            }
            catch (ObjectDisposedException) { }
        }

        // ---- Reliable streams --------------------------------------------------------------------------------------
        void StartReader(Stream st)
        {
            new Thread(() => Reader(st)) { IsBackground = true, Name = "stream in" }.Start();
            new Thread(() => Writer(st)) { IsBackground = true, Name = "stream out" }.Start();
        }

        void Reader(Stream st)
        {
            var buf = new byte[8192];
            while (true)
            {
                int n;
                try { n = st.Sock.Receive(buf); } catch { n = -1; }
                lock (L)
                {
                    if (st.Closed) return;
                    if (n < 0) { Abort(st, true); return; }
                    if (n == 0) { Queue(st, new byte[0], true); return; }
                    for (int at = 0; at < n; at += SEG)
                    {
                        int len = Math.Min(SEG, n - at);
                        var d = new byte[len];
                        Buffer.BlockCopy(buf, at, d, 0, len);
                        Queue(st, d, false);
                    }
                    while (st.InFlight > WINDOW && !st.Closed && !stopping) Monitor.Wait(L, 200);
                }
            }
        }

        // Under L.
        void Queue(Stream st, byte[] d, bool fin)
        {
            var g = new Seg { Off = st.SendNext, Data = d, Fin = fin };
            st.SendNext = g.End;
            st.InFlight += d.Length;
            if (fin) st.FinSent = true;
            st.Unacked.Add(g);
            SendSeg(st, g);
        }
        void SendSeg(Stream st, Seg g)
        {
            var b = new List<byte>(g.Data.Length + 13);
            Util.U32(b, st.Sid); Util.U32(b, g.Off); b.Add((byte)(g.Fin ? 1 : 0)); Util.U16(b, st.SrcPort); Util.U16(b, st.DstPort);
            b.AddRange(g.Data);
            g.SentAt = Util.Ms;
            g.Tries++;
            SendTo(st.Peer, T_DATA, b.ToArray());
        }
        void SendAck(int peer, uint sid, uint ack)
        {
            var b = new List<byte>(8);
            Util.U32(b, sid); Util.U32(b, ack);
            SendTo(peer, T_ACK, b.ToArray());
        }
        void SendRst(int peer, uint sid) { var b = new List<byte>(4); Util.U32(b, sid); SendTo(peer, T_RST, b.ToArray()); }

        // Under L: a piece of a stream from peer p.
        void Data(Peer p, byte[] pl, long now)
        {
            if (pl.Length < 13) return;
            uint sid = Util.R32(pl, 0), off = Util.R32(pl, 4);
            bool fin = pl[8] != 0;
            int sp = Util.R16(pl, 9), dp = Util.R16(pl, 11);
            var d = new byte[pl.Length - 13];
            Buffer.BlockCopy(pl, 13, d, 0, d.Length);
            Stream st;
            if (!streams.TryGetValue(sid, out st))
            {
                KeyValuePair<uint, long> c;
                if (closed.TryGetValue(sid, out c)) { SendAck(p.Slot, sid, c.Key); return; }   // a late copy after a clean close
                if ((sid >> 24) != (uint)p.Slot || self == null) { SendRst(p.Slot, sid); return; }   // only the opener opens
                var sock = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp);
                try
                {
                    sock.Bind(new IPEndPoint(VAddr(p.Slot), 0));
                    sock.Connect(new IPEndPoint(self, dp));
                }
                catch (Exception e)
                {
                    sock.Close();
                    Util.Log("TCP from slot {0} to this game's port {1} refused: {2}", p.Slot, dp, e.Message);
                    SendRst(p.Slot, sid);
                    return;
                }
                st = new Stream { Sid = sid, Peer = p.Slot, Sock = sock, SrcPort = sp, DstPort = dp, LastProgress = now };
                streams[sid] = st;
                Util.Log("TCP from slot {0} to port {1}: stream {2:X8}", p.Slot, dp, sid);
                StartReader(st);
            }
            if (st.Peer != p.Slot) return;
            var g = new Seg { Off = off, Data = d, Fin = fin };
            if (off == st.RecvNext) Deliver(st, g);
            else if (off > st.RecvNext && !st.Ooo.ContainsKey(off) && st.OooBytes < 2 * WINDOW) { st.Ooo[off] = g; st.OooBytes += d.Length; }
            while (!st.Closed && st.Ooo.Count > 0)
            {
                var first = default(KeyValuePair<uint, Seg>);
                foreach (var kv in st.Ooo) { first = kv; break; }
                if (first.Key > st.RecvNext) break;
                if (first.Key == st.RecvNext && !Deliver(st, first.Value)) break;   // the game is behind: keep it for later
                st.Ooo.Remove(first.Key);
                st.OooBytes -= first.Value.Data.Length;
            }
            SendAck(p.Slot, sid, st.RecvNext);
            if (!st.Closed && st.FinRecv && st.FinSent && st.Unacked.Count == 0) Finish(st);
        }

        // Under L. A game that reads slowly: past 1 MB waiting for it, pieces aren't taken (the sender sends them again).
        bool Deliver(Stream st, Seg g)
        {
            if (st.ToGameBytes > 1 << 20) return false;
            if (g.Data.Length > 0) { st.ToGame.Enqueue(g.Data); st.ToGameBytes += g.Data.Length; }
            st.RecvNext = g.End;
            if (g.Fin && !st.FinRecv) { st.FinRecv = true; st.ShutdownAfter = true; }
            Monitor.PulseAll(L);
            return true;
        }

        void Writer(Stream st)
        {
            while (true)
            {
                byte[] d = null;
                bool shut = false;
                lock (L)
                {
                    while (!st.Closed && st.ToGame.Count == 0 && !st.ShutdownAfter) Monitor.Wait(L, 500);
                    if (st.ToGame.Count > 0) { d = st.ToGame.Dequeue(); st.ToGameBytes -= d.Length; }
                    else if (st.ShutdownAfter) { shut = true; st.ShutdownAfter = false; }
                    else if (st.Closed) { try { st.Sock.Close(); } catch { } return; }
                }
                try
                {
                    if (d != null) st.Sock.Send(d);
                    if (shut) st.Sock.Shutdown(SocketShutdown.Send);
                }
                catch { lock (L) Abort(st, true); return; }
            }
        }

        // Under L.
        void Ack(Peer p, byte[] pl, long now)
        {
            if (pl.Length < 8) return;
            Stream st;
            if (!streams.TryGetValue(Util.R32(pl, 0), out st) || st.Peer != p.Slot) return;
            uint ack = Util.R32(pl, 4);
            int before = st.Unacked.Count;
            st.Unacked.RemoveAll(g => g.End <= ack);   // an ack exists only once the stream is open there, so it covers the opening empty piece too
            if (st.Unacked.Count != before)
            {
                st.LastProgress = now;
                int f = 0;
                foreach (var g in st.Unacked) f += g.Data.Length;
                st.InFlight = f;
                Monitor.PulseAll(L);
            }
            if (st.FinRecv && st.FinSent && st.Unacked.Count == 0) Finish(st);
        }

        // Under L.
        void Retransmit(long now)
        {
            foreach (var st in new List<Stream>(streams.Values))
            {
                if (st.Unacked.Count == 0) { st.LastProgress = now; continue; }
                if (now - st.LastProgress > STREAM_GIVE_UP_MS)
                {
                    Util.Log("stream {0:X8} to slot {1}: nothing got through for 30 s, closing it", st.Sid, st.Peer);
                    Abort(st, true);
                    continue;
                }
                Peer p;
                double rtt = peers.TryGetValue(st.Peer, out p) && p.Rtt >= 0 ? p.Rtt : 300;
                int budget = 32;   // per stream and tick (about 700 KB/s): a long queue goes out paced, not in one burst
                foreach (var g in st.Unacked)
                {
                    long rto = Math.Min(2000, (long)Math.Max(100, Math.Min(800, 2 * rtt + 50)) << Math.Max(0, Math.Min(g.Tries - 1, 3)));
                    if (now - g.SentAt >= rto) { SendSeg(st, g); if (--budget == 0) break; }
                }
            }
            var old = new List<uint>();
            foreach (var kv in closed) if (now > kv.Value.Value) old.Add(kv.Key);
            foreach (uint sid in old) closed.Remove(sid);
        }

        // Under L: both ends are done; keep answering late copies for a while. The writer thread closes the
        // socket once the game has everything.
        void Finish(Stream st)
        {
            st.Closed = true;
            streams.Remove(st.Sid);
            closed[st.Sid] = new KeyValuePair<uint, long>(st.RecvNext, Util.Ms + 15000);
            Monitor.PulseAll(L);
        }

        // Under L.
        void Abort(Stream st, bool tellPeer)
        {
            if (st.Closed) return;
            st.Closed = true;
            try { st.Sock.Close(); } catch { }
            streams.Remove(st.Sid);
            if (tellPeer) SendRst(st.Peer, st.Sid);
            Monitor.PulseAll(L);
        }

        // ---- Self test ---------------------------------------------------------------------------------------------
        public static int SelfTest()
        {
            int fails = 0;
            Action<bool, string> check = (ok, what) => { if (!ok) { fails++; Console.WriteLine("FAIL " + what); } };
            var key = new byte[32];
            new Random(5).NextBytes(key);
            var c = new Crypt(key);
            var payload = Encoding.ASCII.GetBytes("hello from slot 3, a bit longer than one AES block");
            byte[] f = c.Make(T_UDP, 3, 7, 123456789UL, payload);
            check(c.Verify(f, f.Length), "a frame verifies");
            check(Encoding.ASCII.GetString(c.Open(f, f.Length)) == Encoding.ASCII.GetString(payload), "a frame opens to its payload");
            check(Encoding.ASCII.GetString(f, 16, payload.Length) != Encoding.ASCII.GetString(payload), "the payload is not sent in the clear");
            f[7] = 1;
            check(c.Verify(f, f.Length), "the relay hop byte is outside the tag");
            f[20] ^= 1;
            check(!c.Verify(f, f.Length), "a changed byte fails");
            f[20] ^= 1; f[5] = 4;
            check(!c.Verify(f, f.Length), "a changed sender fails");
            check(!new Crypt(new byte[32]).Verify(c.Make(T_PING, 1, 2, 1, null), 32), "another party's key fails");
            var p = new Peer();
            check(p.Accept(100) && p.Accept(102) && p.Accept(101), "in-order and late frames are taken");
            check(!p.Accept(101) && !p.Accept(100), "copies are refused");
            check(p.Accept(500) && !p.Accept(400) && p.Accept(499), "the replay window moves");
            var tx = new byte[12];
            for (int i = 0; i < 12; i++) tx[i] = (byte)(i + 1);
            var r = new byte[32];
            r[0] = 0x01; r[1] = 0x01; r[3] = 12; r[4] = 0x21; r[5] = 0x12; r[6] = 0xA4; r[7] = 0x42;
            Buffer.BlockCopy(tx, 0, r, 8, 12);
            r[20] = 0x00; r[21] = 0x20; r[23] = 8; r[25] = 0x01;
            int port = 40000 ^ 0x2112; r[26] = (byte)(port >> 8); r[27] = (byte)port;
            byte[] ip = { 203, 0, 113, 5 }, mask = { 0x21, 0x12, 0xA4, 0x42 };
            for (int i = 0; i < 4; i++) r[28 + i] = (byte)(ip[i] ^ mask[i]);
            var me = ParseStun(r, r.Length, tx);
            check(me != null && me.ToString() == "203.0.113.5:40000", "STUN XOR-MAPPED-ADDRESS");
            tx[0] ^= 1;
            check(ParseStun(r, r.Length, tx) == null, "a STUN answer to another request is ignored");
            // Relay servers: the room comes from the key; only public addresses from the lobby; the server's door.
            var k2 = (byte[])key.Clone(); k2[0] ^= 1;
            check(RoomOf(key).Length == 16 && Convert.ToBase64String(RoomOf(key)) == Convert.ToBase64String(RoomOf(key)), "the relay room comes from the party key");
            check(Convert.ToBase64String(RoomOf(key)) != Convert.ToBase64String(RoomOf(k2)), "another key, another room");
            check(IsPublic(IPAddress.Parse("203.0.113.5")) && !IsPublic(IPAddress.Parse("192.168.1.2")) && !IsPublic(IPAddress.Parse("127.0.0.1")) &&
                  !IsPublic(IPAddress.Parse("10.0.0.1")) && !IsPublic(IPAddress.Parse("172.20.0.1")) && !IsPublic(IPAddress.Parse("100.64.0.1")), "public addresses");
            var svc = new RelayService(new Options { RelayServerAt = "0" });   // no socket: its answers go nowhere
            var hello = new byte[64];
            hello[0] = (byte)'G'; hello[1] = (byte)'5'; hello[2] = (byte)'R'; hello[3] = (byte)'1'; hello[4] = 1;
            Buffer.BlockCopy(RoomOf(key), 0, hello, 5, 16);
            hello[21] = 2;
            var ep1 = new IPEndPoint(IPAddress.Parse("203.0.113.9"), 5000);
            svc.Packet(hello, 64, ep1, 1000);
            check(svc.Members == 0, "a relay server takes no member without its cookie");
            Buffer.BlockCopy(svc.Cookie(ep1, hello, 2, DateTime.UtcNow.Ticks / TimeSpan.TicksPerSecond / 120), 0, hello, 22, 8);
            svc.Packet(hello, 64, ep1, 1000);
            check(svc.Members == 1, "... and takes it with the cookie");
            svc.Packet(hello, 64, new IPEndPoint(IPAddress.Parse("203.0.113.10"), 5000), 1000);
            check(svc.Members == 1, "... but not the same cookie from another address");
            svc.Packet(hello, 63, ep1, 1000);
            check(svc.Members == 1, "a short here-I-am is dropped");
            Console.WriteLine(fails == 0 ? "selftest ok" : fails + " selftest failure(s)");
            return fails == 0 ? 0 : 1;
        }
    }

    // ---- A relay server: GT5Link.exe --relay-server [ip:]port ---------------------------------------------------------
    // For party members whose routers can't reach each other directly. Anyone with a UDP port open to the internet (a
    // player's PC with a forwarded port, or a small server) can run one; links use it through --relay (the host's are
    // also listed to the members by the lobby). It passes the links' frames between the members of one room and does
    // nothing else:
    //   link -> server  "G5R1" 1 room(16) slot(1) cookie(8), padded to 64 bytes: here I am (every 5 s)
    //   server -> link  "G5R1" 2 cookie(8): send that back (it proves the address is really the sender's)
    //   server -> link  "G5R1" 3 slots(4): you're in; the slots in your room (a bit per slot)
    //   link -> server  "G5R1" 4 dst(1) frame: for member dst of my room
    //   server -> link  "G5R1" 5 src(1) frame: from member src of your room (the same size as what came in)
    //   server -> link  "G5R1" 7 why(1): no (1: full, 2: too many from your address, 3: too much from you)
    // What it sees: each member's public address and port, a room number (the links make it from the party key; it
    // says nothing about the party, and the key can't be worked back from it), the slot, and the size and timing of
    // the frames. It can't read or change them (encrypted and signed with the party key, which it never has). It keeps
    // that in memory only, forgets a member 30 s after its last packet, and writes no address to its log. No answer
    // is bigger than the packet that asked for it, and frames go only to and from addresses that proved themselves
    // with a cookie, so it can't be used to flood someone else.
    sealed class RelayService
    {
        const int MAX_MEMBERS = 4096, MAX_PER_IP = 16, EXPIRE_MS = 30000, MAX_SLOT = 16;
        const double RATE_PPS = 4000, RATE_BPS = 4 << 20;   // per member: far above one player's share of a 16-player race
        sealed class Member
        {
            public string Room; public int Slot; public IPEndPoint Ep; public long Seen, Refill; public bool Warned;
            public double Pkts = RATE_PPS, Bytes = RATE_BPS;
        }
        readonly Options o;
        readonly Dictionary<string, Member> byEp = new Dictionary<string, Member>();
        readonly Dictionary<string, Member[]> rooms = new Dictionary<string, Member[]>();
        readonly Dictionary<string, int> perIp = new Dictionary<string, int>();
        readonly HMACSHA256 mac;
        Socket sock;
        volatile bool stopping;
        long passed, passedBytes, dropped, refused, challenges, joined;

        public RelayService(Options opts)
        {
            o = opts;
            var secret = new byte[32];
            using (var r = RandomNumberGenerator.Create()) r.GetBytes(secret);
            mac = new HMACSHA256(secret);
        }

        public int Run()
        {
            string at = o.RelayServerAt.Trim();
            IPAddress ip = IPAddress.Any;
            int c = at.LastIndexOf(':'), port;
            if (c > 0) { ip = IPAddress.Parse(at.Substring(0, c)); port = int.Parse(at.Substring(c + 1)); }
            else port = int.Parse(at);
            sock = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
            Util.NoConnReset(sock);
            sock.ReceiveBufferSize = 4 << 20;
            sock.SendBufferSize = 4 << 20;
            sock.Bind(new IPEndPoint(ip, port));
            Util.Log("relay server on UDP {0}: links use it with --relay <this PC's public address or name>:{1} (that UDP port must be open to the internet)",
                     Util.Str((IPEndPoint)sock.LocalEndPoint), port);
            Util.Out("@relay " + Util.Str((IPEndPoint)sock.LocalEndPoint));
            Console.CancelKeyPress += delegate (object s, ConsoleCancelEventArgs e) { e.Cancel = true; stopping = true; };
            new Thread(() =>
            {
                try { string l; while ((l = Console.ReadLine()) != null) if (l.Trim() == "quit") { stopping = true; return; } } catch { }
            }) { IsBackground = true, Name = "input" }.Start();
            var buf = new byte[65536];
            long lastSweep = Util.Ms, lastReport = Util.Ms;
            while (!stopping)
            {
                if (sock.Poll(500000, SelectMode.SelectRead))
                {
                    EndPoint from = new IPEndPoint(IPAddress.Any, 0);
                    int n;
                    try { n = sock.ReceiveFrom(buf, ref from); }
                    catch (SocketException) { continue; }
                    try { Packet(buf, n, (IPEndPoint)from, Util.Ms); } catch (Exception) { dropped++; }
                }
                long now = Util.Ms;
                if (now - lastSweep >= 1000)
                {
                    lastSweep = now;
                    Sweep(now);
                    if (o.QuitGiven) try { if (File.Exists(o.QuitFile)) { File.Delete(o.QuitFile); stopping = true; } } catch { }
                }
                if (now - lastReport >= 60000) { Report(now - lastReport); lastReport = now; }
            }
            Util.Log("relay server stopped");
            Util.Flush();
            try { sock.Close(); } catch { }
            return 0;
        }

        static byte[] Head(int type, int len)
        {
            var b = new byte[len];
            b[0] = (byte)'G'; b[1] = (byte)'5'; b[2] = (byte)'R'; b[3] = (byte)'1'; b[4] = (byte)type;
            return b;
        }
        void Send(byte[] b, int n, IPEndPoint to) { try { sock.SendTo(b, 0, n, SocketFlags.None, to); } catch (Exception) { } }

        // The cookie for a "here I am" from ep for (room, slot) in a 2-minute window: only that address gets it.
        public byte[] Cookie(IPEndPoint ep, byte[] hello, int sl, long window)
        {
            var m = new byte[31];
            Buffer.BlockCopy(ep.Address.GetAddressBytes(), 0, m, 0, 4);
            m[4] = (byte)(ep.Port >> 8); m[5] = (byte)ep.Port;
            Buffer.BlockCopy(hello, 5, m, 6, 16);
            m[22] = (byte)sl;
            for (int i = 0; i < 8; i++) m[23 + i] = (byte)(window >> (8 * i));
            byte[] h = mac.ComputeHash(m);
            Array.Resize(ref h, 8);
            return h;
        }
        static bool Same(byte[] b, int off, byte[] c) { int d = 0; for (int i = 0; i < 8; i++) d |= b[off + i] ^ c[i]; return d == 0; }

        public void Packet(byte[] b, int n, IPEndPoint from, long now)
        {
            if (n < 5 || b[0] != 'G' || b[1] != '5' || b[2] != 'R' || b[3] != '1' || from.AddressFamily != AddressFamily.InterNetwork) { dropped++; return; }
            string key = Util.Str(from);
            Member m;
            byEp.TryGetValue(key, out m);
            if (b[4] == 1)
            {
                if (n < 64) { dropped++; return; }   // padded, so no answer is bigger than this
                int sl = b[21];
                if (sl < 1 || sl > MAX_SLOT) { dropped++; return; }
                long w = DateTime.UtcNow.Ticks / TimeSpan.TicksPerSecond / 120;
                byte[] cur = Cookie(from, b, sl, w);
                if (!Same(b, 22, cur) && !Same(b, 22, Cookie(from, b, sl, w - 1)))
                {
                    challenges++;
                    var ch = Head(2, 13);
                    Buffer.BlockCopy(cur, 0, ch, 5, 8);
                    Send(ch, ch.Length, from);
                    return;
                }
                string room = Convert.ToBase64String(b, 5, 16);
                if (m != null && (m.Room != room || m.Slot != sl)) { Remove(m); m = null; }
                if (m == null)
                {
                    string ip = from.Address.ToString();
                    int k;
                    perIp.TryGetValue(ip, out k);
                    if (byEp.Count >= MAX_MEMBERS || k >= MAX_PER_IP)
                    {
                        refused++;
                        var no = Head(7, 6);
                        no[5] = (byte)(byEp.Count >= MAX_MEMBERS ? 1 : 2);
                        Send(no, no.Length, from);
                        return;
                    }
                    Member[] r0;
                    if (rooms.TryGetValue(room, out r0) && r0[sl] != null) Remove(r0[sl]);   // that slot from a new address (a new router mapping, a restart)
                    Member[] r;
                    if (!rooms.TryGetValue(room, out r)) { r = new Member[MAX_SLOT + 1]; rooms[room] = r; }
                    perIp.TryGetValue(ip, out k);
                    m = new Member { Room = room, Slot = sl, Ep = from, Refill = now };
                    r[sl] = m; byEp[key] = m; perIp[ip] = k + 1; joined++;
                }
                m.Seen = now;
                uint bits = 0;
                Member[] rr = rooms[room];
                for (int i = 1; i <= MAX_SLOT; i++) if (rr[i] != null) bits |= 1u << i;
                var ok = Head(3, 9);
                ok[5] = (byte)(bits >> 24); ok[6] = (byte)(bits >> 16); ok[7] = (byte)(bits >> 8); ok[8] = (byte)bits;
                Send(ok, ok.Length, from);
                return;
            }
            if (b[4] == 4)
            {
                if (m == null || n < 6 + 32) { dropped++; return; }   // only from a member that proved its address; never answered
                m.Seen = now;
                double dt = Math.Max(0, now - m.Refill) / 1000.0;
                m.Refill = now;
                m.Pkts = Math.Min(RATE_PPS, m.Pkts + dt * RATE_PPS);
                m.Bytes = Math.Min(RATE_BPS, m.Bytes + dt * RATE_BPS);
                if (m.Pkts < 1 || m.Bytes < n)
                {
                    dropped++;
                    if (!m.Warned) { m.Warned = true; var no = Head(7, 6); no[5] = 3; Send(no, no.Length, from); }
                    return;
                }
                m.Pkts -= 1; m.Bytes -= n; m.Warned = false;
                int dst = b[5];
                Member[] r;
                Member t = dst >= 1 && dst <= MAX_SLOT && rooms.TryGetValue(m.Room, out r) ? r[dst] : null;
                if (t == null || t == m) { dropped++; return; }
                b[4] = 5; b[5] = (byte)m.Slot;
                Send(b, n, t.Ep);
                passed++; passedBytes += n;
                return;
            }
            dropped++;
        }

        void Remove(Member m)
        {
            byEp.Remove(Util.Str(m.Ep));
            Member[] r;
            if (rooms.TryGetValue(m.Room, out r))
            {
                if (r[m.Slot] == m) r[m.Slot] = null;
                bool empty = true;
                for (int i = 1; i <= MAX_SLOT; i++) if (r[i] != null) empty = false;
                if (empty) rooms.Remove(m.Room);
            }
            string ip = m.Ep.Address.ToString();
            int k;
            if (perIp.TryGetValue(ip, out k)) { if (k <= 1) perIp.Remove(ip); else perIp[ip] = k - 1; }
        }

        void Sweep(long now)
        {
            var old = new List<Member>();
            foreach (var m in byEp.Values) if (now - m.Seen > EXPIRE_MS) old.Add(m);
            foreach (var m in old) Remove(m);
        }

        // Counts only: no addresses in the log.
        void Report(long ms)
        {
            if (passed + challenges + refused + dropped + joined == 0 && byEp.Count == 0) return;
            Util.Log("relay server: {0} rooms, {1} members; last {2:0} s: {3} frames passed on ({4:0.0} MB), {5} joins, {6} first contacts, {7} refused, {8} dropped",
                     rooms.Count, byEp.Count, ms / 1000.0, passed, passedBytes / 1048576.0, joined, challenges, refused, dropped);
            passed = passedBytes = dropped = refused = challenges = joined = 0;
        }

        public int Members { get { return byEp.Count; } }
    }

    static class Http
    {
        public static Dictionary<string, object> Post(string url, Dictionary<string, object> body, out int status)
        {
            var req = (HttpWebRequest)WebRequest.Create(url);
            req.Method = "POST";
            req.ContentType = "application/json";
            req.UserAgent = "GT5Link";
            req.Timeout = 10000;
            req.ReadWriteTimeout = 10000;
            byte[] b = Encoding.UTF8.GetBytes(new JavaScriptSerializer().Serialize(body));
            using (var s = req.GetRequestStream()) s.Write(b, 0, b.Length);
            HttpWebResponse r;
            try { r = (HttpWebResponse)req.GetResponse(); }
            catch (WebException e)
            {
                r = e.Response as HttpWebResponse;
                if (r == null) throw;
            }
            using (r)
            {
                status = (int)r.StatusCode;
                using (var sr = new StreamReader(r.GetResponseStream(), Encoding.UTF8))
                {
                    try { return new JavaScriptSerializer().DeserializeObject(sr.ReadToEnd()) as Dictionary<string, object>; }
                    catch { return null; }
                }
            }
        }
    }

    sealed class Options
    {
        public string Lobby = "https://gt5-lobby.lack-age-im.workers.dev"; public bool LobbyGiven;
        public string Host, Join, Name = "", Game = "", Region = "", Password = "", Note = "";
        public int Slots = 8, Port;
        public bool Resume, NoStun, SelfTest, Private, HideName, NoRelay;
        public bool NoDirect = Environment.GetEnvironmentVariable("GT5_LINK_NO_DIRECT") == "1";   // tests: the lobby relay only
        public string Session, Status, Subnet = "127.77.0", Bind = "0.0.0.0", LocalIp, DropFile, QuitFile, KickFile, Log;
        public Dictionary<int, int> TestDelay = new Dictionary<int, int>();   // tunnel port -> ms, tests only
        public Dictionary<int, int> TestJitter = new Dictionary<int, int>(), TestLoss = new Dictionary<int, int>();   // port -> ms / %, tests only
        public string Kind = "race", CheckFile;                     // --kind cruise; --check-file (the host check)
        public readonly List<string> Relays = new List<string>();   // --relay host:port (relay servers, see RelayService)
        public long RelayAfter = -1;                                // --relay-after ms (-1: the link's default)
        public string RelayServerAt;                                // --relay-server [ip:]port: run one instead
        public bool QuitGiven;

        public static Options Parse(string[] a)
        {
            var o = new Options();
            for (int i = 0; i < a.Length; i++)
            {
                string k = a[i];
                Func<string> v = () => { if (i + 1 >= a.Length) throw new ArgumentException(k + " needs a value"); return a[++i]; };
                switch (k)
                {
                    case "--lobby": o.Lobby = v().TrimEnd('/'); o.LobbyGiven = true; break;
                    case "--host": o.Host = v(); break;
                    case "--join": o.Join = v().ToUpperInvariant(); break;
                    case "--resume": o.Resume = true; break;
                    case "--name": o.Name = v(); break;
                    case "--game": o.Game = v(); break;
                    case "--region": o.Region = v(); break;
                    case "--slots": o.Slots = int.Parse(v()); break;
                    case "--password": o.Password = v(); break;
                    case "--note": o.Note = v(); break;
                    case "--session": o.Session = v(); break;
                    case "--status": o.Status = v(); break;
                    case "--subnet": o.Subnet = v(); break;
                    case "--bind": o.Bind = v(); break;
                    case "--port": o.Port = int.Parse(v()); break;
                    case "--no-stun": o.NoStun = true; break;
                    case "--local-ip": o.LocalIp = v(); break;
                    case "--drop-file": o.DropFile = v(); break;
                    case "--quit-file": o.QuitFile = v(); o.QuitGiven = true; break;
                    case "--relay":
                        foreach (string r in v().Split(new[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries)) o.Relays.Add(r.Trim());
                        break;
                    case "--relay-after": o.RelayAfter = Math.Max(0, Math.Min(60000, long.Parse(v()))); break;
                    case "--relay-server": o.RelayServerAt = v(); break;
                    case "--kick-file": o.KickFile = v(); break;
                    case "--log": o.Log = v(); break;
                    case "--private": o.Private = true; break;
                    case "--hide-name": o.HideName = true; break;
                    case "--no-relay": o.NoRelay = true; break;
                    case "--test-delay":
                        foreach (string pair in v().Split(','))
                        {
                            string[] pm = pair.Split(':');
                            o.TestDelay[int.Parse(pm[0])] = int.Parse(pm[1]);
                        }
                        break;
                    case "--test-jitter":
                    case "--test-loss":
                        foreach (string pair in v().Split(','))
                        {
                            string[] pm = pair.Split(':');
                            (k == "--test-jitter" ? o.TestJitter : o.TestLoss)[int.Parse(pm[0])] = Math.Max(0, Math.Min(k == "--test-jitter" ? 5000 : 100, int.Parse(pm[1])));
                        }
                        break;
                    case "--kind": o.Kind = v() == "cruise" ? "cruise" : "race"; break;
                    case "--check-file": o.CheckFile = v(); break;
                    case "--selftest": o.SelfTest = true; break;
                    default: throw new ArgumentException("unknown option " + k);
                }
            }
            string dir = AppDomain.CurrentDomain.BaseDirectory;
            if (o.Session == null) o.Session = Path.Combine(dir, "link_session.json");
            if (o.Status == null) o.Status = Path.Combine(dir, "link_status.json");
            if (o.QuitFile == null) o.QuitFile = Path.ChangeExtension(o.Session, ".quit");
            if (o.KickFile == null) o.KickFile = Path.ChangeExtension(o.Session, ".kick");
            if (o.CheckFile == null) o.CheckFile = Path.ChangeExtension(o.Session, ".hostcheck");
            if (o.RelayServerAt != null) return o;
            if (!o.SelfTest && !o.Resume && o.Host == null && o.Join == null) throw new ArgumentException("--host, --join, --resume or --relay-server is needed");
            if (!o.SelfTest && !o.Resume && o.Name == "") throw new ArgumentException("--name is needed");
            return o;
        }
    }

    static class Program
    {
        static int Main(string[] args)
        {
            ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072;   // TLS 1.2
            // Small writes go out at once (the lobby relay's WebSocket rides on these connections), and a check-in
            // doesn't wait a round trip for "100 Continue".
            ServicePointManager.UseNagleAlgorithm = false;
            ServicePointManager.Expect100Continue = false;
            Options o;
            try { o = Options.Parse(args); }
            catch (Exception e) { Console.WriteLine(e.Message); return 64; }
            if (o.SelfTest) return Link.SelfTest();
            if (o.Log != null) Util.OpenLog(o.Log);
            Util.Log("GT5Link {0}", string.Join(" ", args).Replace(o.Password.Length > 0 ? o.Password : "\u0001", "***"));
            if (o.RelayServerAt != null)
            {
                try { return new RelayService(o).Run(); }
                catch (Exception e) { Util.Log("relay server stopped: {0}", e.Message); Util.Flush(); return 1; }
            }
            var link = new Link(o);
            try { return link.Run(); }
            catch (Exception e) { Util.Log("stopped: {0}", e); link.Failed(e.Message); Util.Flush(); return 1; }
        }
    }
}
