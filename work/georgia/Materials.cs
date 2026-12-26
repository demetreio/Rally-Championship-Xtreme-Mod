// Georgian Rally. All distances in the material generators are metres.
// No source bitmaps are required. The art is deterministic across builds.
using System;
using System.IO;

public static class Materials
{
    const double Tau = Math.PI * 2;
    static double Sat(double v) { return Math.Min(1, Math.Max(0, v)); }
    static double Mix(double a, double b, double t) { return a + t * (b - a); }
    static double Ease(double t) { return t * t * (3 - 2 * t); }
    static byte Byte(double v) { return (byte)Math.Max(0, Math.Min(255, v + .5)); }

    // Smooth periodic noise, independently scaled in each direction so the
    // stones, canopy gaps and aggregate keep their scale on rectangular tiles.
    sealed class Field
    {
        readonly int w, h;
        readonly double[] cell;
        public Field(Random random, int nx, int ny)
        {
            w = nx; h = ny;
            cell = new double[nx * ny];
            for (int i = 0; i < cell.Length; i++) cell[i] = random.NextDouble() * 2 - 1;
        }
        public double At(double u, double v)
        {
            double x = u * w, y = v * h;
            int i = (int)x, j = (int)y;
            int next = (i + 1) % w, a = j * w, b = ((j + 1) % h) * w;
            double f = Ease(x - i);
            return Mix(Mix(cell[a+i], cell[a+next], f), Mix(cell[b+i], cell[b+next], f), Ease(y-j));
        }
    }

    sealed class Tile
    {
        readonly int width, height;
        readonly double across, length, sx, sy;
        readonly Random rng;
        readonly byte[] pixels;
        readonly Field shadow, shade, boughs, gaps, bed, grain;
        readonly bool road, gravel, uphill;

        double U() { return rng.NextDouble(); }
        double Jitter() { return U() + U() - 1; }
        Field Noise(double metres)
        {
            return new Field(rng, Math.Max(2, (int)Math.Round(across / metres)),
                             Math.Max(2, (int)Math.Round(length / metres)));
        }
        public Tile(int w, int h, double metresX, double metresY, string kind, int seed, bool turtle=false)
        {
            width = w; height = h;
            across = metresX; length = metresY;
            sx = w / across; sy = h / length;
            rng = new Random(seed);
            uphill = turtle;
            road = kind == "road"; gravel = kind == "shoulder";
            pixels = new byte[4 * w * h];
            shadow = Noise(3.2); shade = Noise(1.13);
            boughs = Noise(.4); gaps = Noise(.15); bed = Noise(.067); grain = Noise(.027);
        }
        int Index(int x, int y)
        {
            return 4 * ((x & (width-1)) + width * (y & (height-1)));
        }
        void Dye(int i, double r, double g, double b, double opacity)
        {
            pixels[i]   = Byte(Mix(pixels[i],   b, opacity));
            pixels[i+1] = Byte(Mix(pixels[i+1], g, opacity));
            pixels[i+2] = Byte(Mix(pixels[i+2], r, opacity));
            pixels[i+3] = 255;
        }

        // Cold asphalt, slightly burnished wheel tracks and two older repairs.
        // Narrow tar seams follow the ragged outlines of the milled patches.
        void Asphalt(int i, double u, double v, double low, double mid, double high, double grit)
        {
            double x = (u - .5) * across, z = v * length, ax = Math.Abs(x);
            double track = Math.Min(Math.Abs(ax-.82), Math.Abs(ax-2.27));
            double wear = Sat(1 - 2.45 * track + mid * .13);
            double noise = 5 * low + 5 * mid + 10 * high + 24 * grit;
            double value = 101 + noise - 8 * wear + 10 * Sat((ax-2.72)*2);
            double ragged = .04 * high + .065 * mid;
            double joint = Math.Min(
                Math.Max(Math.Abs(x + 1.91 + .045*(z-7))-.61, Math.Abs(z-7)-1.48),
                Math.Max(Math.Abs(x - .81 + .08*(z-16))-.34, Math.Abs(z-16)-.71)) + ragged;
            value -= 12 * Sat(.5 - joint * 30) + 12 * Sat(1 - Math.Abs(joint)*21);
            double dust = Sat((ax - 2.99 + .09 * mid + .04 * high)*4);
            if (uphill) {
                // Refreshed asphalt, a continuous centre line and pale dusty edges.
                value = 86 + noise - 5*wear + 17*dust;
                Dye(i, value+6*dust, value+1, value+3-9*dust, 1);
            } else Dye(i, value+9*dust, value+2, value+4-10*dust, 1);

            double xEdge = Math.Abs(ax-2.98) - .052;
            double dash = uphill ? ax-.065 : Math.Max(ax-.059, Math.Abs((z%10)-5)-1.54);
            double paint = Sat(.5 - Math.Min(xEdge, dash)*72 + .26*grit + .25*high);
            if (paint > 0) {
                double erosion = Sat(.85 + .31*mid + .5*high + .64*grit);
                double white = 204 + .48*noise;
                Dye(i, white+5, white+3, white-6, paint*erosion);
            }
        }

