// Pink slips: two of a party race for each other's car. The lobby keeps where the two are (/api/slip); car_share.py moves the car, as a code
// only the winner is given. Nobody but the two can say who won, and both have to say the same before a car moves.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Web.Script.Serialization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Threading;

namespace Gt5Launcher
{
    class PinkSlip
    {
        readonly Hub A; readonly string notes;
        string lobby = "", code = "", token = "", release = "", id = "";      // id: the garage car picked here
        List<Dictionary<string, object>> cars = new List<Dictionary<string, object>>(), members = new List<Dictionary<string, object>>();
        Dictionary<string, object> slip; int me, to; bool asking, old, read;
        public string Error = ""; public event Action Changed = delegate { };

        public PinkSlip(Hub a)
        {
            A = a; notes = A.Party.At("pinkslip.json");
            var s = Load(A.Party.At("link_session.json"));                    // GT5Link's: this player's place in the party
            code = Str(s, "code"); token = Str(s, "token"); me = Js.Int(s, "slot", 0); lobby = Str(s, "lobby") != "" ? Str(s, "lobby").TrimEnd('/') : A.Party.Lobby;
        }
        static string Str(Dictionary<string, object> d, string k) { return ModTools.Str(d, k); }
        static Dictionary<string, object> Load(string f) { try { return ModTools.Json(File.ReadAllText(f)) ?? new Dictionary<string, object>(); } catch { return new Dictionary<string, object>(); } }

        // -- how it stands --
        string NameOf(int slot) { foreach (var m in members) if (Js.Int(m, "slot", 0) == slot) return Str(m, "name"); return "#" + slot; }
        int Of(string k) { return Js.Int(slip, k, 0); }
        bool Mine { get { return slip != null && (Of("a") == me || Of("b") == me); } }
        int Other { get { return slip == null ? 0 : Of("a") == me ? Of("b") : Of("a"); } }
        string St { get { return Str(slip, "state"); } }
        bool Finished { get { return slip == null || St == "done" || St == "off" || St == "disputed"; } }
        Dictionary<string, object> Car(int slot) { return Js.Sub(Js.Sub(slip, "cars"), slot.ToString(CultureInfo.InvariantCulture)); }
        bool Agreed(int slot) { object v; var d = Js.Sub(slip, "agree"); return d != null && d.TryGetValue(slot.ToString(CultureInfo.InvariantCulture), out v) && v != null && !(v is bool && !(bool)v); }
        int Said { get { return Js.Int(Js.Sub(slip, "said"), me.ToString(CultureInfo.InvariantCulture), 0); } }
        static string Words(Dictionary<string, object> c) { return c == null ? "" : Str(c, "name") + (Str(c, "pp") == "" ? "" : ", " + Str(c, "pp") + " PP"); }

        // -- what this PC did for this slip, written the moment it happened: "car" and "name" put up, "given" the code the car left as, "took" the
        // code a car came from. With them a second press only tells the lobby again; no car goes or comes twice. --
        string Noted(string k) { var d = Load(notes); return slip != null && Str(d, "slip") == Str(slip, "id") ? Str(d, k) : ""; }
        void Note(string slipId, params string[] kv)
        {
            var d = Load(notes); if (Str(d, "slip") != slipId) d = new Dictionary<string, object> { { "slip", slipId } };
            for (int i = 0; i + 1 < kv.Length; i += 2) d[kv[i]] = kv[i + 1];
            try { File.WriteAllText(notes, new JavaScriptSerializer().Serialize(d)); } catch { }
        }

