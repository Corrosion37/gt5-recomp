// Mods > Player card: what the others in a LAN room or an online party see of this player on "Basic Info" (GT5_ROOM_CARD; the game's side is
// GT5/src/gt5_room.cpp). Kept beside settings.bat in player\: card.txt (UTF-8, "flag=" and "text=") and card.bmp, 192 x 108 and 24 bits.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    static class PlayerCard
    {
        const int W = 192, H = 108;
        // The countries the game's players could be from.
        const string Lands = "ae ar at au be bg bh bo br ca ch cl cn co cr cy cz de dk ec ee es fi fr gb gr gt hk hn hr hu id ie il in is it jp kr kw lb lt lu lv mt mx my ni nl no nz om pa pe pl pt py qa ro ru sa se sg si sk sv th tr tw ua us uy za";

        public static void Open(Shell s)
        {
            Card c = null; var p = new StackPanel { Margin = new Thickness(12, 0, 12, 0) }; bool open = true;
            Action fill = delegate { if (open) c.Into(p, null); };
            c = new Card(s, delegate { s.A.Later(fill); }); c.Into(p, null); c.Levels();
            s.Sheet2(T.Get("rc.card"), new Scroll(p), 760, -620, delegate { open = false; });
        }

        // The card and its rows; the page Online has them too. again: something changed.
        public class Card
        {
            readonly Shell S; readonly Hub A; readonly string dir; readonly Action again;
            string flag = "", text = "", levels = "";
            string Bmp { get { return Path.Combine(dir, "card.bmp"); } }
            string Txt { get { return Path.Combine(dir, "card.txt"); } }
            public Card(Shell s, Action again)
            {
                S = s; A = s.A; this.again = again; dir = Path.Combine(A.P.Gt5, "player");
                try
                {
                    if (File.Exists(Txt)) foreach (string l in File.ReadAllLines(Txt, Encoding.UTF8))
                        if (l.StartsWith("flag=")) flag = l.Substring(5).Trim(); else if (l.StartsWith("text=")) text = l.Substring(5).Trim();
                }
                catch { }
            }
            // From the save in the game, as the room shows them.
            public void Levels()
            {
                A.Saves.Ask("save_look.py", new[] { "profiles" }, delegate (Answer a)
                {
                    if (!a.Ok) return;
                    foreach (var x in ModTools.Rows(a.R, "profiles"))
                        if (ModTools.True(x, "active") && ModTools.True(x, "has_save")) { var k = SaveLook.Of(Js.Sub(x, "look"), A); if (k.Ok) { levels = PageMods.Under("A-Spec " + k.Aspec, "B-Spec " + k.Bspec); again(); } }
                });
            }
            // As the others see it.
            FrameworkElement View(BitmapSource pic, bool on)
            {
                string name = A.S.Get("PS3_USER_NAME").Trim(); if (name == "") name = "User";
                var g = new Grid { Height = 135 };
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); g.ColumnDefinitions.Add(new ColumnDefinition());
                var at = new Border { Width = 240, CornerRadius = new CornerRadius(9, 0, 0, 9), Background = Ui.Hot };
                if (pic != null) { at.Background = new ImageBrush(pic) { Stretch = Stretch.UniformToFill }; RenderOptions.SetBitmapScalingMode(at.Background, BitmapScalingMode.HighQuality); }
                else { var one = People.One(name, 64); one.HorizontalAlignment = HorizontalAlignment.Center; at.Child = one; }
                g.Children.Add(at);
                var p = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(22, 0, 18, 0) }; Grid.SetColumn(p, 1);
                var n = Ui.Bold(name, 22, Ui.Text); n.FontFamily = Ui.Wide; p.Children.Add(n);
                string land = flag == "none" ? "" : Land(flag == "" ? RegionInfo.CurrentRegion.TwoLetterISORegionName : flag);
                var u = Ui.Label(PageMods.Under(land, levels), 13.5, Ui.Dim); u.Margin = new Thickness(0, 4, 0, 0); p.Children.Add(u);
                if (text != "") { var t = Ui.Label(text, 14.5, Ui.Text); t.Margin = new Thickness(0, 12, 0, 0); t.TextWrapping = TextWrapping.Wrap; t.MaxHeight = 42; p.Children.Add(t); }
                g.Children.Add(p);
                return new Border { Child = g, CornerRadius = new CornerRadius(9), Background = Ui.Card, Margin = new Thickness(-1, 2, -1, 12), Opacity = on ? 1 : 0.45 };
            }
            // more: rows of the page's own, after these.
            public void Into(StackPanel p, Action more)
            {
                var was = S.Current as Row; string at = was != null && p.Children.Contains(was) ? was.Say : null;
                p.Children.Clear(); bool on = A.S.Get("GT5_ROOM_CARD") == "1"; BitmapSource pic = Now();
                p.Children.Add(View(pic, on));
                Action<string, Value> add = delegate (string name, Value v) { p.Children.Add(new Row(name, null, v)); p.Children.Add(new Border { Height = 1, Background = Ui.Line }); };
                var sw = new OnOff(on, T.Get("on"), T.Get("off")); sw.S.Changed += delegate (bool v) { A.S.Set("GT5_ROOM_CARD", v ? "1" : ""); A.Saved("GT5_ROOM_CARD"); again(); };
                add(T.Get("rc.show"), sw);
                add(T.Get("on.name"), RowList.Typed(A.S.Get("PS3_USER_NAME").Trim(), "User", 16, delegate (string v) { A.S.Set("PS3_USER_NAME", v.Replace("\"", "").Trim()); A.Saved("PS3_USER_NAME"); again(); return true; }));
                var pick = new Btn(T.Get(pic == null ? "slip.choose" : "b.change"), Look2.Plain, Pick);
                add(T.Get("op.picture"), pic == null ? new Buttons(pick) : new Buttons(pick, new Btn(T.Get("b.remove"), Look2.Text, delegate { Do(delegate { File.Delete(Bmp); }); })));

                var codes = new List<string> { "", "none" }; var names = new List<string> { Land(RegionInfo.CurrentRegion.TwoLetterISORegionName), T.Get("none") };
                var all = new List<KeyValuePair<string, string>>();
                foreach (string c in Lands.Split(' ')) all.Add(new KeyValuePair<string, string>(c, Land(c)));
                all.Sort(delegate (KeyValuePair<string, string> a, KeyValuePair<string, string> b) { return string.Compare(a.Value, b.Value, StringComparison.CurrentCultureIgnoreCase); });
                foreach (var k in all) if (k.Value != names[0]) { codes.Add(k.Key); names.Add(k.Value); }
                var land = new Drop(names.ToArray(), Math.Max(0, codes.IndexOf(flag)), ""); land.Changed += delegate (int i) { flag = codes[i]; Do(Write); };
                add(T.Get("rc.land"), land);
                add(T.Get("rc.text"), RowList.Typed(text, "", 60, delegate (string v) { text = v.Replace("%", "").Trim(); Do(Write); return true; }));
                if (more != null) more();
                S.Settle();
                if (at != null) foreach (var u in p.Children) { var r = u as Row; if (r != null && r.Say == at) { S.Put(r, S.ByKeys); break; } }
            }
            // The country's name in the language Windows speaks.
            static string Land(string code) { try { return new RegionInfo(code.ToUpperInvariant()).DisplayName; } catch { return code.ToUpperInvariant(); } }
            void Write() { Directory.CreateDirectory(dir); File.WriteAllText(Txt, (flag == "" ? "" : "flag=" + flag + "\r\n") + (text == "" ? "" : "text=" + text + "\r\n"), new UTF8Encoding(false)); }
            void Do(Action what)
            {
                if (A.Look && !A.Writes) return;
                try { what(); } catch (Exception e) { ProblemReport.Log(A.P, "player card: " + e.Message); S.Say(T.Get("sv.f.file")); }
                again();
            }
            void Pick()
            {
                string shots = Path.Combine(A.P.Gt5, "screenshots");
                string f = Files2.One("*.jpg, *.png, *.bmp, *.gif, *.tif|*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff", Directory.Exists(shots) ? shots : null);
                if (f != null) Do(delegate { Directory.CreateDirectory(dir); File.WriteAllBytes(Bmp, Small(File.ReadAllBytes(f))); if (A.S.Get("GT5_ROOM_CARD") != "1") { A.S.Set("GT5_ROOM_CARD", "1"); A.Saved("GT5_ROOM_CARD"); } });
            }
            BitmapSource Now()
            {
                try { if (!File.Exists(Bmp)) return null; var i = new BitmapImage(); i.BeginInit(); i.CacheOption = BitmapCacheOption.OnLoad; i.StreamSource = new MemoryStream(File.ReadAllBytes(Bmp)); i.EndInit(); i.Freeze(); return i; }
                catch { return null; }
            }
        }

        // The middle of a picture at 16 : 9, as a plain .bmp of W x H.
        public static byte[] Small(byte[] file)
        {
            var i = new BitmapImage(); i.BeginInit(); i.CacheOption = BitmapCacheOption.OnLoad; i.CreateOptions = BitmapCreateOptions.IgnoreColorProfile; i.StreamSource = new MemoryStream(file); i.EndInit();
            double w = i.PixelWidth, h = i.PixelHeight, k = Math.Max(W / w, H / h);
            var v = new DrawingVisual(); RenderOptions.SetBitmapScalingMode(v, BitmapScalingMode.Fant);
            using (var d = v.RenderOpen()) { d.DrawRectangle(Brushes.Black, null, new Rect(0, 0, W, H)); d.DrawImage(i, new Rect((W - w * k) / 2, (H - h * k) / 2, w * k, h * k)); }
            var r = new RenderTargetBitmap(W, H, 96, 96, PixelFormats.Pbgra32); r.Render(v);
            var c = new FormatConvertedBitmap(r, PixelFormats.Bgr24, null, 0); int row = W * 3; var at = new byte[row * H]; c.CopyPixels(at, row, 0);
            var o = new MemoryStream(); var b = new BinaryWriter(o);
            b.Write((byte)'B'); b.Write((byte)'M'); b.Write(54 + at.Length); b.Write(0); b.Write(54);
            b.Write(40); b.Write(W); b.Write(H); b.Write((short)1); b.Write((short)24); b.Write(0); b.Write(at.Length); b.Write(2835); b.Write(2835); b.Write(0); b.Write(0);
            for (int y = H - 1; y >= 0; y--) b.Write(at, y * row, row);
            return o.ToArray();
        }
    }
}
