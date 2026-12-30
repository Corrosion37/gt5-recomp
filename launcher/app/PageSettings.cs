// Settings: Graphics, Controls and Game with at most nine rows each, and the long list of everything with a search line.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;

namespace Gt5Launcher
{
    class PageSettings : Page
    {
        static readonly string[] Parts = { "graphics", "controls", "game", "all" };
        Side side;
        string part = "graphics", looked = "";
        Field find;
        public string Part { get { return part; } set { part = value; if (side != null) Open(value); } }

        public override void Shown() { if (side == null) Make(); Open(part); }
        public override void Refresh() { if (side != null) side.Again(); }
        public override Stop First() { return side == null ? null : side.First(); }
        public override bool Back() { return side.Back(); }

        void Make()
        {
            side = Side.OfPage("settings", T.Get("tab.settings")); Children.Add(side);
            foreach (string p in Parts) side.Part(p, T.Get("set." + p));
            side.Fill = Fill;
            side.Top = delegate (string id)
            {
                part = id; find = null;
                if (id != "all") return null;
                find = new Field(looked, T.Get("search"), 60) { Margin = new Thickness(12, 4, 12, 14), Width = 420, HorizontalAlignment = HorizontalAlignment.Left };
                find.Typed += delegate (string s) { looked = s; side.Again(); };
                return find;
            };
        }

        public void Find() { Open("all"); if (find != null) { Shell.Put(find, false); find.Box.Focus(); find.Box.SelectAll(); } }
        public void Open(string id) { side.Open(id); }

        void Fill(string id)
        {
            if (id != "all") { foreach (var r in A.Rows.Of(id)) Add(r); return; }
            string group = null;
            // Without a word: only what isn't on the other three pages. The search looks everywhere.
            foreach (var r in looked.Trim() == "" ? Rest() : Everything())
            {
                string g = r.Place == "all" ? T.Of(r.GroupName) : T.Get("set." + r.Place);
                if (looked.Trim() != "" && !Matches(r, looked, g)) continue;
                if (g != group) { side.Head(g); group = g; }
                Add(r);
            }
        }
        List<SetRow> Everything()
        {
            var l = new List<SetRow>();
            foreach (string p in Parts) if (p != "all") l.AddRange(A.Rows.Of(p));
            l.AddRange(Rest()); l.AddRange(A.Rows.Of("all").FindAll(OfMods));
            return l;
        }
        // A mod's settings are on its card (Gallery.cs); only the search finds them here too.
        static bool OfMods(SetRow r) { return r.GroupName.Length > 0 && r.GroupName[0] == "Mods"; }
        List<SetRow> Rest()
        {
            var l = new List<SetRow>(); var rest = A.Rows.Of("all").FindAll(delegate (SetRow r) { return !OfMods(r); }); var groups = new List<string>();
            foreach (var r in rest) if (!groups.Contains(r.Group)) groups.Add(r.Group);
            foreach (string g in groups) foreach (var r in rest) if (r.Group == g) l.Add(r);
            return l;
        }
        // Every word typed is in the name, the heading or a value, in the player's language or in English; marks over letters don't count.
        bool Matches(SetRow r, string words, string group)
        {
            string all = T.Of(r.Name) + " " + (r.Name.Length > 0 ? r.Name[0] : "") + " " + group + " " + (r.GroupName.Length > 0 ? r.GroupName[0] : "");
            foreach (var c in r.Choices) all += " " + T.Of(c.Name) + " " + (c.Name.Length > 0 ? c.Name[0] : "");
            all = BigList.Plain(all);
            foreach (string w in BigList.Plain(words).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries)) if (all.IndexOf(w, StringComparison.Ordinal) < 0) return false;
            return true;
        }
        void Add(SetRow r)
        {
            Row row = null;
            // Another choice can bring rows or take them away (the renderer, the monitor): the page is looked at again.
            Value v = A.Rows.Make(r, delegate { if (row != null) row.Changed = A.Rows.Changed(r); A.Later(After); });
            row = new Row(T.Of(r.Name), null, v) { Id = r.Id };
            row.Changed = A.Rows.Changed(r);
            row.Undo = delegate { A.Rows.Undo(r); sign = ""; side.Again(); };
            side.Add(row);
        }
        string sign = "";
        void After()
        {
            string now = "";
            foreach (string p in Parts) foreach (var r in A.Rows.Of(p)) { now += r.Id + (r.Opens != null && A.Rows.IsOn(r) ? "+," : ","); if (r.Source != "" || r.Id == "quality" || r.Key == "LD_SHADOWS") now += A.Rows.At(r, A.Rows.Picks(r)) + "/" + A.Rows.Picks(r).Count + ","; }
            if (now == sign) return;
            sign = now;
            side.Again();
        }
    }
}
