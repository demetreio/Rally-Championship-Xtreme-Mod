// Turtle Lake roadside architecture. Each 512px face has eight pixels of
// edge extrusion on all sides for bilinear filtering and the BC1 mip chain.
// UVs start at the upper left. Both roof profiles shed water toward +V.
using System;

internal static class BuildingArt
{
    const int Size = 2048, Tile = 512, Pad = 8, Face = Tile - 2 * Pad;
    const double Tau = Math.PI * 2;

    struct Ink
    {
        public readonly double R, G, B;
        public Ink(double r, double g, double b) { R = r; G = g; B = b; }
        public Ink Light(double d) { return new Ink(R + d, G + d, B + d); }
        public Ink Blend(Ink other, double amount)
        {
            double t = Sat(amount);
            return new Ink(Mix(R, other.R, t), Mix(G, other.G, t), Mix(B, other.B, t));
        }
    }

    static double Sat(double t) { return Math.Min(1, Math.Max(0, t)); }
    static double Mix(double a, double b, double t) { return a + (b - a) * t; }
    static double Frac(double x) { return x - Math.Floor(x); }
    static double Edge(double t) { return Math.Min(t, 1 - t); }
    static double Curve(double t) { return t * t * (3 - 2 * t); }
    static byte Byte(double c) { return (byte)Math.Max(0, Math.Min(255, c + .5)); }

    // Repeatable variation per block, plank, or lattice point.
    static double Rand(int x, int y, int seed)
    {
        unchecked
        {
            uint a = (uint)x * 374761393u + (uint)y * 668265263u + (uint)seed * 2654435761u;
            a = (a ^ (a >> 13)) * 1274126177u;
            return (a ^ (a >> 16)) / 2147483648.0 - 1;
        }
    }

    static double Noise(double u, double v, int width, int height, int seed)
    {
        double x = Frac(u) * width, y = Frac(v) * height;
        int i = (int)x, j = (int)y, k = (i + 1) % width, l = (j + 1) % height;
        double f = Curve(x - i);
        return Mix(Mix(Rand(i, j, seed), Rand(k, j, seed), f),
                   Mix(Rand(i, l, seed), Rand(k, l, seed), f), Curve(y - j));
    }

    // The same relief pattern works at several scales. The retaining wall
    // uses thinner, broken courses with roughly dressed edges and dark lichen.
    static Ink Stone(int id, double u, double v, double cloud, double grit, double grain)
    {
        bool old = id == 13, apron = id == 14;
        int rows = old ? 16 : apron ? 6 : 7;
        double fault = apron ? 0 : (old ? .004 : .002) * (grit + .32 * grain);
        double y = Frac(v + fault + (old ? .003 * Noise(u, v, 4, 9, 15) : 0)) * rows;
        int row = (int)y;
        int columns = old ? 5 + (int)(2.9 * Rand(row, 2, id)) : 4;
        double shift = apron ? .5 * (row & 1) : Rand(row, 3, id);
        double x = Frac(u + fault + (old ? .02 * Noise(u, v, 6, 11, 57) : 0) + shift / columns) * columns;
        double var = Rand((int)x, row, id + 3);
        double tint = Rand((int)x, row, id + 8);
        double dx = Edge(Frac(x)) * Face / columns, dy = Edge(Frac(y)) * Face / rows;
        double d = Math.Min(dx, dy), joint = apron ? .85 : old ? 1.25 : 1.8;
        double veins = Noise(u, v + .011 * cloud, 6, old ? 120 : 73, 21);
        Ink face = old ? new Ink(180 + 9 * tint, 161, 133 - 7 * tint) :
            apron ? new Ink(188, 185, 176) : new Ink(201 + 6 * tint, 182, 152 - 8 * tint);
        double bevel = (dx < dy ? (Frac(x) < .5 ? 13 : -18) : (Frac(y) < .5 ? 26 : -28));
        double pits = Math.Max(0, -.84 - grit - .45 * grain) * 65;
        face = face.Light((apron ? 7 : old ? 24 : 15) * var + 12 * cloud + 12 * grit + 9 * grain
            + (apron ? 2 : 13) * veins - pits + bevel * Sat(1 - (d - joint) / (old ? 2 : 3.8)));
        if (old) face = face.Blend(new Ink(92, 99, 65), .7 * (cloud + .38 * grit - .42));
        Ink mortar = new Ink(123, 116, 102).Light(12 * grit + 10 * grain + (apron ? 0 : 13));
        return mortar.Blend(face, d - joint + .5);
    }

