// BC1, BC2 and BC3 block codec for the PC game's little-endian texture data.
// One complete top level per call, with tightly packed, straight-alpha BGRA pixels.
public static class DxtCodec
{
    static int Size(int w, int h, int type)
    {
        if (w < 4 || h < 4 || ((w | h) & 3) != 0)
            throw new System.ArgumentException("DXT dimensions must be positive multiples of four.");
        if (type != 1 && type != 3 && type != 5)
            throw new System.ArgumentOutOfRangeException("type");
        int bytes = checked(w * h * 4);
        return type == 1 ? bytes / 8 : bytes / 4;
    }

    static int Expand5(int x) { return (x << 3) | (x >> 2); }
    static int Expand6(int x) { return (x << 2) | (x >> 4); }

    static void Ramp(int[] ch, int x, int y, bool three)
    {
        ch[0] = x; ch[1] = y;
        ch[2] = three ? (x + y) / 2 : (2 * x + y) / 3;
        ch[3] = three ? 0 : (x + 2 * y) / 3;
    }

    static void Palette(int[] b, int[] g, int[] r, int c0, int c1, bool three)
    {
        Ramp(b, Expand5(c0 & 31), Expand5(c1 & 31), three);
        Ramp(g, Expand6((c0 >> 5) & 63), Expand6((c1 >> 5) & 63), three);
        Ramp(r, Expand5(c0 >> 11), Expand5(c1 >> 11), three);
    }

    static void AlphaPalette(int[] a, int x, int y)
    {
        a[0] = x; a[1] = y;
        int d = x > y ? 7 : 5;
        for (int i = 1; i < d; ++i) a[i + 1] = ((d - i) * x + i * y) / d;
        if (d == 5) { a[6] = 0; a[7] = 255; }
    }

    static ulong Read64(byte[] src, int at)
    {
        ulong v = 0;
        for (int i = 7; i >= 0; --i) v = (v << 8) | src[at + i];
        return v;
    }

    static void Write64(byte[] dst, int at, ulong value)
    {
        for (int i = 0; i < 8; ++i) { dst[at + i] = unchecked((byte)value); value >>= 8; }
    }

    public static byte[] Decode(byte[] source, int offset, int width, int height, int type)
    {
        int count = Size(width, height, type);
        if (source == null) throw new System.ArgumentNullException("source");
        if (offset < 0 || offset > source.Length - count)
            throw new System.ArgumentException("Truncated input or invalid offset.");
        byte[] pixels = new byte[width * height * 4];
        int[] b = new int[4], g = new int[4], r = new int[4], a = new int[8];
        for (int y = 0; y < height; y += 4)
        for (int x = 0; x < width; x += 4)
        {
            ulong alpha = 0;
            if (type != 1)
            {
                alpha = Read64(source, offset);
                if (type == 5)
                {
                    AlphaPalette(a, source[offset], source[offset + 1]);
                    alpha >>= 16;
                }
                offset += 8;
            }
            ulong block = Read64(source, offset);
            offset += 8;
            int c0 = (int)(block & 65535), c1 = (int)((block >> 16) & 65535);
            uint indices = (uint)(block >> 32);
            bool three = type == 1 && c0 <= c1;
            Palette(b, g, r, c0, c1, three);
            for (int row = 0; row < 4; ++row)
            {
                int p = ((y + row) * width + x) * 4;
                for (int col = 0; col < 4; ++col)
                {
                    int k = (int)(indices & 3);
                    indices >>= 2;
                    pixels[p++] = (byte)b[k]; pixels[p++] = (byte)g[k]; pixels[p++] = (byte)r[k];
                    if (type == 1) pixels[p++] = (byte)(three && k == 3 ? 0 : 255);
                    else if (type == 3) { pixels[p++] = (byte)((alpha & 15) * 17); alpha >>= 4; }
                    else { pixels[p++] = (byte)a[alpha & 7]; alpha >>= 3; }
                }
            }
        }
        return pixels;
    }

    static int Clamp(int x) { return x < 0 ? 0 : x > 255 ? 255 : x; }
    static int Pack(int b, int g, int r)
    {
        return ((Clamp(b) * 31 + 127) / 255)
            | (((Clamp(g) * 63 + 127) / 255) << 5)
            | (((Clamp(r) * 31 + 127) / 255) << 11);
    }

