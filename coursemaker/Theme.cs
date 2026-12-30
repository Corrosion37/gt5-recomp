// GT5 Course Maker: the game's sceneries as the 3D view draws them. The game builds its country from its own files; these
// are looks made to resemble it (colours, trees, hills, what stands beside the road), one per scenery of the game.
using System;
using System.Collections.Generic;

namespace Gt5CourseMaker
{
    // A kind of tree or bush: a trunk and a crown of leaf cards (Plants.cs builds it).
    class Plant
    {
        public string Name; public double Height, Trunk, Width; public int Shape, Leaf, Cards; public double CardSize; public float[] Dark, Light;
        public const int Ball = 0, Cone = 1, Umbrella = 2, Column = 3, Bush = 4;
        public Plant(string n, double h, double trunk, double w, int shape, int leaf, int cards, double size, uint dark, uint light)
        { Name = n; Height = h; Trunk = trunk; Width = w; Shape = shape; Leaf = leaf; Cards = cards; CardSize = size; Dark = Theme.Rgb(dark); Light = Theme.Rgb(light); }

        public static readonly Plant Oak = new Plant("oak", 13, 3.2, 11, Ball, 0, 330, 2.2, 0x141D0D, 0x43552A);
        public static readonly Plant DryOak = new Plant("dryoak", 10, 2.6, 10, Ball, 3, 300, 2.1, 0x14150C, 0x42452A);
        public static readonly Plant Beech = new Plant("beech", 17, 4.5, 10, Ball, 0, 340, 2.25, 0x121F0C, 0x3E5627);
        public static readonly Plant Spruce = new Plant("spruce", 20, 1.6, 7, Cone, 3, 260, 2.7, 0x0A1510, 0x2F4A34);
        public static readonly Plant SnowSpruce = new Plant("snowspruce", 17, 1.4, 6.4, Cone, 3, 260, 2.6, 0x1E2C28, 0x8FA0A4);
        public static readonly Plant Pine = new Plant("pine", 14, 8.2, 12, Umbrella, 3, 170, 2.6, 0x1B1B0F, 0x545632);
        public static readonly Plant Cypress = new Plant("cypress", 15, 0.8, 2.9, Column, 3, 210, 1.5, 0x0C140A, 0x2A3A1E);
        public static readonly Plant Birch = new Plant("birch", 12, 4, 6, Ball, 0, 130, 2.0, 0x28381A, 0x5A6E38);
        public static readonly Plant Hedge = new Plant("bush", 2.4, 0.1, 3.4, Bush, 0, 46, 1.4, 0x1B2213, 0x434E2C);
        public static readonly Plant DryBush = new Plant("drybush", 1.6, 0.1, 2.6, Bush, 0, 36, 1.1, 0x4A4022, 0x94844A);
        public static readonly Plant Street = new Plant("street", 7.5, 2.6, 5, Ball, 0, 90, 1.9, 0x20341A, 0x4F6E30);
    }

    class Theme
    {
        public string Code; public ulong Template; public string Fallback;         // Fallback: its name while the texts have none
        public float[] Grass, Grass2, Field, Dirt, Rock, Road, Haze;
        public double Hills = 18, HillSize = 620, Mountains = 160, Ridge = 1900, Forest = 0.4, Fields, Snow, Tufts = 1, Houses = 10;
        public int Surface;                                                               // 0 asphalt, 1 gravel, 2 snow
        public bool Kerbs, Bales, Sea, Station;          // Station: a filling station by the start in place of pits
        public const int Steel = 0, Wood = 1, Net = 2, High = 3;
        public int Fence; public double Rails = 0.5;     // what stands along the road, and how much of the road has it (1: all of it)
        public double Clear = 30, Lone = 0.02, Long = 1; // woods begin that many metres from the road; single trees near it; how high the grass grows
        public double Crowd;                              // how much of the road has spectators behind the fence
        public bool Tents, Yellow; public double Inset = 0.45;      // tents at the start in place of pits; a double yellow line in the middle; how far from the edge the white one runs
        public Plant[] Trees; public double[] Share; 
        // The place as the game has it: how far north, the day of the year, and the first hour a race may start at with the hours after it.
        public double North = 50.3, Day = 120, First = 6, Hours = 12; public bool Dusk; public double Pale;   // Pale: how white the whole sky is at midday; Dusk: from full day to night in those hours; no hours: the light never changes
        public int Within(int minutes) { return (int)Math.Max(First * 60, Math.Min((First + Hours) * 60, minutes)); }
        public double Rolling = 30;                                                        // hills a new road gets, metres