    static Ink Timber(double u, double v, bool cedar, double grain)
    {
        // Grain bends around the heart of a knot. Each course wraps with
        // its own offset and a tiny specular chamfer on the exposed edge.
        double x = u * (cedar ? 12 : 10);
        int plank = (int)x;
        double s = Frac(x), tone = Rand(plank, 0, 7);
        double a = s - .5 + .29 * Rand(plank, 3, 5);
        double b = Frac(v + Rand(plank, 9, 12)) - .5;
        double q = a * a * 16 + b * b * 480;
        double warp = Noise(u, v, 29, 4, 25);
        double thread = u + .003 * warp + .037 * a / (1 + q);
        double streak = Noise(thread, v, 99, 3, 4) + .58 * Noise(thread, v, 212, 7, 18);
        double knot = (15 * Math.Sin(q * 22) - 13) * Sat(1 - q) - 20 * Sat(1 - 5 * q);
        double light = 14 * tone + 13 * streak + 5 * warp + knot + 5 * grain
            + 3 * Math.Sin(Tau * thread * 164) + (s < .5 ? 21 : -23) * Sat(1 - Edge(s) * 11);
        if (cedar) light -= 29 * Sat(1 - Edge(Frac(v + Rand(plank, 4, 9))) * 228);
        Ink board = (cedar ? new Ink(110, 75, 55) : new Ink(148, 87, 58)).Light(light);
        return new Ink(53, 40, 35).Light(grain * 5).Blend(board, Edge(s) * 44 - .9);
    }

    static Ink Roof(int id, double u, double v, double cloud, double grit, double grain)
    {
        if (id == 5)
        {
            double x = Frac(u * 10);
            double streaks = Noise(u, v, 130, 4, 31);
            double fold = x < .026 ? 33 : x < .052 ? 12 : x > .957 ? -45 : x > .9 ? -16 : 0;
            return new Ink(139, 154, 127).Light(fold + 6 * streaks + 5 * cloud + 3 * grain - 8 * x);
        }
        bool clay = id == 4;
        int rows = clay ? 8 : 13;
        double y = Frac(v + (clay ? .006 * Math.Cos(Tau * u * 10) : .002 * grit)) * rows;
        double xTile = Frac(u + (clay ? 0 : .0625 * ((int)y & 1))) * (clay ? 10 : 8);
        double s = Frac(xTile), t = Frac(y);
        double shade = 14 * Rand((int)xTile, (int)y, 4) + 6 * cloud + 6 * grit + 6 * grain;
        if (clay)
        {
            double arch = Math.Cos(Tau * (s - .38));
            shade += 23 * arch + 16 * Math.Sin(Tau * s) + 12 * Sat(arch * 5 - 4);
        }
        shade += 13 * t - 37 * Sat(1 - t * 5) - 26 * Sat(1 - Edge(s) * 34);
        shade += t > .955 ? -21 : t > .91 ? 12 : 0;
        return (clay ? new Ink(170, 95, 63) : new Ink(86, 90, 92)).Light(shade);
    }

    // Wide glass reflects a band of wooded hillside and the pale sky.
    // Individual panes shift the reflection and brightness very slightly.
    static Ink Glass(double u, double v, int bays, double cloud, double grit)
    {
        double pane = Rand((int)(u * bays), 0, 40);
        double y = v + .026 * pane;
        double leaves = Noise(u, y, 42, 21, 33) + .56 * Noise(u, y, 124, 81, 26);
        double ridge = .44 + .12 * Noise(u, .3, 5, 1, 21)
            + .064 * Noise(u, .35, 18, 1, 2) + .038 * leaves + .022 * grit;
        Ink sky = new Ink(64, 106, 125).Light(82 * v + 12 * cloud);
        Ink tree = new Ink(49, 79, 68).Light(19 * cloud + 9 * leaves + 7 * grit);
        Ink glass = sky.Blend(tree, (y - ridge) * 96);
        double sheen = Sat(1 - 14 * Math.Abs(Frac(u + .28 * y) - .59));
        return glass.Light(10 * pane + 14 * sheen - 25 * Sat(1 - 5 * v) - 13 * Sat(6 * v - 5));
    }

    static Ink Window(double u, double v, bool apartment, double cloud, double grit)
    {
        double s = Frac(u * (apartment ? 2 : 3));
        double jamb = Edge(s) / (apartment ? 2 : 3);
        double inset = Math.Min(Edge(u), Edge(v));
        Ink frame = new Ink(195, 188, 167).Light(6 * cloud + 4 * grit);
        if (apartment)
        {
            if (inset < .036) return frame.Light(v > .964 ? 27 : -35);
            if (inset < .058) return frame.Light(-94);
            jamb = Math.Min(jamb, inset - .058);
        }
        double rail = Math.Abs(v - (apartment ? .31 : .78));
        double border = Math.Min(jamb, Math.Min(rail, Edge(v)));
        double width = apartment ? .018 : .009;
        if (border < width * .74) return frame;
        if (border < width) return frame.Light(29);
        if (border < width * 1.65) return new Ink(51, 58, 52);
        Ink glass = Glass(u, v, apartment ? 2 : 3, cloud, grit);
        if (apartment && v > .31)
        {
            double gather = .365 - .12 * Math.Sin((v - .31) * 4.2) + .015 * (u - .5);
            double gap = gather - Edge(u);
            double fold = Math.Sin(Tau * (gap / gather * 4.8 + .016 * cloud));
            Ink linen = new Ink(172, 153, 126).Light(19 * fold + 8 * cloud - 21 * Sat(1 - 52 * gap));
            glass = glass.Blend(linen, .73 * Sat(gap * 100));
        }
        return glass.Light(-20 * Sat(1 - (border - width * 1.65) * 38));
    }

