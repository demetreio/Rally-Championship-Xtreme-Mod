using System;

// Bake a small relief model into the game's existing BGRA foliage cutouts.
// The silhouettes and alpha-test coverage are owned by the original art.
public static class Canopy
{
    public static void Apply(byte[] bgra, int w, int h, int seed, string kind)
    {
        if (bgra == null || w <= 0 || h <= 0 || bgra.Length < checked(w * h * 4))
            throw new ArgumentException("Expected a complete packed BGRA texture.");
        if (kind != "tree" && kind != "shrub" && kind != "tuft" && kind != "forest" && kind != "trunk")
            throw new ArgumentException("Unknown foliage material.");
        if (w >= 8 && h >= 8) new Field(bgra, w, h, seed, kind).Bake();
    }

    static float Sat(float a) { return a < 0 ? 0 : a > 1 ? 1 : a; }
    static float Signed(float a) { return a / (1 + Math.Abs(a)); }
    static int Bound(int x, int w) { return x < 0 ? 0 : x >= w ? w - 1 : x; }
    static byte Byte(float a) { return (byte)(a < 0 ? 0 : a > 255 ? 255 : a + .5f); }

    sealed class Field
    {
        readonly byte[] pixels;
        readonly int w, h, n, radius;
        readonly bool forest, tuft, trunk, needle;
        readonly float[] coverage, luma, weighted, relief, detail, temp;
        uint state;
        int upX, upY = -1;

        float Unit()
        {
            state ^= state << 13; state ^= state >> 17; state ^= state << 5;
            return (state >> 8) / 16777216f;
        }

        public Field(byte[] bgra, int width, int height, int seed, string kind)
        {
            w = width; h = height; n = w * h; pixels = bgra;
            state = unchecked((uint)seed ^ 0xDE8729CDu);
            if (state == 0) state = 8371951;
            forest = kind == "forest"; tuft = kind == "tuft"; trunk = kind == "trunk";
            radius = Math.Min(18, Math.Max(5, Math.Max(w,h)/26));
            coverage = new float[n]; luma = new float[n]; weighted = new float[n];
            relief = new float[n]; detail = new float[n]; temp = new float[n];
            float left = 0, right = 0, top = 0, bottom = 0, sum = 0, total = 0;
            for (int i=0; i<n; i++)
            {
                int p = i*4, x = i%w, y = i/w;
                float a = pixels[p+3]/255f;
                coverage[i] = a;
                luma[i] = (.114f*pixels[p] + .587f*pixels[p+1] + .299f*pixels[p+2]);
                weighted[i] = a*luma[i];
                sum += weighted[i]; total += a;
                if (x < w/6) left += a;
                if (x >= w-w/6) right += a;
                if (y < h/6) top += a;
                if (y >= h-h/6) bottom += a;
            }
            // Some tree lines have the canopy edge on the side of the atlas.
            if (forest && Math.Abs(right-left) > Math.Abs(bottom-top)+.028f*n)
            {
                upX = right < left ? 1 : -1; upY = 0;
            }
            needle = !tuft && !trunk && (h > 1.4f*w || (sum < total*51 && kind!="shrub") || upX!=0);
        }

        // Two sliding-window passes give a triangular kernel. Filter color
        // premultiplied by coverage so empty space cannot darken thin branches.
        void Filter(float[] src, float[] dest, int k)
        {
            float scale = 1f/(2*k+1);
            for (int y=0; y<h; y++)
            {
                int row = y*w;
                float s = 0;
                for (int j=-k; j<=k; j++) s += src[row+Bound(j,w)];
                for (int x=0; x<w; x++)
                {
                    temp[row+x] = s*scale;
                    s += src[row+Bound(x+k+1,w)] - src[row+Bound(x-k,w)];
                }
            }
            for (int x=0; x<w; x++)
            {
                float s = 0;
                for (int j=-k; j<=k; j++) s += temp[x+w*Bound(j,h)];
                for (int y=0; y<h; y++)
                {
                    dest[x+y*w] = s*scale;
                    s += temp[x+w*Bound(y+k+1,h)] - temp[x+w*Bound(y-k,h)];
                }
            }
        }
        float[] Blur(float[] src, int k)
        {
            float[] a = new float[n];
            Filter(src,a,k); Filter(a,a,k);
            return a;
        }
        float[] Color(float[] a, int k)
        {
            float[] c = Blur(weighted,k);
            for (int i=0; i<n; i++) c[i] = a[i] > .002f ? c[i]/a[i] : 0;
            return c;
        }