        // -- the lobby; its answer is the slip as it is now --
        void Lobby(string op, Dictionary<string, object> extra, Action<bool> after)
        {
            if (code == "" || token == "" || old || asking) { if (after != null) after(false); return; }
            asking = true;
            var body = new Dictionary<string, object> { { "code", code }, { "token", token }, { "op", op } };
            if (extra != null) foreach (var kv in extra) body[kv.Key] = kv.Value;
            Net.Call(A, "POST", lobby + "/api/slip", body, null, delegate (int status, Dictionary<string, object> r)
            {
                asking = false; bool ok = status == 200;
                if (ok) { slip = Js.Sub(r, "slip"); members = ModTools.Rows(r, "members"); me = Js.Int(r, "slot", me); Error = ""; }
                else if (status == 404 && Str(r, "error") == "unknown call") old = true;
                else if (!A.Look) Error = status == 0 ? T.Get("on.offline") : Party.Words(Str(r, "error"));
                Changed(); if (after != null) after(ok);
            });
        }
        public void Look() { if (!asking) Lobby("get", null, null); }
        public void Garage()
        {
            A.Saves.Ask("car_share.py", new[] { "list" }, delegate (Answer a) { read = true; cars = a.Ok ? ModTools.Rows(a.R, "cars") : new List<Dictionary<string, object>>(); release = Str(a.R, "release"); if (!a.Ok && a.Why != "look") Error = SaveWork.Line(a); Changed(); });
        }

        // -- the steps --
        Dictionary<string, object> Picked { get { return cars.Find(delegate (Dictionary<string, object> c) { return Str(c, "id") == id && ModTools.True(c, "can_give"); }); } }
        Dictionary<string, object> ForSlip(Dictionary<string, object> c) { return new Dictionary<string, object> { { "name", Str(c, "name") }, { "release", release }, { "pp", Js.Int(c, "pp", 0) }, { "colour", Js.Int(c, "colour", 0) } }; }
        void Put(string op)
        {
            var c = Picked; if (c == null) return;
            var d = new Dictionary<string, object> { { "car", ForSlip(c) } }; if (op == "offer") d["to"] = to;
            Lobby(op, d, delegate (bool ok) { if (ok) Note(Str(slip, "id"), "car", Str(c, "id"), "name", Str(c, "name")); });
        }
        // The loser: the car leaves as a code (a backup first, by the script), then the code goes to the lobby.
        void Give()
        {
            string given = Noted("given"), winner = NameOf(Of("winner")), slipId = Str(slip, "id"), name = Str(Car(me), "name"), was = Noted("car");
            Action<string> post = delegate (string c) { Lobby("handover", new Dictionary<string, object> { { "car_code", c } }, delegate (bool ok) { if (!ok) { Error = string.Format(T.Get("slip.nopost"), c, winner); Changed(); } }); };
            if (given.Length == 6) { post(given); return; }
            // By its name alone only when this PC has no note of which car it was (another PC, a fresh install).
            var car = cars.Find(delegate (Dictionary<string, object> c) { return Str(c, "id") == was && Str(c, "name") == name; });
            if (car == null && was == "") car = cars.Find(delegate (Dictionary<string, object> c) { return Str(c, "name") == name && ModTools.True(c, "can_give"); }) ?? cars.Find(delegate (Dictionary<string, object> c) { return Str(c, "name") == name; });
            if (car == null) { Error = T.Get("slip.notmine"); Changed(); return; }
            A.Saves.Change("car_share.py", new[] { "upload", Str(car, "id"), "--give" }, delegate (Answer a)
            {
                string c = Str(a.R, "code"); if (c.Length != 6) { A.Say(T.Get("e.oops")); return; }
                Note(slipId, "given", c); post(c); Garage();
            }, null);
        }
        // The winner: the code only the winner is shown, and only the car that was put up.
        void Take()
        {
            var their = Car(Other); string c = Str(slip, "code"), slipId = Str(slip, "id"); if (their == null || c.Length != 6) return;
            if (Noted("took") == c) { Lobby("got", null, null); return; }
            A.Saves.Change("car_share.py", new[] { "download", c, "--expect", Str(their, "name") }, delegate { Note(slipId, "took", c); Lobby("got", null, null); }, null,
                delegate (Answer a) { if (a.Why != "again") return false; Lobby("got", null, null); return true; });      // it came already, only the lobby doesn't know
        }

