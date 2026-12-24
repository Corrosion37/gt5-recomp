// The rows that open something of their own.
namespace Gt5Launcher
{
    static class OpenParts
    {
        public static void Open(Hub A, string id)
        {
            if (A.Shell == null) return;
            switch (id)
            {
                case "keys": KeysPart.Open(A); break;
                case "wheel": WheelPart.Open(A); break;
                case "pad": PadPart.Open(A); break;
                case "musicfolders": MusicPart.Open(A); break;
                case "version": VersionPart.Open(A); break;
                case "reset": Reset(A); break;
            }
        }
        // Every row as it comes. A wheel's or controller's own file keeps its buttons; what a row of Settings shows from it goes back too.
        static void Reset(Hub A)
        {
            foreach (var r in SettingsTable.Rows) if (r.Key != "" && Settings.Resets(r.Key)) A.Controls.Take(r.Key, "");
            A.S.Reset(); A.Care.Values(false); A.Save(); A.Shell.RefreshAll();
        }
    }
}
