// Online: the open parties or the one this PC is in, LAN play, and the player (name, race code).
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    class PageOnline : Page
    {
        const string Where = "Online Race  ›  LAN Battle";
        Side side; string code = "...", list = "";
        Party P { get { return A.Party; } }
        public Side Side { get { return side; } }
        public void Open(string part) { side.Open(part); Look(); }

        public override void Shown() { if (side == null) Make(); side.Open(side.At != "" ? side.At : "parties"); Look(); }
        public override void Hidden() { P.Watched = false; }
        public override void Refresh() { if (side == null || side.At == "" || Shell.At != "online") return; if (side.At == "parties") Parties1(); else side.Again(); }
        public override Stop First() { return side == null ? null : side.First(); }
        public override bool Back() { return side.Back(); }

        void Make()
        {
            side = Side.OfPage("online", T.Get("tab.online")); Children.Add(side);
            foreach (string p in new[] { "parties", "lan", "player" }) side.Part(p, T.Get("on." + p));
            side.Whole = delegate (string id) { return id == "player" || A.Lan.Ready() ? null : A.Busy ? new Nothing(T.Get("st.install"), null) : new Nothing(T.Get("on.need"), new Btn(T.Get("b.install"), Look2.Main, A.Mods.GetMaster), "master"); };
            side.Fill = delegate (string id) { if (id == "lan") LanRows(); else if (id == "player") PlayerRows(); else if (P.In) Members(); else Parties(); };
            side.Top = delegate (string id) { return id != "parties" ? null : P.In ? InTop() : ListTop(); };
            foreach (var t in side.Tabs) t.Click += Look;
            P.Changed += delegate { if (side != null && Shell != null && Shell.PageOf("online") == this && Shell.At == "online" && side.At == "parties") Parties1(); };
        }
        void Look()
        {
            P.Watched = side.At == "parties" && A.Lan.Ready() && !P.In;
            if (P.Watched) { P.Watch(); P.Ask(); }
            if (side.At == "player") ModSets.Ask(A, new[] { "code" }, delegate (Dictionary<string, object> r) { Code(ModTools.Str(r, "text"), ModTools.Str(r, "code")); });
        }
        public void Code(string text, string its) { list = text; code = its; if (side.At == "player") side.Again(); }
        // Joined, left, or something in it is another: the head of the page as well.
        void Parties1()
        {
            var s = Shell; Row at = s.Current as Row; string id = at == null ? null : at.Id; bool inside = s.Layers == 0 && s.Current != null && s.Current != side.Tab && !(s.Current is Tab), keys = s.ByKeys;
            double off = side.Scroll == null ? 0 : side.Scroll.View.VerticalOffset;
            side.Open("parties"); P.Watched = A.Lan.Ready() && !P.In; if (P.Watched) P.Watch();
            if (off > 0 && side.Scroll != null) side.Scroll.View.ScrollToVerticalOffset(off);
            if (!inside) return;
            foreach (var e in side.List == null ? new UIElement[0] : (System.Collections.IEnumerable)side.List.Children) { var r = e as Row; if (r != null && r.Id == id) { s.Put(r, keys); return; } }
            s.Put(side.First(), keys);
        }
        static FrameworkElement Bar(string words, bool bold, string under, params Btn[] b)
        {
            var d = new DockPanel { Margin = new Thickness(12, 4, 12, 14), MinHeight = 38 };
            var p = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(16, 0, -1.5, 0) };
            foreach (var x in b) { x.Margin = new Thickness(p.Children.Count == 0 ? 0 : 8, 0, 0, 0); p.Children.Add(x); }
            DockPanel.SetDock(p, Dock.Right); d.Children.Add(p);
            var t = new StackPanel { VerticalAlignment = VerticalAlignment.Center };
            t.Children.Add(bold ? Ui.Bold(words, 19, Ui.Text) : Ui.Label(words, 14, Ui.Text)); if (!string.IsNullOrEmpty(under)) { var u = Ui.Label(under, 13.5, Ui.Dim); u.Margin = new Thickness(0, 3, 0, 0); t.Children.Add(u); }
            d.Children.Add(t); return d;
        }

        // -- the open ones --
        FrameworkElement ListTop()
        {
            if (P.Open.Count > 0) return Bar(P.Error, false, null, new Btn(T.Get("on.code"), Look2.Plain, ByCode), new Btn(T.Get("on.new"), Look2.Main, delegate { Named(New); }));
            return P.Error == "" ? null : Bar(P.Error, false, null);
        }
        // Nobody there: a table with one's own seat taken, and what fills the others.
        FrameworkElement Nobody()
        {
            bool off = P.State == T.Get("on.offline"), look = !off && P.State != T.Get("on.none"); var p = new StackPanel { HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 112, 0, 0) };
            if (look) { p.Children.Add(Ui.Label(P.State, 15, Ui.Dim)); return p; }
            string me = A.S.Get("PS3_USER_NAME").Trim(); var seats = People.Table(me == "" ? "User" : me, 6, 44); if (off) seats.Opacity = 0.35; p.Children.Add(seats);
            var t = Ui.Bold(P.State, 19, Ui.Text); t.HorizontalAlignment = HorizontalAlignment.Center; t.Margin = new Thickness(0, 20, 0, 0); p.Children.Add(t);
            var u = Ui.Label(T.Get(off ? "on.off.text" : "on.none.text"), 14, Ui.Dim); u.HorizontalAlignment = HorizontalAlignment.Center; u.Margin = new Thickness(0, 6, 0, 22); p.Children.Add(u);
            var b = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center };
            if (off) b.Children.Add(new Btn(T.Get("on.lan"), Look2.Plain, delegate { Open("lan"); }));
            else { b.Children.Add(new Btn(T.Get("on.code"), Look2.Plain, ByCode) { Margin = new Thickness(0, 0, 10, 0) }); b.Children.Add(new Btn(T.Get("on.new"), Look2.Main, delegate { Named(New); })); }
            p.Children.Add(b); return p;
        }
        void Parties()
        {
            if (P.State != "") { side.List.Children.Add(Nobody()); return; }
            string region, mine = P.Game(out region); bool others = false;
            foreach (var x in P.Open)
            {
                if (!others && Party.Other(x, mine)) { others = true; side.Head(T.Get("on.others")); }
                string code = ModTools.Str(x, "code"); bool locked = ModTools.True(x, "locked"), other = Party.Other(x, mine), full = Party.Full(x);
                var who = new List<string>(); foreach (var m in ModTools.Rows(x, "members")) who.Add(ModTools.True(m, "hidden") ? "" : ModTools.Str(m, "name"));
                if (who.Count == 0) who.Add(ModTools.True(x, "host_hidden") ? "" : ModTools.Str(x, "host"));
                while (who.Count < Js.Int(x, "players", 0) && who.Count < 16) who.Add("");
                Value v = other ? (Value)new Word(string.Format(T.Get("on.needs"), ModTools.Str(x, "game"))) : full ? (Value)new Word(T.Get("on.full")) : new Buttons(new Btn(T.Get("on.join"), Look2.Plain, delegate { Named(delegate { Into(code, locked); }); }));
                var seats = People.Seats(who, other || full ? 0 : Js.Int(x, "slots", 0), 26, 7); seats.Margin = new Thickness(0, 0, 18, 0); if (other || full) seats.Opacity = 0.5;
                side.Add(code, ModTools.Str(x, "name"), PageMods.Under(ModTools.True(x, "room") ? T.Get("on.open") : ModTools.True(x, "play") ? T.Get("on.noroom") : "", ModTools.Str(x, "note"), ModTools.Str(x, "kind") == "cruise" ? T.Get("on.cruise") : "", string.Join(", ", who.FindAll(delegate (string n) { return n != ""; }).ToArray()), ModTools.Str(x, "region")),
                         new Beside(seats, v));
            }
        }
        void Into(string code, bool locked)
        {
            if (!locked) { P.Join(code, ""); return; }
            Sheets.Type(Shell, T.Get("on.pw"), "", "", 32, T.Get("on.join"), delegate (string t) { P.Join(code, t); return true; });
        }
        // The others see the name: asked for once, when there is none yet.
        void Named(Action then)
        {
            if (A.S.Get("PS3_USER_NAME").Trim() != "") { then(); return; }
            Sheets.Type(Shell, T.Get("on.name"), "", "", 16, T.Get("b.ok"), delegate (string t) { A.S.Set("PS3_USER_NAME", t); A.Saved("PS3_USER_NAME"); A.Later(then); return true; });
        }
        public void ByCode()
        {
            Named(delegate
            {
                Layer l = null; var c = new Field("", "", 6); var pw = new Field("", "", 32); c.Box.CharacterCasing = CharacterCasing.Upper;
                Action go = delegate { string t = c.Box.Text.Trim(); if (t.Length != 6) { Shell.Say(T.Get("on.badcode")); c.Box.Focus(); return; } Shell.Close(l); P.Join(t, pw.Box.Text.Trim()); };
                c.Entered += go; pw.Entered += go;
                var p = new RowList(); p.Add(T.Get("on.code.its"), null, new FieldValue(c, Ui.Col)); p.Add(T.Get("on.pw"), null, new FieldValue(pw, Ui.Col));
                l = Under(T.Get("on.code"), p, T.Get("on.join"), go); A.Later(delegate { c.Box.Focus(); });
            });
        }
        Layer Under(string title, FrameworkElement rows, string button, Action go)
        {
            var d = new StackPanel(); d.Children.Add(rows);
            d.Children.Add(new Btn(button, Look2.Main, go) { HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 22, 10, 0) });
            return Shell.Sheet2(title, d, 640, -560, null);
        }
        public void New()
        {
            Layer l = null; var name = new Field("", P.Hidden ? T.Get("on.unnamed") : string.Format(T.Get("on.named"), A.S.Get("PS3_USER_NAME").Trim()), 40); var pw = new Field("", "", 32); var note = new Field("", "", 80);
            var n = new Slide(2, 16, 1, 8, delegate (double v) { return v.ToString("0", CultureInfo.CurrentCulture); });
            var who = new Segments(new[] { T.Get("on.all"), T.Get("on.codeonly") }, 0); var kind = new Segments(new[] { T.Get("on.race"), T.Get("on.cruise") }, 0);
            var p = new RowList();
            p.Add(T.Get("on.name.of"), null, new FieldValue(name, Ui.Col)); p.Add(T.Get("on.players"), null, n); p.Add(T.Get("on.who"), null, who); p.Add(T.Get("on.kind"), null, kind);
            p.Add(T.Get("on.pw"), null, new FieldValue(pw, Ui.Col)); p.Add(T.Get("on.note"), null, new FieldValue(note, Ui.Col));
            l = Under(T.Get("on.new"), p, T.Get("on.create"), delegate { Shell.Close(l); P.Create(name.Box.Text.Trim(), (int)n.Now, pw.Box.Text.Trim(), note.Box.Text.Trim(), who.Chosen == 0, kind.Chosen == 1); });
        }

        // -- in one --
        FrameworkElement InTop()
        {
            if (!P.Ready) return Bar(T.Get("p.joining"), true, null, new Btn(T.Get("on.leave"), Look2.Plain, P.Leave));
            Btn more = null; more = new Btn(T.Get("more"), Look2.Plain, delegate
            {
                var m = new List<Entry>(); if (P.Checking == -1 && P.Members.Count > 2) m.Add(new Entry(T.Get("on.check"), P.CheckHost));
                m.Add(new Entry(T.Get("on.slip"), delegate { PinkSlip.Open(Shell); })); m.Add(new Entry(T.Get("on.leave"), P.Leave));
                Rect r = Ui.Where(more, Shell); Shell.OpenMenu(new Rect(r.Right - 220, r.Top, 220, r.Height), 220, m);
            });
            return Bar(P.Name, true, PageMods.Under(P.Code, P.Cruise ? T.Get("on.cruise") : "", P.Checking >= 0 ? string.Format(T.Get("on.checking"), P.Checking) : ""),
                       more, new Btn(T.Get("on.invite"), P.Members.Count < 2 ? Look2.Main : Look2.Plain, Invite));
        }
        void Invite() { Sheets.Code(Shell, T.Get("on.invite"), P.Code, P.Invite()); }
        void Members()
        {
            if (!P.Ready) return;
            int best = P.Best;
            foreach (var m in P.Members)
            {
                int slot = Js.Int(m, "slot", 0), ms = Js.Int(m, "rtt_ms", -1); string st = ModTools.Str(m, "state"), name = ModTools.Str(m, "name"); bool host = ModTools.True(m, "host"), up = st == "direct" || st == "relayed";
                Value v = new Word(up && ms >= 0 ? ms + " " + T.Get("unit.ms") : "");
                if (P.CanKick && st != "you" && !host && slot > 0)
                    v = new WithMenu(v, delegate { return new[] { new Entry(T.Get("b.remove"), delegate { Shell.Ask(string.Format(T.Get("sure.remove"), name), T.Get("on.kick.text"), T.Get("b.remove"), T.Get("b.cancel"), delegate { P.Kick(slot); }, null); }) }; });
                side.Add(new PersonRow(name, PageMods.Under(st == "you" ? T.Get("on.you") : "", host ? T.Get("on.host") : slot == best ? T.Get("on.best") : "", Party.Place(m), P.Way(m)), v) { Id = "m" + slot });
            }
            if (P.Members.Count < 2) Alone();
            side.Head(T.Get("on.where"));
            side.Add("where", T.Get("on.room"), P.Apart ? T.Get("on.outside") : !P.Host && P.Room == 0 ? T.Get("on.noroom") : null, new Word(!P.Host ? Where : P.Cruise ? Where + "  ›  Create New  ›  Free Run" : Where + "  ›  Create New"));
            if (P.Host) Games();
        }
        // The host's choice; the others play along with it.
        void Games()
        {
            var r = Gallery.Row("GT5_PARTY"); if (r == null) return;
            var keys = new List<string> { "" }; var names = new List<string> { T.Get("off") };
            foreach (var c in r.Choices) if (c.Value != "" && c.Value != "off") { keys.Add(c.Value); names.Add(T.Of(c.Name)); }
            var d = new Drop(names.ToArray(), Math.Max(0, keys.IndexOf(A.S.Get(r.Key).Trim())), ""); d.Changed += delegate (int i) { A.S.Set(r.Key, keys[i]); A.Saved(r.Key); };
            side.Add("game", T.Of(r.Name), null, d);
        }
        // Nobody else yet: the code, large, for a friend to type in.
        void Alone()
        {
            var p = new StackPanel { HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 26, 0, 8) };
            var c = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center };
            foreach (char x in P.Code) { var t = Ui.Bold(x.ToString(), 24, Ui.Text); t.FontFamily = Ui.Wide; t.HorizontalAlignment = HorizontalAlignment.Center; c.Children.Add(new Border { Width = 44, Height = 52, CornerRadius = new CornerRadius(7), Background = Ui.Card, Margin = new Thickness(4, 0, 4, 0), Child = t }); }
            p.Children.Add(c); var u = Ui.Label(T.Get("on.alone"), 14, Ui.Dim); u.HorizontalAlignment = HorizontalAlignment.Center; u.Margin = new Thickness(0, 14, 0, 0); p.Children.Add(u); side.List.Children.Add(p);
        }

        // -- LAN --
        void LanRows()
        {
            var S = A.S; bool on = S.Get("GT5_LAN") == "1"; var sw = new OnOff(on, T.Get("on"), T.Get("off"));
            sw.S.Changed += delegate (bool b) { S.Set("GT5_LAN", b ? "1" : ""); A.Lan.Prepare(); A.Saved("GT5_LAN"); A.Later(delegate { if (side.At == "lan") side.Again(); }); };
            side.Add("lan", T.Get("on.lan"), null, sw);
            if (!on) { side.List.Children.Add(new Nothing(T.Get("on.lan.text"), null) { Margin = new Thickness(0, 110, 0, 0) }); return; }
            var nets = A.Lan.Addresses(); string ip = S.Get("GT5_LAN_IP");
            if (nets.Count <= 1) side.Add("ip", T.Get("on.ip"), nets.Count == 0 ? T.Get("on.nonet") : nets[0].Key, nets.Count == 0 ? null : new Buttons(new Btn(T.Get("b.copy"), Look2.Plain, delegate { Copy(nets[0].Key); })));
            else
            {
                var d = new Drop(nets.ConvertAll(delegate (KeyValuePair<string, string> k) { return k.Value; }).ToArray(), nets.FindIndex(delegate (KeyValuePair<string, string> k) { return k.Key == ip; }), ip);
                d.Changed += delegate (int i) { S.Set("GT5_LAN_IP", nets[i].Key); A.Lan.Prepare(); A.Saved("GT5_LAN_IP"); };
                side.Add("ip", T.Get("on.ip"), null, new WithMenu(d, delegate { return new[] { new Entry(T.Get("b.copy"), delegate { Copy(S.Get("GT5_LAN_IP")); }) }; }));
            }
            side.Add("pw", T.Get("on.pw"), null, RowList.Typed(S.Get("GT5_LAN_PASSWORD"), "", 32, delegate (string t) { S.Set("GT5_LAN_PASSWORD", t.Trim()); A.Saved("GT5_LAN_PASSWORD"); return true; }));
            // Rooms are found by themselves on one network; through a VPN or a router between they need the addresses.
            side.Add("peers", T.Get("on.peers"), null, RowList.Typed(S.Get("GT5_LAN_PEERS"), "192.168.1.20, 192.168.1.21", 160, delegate (string t) { S.Set("GT5_LAN_PEERS", t.Trim()); A.Saved("GT5_LAN_PEERS"); return true; }));
            side.Add("where", T.Get("on.where"), null, new Word(Where));
        }

        void Copy(string what) { if (what == "") return; Shell.Say(T.Get(Outside.Copy(what) ? "copied" : "e.oops")); }

        // -- the player --
        void PlayerRows()
        {
            if (card == null) { card = new PlayerCard.Card(Shell, delegate { A.Later(delegate { if (Shell.At == "online" && side.At == "player") side.Again(); }); }); card.Levels(); }
            card.Into(side.List, PlayerMore);
        }
        PlayerCard.Card card;
        void PlayerMore()
        {
            var S = A.S;
            var show = new OnOff(!P.Hidden, T.Get("on"), T.Get("off")); show.S.Changed += delegate (bool b) { S.Set("GT5_PARTY_HIDE_NAME", b ? "" : "1"); A.Saved("GT5_PARTY_HIDE_NAME"); };
            side.Add("show", T.Get("on.show"), null, show);
            if (!ModTools.Ready(A.P, A.Script("mod_profile.py")) && !A.Look) return;
            side.Add("code", T.Get("on.racecode"), code, new Buttons(new Btn(T.Get("b.copy"), Look2.Plain, delegate { Copy(list); }),
                                                                  new Btn(T.Get("on.compare"), Look2.Plain, Compare)));
        }
        void Compare()
        {
            Sheets.Type(Shell, T.Get("on.compare"), "", T.Get("on.theirs"), 4000, T.Get("on.compare"), delegate (string t)
            {
                ModSets.Ask(A, new[] { "compare", t }, delegate (Dictionary<string, object> r) { bool same = ModTools.True(r, "same"); Shell.Note(T.Get(same ? "on.same" : "on.differ"), same ? "" : Differ(r)); });
                return true;
            });
        }
        public static string Differ(Dictionary<string, object> r)
        {
            var l = new List<string>();
            foreach (var k in new[] { new[] { "only_mine", "on.d.mine" }, new[] { "only_theirs", "on.d.theirs" }, new[] { "differ", "on.d.other" } })
            {
                var names = new List<string>(); object o; var a = r.TryGetValue(k[0], out o) ? o as System.Collections.IEnumerable : null;
                if (a != null && !(a is string)) foreach (object x in a) { var d = x as Dictionary<string, object>; names.Add(d == null ? Convert.ToString(x, CultureInfo.InvariantCulture) : ModTools.Str(d, "name")); }
                if (names.Count > 0) l.Add(string.Format(T.Get(k[1]), string.Join(", ", names.ToArray())));
            }
            if (l.Count == 0 && ModTools.True(r, "list")) l.Add(T.Get("on.d.order"));
            return string.Join("\r\n", l.ToArray());
        }
    }
}
