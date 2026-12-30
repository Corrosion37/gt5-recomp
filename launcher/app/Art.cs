using System;
using System.Collections.Generic;
using System.Reflection;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    // The pictures on the mods' cards: launcher\art\<id>.jpg, built into the exe by build-launcher.ps1.
    static class Art
    {
        static readonly Dictionary<string, Brush> brushes = new Dictionary<string, Brush>(); static readonly Dictionary<string, List<string>> sizes = new Dictionary<string, List<string>>();

        public static bool Has(string id) { return Assembly.GetExecutingAssembly().GetManifestResourceInfo("art." + id + ".jpg") != null; }

        // A drawing for a page's band or the Play page, whole; null: there is none.
        public static BitmapSource Picture(string id)
        {
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("art." + id + ".jpg"))
            {
                if (s == null) return null;
                var p = new BitmapImage(); p.BeginInit(); p.CacheOption = BitmapCacheOption.OnLoad; p.StreamSource = s; p.EndInit(); p.Freeze(); return p;
            }
        }

        // A picture in its own size (the career card's paper).
        public static Brush Whole(string id)
        {
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("art." + id + ".jpg"))
            {
                if (s == null) return new SolidColorBrush(Ui.Rgb(0xF3E9D1));
                var p = new BitmapImage(); p.BeginInit(); p.CacheOption = BitmapCacheOption.OnLoad; p.StreamSource = s; p.EndInit(); p.Freeze();
                var b = new ImageBrush(p) { Stretch = Stretch.Fill }; b.Freeze(); return b;
            }
        }

        // wide: in the units of the page; where: something in the window, for how many pixels those are.
        public static Brush Brush(string id, double wide, Visual where)
        {
            var at = PresentationSource.FromVisual(where); double scale = at == null || at.CompositionTarget == null ? 2 : at.CompositionTarget.TransformToDevice.M11;
            int w = Math.Min(960, (int)Math.Round(wide * scale * Ui.Zoom)); string key = id + " " + w; Brush b;
            if (brushes.TryGetValue(key, out b)) return b;
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("art." + id + ".jpg"))
            {
                if (s == null) b = Ui.Hot;
                else
                {
                    var p = new BitmapImage(); p.BeginInit(); p.CacheOption = BitmapCacheOption.OnLoad; p.StreamSource = s; p.DecodePixelWidth = w; p.EndInit(); p.Freeze();
                    b = new ImageBrush(p) { Stretch = Stretch.UniformToFill }; RenderOptions.SetBitmapScalingMode(b, BitmapScalingMode.HighQuality); b.Freeze();
                }
            }
            // The two newest sizes of a picture are kept: a window that is being pulled asks for one after the other.
            List<string> had; if (!sizes.TryGetValue(id, out had)) sizes[id] = had = new List<string>(); had.Add(key); if (had.Count > 2) { brushes.Remove(had[0]); had.RemoveAt(0); }
            brushes[key] = b; return b;
        }
    }
}
