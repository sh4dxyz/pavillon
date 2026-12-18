#include "EarFx.h"
#include <cmath>

using namespace juce;

static inline float sstep (float a, float b, float x) { const float t = jlimit (0.f, 1.f, (x - a) / (b - a)); return t * t * (3.f - 2.f * t); }
static inline float hash2 (int x, int y)
{
    uint32 h = (uint32) x * 374761393u + (uint32) y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16;
    return (float) (h & 0xffffff) / 16777215.0f;
}

float EarFx::noise2 (float x, float y) const
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    const float fx = x - (float) xi, fy = y - (float) yi;
    const float u = fx * fx * (3.f - 2.f * fx), v = fy * fy * (3.f - 2.f * fy);
    const float a = hash2 (xi, yi), b = hash2 (xi + 1, yi), c = hash2 (xi, yi + 1), d = hash2 (xi + 1, yi + 1);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
float EarFx::fbm (float x, float y, int oct) const
{
    float s = 0, amp = 0.5f, norm = 0;
    for (int i = 0; i < oct; ++i) { s += amp * noise2 (x, y); norm += amp; x = x * 2.03f + 17.f; y = y * 2.03f + 5.f; amp *= 0.5f; }
    return s / norm;
}

static void boxBlur (std::vector<float>& a, int W, int H, int r)
{
    std::vector<float> t (a.size());
    for (int y = 0; y < H; ++y)
    {
        float s = 0; for (int x = -r; x <= r; ++x) s += a[(size_t) (y * W + jlimit (0, W - 1, x))];
        for (int x = 0; x < W; ++x)
        { t[(size_t) (y * W + x)] = s / (float) (2 * r + 1); s += a[(size_t) (y * W + jmin (W - 1, x + r + 1))] - a[(size_t) (y * W + jmax (0, x - r))]; }
    }
    for (int x = 0; x < W; ++x)
    {
        float s = 0; for (int y = -r; y <= r; ++y) s += t[(size_t) (jlimit (0, H - 1, y) * W + x)];
        for (int y = 0; y < H; ++y)
        { a[(size_t) (y * W + x)] = s / (float) (2 * r + 1); s += t[(size_t) (jmin (H - 1, y + r + 1) * W + x)] - t[(size_t) (jmax (0, y - r) * W + x)]; }
    }
}

void EarFx::prepare (const Image& earImage)
{
    w = earImage.getWidth(); h = earImage.getHeight();
    const size_t n = (size_t) (w * h);
    R.assign (n, 0); G.assign (n, 0); B.assign (n, 0); A.assign (n, 0); edge.assign (n, 0);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
    {
        const auto c = earImage.getPixelAt (x, y); const size_t k = (size_t) (y * w + x);
        R[k] = c.getFloatRed(); G[k] = c.getFloatGreen(); B[k] = c.getFloatBlue(); A[k] = c.getFloatAlpha();
    }
    // reflet de bord : intérieur de la silhouette près du contour
    std::vector<float> bl = A; boxBlur (bl, w, h, 6);
    for (size_t k = 0; k < n; ++k) edge[k] = jlimit (0.f, 1.f, (1.0f - bl[k]) * 2.2f) * A[k];

    frame = Image (Image::ARGB, w, h, true);

    auto makeGlow = [&] (int pad, int radius, Image& out)
    {
        const int W = w + 2 * pad, H = h + 2 * pad;
        std::vector<float> m ((size_t) (W * H), 0.f);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) m[(size_t) ((y + pad) * W + x + pad)] = A[(size_t) (y * w + x)];
        for (int i = 0; i < 3; ++i) boxBlur (m, W, H, radius / 2);
        out = Image (Image::SingleChannel, W, H, true);
        Image::BitmapData bd (out, Image::BitmapData::writeOnly);
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) *bd.getPixelPointer (x, y) = (uint8) jlimit (0, 255, (int) (m[(size_t) (y * W + x)] * 255.f));
    };
    glowPadNear = 30; glowPadFar = 70;
    makeGlow (glowPadNear, 22, glowNear); makeGlow (glowPadFar, 64, glowFar);

    smoke = Image (Image::ARGB, sw, sh, true);
    smokeReady = false;
}