    // Choose near-by 565 endpoints whose interpolated value is closest to a solid
    // source channel. This preserves subtle shading on nearly flat surfaces.
    static int[] Solids(int bits, int d)
    {
        int[] table = new int[256];
        int n = 1 << bits;
        for (int z = 0; z < 256; ++z)
        {
            int center = (z * (n - 1) + 127) / 255, best = int.MaxValue;
            int lo = center < 4 ? 0 : center - 4, hi = center + 4 >= n ? n - 1 : center + 4;
            for (int i = lo; i <= hi; ++i)
            for (int j = lo; j <= hi; ++j)
            {
                int a = bits == 5 ? Expand5(i) : Expand6(i);
                int b = bits == 5 ? Expand5(j) : Expand6(j);
                int error = ((d - 1) * a + b) / d - z;
                int cost = 1024 * error * error + (i - j) * (i - j);
                if (cost < best) { best = cost; table[z] = i | (j << 16); }
            }
        }
        return table;
    }
    static readonly int[] Half5 = Solids(5, 2), Half6 = Solids(6, 2);
    static readonly int[] Third5 = Solids(5, 3), Third6 = Solids(6, 3);

    sealed class Scratch
    {
        public readonly int[] b = new int[16], g = new int[16], r = new int[16], a = new int[16];
        readonly int[] pb = new int[4], pg = new int[4], pr = new int[4], pa = new int[8];

        public ulong Alpha(int type)
        {
            if (type == 3)
            {
                ulong result = 0;
                for (int i = 15; i >= 0; --i) result = (result << 4) | (uint)((a[i] + 8) / 17);
                return result;
            }
            int lo = 255, hi = 0, lowMid = 255, highMid = 0;
            for (int i = 0; i < 16; ++i)
            {
                int t = a[i];
                if (t < lo) lo = t;
                if (t > hi) hi = t;
                if (t > 0 && t < lowMid) lowMid = t;
                if (t < 255 && t > highMid) highMid = t;
            }
            if (lo == hi) return (ulong)(uint)lo;
            int lowest = int.MaxValue;
            ulong output = 0;
            for (int mode = 0; mode < 2; ++mode)
            {
                int u = mode == 0 ? hi : lowMid, v = mode == 0 ? lo : highMid;
                if (mode == 1 && (u > v || (lo > 0 && hi < 255))) break;
                int d = mode == 0 ? 7 : 5;
                for (int pass = 0; pass < 3; ++pass)
                {
                    AlphaPalette(pa, u, v);
                    int aa = 0, ab = 0, bb = 0, at = 0, bt = 0, error = 0;
                    ulong bits = 0;
                    for (int i = 15; i >= 0; --i)
                    {
                        int t = a[i], delta = t - pa[0], k = 0, min = delta * delta;
                        for (int j = 1; j < 8; ++j)
                        {
                            delta = t - pa[j];
                            int score = delta * delta;
                            if (score < min) { min = score; k = j; }
                        }
                        error += min;
                        bits = (bits << 3) | (uint)k;
                        if (k > d) continue;
                        int q = k == 0 ? 0 : k == 1 ? d : k - 1, p = d - q;
                        aa += p * p; ab += p * q; bb += q * q;
                        at += t * p; bt += t * q;
                    }
                    if (error < lowest)
                    {
                        output = (bits << 16) | (uint)(u | (v << 8));
                        if (error == 0) return output;
                        lowest = error;
                    }
                    int det = aa * bb - ab * ab;
                    if (det == 0 || pass == 2) break;
                    int nu = Clamp(((bb * at - ab * bt) * d + det / 2) / det);
                    int nv = Clamp(((aa * bt - ab * at) * d + det / 2) / det);
                    if ((nu == u && nv == v) || ((nu > nv) != (mode == 0))) break;
                    u = nu; v = nv;
                }
            }
            return output;
        }

