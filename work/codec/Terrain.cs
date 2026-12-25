// Periodic, material-dependent microstructure for the new top texture level.
// The original maps retain the large-scale color, shading and all coverage data.
public static class Terrain
{
    enum Surface { Asphalt, Dirt, Gravel, Grass, Snow, Rock, Sand, Ice }

    public static void Detail(byte[] bgra, int w, int h, string material, int seed)
    {
        Surface kind;
        switch ((material ?? "").Trim().ToLowerInvariant())
        {
            case "asphalt": case "road": case "tarmac": case "concrete": kind = Surface.Asphalt; break;
            case "dirt": case "mud": case "earth": kind = Surface.Dirt; break;
            case "gravel": kind = Surface.Gravel; break;
            case "grass": kind = Surface.Grass; break;
            case "snow": kind = Surface.Snow; break;
            case "ice": kind = Surface.Ice; break;
            case "rock": case "stone": kind = Surface.Rock; break;
            case "sand": kind = Surface.Sand; break;
            default: return;
        }
        if (bgra == null || w < 1 || h < 1 || bgra.Length < checked(w * h * 4))
            throw new System.ArgumentException("Expected a complete packed BGRA texture.");
        if (w < 16 || h < 16) return;
        new Field(w,h,seed).Apply(bgra,kind);
    }

    // Each call owns its random stream and planes, even when building in parallel.
    sealed class Field
    {
        readonly int w, h, count;
        readonly float[] relief, patch;
        static readonly float[] cos = Directions(0), sin = Directions(1);
        uint state;