        // Lobes of different sizes intersect to give the crowns a broken surface.
        // A flattened lobe under each fir bough follows the local growth axis.
        void Lobes(float r)
        {
            int count = (int)(1.55f*n/(r*r));
            for (int z=0; z<count; z++)
            {
                int cx = (int)(Unit()*w), cy = (int)(Unit()*h);
                if (coverage[cx+cy*w] < .12f) continue;
                float rx = r*(.55f+.8f*Unit()), ry = rx*((needle?.24f:.49f)+.41f*Unit());
                float angle = (Unit()-.5f)*(needle?.72f:2.6f);
                float u = (float)Math.Cos(angle), v = (float)Math.Sin(angle);
                if (upX!=0) { float t=u; u=-v; v=t; }
                float z0 = (.31f+.69f*Unit())*(.75f+.25f*r/radius);
                int extent = (int)rx + 1;
                for (int y=Math.Max(cy-extent,0); y<=Math.Min(cy+extent,h-1); y++)
                for (int x=Math.Max(cx-extent,0); x<=Math.Min(cx+extent,w-1); x++)
                {
                    float a = ((x-cx)*u+(y-cy)*v)/rx, b = ((y-cy)*u-(x-cx)*v)/ry;
                    float crown = 1-a*a-b*b;
                    if (crown <= 0) continue;
                    int i = x+y*w;
                    float h0 = z0*crown;
                    relief[i] = Math.Max(relief[i],h0);
                }
            }
        }

        // Render pointed leaves with a folded blade, a brighter tip, and a short
        // cast shadow. Cluster directions around a twig, leaving spaces between.
        void Sprays()
        {
            int count = n/(tuft ? 25 : needle ? 34 : 51);
            for (int z=0; z<count; z++)
            {
                int cx=(int)(Unit()*w), cy=(int)(Unit()*h);
                if (coverage[cx+cy*w] < .1f) continue;
                float axis = (tuft ? -.5f+Unit() : 6.283185f*Unit());
                float size = (tuft ? 8 : needle ? 4.3f : 3.5f)*(.66f+.65f*Unit());
                int blades = tuft ? 3 : 4;
                for (int j=0; j<blades; j++)
                {
                    float angle = axis + (j-1.5f)*(tuft?.26f:.71f) + .36f*(Unit()-.5f);
                    float u=(float)Math.Sin(angle), v=-(float)Math.Cos(angle);
                    float len=size*(.64f+.54f*Unit()), width=(tuft?.8f:needle?.66f:1.28f)*(.68f+.6f*Unit());
                    float x0=cx+u*len*.66f, y0=cy+v*len*.66f;
                    float gloss = Unit(); gloss *= gloss; gloss *= gloss;
                    float face = 29*Unit()-14+28*gloss;
                    int dx=(int)(Math.Abs(u)*len+width+1), dy=(int)(Math.Abs(v)*len+width+1);
                    for (int y=Math.Max(0,(int)y0-dy); y<=Math.Min(h-1,(int)y0+dy); y++)
                    for (int x=Math.Max(0,(int)x0-dx); x<=Math.Min(w-1,(int)x0+dx); x++)
                    {
                        float t=((x-x0)*u+(y-y0)*v)/len;
                        if (Math.Abs(t)>=1) continue;
                        float q=(y-y0)*u-(x-x0)*v+.32f*t*t;
                        float d=width*(1-t*t)-Math.Abs(q);
                        if (d<-.72f) continue;
                        float edge=Sat(d+.56f);
                        float fold=Signed(4*q)*(v*.6f-u*.8f)*15;
                        int i=x+y*w;
                        float blade=face+fold+11*t;
                        detail[i]+=edge*(blade-detail[i])-(1-edge)*Sat(d+.72f)*14;
                        int xx=x-upX-upY, yy=y-upY+upX;
                        if (xx>=0 && xx<w && yy>=0 && yy<h) detail[xx+yy*w]-=8*edge;
                    }
                }
            }
        }

        void Bark()
        {
            for (int k=0; k<n/61; k++)
            {
                float x=Unit()*w, u=(Unit()-.5f)*.24f;
                int y=(int)(Unit()*h), length=(int)(8+Unit()*43);
                float strength=9+Unit()*24;
                for (int j=0; j<length && y<h && x>=1 && x<w-1; j++, y++)
                {
                    int i=(int)x+y*w;
                    float taper = Sat(Math.Min(j,length-j)*.26f), f=x-(int)x;
                    detail[i-1]+=strength*taper*(1-f)*.73f;
                    detail[i]+=strength*taper*(1.73f*f-1);
                    detail[i+1]-=strength*taper*f;
                    u=.91f*u+(Unit()-.5f)*.15f;
                    x+=u;
                }
            }
        }