        void Base()
        {
            for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                double u = (x+.5)/width, v = (y+.5)/height;
                int i = Index(x, y);
                double low = shade.At(u,v), mid = boughs.At(u,v);
                double high = .58 * bed.At(u,v) + .42 * grain.At(u,v), grit = Jitter();
                if (road) { Asphalt(i, u, v, low, mid, high, grit); continue; }
                double light = 14*low + 12*mid + 17*gaps.At(u,v) + 24*high + 37*grit;
                double soil = gravel ? Ease(Sat(u*1.35 - .18 + .17*mid + .07*grit)) : 1;
                double moss = Sat(.44 + mid*.55 - low*.41 + .29*high);
                if (uphill) {
                    Dye(i, Mix(152,121-42*moss,soil)+light, Mix(141,105-5*moss,soil)+light,
                        Mix(121,57-10*moss,soil)+light*.8,1);
                    continue;
                }
                Dye(i, Mix(123, 86-17*moss, soil)+light, Mix(114, 66+21*moss, soil)+light,
                    Mix(99, 43+6*moss, soil)+light*.8, 1);
            }
        }

        // Leaves are measured in real space. A folded blade has a jagged edge,
        // central vein, two differently lit halves and a soft contact shadow.
        void Scatter(double x, double y, double radius, bool leaf)
        {
            double angle = U()*Tau, c = Math.Cos(angle), s = Math.Sin(angle);
            double ratio = leaf ? .39+.28*U() : .46+.48*U();
            double curl = Jitter()*.25, tint = U(), light = .81 + .29*U();
            int rgb = !leaf ? (U()<.4 ? 0x746e63 : 0xb7ac95) :
                tint < .17 ? 0x879044 : tint < .44 ? 0xb07533 : tint < .68 ? 0x976131 :
                tint < .82 ? 0xd79c42 : tint < .94 ? 0x754126 : 0xc76828;
            double r = rgb >> 16, g = (rgb >> 8)&255, b = rgb&255;
            int nx = (int)(sx * radius * 1.4) + 1, ny = (int)(sy * radius * 1.4) + 1;
            for (int j = (int)y-ny; j <= (int)y+ny; j++)
            for (int i = (int)x-nx; i <= (int)x+nx; i++) {
                if ((gravel || road) && (i < 0 || i >= width)) continue;
                double dx = (i-x)/(sx*radius), dy = (j-y)/(sy*radius);
                double a = dx*c + dy*s, t = (dy*c-dx*s)/ratio;
                double depth, value;
                if (leaf) {
                    if (Math.Abs(a)>1.21) continue;
                    t += a*a*curl;
                    double margin = (1-a*a)*(.89-.17*a) + .065*Math.Sin(25*a);
                    depth = Math.Min(margin - Math.Abs(t), 1-Math.Abs(a));
                    value = light + (t<0 ? .09 : -.09) + .14*Sat(1-10*Math.Abs(t)) - .13*a;
                } else {
                    depth = 1 - Math.Max(Math.Abs(a)+.32*Math.Abs(t), Math.Abs(t)+.34*Math.Abs(a));
                    value = light - .26*dy - .13*dx - .15*Sat(1-4*depth);
                }
                if (depth < -.3) continue;
                int p = Index(i,j);
                Dye(p, 32, 25, 16, .55 * Sat((.3+depth)*4));
                if (depth > -.05) Dye(p, r*value, g*value, b*value, Sat(.34+depth*7));
            }
        }

        // A perturbed polyline creates hairline fractures or woody debris.
        void Stroke(double x, double y, int count, double heading, bool fork)
        {
            for (int i = 0; i < count; i++) {
                double cover = Sat(6.0*Math.Min(i+1, count-i)/count);
                double tone = road ? 44 : 68+Jitter()*17;
                for (int v = -1; v <= 1; v++)
                for (int u = -1; u <= 1; u++) {
                    int ix = (int)x+u, iy = (int)y+v;
                    if ((road || gravel) && (ix<0 || ix>=width)) continue;
                    double d2 = (ix-x)*(ix-x) + (iy-y)*(iy-y);
                    double a = Sat(1.22 - d2*(road ? 1.4 : .8));
                    if (a>0) Dye(Index(ix,iy), tone+5, tone, tone-(road ? 1 : 17), a*.8*cover);
                }
                if (fork && i==count/2) Stroke(x,y,count/3,heading+1.05,false);
                heading += Jitter()*(road ? .64 : .21);
                x += Math.Cos(heading)*.8;
                y += Math.Sin(heading)*.8;
            }
        }