        static float[] Directions(int component)
        {
            var table = new float[64];
            for (int i = 0; i < table.Length; ++i)
                table[i] = (float)System.Math.Cos((i - component * 16) * System.Math.PI / 32);
            return table;
        }
        uint Next()
        {
            state ^= state << 13; state ^= state >> 17; state ^= state << 5;
            return state;
        }
        float Unit() { return (Next() >> 8) * (1f / 16777216f); }
        static int Wrap(int i, int n) { return i < 0 ? i + n : i >= n ? i - n : i; }
        static float Sat(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
        static byte Channel(int t) { return (byte)(t < 0 ? 0 : t > 255 ? 255 : t); }

        public Field(int width, int height, int seed)
        {
            w = width; h = height; count = w * h;
            state = unchecked((uint)seed ^ 0xD12CB5B9u);
            if (state == 0) state = 0x9E3779B9u;
            Next(); Next(); Next();
            relief = new float[count]; patch = new float[count];
            // A wrapped drift field groups aggregate size, bedding and wind direction.
            int nx = System.Math.Max(2, w / 20), ny = System.Math.Max(2, h / 20);
            var map = new float[nx * ny];
            for (int i = 0; i < map.Length; ++i) map[i] = Unit() * 2 - 1;
            for (int y = 0; y < h; ++y)
            {
                float v = (float)y * ny / h; int j = (int)v; v -= j;
                v *= v * (3 - 2 * v);
                int top = j * nx, bottom = Wrap(j+1,ny) * nx;
                for (int x = 0; x < w; ++x)
                {
                    float u = (float)x * nx / w; int i = (int)u, k = Wrap(i+1,nx); u -= i;
                    u *= u * (3 - 2 * u);
                    float a = map[top+i] * (1-u) + map[top+k] * u;
                    float b = map[bottom+i] * (1-u) + map[bottom+k] * u;
                    patch[y*w+x] = a + v * (b-a);
                }
            }
        }

        // Jittered polygonal grains with a lit face, bevel and small contact shadow.
        // Positive alignment aligns strata locally, negative alignment scatters chips.
        void Grains(int number, float radius, float flatness, float strength, int alignment)
        {
            for (int i = 0; i < number; ++i)
            {
                int cx = (int)(Next() % (uint)w), cy = (int)(Next() % (uint)h);
                float p = patch[cy*w+cx];
                int a = alignment < 0 ? (int)(Next() & 63)
                    : (alignment + (int)(5*p + 9*Unit() - 4.5f)) & 63;
                float u = cos[a], v = sin[a];
                float r = radius * (.64f + .64f * Unit()) * (1 + p * .16f);
                float s = r * flatness * (.68f + .32f * Unit());
                if (s < .58f) s = .58f;
                float ox = Unit() - .5f, oy = Unit() - .5f;
                float bevel = .24f + Unit() * .56f;
                float shade = Unit() * 1.65f - .74f;
                float scale = strength * (.74f + .52f * Unit()) * (1 + .31f * p);
                int dx = (int)(System.Math.Abs(r*u) + System.Math.Abs(s*v) + 1);
                int dy = (int)(System.Math.Abs(r*v) + System.Math.Abs(s*u) + 1);
                float ux = u/r, uy = v/r, vx = -v/s, vy = u/s;
                float slope = .55f / r;
                for (int y = -dy; y <= dy; ++y)
                {
                    int row = Wrap(cy+y,h)*w;
                    float fy = y - oy;
                    for (int x = -dx; x <= dx; ++x)
                    {
                        float fx = x - ox;
                        float ax = System.Math.Abs(fx*ux + fy*uy), ay = System.Math.Abs(fx*vx + fy*vy);
                        float dist = ax > ay ? ax + ay * bevel : ay + ax * bevel;
                        if (dist >= 1.24f) continue;
                        float face = Sat((1.06f - dist) * 2.85f);
                        float shadow = Sat((1.24f - dist) * 2.5f) * (1 - face);
                        float tilt = -(fx * .67f + fy) * slope;
                        relief[row + Wrap(cx+x,w)] += scale * (face * (shade+tilt) - .56f * shadow);
                    }
                }
            }
        }

        // Tapered, slightly curved traces form grass blades, fine fissures or drifts.
        // A bilinear footprint keeps random subpixel orientations free of stair steps.
        void Dab(float x, float y, float amount)
        {
            if (x < 0) x += w;
            if (y < 0) y += h;
            int i = (int)x, j = (int)y;
            float a = x-i, b = y-j;
            int l = Wrap(i,w), r = Wrap(i+1,w), t = Wrap(j,h)*w, d = Wrap(j+1,h)*w;
            relief[t+l] += amount*(1-a)*(1-b); relief[t+r] += amount*a*(1-b);
            relief[d+l] += amount*(1-a)*b; relief[d+r] += amount*a*b;
        }
        void Traces(int number, int length, int direction, float spread, float amount, bool blade)
        {
            for (int i = 0; i < number; ++i)
            {
                float x = Unit()*w, y = Unit()*h;
                float p = patch[(int)y*w + (int)x];
                int angle = (direction + (int)(6*p + spread*(Unit()-.5f))) & 63;
                float u = cos[angle], v = sin[angle];
                float bend = (Unit()-.5f) * (blade ? .15f : .042f);
                float scale = amount * (.64f + Unit() * .64f) * (1 + p * .43f);
                int steps = (int)(length * (.58f + .55f * Unit()));
                for (int k = 0; k < steps; ++k)
                {
                    float f = (k + .5f) / steps, profile = 4*f*(1-f);
                    float c = scale * profile * (blade ? 1.8f * f - .36f : 1f);
                    Dab(x,y,c); Dab(x-v,y+u,-.66f*c);
                    x += u; y += v;
                    u -= v*bend; v += u*bend;
                }
            }
        }

        public void Apply(byte[] bgra, Surface kind)
        {
            int trend = (int)(Next() & 63);
            switch (kind)
            {
                case Surface.Asphalt:
                    Grains(count/5,1.08f,.96f,14,-1);
                    Grains(count/29,1.86f,.86f,8,-1);
                    break;
                case Surface.Dirt:
                    Grains(count/21,2.52f,.72f,13,-1);
                    Grains(count/8,1.12f,.92f,14,-1);
                    break;
                case Surface.Gravel:
                    Grains(count/14,2.36f,.81f,20,-1);
                    Grains(count/9,1.24f,.89f,15,-1);
                    break;
                case Surface.Grass:
                    Grains(count/17,1.62f,.72f,12,-1);
                    Traces(count/4,5,trend,27,19,true);
                    break;
                case Surface.Snow:
                    Grains(count/9,1.03f,1f,9,-1);
                    Traces(count/23,8,trend,8,5,false);
                    break;
                case Surface.Ice:
                    Grains(count/21,1.52f,.52f,8,trend);
                    Traces(count/32,8,trend,9,7,false);
                    Traces(count/157,11,(trend+21)&63,8,-11,false);
                    break;
                case Surface.Rock:
                    Grains(count/14,2.82f,.48f,18,trend);
                    Grains(count/11,1.23f,.84f,12,-1);
                    Traces(count/61,10,trend,8,-11,false);
                    break;
                case Surface.Sand:
                    Grains(count/4,.96f,.95f,11,-1);
                    Traces(count/34,9,trend,8,4,false);
                    break;
            }
            // Remove the local mean before modulating the source. This avoids tone
            // shifts where the engine blends into the original mipmaps at distance.
            byte[] lum = new byte[count];
            for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                int row = y*w, i = row+x, k = 4*i;
                lum[i] = (byte)((29*bgra[k]+150*bgra[k+1]+77*bgra[k+2]+128)>>8);
                patch[i] = (relief[row+Wrap(x-2,w)] + relief[row+Wrap(x+2,w)]
                    + 2*(relief[row+Wrap(x-1,w)]+relief[row+Wrap(x+1,w)]) + 3*relief[i]) / 9;
            }
            float limit = kind == Surface.Snow ? 9 : kind == Surface.Ice ? 12 : kind == Surface.Gravel ? 21 : 16;
            for (int y = 0; y < h; ++y)
            {
                int t = Wrap(y-1,h)*w, d = Wrap(y+1,h)*w;
                int above = Wrap(y-2,h)*w, below = Wrap(y+2,h)*w;
                for (int x = 0; x < w; ++x)
                {
                    int row = y*w, i = row+x, k = 4*i;
                    int l = row+Wrap(x-1,w), r = row+Wrap(x+1,w);
                    int b = bgra[k], g = bgra[k+1], red = bgra[k+2], light = lum[i];
                    // Suppress marks near high-contrast boundaries, colored decals,
                    // crushed shadows, snow highlights and saturated paint.
                    int contrast = System.Math.Max(System.Math.Abs(lum[l]-lum[r]),System.Math.Abs(lum[t+x]-lum[d+x]));
                    int spread = System.Math.Max(red,System.Math.Max(g,b))-System.Math.Min(red,System.Math.Min(g,b));
                    float gain = Sat((68-contrast)/48f) * Sat((128-spread)/54f)
                               * Sat((light-5)/48f) * Sat((252-light)/(kind == Surface.Snow ? 24f : 46f));
                    if (gain <= 0) continue;
                    float mean = (patch[above+x] + patch[below+x] + 2*(patch[t+x] + patch[d+x]) + 3*patch[i]) / 9;
                    float grain = relief[i] - mean;
                    // Complement the microgeometry with a small amount of the local
                    // texture's own edge detail, preserving hue and all alpha bytes.
                    float laplace = light - .25f*(lum[l]+lum[r]+lum[t+x]+lum[d+x]);
                    float delta = (grain + .24f * laplace) * gain;
                    delta *= limit / (limit + .38f * System.Math.Abs(delta));
                    if (delta > limit) delta = limit;
                    if (delta < -limit) delta = -limit;
                    int v = (int)(delta + (delta < 0 ? -.5f : .5f));
                    bgra[k] = Channel(b+v); bgra[k+1] = Channel(g+v); bgra[k+2] = Channel(red+v);
                }
            }
        }
    }
}