        public void Bake()
        {
            int k=Math.Max(2,radius/3);
            float[] near = Color(Blur(coverage,1),1);
            float[] density = Blur(coverage,k), broad = Blur(coverage,radius);
            float[] mid = Color(density,k), far = Color(broad,radius);
            float[] mass = !trunk && !tuft ? Blur(coverage,2*radius) : null;
            if (trunk) Bark();
            else
            {
                if (!tuft) { Lobes(radius*1.35f); Lobes(radius*.52f); }
                Sprays();
            }
            for (int i=0; i<n; i++)
            {
                float glint = Signed((mid[i]-far[i])/(18+.2f*far[i]));
                float swell = Signed((near[i]-mid[i])/(30+.28f*mid[i]));
                relief[i] = (.8f*density[i]+.65f*broad[i])+.66f*glint+.35f*swell
                          + relief[i]*Sat(2.4f*density[i])*.64f;
            }
            // Sample the surface slopes and the horizon towards the light.
            // Farther occluders darken hollows between overlapping boughs.
            int dx = upX*k + upY*(k+1)/2, dy = upY*k - upX*(k+1)/2;
            for (int y=0; y<h; y++)
            for (int x=0; x<w; x++)
            {
                int i=y*w+x, p=4*i;
                if (coverage[i]<=0) continue;
                int a=Bound(x+dx,w)+w*Bound(y+dy,h), b=Bound(x-dx,w)+w*Bound(y-dy,h);
                int c=Bound(x+3*dx,w)+w*Bound(y+3*dy,h), d=Bound(x-3*dx,w)+w*Bound(y-3*dy,h);
                float slope=.69f*(relief[b]-relief[a])+.31f*(relief[d]-relief[c]);
                float horizon=Math.Max(relief[a]-.10f,relief[c]-.31f)-relief[i];
                float light=Signed(slope*1.62f)*36 - 19*Sat(horizon);
                // Follow the silhouette of each crown instead of assuming one
                // centered tree. A broad key light survives downsampling at speed.
                if (mass!=null)
                {
                    int reach=radius*2;
                    int u=Bound(x+upX*reach+upY*radius,w)+w*Bound(y+upY*reach-upX*radius,h);
                    int v=Bound(x-upX*reach-upY*radius,w)+w*Bound(y-upY*reach+upX*radius,h);
                    float tilt = (mass[v]-mass[u])/(.18f+mass[v]+mass[u]);
                    light += (forest ? 14 : 26)*tilt;
                }
                float sun=Signed((mid[i]-far[i])/(15+.32f*far[i]));
                float fringe=Sat(coverage[i]*2)*Sat(.88f-broad[i]);
                float accent=Signed((near[i]-mid[i])/(22+.32f*mid[i]));
                float l=luma[i], micro=Signed(detail[i]/36)*44;
                // Lift a little skylight into the dark old sprites. Smooth some
                // coarse block noise before adding the new high-frequency leaves.
                float gain=.32f+.68f*Sat(near[i]/62);
                float delta = gain*(light+sun*26+accent*12+micro+fringe*8+3);
                if (trunk) delta = gain*(light*.51f+sun*22+accent*10+micro);
                if (tuft) delta += 12*(.5f-(float)y/h);
                delta = Math.Max(-.57f*l,Math.Min(61,delta));
                delta += (near[i]-l)*(trunk?.13f:.26f);
                float warmth=Signed((light+delta)*.036f);
                float strength=Sat(coverage[i]*2.4f)*Sat((277-l)/45);
                float r=pixels[p+2], g=pixels[p+1], blue=pixels[p];
                float leaf=Sat((g-blue+8)/42)*Sat((g-r+38)/45);
                float cool=leaf*(1-warmth);
                float hue=leaf*Sat((g-blue-30)/62);
                pixels[p]   = Byte(blue+strength*(delta*.74f+cool*6+hue*7));
                pixels[p+1] = Byte(g+strength*(delta+leaf*2-hue*2));
                pixels[p+2] = Byte(r+strength*(delta*.95f+warmth*4-hue*3));
            }
        }
    }
}