        public static float[] Rgb(uint c) { return new[] { Lin((c >> 16 & 255) / 255.0), Lin((c >> 8 & 255) / 255.0), Lin((c & 255) / 255.0) }; }
        static float Lin(double v) { return (float)Math.Pow(v, 2.2); }

        public static readonly Theme[] All =
        {
            new Theme { Code = "toscana", Template = 0x2900000101, Grass = Rgb(0xA67E57), Grass2 = Rgb(0x8A6C49), Field = Rgb(0xC58F5C), Dirt = Rgb(0x84583A), Rock = Rgb(0x9C8A70), Road = Rgb(0x57524C), Haze = Rgb(0xFAFBFA),
                Hills = 26, HillSize = 700, Mountains = 210, Forest = 0.04, Clear = 90, Lone = 0.011, Inset = 1.5, Fields = 0.62, Tufts = 1, Houses = 14, Bales = true, Station = true, Rails = 0.36, North = 35.66, Day = 1, First = 18, Hours = 3, Dusk = true, Pale = 0.6, Rolling = 38,
                Trees = new[] { Plant.DryOak, Plant.Pine, Plant.Cypress, Plant.Hedge, Plant.DryBush }, Share = new[] { 0.14, 0.2, 0.2, 0.32, 0.14 } },
            new Theme { Code = "eifel", Template = 0x2900000100, Grass = Rgb(0x5E7438), Grass2 = Rgb(0x4A602E), Field = Rgb(0x7C8640), Dirt = Rgb(0x7A6A4E), Rock = Rgb(0x7F7B72), Road = Rgb(0x4C4C4E), Haze = Rgb(0xC6D4DE),
                Hills = 30, HillSize = 640, Mountains = 170, Forest = 0.62, Clear = 110, Lone = 0.006, Long = 0.4, Fence = High, Fields = 0.14, Tufts = 1, Houses = 5, Kerbs = true, Rails = 1, Rolling = 46,
                Trees = new[] { Plant.Spruce, Plant.Beech, Plant.Oak, Plant.Birch, Plant.Hedge }, Share = new[] { 0.46, 0.22, 0.12, 0.08, 0.12 } },
            new Theme { Code = "aso", Template = 0x2900000102, Grass = Rgb(0x65793F), Grass2 = Rgb(0x4F6633), Field = Rgb(0x76854A), Dirt = Rgb(0x6E5C48), Rock = Rgb(0x6C6660), Road = Rgb(0x555553), Haze = Rgb(0xCDDDE8),
                Hills = 40, HillSize = 900, Mountains = 520, Forest = 0.16, Clear = 130, Lone = 0.003, Long = 1.5, Fence = Wood, Tents = true, Crowd = 0.08, Yellow = true, Inset = 1, Fields = 0.1, Tufts = 1.2, Houses = 3, Rails = 1, First = 9.1, Hours = 0, Rolling = 60,
                Trees = new[] { Plant.Spruce, Plant.Birch, Plant.Hedge, Plant.Oak }, Share = new[] { 0.3, 0.16, 0.4, 0.14 } },
            new Theme { Code = "alaska", Template = 0x2900000103, Grass = Rgb(0xE8EEF4), Grass2 = Rgb(0xD2DCE8), Field = Rgb(0xF0F4F8), Dirt = Rgb(0xB8BEC4), Rock = Rgb(0x4A4B50), Road = Rgb(0xB4C0CE), Haze = Rgb(0xD6E0EA),
                Hills = 26, HillSize = 640, Mountains = 900, Ridge = 1150, Forest = 0, Lone = 0, Fence = Net, Tents = true, Crowd = 0.16, Snow = 1, Tufts = 0, Houses = 4, Surface = 2, Rails = 1, North = 66, Day = 90, Rolling = 34,
                Trees = new[] { Plant.SnowSpruce, Plant.Spruce }, Share = new[] { 0.85, 0.15 } },
            new Theme { Code = "liege", Template = 0x29000000F1, Grass = Rgb(0x66703E), Grass2 = Rgb(0x545E34), Field = Rgb(0x988E52), Dirt = Rgb(0x7A6A50), Rock = Rgb(0x857C6C), Road = Rgb(0x6C665C), Haze = Rgb(0xD0DAE0),
                Hills = 20, HillSize = 560, Mountains = 90, Forest = 0.2, Clear = 90, Lone = 0.012, Fence = Net, Tents = true, Crowd = 0.34, Fields = 0.4, Tufts = 1.1, Houses = 6, Surface = 1, Rails = 1, North = 50.52, Day = 240, Rolling = 30,
                Trees = new[] { Plant.Beech, Plant.Oak, Plant.Birch, Plant.Hedge }, Share = new[] { 0.14, 0.28, 0.14, 0.44 } },
            new Theme { Code = "eifel_kart", Template = 0x2900000105, Grass = Rgb(0x5F783A), Grass2 = Rgb(0x4E6630), Field = Rgb(0x7E9444), Dirt = Rgb(0x7A6A4E), Rock = Rgb(0x7F7B72), Road = Rgb(0x4C4C4E), Haze = Rgb(0xC6D4DE),
                Hills = 7, HillSize = 420, Mountains = 120, Forest = 0.4, Clear = 45, Lone = 0.02, Long = 0.4, Fence = High, Crowd = 0.2, Tufts = 0.7, Houses = 3, Kerbs = true, Rails = 1, Rolling = 6,
                Trees = new[] { Plant.Beech, Plant.Spruce, Plant.Birch, Plant.Hedge }, Share = new[] { 0.34, 0.32, 0.14, 0.2 } },
            new Theme { Code = "tokyo_kart", Template = 0x2900000106, Grass = Rgb(0x6E8A48), Grass2 = Rgb(0x8C8C84), Field = Rgb(0x9A9A92), Dirt = Rgb(0x8A8780), Rock = Rgb(0x8C8C88), Road = Rgb(0x54565A), Haze = Rgb(0xC8D6E2),
                Hills = 0.8, HillSize = 400, Mountains = 0, Forest = 0.06, Clear = 40, Lone = 0.008, Fence = High, Fields = 0.3, Tufts = 0.15, Houses = 0, Kerbs = true, Sea = true, Rails = 1, North = 35.66, Day = 270, First = 7, Hours = 10, Rolling = 2,
                Trees = new[] { Plant.Street, Plant.Hedge }, Share = new[] { 0.7, 0.3 } },
        };

        // The ones a track can be made in: those whose building units are known.
        // The scenery of that name, or the first one where tracks can't be built there yet.
        public static Theme Usable(string code) { var t = Find(code); return Units.Of(t.Template) != null ? t : All[0]; }
        public static Theme[] Ready { get { return Array.FindAll(All, delegate(Theme t) { return Units.Of(t.Template) != null; }); } }
        public static Theme Find(string code)
        {
            foreach (var t in All) if (t.Code == code) return t;
            if (code == "eifel_flat") return Find("eifel");
            return All[0];                                       // the older previews' dry looks were Toscana in the game too
        }
        // The nearest look for a scenery of the game.
        public static Theme ByTemplate(ulong code)
        {
            foreach (var t in All) if (t.Template == code) return t;
            uint c = (uint)code;
            if (c == 0x168 || c == 0xF2) return Find("liege");
            return All[0];
        }
        public string Name { get { return S.Get("theme." + Code); } }
    }
}