        void Detail()
        {
            if (gravel) {
                for (int i=0; i<12800; i++) {
                    double u = U();
                    if (u*.85 < U()) Scatter(u*width, U()*height, .004+.024*U()*U(), false);
                }
            }
            int strokes = road ? 21 : gravel ? 120 : 820;
            for (int i=0; i<strokes; i++)
                Stroke(U()*width, U()*height, rng.Next(8, road ? 122 : 49), U()*Tau, true);

            int leaves = uphill ? (road ? 44 : gravel ? 280 : 2600) : road ? 240 : gravel ? 820 : 11600;
            for (int j=0; j<leaves; j++) {
                double u = U(), v = U();
                if (road) {
                    u = .18 * u*u*u;
                    if (j%2 == 0) u = 1-u;
                } else if (gravel && U() > u+.16) continue;
                if (U() > .83 + .45*boughs.At(u,v) - .24*shade.At(u,v)) continue;
                Scatter(u*width, v*height, .032+.058*U(), true);
            }
            // Filtered light through the deciduous canopy. Warmer sun patches
            // alternate with cooler shade, at several physical scales.
            for (int y=0; y<height; y++)
            for (int x=0; x<width; x++) {
                double u=(x+.5)/width, v=(y+.5)/height;
                double sky = .65*shadow.At(u,v) + .67*shade.At(u,v) + .48*boughs.At(u,v)
                    + .35*gaps.At(u,v) + .21*bed.At(u,v);
                double sun = Ease(Sat((sky-.14)*1.6));
                double k = .925 + .077*sky + .19*sun;
                int p = Index(x,y);
                pixels[p]   = Byte(pixels[p]   * (k+.022-.06*sun));
                pixels[p+1] = Byte(pixels[p+1] * k);
                pixels[p+2] = Byte(pixels[p+2] * (k-.013+.056*sun));
            }
        }

        public void Write(string path)
        {
            Base();
            Detail();
            WriteTile(path,pixels,width,height);
        }

        public static void WriteTile(string path,byte[] pixels,int width,int height)
        {
            if (pixels.Length!=width*height*4) throw new InvalidDataException("Unexpected tile size");
            int levels = 1;
            for (int n=Math.Max(width,height); n>1; n>>=1) levels++;
            using (var output = new BinaryWriter(File.Create(path))) {
                output.Write(0x0da7adde); output.Write(1);
                output.Write(width); output.Write(height);
                output.Write(0x31545844); output.Write(levels);
                byte[] src = pixels;
                int w=width, h=height;
                for (int m=0; m<levels; m++) {
                    // A sub-four-pixel mip still occupies one whole BC1 block.
                    int bw=Math.Max(4,w), bh=Math.Max(4,h);
                    byte[] padded=src;
                    if (bw!=w || bh!=h) {
                        padded=new byte[4*bw*bh];
                        for (int y=0; y<bh; y++)
                        for (int x=0; x<bw; x++)
                            Buffer.BlockCopy(src,4*((y%h)*w+x%w),padded,4*(y*bw+x),4);
                    }
                    output.Write(DxtCodec.Encode(padded,bw,bh,1));
                    if (m+1==levels) break;
                    int nw=Math.Max(1,w/2), nh=Math.Max(1,h/2);
                    var dst=new byte[4*nw*nh];
                    for (int y=0; y<nh; y++)
                    for (int x=0; x<nw; x++) {
                        int a=4*(y*2*w+x*2), b=a+(w>1?4:0);
                        int c=a+(h>1?4*w:0), d=c+b-a;
                        int t=4*(y*nw+x);
                        for (int k=0; k<4; k++)
                            dst[t+k]=(byte)((src[a+k]+src[b+k]+src[c+k]+src[d+k]+2)/4);
                    }
                    src=dst; w=nw; h=nh;
                }
            }
        }
    }

    public static void Main(string[] args)
    {
        if (args.Length != 2) throw new ArgumentException("Expected an output directory and event poster");
        if (args[0]=="--menu") {
            StageMenu.Write(args[1]);
            return;
        }
        Directory.CreateDirectory(args[0]);
        RallyArt.Write(args[1],args[0]);
        Tile.WriteTile(Path.Combine(args[0],"turtle-buildings.tex"),BuildingArt.Pixels(),2048,2048);
        new Tile(512,1024,6.4,20,"road",7948,true).Write(Path.Combine(args[0],"turtle-road.tex"));
        new Tile(256,1024,1.4,6,"shoulder",9602,true).Write(Path.Combine(args[0],"turtle-shoulder.tex"));
        new Tile(1024,1024,10,10,"ground",6943,true).Write(Path.Combine(args[0],"turtle-ground.tex"));
        new Tile(512,1024,6.4,20,"road",1030).Write(Path.Combine(args[0],"road.tex"));
        new Tile(256,1024,1.4,6,"shoulder",2104).Write(Path.Combine(args[0],"shoulder.tex"));
        new Tile(1024,1024,10,10,"ground",3006).Write(Path.Combine(args[0],"ground.tex"));
    }
}
