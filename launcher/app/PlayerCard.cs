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

        public static void Open(Shell s) { new Card(s).Show(); }

        class Card
        {
            readonly Shell S; readonly Hub A; readonly RowList p = new RowList(); readonly string dir;
            string flag = "", text = "";
            string Bmp { get { return Path.Combine(dir, "card.bmp"); } }
            string Txt { get { return Path.Combine(dir, "card.txt"); } }
            public Card(Shell s)
            {
                S = s; A = s.A; dir = Path.Combine(A.P.Gt5, "player");
                try
                {
                    if (File.Exists(Txt)) foreach (string l in File.ReadAllLines(Txt, Encoding.UTF8))
                        if (l.StartsWith("flag=")) flag = l.Substring(5).Trim(); else if (l.StartsWith("text=")) text = l.Substring(5).Trim();
                }
                catch { }
            }
            public void Show() { Fill(); S.Sheet2(T.Get("rc.card"), new Scroll(p), 760, -520, null); }

            void Fill()
            {
                var was = S.Current as Row; string at = was != null && p.Children.Contains(was) ? was.Say : null;
                p.Children.Clear();
                var on = new OnOff(A.S.Get("GT5_ROOM_CARD") == "1", T.Get("on"), T.Get("off")); on.S.Changed += delegate (bool v) { A.S.Set("GT5_ROOM_CARD", v ? "1" : ""); A.Save(); };
                p.Add(T.Get("rc.show"), null, on);
                BitmapSource pic = Now();
                var pick = new Btn(T.Get(pic == null ? "slip.choose" : "b.change"), Look2.Plain, Pick);
                var row = p.Add(T.Get("op.picture"), null, pic == null ? new Buttons(pick) : new Buttons(pick, new Btn(T.Get("b.remove"), Look2.Text, delegate { Do(delegate { File.Delete(Bmp); }); })));
                if (pic != null) row.Picture(pic);

                var codes = new List<string> { "", "none" }; var names = new List<string> { Land(RegionInfo.CurrentRegion.TwoLetterISORegionName), T.Get("none") };
                var all = new List<KeyValuePair<string, string>>();
                foreach (string c in Lands.Split(' ')) all.Add(new KeyValuePair<string, string>(c, Land(c)));
                all.Sort(delegate (KeyValuePair<string, string> a, KeyValuePair<string, string> b) { return string.Compare(a.Value, b.Value, StringComparison.CurrentCultureIgnoreCase); });
                foreach (var k in all) if (k.Value != names[0]) { codes.Add(k.Key); names.Add(k.Value); }
                var land = new Drop(names.ToArray(), Math.Max(0, codes.IndexOf(flag)), ""); land.Changed += delegate (int i) { flag = codes[i]; Do(Write); };
                p.Add(T.Get("rc.land"), null, land);
                p.Add(T.Get("rc.text"), null, RowList.Typed(text, "", 60, delegate (string v) { text = v.Replace("%", "").Trim(); Do(Write); return true; }));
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
                A.Later(Fill);
            }
            void Pick()
            {
                string shots = Path.Combine(A.P.Gt5, "screenshots");
                string f = Files2.One("*.jpg, *.png, *.bmp, *.gif, *.tif|*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff", Directory.Exists(shots) ? shots : null);
                if (f != null) Do(delegate { Directory.CreateDirectory(dir); File.WriteAllBytes(Bmp, Small(File.ReadAllBytes(f))); });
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