        // -- the window --
        public static PinkSlip Open(Shell s) { var p = new PinkSlip(s.A); p.Show(s); return p; }
        // Pictures and tests: how it stands, without a lobby.
        public void Stand(Dictionary<string, object> slip, List<Dictionary<string, object>> members, int me) { this.slip = slip; this.members = members; this.me = me; Changed(); }
        public void Show(Shell s)
        {
            var box = new StackPanel(); Layer l = null; string drawn = null;
            var tick = new DispatcherTimer(DispatcherPriority.Background) { Interval = TimeSpan.FromSeconds(4) }; tick.Tick += delegate { Look(); };
            Action draw = delegate { string now = Sign(); if (now == drawn) return; drawn = now; bool keys = s.ByKeys, inside = l != null && s.Last == l; box.Children.Clear(); Fill(s, box); if (inside) { var st = new List<Stop>(); Ui.Stops(box, st); if (st.Count > 0) s.Put(st[st.Count - 1], keys); } };
            Changed += draw; draw();
            l = s.Sheet2(T.Get("on.slip"), box, 660, -560, delegate { tick.Stop(); Changed -= draw; });
            if (!A.Look) { tick.Start(); Look(); }
            Garage();
        }
        string Sign() { return new JavaScriptSerializer().Serialize(new object[] { slip, members, me, to, id, Error, old, cars.Count, read, T.Lang }); }
        void Fill(Shell s, StackPanel box)
        {
            var rows = new RowList(); int other = Other, winner = Of("winner"); string st = St; bool live = !old && Mine && !Finished;
            var others = members.FindAll(delegate (Dictionary<string, object> m) { return Js.Int(m, "slot", 0) != me; });
            if (id == "" || Picked == null) { string was = Noted("car"); id = was; if (Picked == null) id = ""; }
            // Against whom: fixed once a race is on.
            if (live) rows.Add(T.Get("slip.who"), null, new Word(NameOf(other)));
            else
            {
                if (others.Find(delegate (Dictionary<string, object> m) { return Js.Int(m, "slot", 0) == to; }) == null) to = others.Count > 0 ? Js.Int(others[0], "slot", 0) : 0;
                var d = new Drop(others.ConvertAll(delegate (Dictionary<string, object> m) { return Str(m, "name"); }).ToArray(), others.FindIndex(delegate (Dictionary<string, object> m) { return Js.Int(m, "slot", 0) == to; }), "");
                d.Changed += delegate (int i) { to = Js.Int(others[i], "slot", 0); }; rows.Add(T.Get("slip.who"), null, d);
            }
            bool choose = !old && (Finished || (live && (st == "offered" || st == "set")));
            if (choose) rows.Add(T.Get("slip.mine"), Picked != null ? Words(Picked) : live && Car(me) != null ? Words(Car(me)) : null, new Buttons(new Btn(T.Get("slip.choose"), Look2.Plain, delegate { Choose(s); })));
            else rows.Add(T.Get("slip.mine"), null, new Word(Words(Car(me))));
            if (live) rows.Add(T.Get("slip.theirs"), null, new Word(Car(other) == null ? T.Get("slip.none") : Words(Car(other))));
            box.Children.Add(rows);

            var b = new List<Btn>(); string say = "";
            Action<string, Look2, Action> add = delegate (string k, Look2 how, Action a) { b.Add(new Btn(k, how, a)); };
            if (old) say = T.Get("slip.oldlobby");
            else if (slip != null && !Mine && !Finished) say = string.Format(T.Get("slip.others"), NameOf(Of("a")), NameOf(Of("b")));
            else if (Finished)
            {
                if (Mine) say = st == "done" ? string.Format(T.Get("slip.done"), NameOf(winner)) : st == "disputed" ? T.Get("slip.disputed") : Str(slip, "why") == "left" ? string.Format(T.Get("slip.left"), NameOf(Of("by"))) : T.Get("slip.isoff");
                if (Picked != null && to != 0) add(T.Get("slip.offer"), Look2.Main, delegate { Put("offer"); });
            }
            else
            {
                bool put = Picked != null && (Car(me) == null || Str(Picked, "name") != Str(Car(me), "name") || (Noted("car") != "" && Noted("car") != id));
                if (!(st == "handed" || (st == "decided" && winner != me && Noted("given") != ""))) add(T.Get("slip.off"), Look2.Plain, delegate { Lobby("off", null, null); });      // not once the car left
                if (st == "offered") say = string.Format(T.Get(Of("a") == me ? "slip.wait" : "slip.asked"), NameOf(other));
                if ((st == "offered" || st == "set") && put) add(T.Get("slip.put"), Look2.Main, delegate { Put("put"); });
                if (st == "set")
                {
                    if (Agreed(me)) say = string.Format(T.Get("slip.wait"), NameOf(other));
                    else if (!put && Car(me) != null && Car(other) != null)
                        add(T.Get("slip.agree"), Look2.Main, delegate { s.Ask(string.Format(T.Get("slip.sure.agree"), Str(Car(other), "name")), string.Format(T.Get("slip.sure.lose"), Str(Car(me), "name")), T.Get("slip.agree"), T.Get("b.cancel"), delegate { Lobby("agree", null, null); }, null); });
                }
                if (st == "racing")
                {
                    if (Said != 0) say = string.Format(T.Get("slip.wait"), NameOf(other));
                    else foreach (int w in new[] { me, other })
                    {
                        int who = w; string name = who == me ? T.Get("slip.iwon") : string.Format(T.Get("slip.won"), NameOf(who));
                        add(name, who == me ? Look2.Main : Look2.Plain, delegate { s.Ask(name + "?", T.Get("slip.sure.won"), T.Get("b.yes"), T.Get("b.cancel"), delegate { Lobby("result", new Dictionary<string, object> { { "winner", who } }, null); }, null); });
                    }
                }
                if (st == "decided")
                {
                    say = winner == me ? string.Format(T.Get("slip.wait"), NameOf(other)) : string.Format(T.Get("slip.won"), NameOf(winner));
                    if (winner != me)
                        add(T.Get("slip.give"), Look2.Main, delegate { if (Noted("given") != "") Give(); else s.Ask(string.Format(T.Get("slip.sure.give"), Str(Car(me), "name")), T.Get("slip.sure.backup"), T.Get("slip.give"), T.Get("b.cancel"), Give, null); });
                }
                if (st == "handed")
                {
                    // The one who gave it has the code too: a winner who fell out of the party comes back as somebody the lobby doesn't show it to.
                    if (winner == me) add(T.Get("slip.take"), Look2.Main, Take);
                    else { say = string.Format(T.Get("slip.wait"), NameOf(winner)); string c = Noted("given"); if (c.Length == 6) add(T.Get("slip.code"), Look2.Plain, delegate { Sheets.Code(s, Str(Car(me), "name"), c, c); }); }
                }
            }
            if (Error != "") say = Error;
            var foot = new DockPanel { Margin = new Thickness(12, 22, 10, 0), MinHeight = 38 }; var p = new StackPanel { Orientation = Orientation.Horizontal }; DockPanel.SetDock(p, Dock.Right); foot.Children.Add(p);
            foreach (var x in b) { x.Margin = new Thickness(p.Children.Count == 0 ? 0 : 8, 0, 0, 0); x.VerticalAlignment = VerticalAlignment.Top; p.Children.Add(x); }
            var t = Ui.Label(say, 14, Ui.Dim); t.TextWrapping = TextWrapping.Wrap; t.TextTrimming = TextTrimming.None; t.VerticalAlignment = VerticalAlignment.Center; t.Margin = new Thickness(0, 0, 18, 0); foot.Children.Add(t);
            box.Children.Add(foot);
        }
        // Only what can be given away.
        void Choose(Shell s)
        {
            var give = cars.FindAll(delegate (Dictionary<string, object> c) { return ModTools.True(c, "can_give"); });
            if (give.Count == 0) { if (read) s.Say(T.Get("slip.nocar")); return; }
            Layer l = null; var t = new Table();
            t.List.Set(give.ConvertAll(delegate (Dictionary<string, object> c) { return new Line { Id = Str(c, "id"), Name = Str(c, "name"), Right = Str(c, "pp") + " PP" }; }));
            t.List.Pick += delegate (Line x) { id = x.Id; s.Close(l); Changed(); };
            l = s.Sheet2(T.Get("slip.mine"), t, 660, 560, null);
        }
    }
}