        public ulong Color(bool bc1)
        {
            int bs = 0, gs = 0, rs = 0, n = 0;
            int bb = 0, bg = 0, br = 0, gg = 0, gr = 0, rr = 0;
            for (int i = 0; i < 16; ++i)
            {
                if (bc1 && a[i] < 128) continue;
                int x = b[i], y = g[i], z = r[i];
                ++n; bs += x; gs += y; rs += z;
                bb += x * x; bg += x * y; br += x * z;
                gg += y * y; gr += y * z; rr += z * z;
            }
            if (n == 0) return 0xffffffff00000000ul;
            bool three = n != 16;
            bb = n * bb - bs * bs; bg = n * bg - bs * gs; br = n * br - bs * rs;
            gg = n * gg - gs * gs; gr = n * gr - gs * rs; rr = n * rr - rs * rs;
            if ((bb | gg | rr) == 0)
            {
                int[] m5 = three ? Half5 : Third5, m6 = three ? Half6 : Third6;
                uint pair = unchecked((uint)(m5[bs / n] | (m6[gs / n] << 5) | (m5[rs / n] << 11)));
                uint indices = 0xaaaaaaaau;
                if (three)
                {
                    for (int i = 0; i < 16; ++i) if (a[i] < 128) indices |= 1u << (2 * i);
                }
                if (three ? (pair & 65535) > (pair >> 16) : (pair & 65535) < (pair >> 16))
                {
                    pair = (pair >> 16) | (pair << 16);
                    if (!three) indices = 0xffffffffu;
                }
                return pair | ((ulong)indices << 32);
            }
            // Power iteration on the covariance matrix in weighted RGB space.
            double db = bb >= 4 * gg && bb >= 2 * rr ? 1 : 0;
            double dg = db == 0 && 4 * gg >= 2 * rr ? 1 : 0;
            double dr = 1 - db - dg;
            for (int i = 0; i < 5; ++i)
            {
                double nb = bb * db + bg * dg + br * dr;
                double ng = bg * db + gg * dg + gr * dr;
                double nr = br * db + gr * dg + rr * dr;
                db = nb; dg = 4 * ng; dr = 2 * nr;
            }
            double low = double.MaxValue, high = double.MinValue;
            int ix = 0, iy = 0;
            for (int i = 0; i < 16; ++i)
            {
                if (three && a[i] < 128) continue;
                double t = b[i] * db + g[i] * dg + r[i] * dr;
                if (t < low) { low = t; ix = i; }
                if (t > high) { high = t; iy = i; }
            }
            int c0 = Pack(b[ix], g[ix], r[ix]), c1 = Pack(b[iy], g[iy], r[iy]);
            int d = three ? 2 : 3, best = int.MaxValue;
            ulong result = 0;
            for (int pass = 0; pass < 4; ++pass)
            {
                if (three ? c0 > c1 : c0 < c1) { int tmp = c0; c0 = c1; c1 = tmp; }
                if (!three && c0 == c1)
                {
                    if (c0 < 65535) ++c0; else --c1;
                }
                Palette(pb, pg, pr, c0, c1, three);
                int aa = 0, ac = 0, cc = 0, ab = 0, ag = 0, ar = 0, error = 0;
                uint indices = 0;
                for (int i = 15; i >= 0; --i)
                {
                    indices <<= 2;
                    if (three && a[i] < 128) { indices |= 3; continue; }
                    int x = b[i], y = g[i], z = r[i], k = 0, least = int.MaxValue;
                    for (int j = 0; j <= d; ++j)
                    {
                        int xb = x - pb[j], yg = y - pg[j], zr = z - pr[j];
                        int score = xb * xb + 4 * yg * yg + 2 * zr * zr;
                        if (score < least) { least = score; k = j; }
                    }
                    error += least; indices |= (uint)k;
                    int q = k == 0 ? 0 : k == 1 ? d : k - 1, p = d - q;
                    aa += p * p; ac += p * q; cc += q * q;
                    ab += p * x; ag += p * y; ar += p * z;
                }
                if (error < best)
                {
                    best = error;
                    result = (uint)c0 | ((ulong)(uint)c1 << 16) | ((ulong)indices << 32);
                }
                int det = aa * cc - ac * ac;
                if (pass == 3 || det == 0 || error == 0) break;
                // Fit both endpoints jointly to the current texel assignments.
                int cb = d * bs - ab, cg = d * gs - ag, cr = d * rs - ar, h = det / 2;
                int nc0 = Pack(((cc * ab - ac * cb) * d + h) / det,
                               ((cc * ag - ac * cg) * d + h) / det,
                               ((cc * ar - ac * cr) * d + h) / det);
                int nc1 = Pack(((aa * cb - ac * ab) * d + h) / det,
                               ((aa * cg - ac * ag) * d + h) / det,
                               ((aa * cr - ac * ar) * d + h) / det);
                if (nc0 == c0 && nc1 == c1) break;
                c0 = nc0; c1 = nc1;
            }
            return result;
        }
    }

    public static byte[] Encode(byte[] bgra, int width, int height, int type)
    {
        int count = Size(width, height, type);
        if (bgra == null) throw new System.ArgumentNullException("bgra");
        if (bgra.Length < width * height * 4) throw new System.ArgumentException("Truncated BGRA data.");
        byte[] data = new byte[count];
        Scratch s = new Scratch();
        int pos = 0;
        for (int y = 0; y < height; y += 4)
        for (int x = 0; x < width; x += 4)
        {
            int i = 0;
            for (int row = 0; row < 4; ++row)
            {
                int p = ((y + row) * width + x) * 4;
                for (int col = 0; col < 4; ++col, ++i)
                {
                    s.b[i] = bgra[p++]; s.g[i] = bgra[p++]; s.r[i] = bgra[p++]; s.a[i] = bgra[p++];
                }
            }
            if (type != 1) { Write64(data, pos, s.Alpha(type)); pos += 8; }
            Write64(data, pos, s.Color(type == 1)); pos += 8;
        }
        return data;
    }
}