void EarFx::paintEar (Graphics& g, Point<float> topLeft, float heat, float t)
{
    if (w == 0) return;
    heat = jlimit (0.f, 1.f, heat);
    const float pulse = 0.5f + 0.5f * std::sin (t * 2.1f);

    // halo (derrière l'oreille)
    if (heat > 0.02f)
    {
        g.setColour (Colour::fromFloatRGBA (1.0f, 0.22f, 0.05f, 0.40f * heat * heat * (0.85f + 0.15f * pulse)));
        g.drawImageAt (glowFar, (int) topLeft.x - glowPadFar, (int) topLeft.y - glowPadFar, true);
        g.setColour (Colour::fromFloatRGBA (1.0f, 0.38f, 0.10f, 0.55f * heat * (0.85f + 0.15f * pulse)));
        g.drawImageAt (glowNear, (int) topLeft.x - glowPadNear, (int) topLeft.y - glowPadNear, true);
    }

    // petit champ de bruit basse résolution : zones plus chaudes qui bougent lentement
    constexpr int gw = 22, gh = 30;
    float field[gw * gh];
    for (int j = 0; j < gh; ++j) for (int i = 0; i < gw; ++i)
        field[j * gw + i] = fbm ((float) i * 0.22f + t * 0.05f, (float) j * 0.22f - t * 0.11f, 3);

    Image::BitmapData bd (frame, Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
    {
        const float fy = (float) y / (float) (h - 1) * (float) (gh - 1);
        const int j0 = jmin (gh - 2, (int) fy); const float ty = fy - (float) j0;
        auto* line = (PixelARGB*) bd.getLinePointer (y);
        for (int x = 0; x < w; ++x)
        {
            const size_t k = (size_t) (y * w + x);
            const float a = A[k];
            if (a <= 0.003f) { line[x].setARGB (0, 0, 0, 0); continue; }
            const float fx = (float) x / (float) (w - 1) * (float) (gw - 1);
            const int i0 = jmin (gw - 2, (int) fx); const float tx = fx - (float) i0;
            const float n = (field[j0 * gw + i0] * (1 - tx) + field[j0 * gw + i0 + 1] * tx) * (1 - ty)
                          + (field[(j0 + 1) * gw + i0] * (1 - tx) + field[(j0 + 1) * gw + i0 + 1] * tx) * ty;

            float r = R[k], gg = G[k], b = B[k];
            const float lum = 0.30f * r + 0.59f * gg + 0.11f * b;
            const float hh = jlimit (0.f, 1.f, heat * (0.80f + 0.55f * (n - 0.5f) + 0.10f * pulse));
            // 1) la peau vire au rouge-orangé (les ombres des replis restent plus sombres)
            const float k1 = sstep (0.f, 1.f, hh) * 0.88f;
            const float tr = jmin (1.0f, lum * 1.45f), tg = lum * lum * 0.95f, tb = std::pow (lum, 2.4f) * 0.80f;   // corail : hautes lumières saumon, ombres rouge sombre
            r += (tr - r) * k1; gg += (tg - gg) * k1; b += (tb - b) * k1;
            // 2) émission : la chaleur "éclaire" l'oreille de l'intérieur
            const float em = std::pow (hh, 1.5f) * (0.20f + 0.85f * lum);
            r += em * 0.30f; gg += em * 0.09f; b += em * 0.04f;
            // 3) reflet incandescent sur le contour
            const float rim = edge[k] * hh * (0.55f + 0.45f * pulse);
            r += rim * 0.40f; gg += rim * 0.14f; b += rim * 0.05f;
            line[x].setARGB ((uint8) (a * 255.f), (uint8) (jlimit (0.f, 1.f, r) * 255.f), (uint8) (jlimit (0.f, 1.f, gg) * 255.f), (uint8) (jlimit (0.f, 1.f, b) * 255.f));
            line[x].premultiply();
        }
    }
    g.setOpacity (1.0f);
    g.drawImageAt (frame, (int) topLeft.x, (int) topLeft.y);
}

void EarFx::paintSmoke (Graphics& g, Rectangle<float> area, Point<float> earTopLeft, float heat, float t)
{
    if (w == 0 || heat < 0.18f) return;
    const float strength = sstep (0.18f, 0.85f, heat);

    if (! smokeReady)
    {   // émission : silhouette de l'oreille (en coordonnées basse résolution), étirée vers le haut
        emit.assign ((size_t) (sw * sh), 0.f);
        std::vector<float> mask ((size_t) (sw * sh), 0.f);
        for (int y = 0; y < sh; ++y) for (int x = 0; x < sw; ++x)
        {
            const float dx = area.getX() + (float) x / (float) sw * area.getWidth() - earTopLeft.x;
            const float dy = area.getY() + (float) y / (float) sh * area.getHeight() - earTopLeft.y;
            const int ex = (int) dx, ey = (int) dy;
            if (ex >= 0 && ey >= 0 && ex < w && ey < h) mask[(size_t) (y * sw + x)] = A[(size_t) (ey * w + ex)];
        }
        for (int y = 0; y < sh; ++y) for (int x = 0; x < sw; ++x)
        {
            float m = 0;
            for (int k = 0; k < 70; ++k) { const int yy = y + k, xx = x - (int) (0.45f * (float) k); if (yy >= sh || xx < 0) break; m = jmax (m, mask[(size_t) (yy * sw + xx)] * std::exp (-(float) k / 26.f)); }
            emit[(size_t) (y * sw + x)] = m;
        }
        boxBlur (emit, sw, sh, 3);
        std::vector<float> mb = mask; boxBlur (mb, sw, sh, 2);
        for (size_t k = 0; k < emit.size(); ++k) emit[k] *= jlimit (0.f, 1.f, 1.0f - mb[k] * 1.25f);   // la fumée reste autour de l'oreille, pas dessus
        smokeReady = true;
    }

    Image::BitmapData bd (smoke, Image::BitmapData::writeOnly);
    for (int y = 0; y < sh; ++y)
    {
        auto* line = (PixelARGB*) bd.getLinePointer (y);
        const float v = (float) y / (float) sh;
        for (int x = 0; x < sw; ++x)
        {
            const float u = (float) x / (float) sw;
            // le motif monte (on échantillonne de plus en plus bas), avec une oscillation latérale lente
            // filaments : bruit "ridged" avec déformation de domaine ; le motif monte et se tord lentement
            const float qx = fbm (u * 2.3f + 3.1f, v * 2.3f - t * 0.12f, 2) - 0.5f, qy = fbm (u * 2.3f + 8.7f, v * 2.3f - t * 0.10f, 2) - 0.5f;
            const float nx = u * 5.2f + qx * 2.6f + 0.25f * std::sin (t * 0.35f + v * 4.f), ny = v * 6.0f + t * 0.50f + qy * 2.6f;
            const float rdg = 1.0f - std::abs (2.0f * fbm (nx, ny, 3) - 1.0f);
            const float dens = sstep (0.87f, 0.98f, rdg) * emit[(size_t) (y * sw + x)] * sstep (0.0f, 0.18f, v) * (1.0f - 0.35f * v);
            const float al = jlimit (0.f, 1.f, dens * 0.90f * strength);
            const float warm = 0.35f + 0.65f * heat;
            line[x].setARGB ((uint8) (al * 255.f), (uint8) ((0.46f + 0.16f * warm) * 255.f), (uint8) ((0.37f + 0.06f * warm) * 255.f), (uint8) ((0.32f + 0.02f * warm) * 255.f));
            line[x].premultiply();
        }
    }
    g.setOpacity (1.0f);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (smoke, area);
}
