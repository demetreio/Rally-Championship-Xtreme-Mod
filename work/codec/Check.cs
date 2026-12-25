using System;
using System.Diagnostics;

class Check
{
    static void Assert(bool ok, string detail)
    {
        if (!ok) throw new Exception(detail);
    }

    static void Main()
    {
        byte[] block = { 9, 8, 0, 248, 31, 0, 228, 228, 228, 228 };
        byte[] pixels = DxtCodec.Decode(block, 2, 4, 4, 1);
        int[] expected = { 0,0,255,255, 255,0,0,255, 85,0,170,255, 170,0,85,255 };
        for (int i = 0; i < pixels.Length; ++i) Assert(pixels[i] == expected[i % 16], "BC1 channels " + i);
        block = new byte[] { 31,0,0,248,228,228,228,228 };
        pixels = DxtCodec.Decode(block, 0, 4, 4, 1);
        Assert(pixels[8] == 127 && pixels[10] == 127 && pixels[11] == 255, "BC1 three-color midpoint");
        Assert(pixels[12] + pixels[13] + pixels[14] + pixels[15] == 0, "BC1 transparent");
        block = new byte[] {16,50,84,118,152,186,220,254,31,0,0,248,228,228,228,228};
        pixels = DxtCodec.Decode(block, 0, 4, 4, 3);
        for (int i = 0; i < 16; ++i) Assert(pixels[4 * i + 3] == i * 17, "BC2 alpha");
        Assert(pixels[12] == 85 && pixels[14] == 170, "BC2 color order");
        for (int mode = 0; mode < 2; ++mode)
        {
            int[] ap = mode == 0 ? new int[] { 210,0,180,150,120,90,60,30 } : new int[] { 20,220,60,100,140,180,0,255 };
            ulong alpha = 0;
            for (int i = 15; i >= 0; --i) alpha = (alpha << 3) | (uint)(i & 7);
            block[0] = (byte)ap[0]; block[1] = (byte)ap[1];
            for (int j = 0; j < 6; ++j) { block[j + 2] = (byte)(alpha & 255); alpha >>= 8; }
            pixels = DxtCodec.Decode(block, 0, 4, 4, 5);
            for (int i = 0; i < 16; ++i) Assert(pixels[4 * i + 3] == ap[i % 8], "BC3 alpha");
            Assert(pixels[12] == 85 && pixels[14] == 170, "BC3 color order");
        }
        bool caught = false;
        try { DxtCodec.Decode(block, 1, 4, 4, 5); } catch (ArgumentException) { caught = true; }
        Assert(caught, "offset size check");
        Random rng = new Random(11);
        int maxSolidError = 0;
        foreach (int type in new int[]{1,3,5})
        {
            for (int test = 0; test < 4096; ++test)
            {
                byte[] sample = new byte[64]; rng.NextBytes(sample);
                bool solid = (test & 1) == 0;
                for (int i = 0; i < 16; ++i)
                {
                    if (solid) Array.Copy(sample, 0, sample, i * 4, 3);
                    if (test % 7 == 0) sample[4 * i + 3] = 255;
                    if (test % 13 == 0) sample[4 * i + 3] = 0;
                }
                byte[] packed = DxtCodec.Encode(sample, 4, 4, type), rebuilt = DxtCodec.Decode(packed, 0, 4, 4, type);
                for (int i = 0; i < 16; ++i)
                {
                    int a = sample[4 * i + 3], b = rebuilt[4 * i + 3];
                    if (type == 1) Assert(b == (a < 128 ? 0 : 255), "BC1 punchthrough roundtrip");
                    if (type == 3) Assert(Math.Abs(a - b) <= 8, "BC2 alpha roundtrip");
                    if (type == 5) Assert(Math.Abs(a - b) <= 41, "BC3 alpha roundtrip");
                    if (solid && (type != 1 || b == 255))
                        for (int j = i * 4; j < i * 4 + 3; ++j)
                            maxSolidError = Math.Max(maxSolidError, Math.Abs(rebuilt[j] - sample[j]));
                }
            }
        }
        Assert(maxSolidError <= 4, "solid color drift");
        Console.WriteLine("Golden blocks and 12,288 randomized tests passed. Maximum solid error: {0}", maxSolidError);
        const int W=1536, H=1024;
        byte[] tex = new byte[W * H * 4];
        for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            int j = (y * W + x) * 4;
            double v = 80 + 52 * Math.Sin(.08 * y + .09 * x) + rng.Next(18);
            tex[j] = (byte)(v + 22 * Math.Sin(.18 * y));
            tex[j + 1] = (byte)(v + 21 * Math.Cos(.08 * x));
            tex[j + 2] = (byte)(v + 40);
            tex[j + 3] = (byte)(x % 32 < 5 ? 255 : (x+y) & 255);
        }
        foreach (int type in new int[]{1,3,5})
        {
            Stopwatch sw = Stopwatch.StartNew();
            byte[] data = DxtCodec.Encode(tex,W,H,type);
            double t1 = sw.Elapsed.TotalSeconds;
            byte[] reb = DxtCodec.Decode(data,0,W,H,type);
            double t2 = sw.Elapsed.TotalSeconds - t1;
            byte[] data2 = DxtCodec.Encode(tex,W,H,type);
            for(int i=0;i<data.Length;++i) Assert(data[i] == data2[i], "determinism");
            long err = 0, n = 0;
            for (int i=0;i<tex.Length;i+=4)
            {
                if (type == 1 && reb[i+3] == 0) continue;
                for (int j=i;j<i+3;++j) { int d = tex[j] - reb[j]; err += d * d; ++n; }
            }
            double psnr = 10 * Math.Log10(65025.0 * n / err);
            Assert(psnr > 32, "quality on test texture");
            Console.WriteLine("DXT{0} {1}x{2}: encode {3:F1} MP/s, decode {4:F1} MP/s, RGB PSNR {5:F2} dB",type,W,H,W*H/t1/1e6,W*H/t2/1e6,psnr);
        }
    }
}