    static Ink Door(double u, double v, double cloud, double grit, double grain)
    {
        double edge = Math.Min(Edge(u), v * 2);
        Ink wood = new Ink(123, 75, 47).Light(14 * Noise(u, v, 114, 3, 88) + 10 * cloud + 4 * grain);
        if (v > .962) return new Ink(105, 95, 78).Light(v < .97 ? 33 : -13);
        if (edge < .086) return wood.Light(edge < .016 ? 28 : -21);
        if (edge < .11) return new Ink(56, 44, 37);
        double lockX = (u - .846) * 14, lockY = (v - .55) * 27;
        if (Math.Abs(lockX) < .078 && Math.Abs(lockY - .52) < .14) return new Ink(75, 58, 38);
        if ((Math.Abs(lockX) < .33 && Math.Abs(lockY) < .94) ||
            (lockX > -1.32 && lockX < .17 && Math.Abs(lockY) < .16))
            return new Ink(185, 143, 79).Light(Math.Abs(lockY) < .16 ? 47 : -23);
        double panel = Math.Min(Edge(u) - .194, Math.Min(v - .105, .425 - v) * 2);
        if (panel > .02) return Glass(u, v * 2, 1, cloud, grit);
        if (panel > -.013) return wood.Light(panel > 0 ? -49 : 27);
        double w = Edge(u);
        double trim = Math.Min(Math.Min(w - .19, .46 - w), 2 * Math.Min(v - .486, .91 - v));
        if (trim > 0) return wood.Light(trim < .016 ? -37 : trim < .036 ? 17 : -10);
        return wood.Light(9 - 34 * Sat(1 - (v - .055) * 18));
    }

    static Ink Paint(int id, double u, double v, double grain)
    {
        if (id == 15) return new Ink(255, 255, 255);
        double cloud = Noise(u, v, 5, 5, id + 58) + .49 * Noise(u, v, 17, 13, id);
        double grit = Noise(u, v, 95, 97, id + 11);
        switch (id)
        {
            case 0: case 13: case 14: return Stone(id, u, v, cloud, grit, grain);
            case 2: return Timber(u, v, false, grain);
            case 3: return Timber(v, u, true, grain);
            case 4: case 5: case 12: return Roof(id, u, v, cloud, grit, grain);
            case 6: case 7: return Window(u, v, id == 7, cloud, grit);
            case 9: return Door(u, v, cloud, grit, grain);
            case 8:
                // Shuttered concrete with pairs of recessed form-tie sockets.
                double dx = Edge(Frac(u * 2)) - .18, dy = Edge(v) - .18;
                double hole = Math.Sqrt(dx * dx + 4 * dy * dy);
                double pit = hole < .022 ? -49 : hole < .032 ? 13 : 0;
                double line = Math.Min(Edge(Frac(u * 2)) * .5, Edge(v));
                return new Ink(163, 157, 145).Light(pit + 12 * cloud + 8 * grit + 8 * grain
                    - 21 * Sat(1 - 184 * line) + 5 * Noise(u, v, 59, 3, 8));
            case 10:
                return new Ink(75, 64, 52).Light(4 * cloud + 3 * grain
                    + 7 * Math.Cos(Tau * u) + 4 * Noise(u, v, 181, 3, 63));
            case 11:
                return new Ink(227, 216, 193).Light(4 * cloud + 3 * grit + 3 * grain);
            default: // Warm roughcast stucco.
                return new Ink(208, 192, 166).Light(8 * cloud + 11 * grit + 12 * grain
                    - 17 * Sat(-grain - grit - .68));
        }
    }

    internal static byte[] Pixels()
    {
        byte[] bgra = new byte[Size * Size * 4];
        for (int id = 0; id < 16; ++id)
        {
            int origin = (id / 4 * Size + id % 4) * Tile * 4;
            for (int y = 0; y < Tile; ++y)
            for (int x = 0; x < Tile; ++x)
            {
                int i = Math.Max(0, Math.Min(Face - 1, x - Pad));
                int j = Math.Max(0, Math.Min(Face - 1, y - Pad));
                Ink c = Paint(id, (i + .5) / Face, (j + .5) / Face, Rand(i, j, id + 8));
                int at = origin + (y * Size + x) * 4;
                bgra[at] = Byte(c.B);
                bgra[at + 1] = Byte(c.G);
                bgra[at + 2] = Byte(c.R);
                bgra[at + 3] = 255;
            }
        }
        return bgra;
    }
}
