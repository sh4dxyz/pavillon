#include "Engine.h"
#include <cstdio>
#include <vector>
#include <string>

// Banc de mesure hors ligne : niveau, distorsion (THD+N, H2, H3, harmoniques >=H5), largeur stéréo, compatibilité mono.
using namespace pavillon;
static const double SR = 48000; static const int BS = 512;

static double dftMag (const std::vector<float>& x, double f)
{
    double re = 0, im = 0; const double w = 2 * 3.14159265358979 * f / SR;
    for (size_t i = 0; i < x.size(); ++i) { re += x[i] * std::cos (w * i); im += x[i] * std::sin (w * i); }
    return 2.0 * std::sqrt (re * re + im * im) / x.size();
}
static double rmsOf (const std::vector<float>& x) { double s = 0; for (float v : x) s += (double) v * v; return std::sqrt (s / x.size()); }

struct SineRes { double rmsDb, thd, h2, h3, hi, peak; };
static SineRes sineTest (float inDb, Params p)
{
    Engine e; e.prepare (SR, BS);
    const int total = 48000 * 2; std::vector<float> out; out.reserve (total);
    juce::AudioBuffer<float> b (2, BS); double ph = 0; const float A = std::pow (10.f, inDb / 20.f); bool bad = false;
    for (int done = 0; done < total; done += BS)
    {
        for (int i = 0; i < BS; ++i, ph += 2 * 3.14159265358979 * 1000 / SR) { float v = A * (float) std::sin (ph); b.setSample (0, i, v); b.setSample (1, i, v); }
        e.process (b, p);
        for (int i = 0; i < BS; ++i) { float v = b.getSample (0, i); if (! std::isfinite (v)) bad = true; if (done >= 48000) out.push_back (v); }
    }
    out.resize (4800 * 10);
    const double f1 = dftMag (out, 1000), tot = rmsOf (out) * std::sqrt (2.0);
    double hi = 0; for (int h = 5; h <= 20; ++h) { double m = dftMag (out, 1000.0 * h); hi += m * m; }
    SineRes r; r.rmsDb = 20 * std::log10 (rmsOf (out) + 1e-9);
    r.thd = 100 * std::sqrt (std::max (0.0, tot * tot - f1 * f1)) / f1;
    r.h2 = 100 * dftMag (out, 2000) / f1; r.h3 = 100 * dftMag (out, 3000) / f1; r.hi = 100 * std::sqrt (hi) / f1;
    r.peak = 0; for (float v : out) r.peak = std::max (r.peak, (double) std::abs (v));
    if (bad) r.peak = 99;
    return r;
}

struct WideRes { double corr, sideMid, monoDb, rmsDb, bassCorr, crestDb, bassSideDb; };
// Sources : 0 bruit mono, 1 sinus 100 Hz, 2 sinus 2 kHz, 3 percussion, 4 nappe mono, 5 voix sèche (mono),
//           6 synthé stéréo (2 dents de scie désaccordées), 7 master hip-hop (kick+basse+caisse claire+charley+nappe stéréo)
static WideRes wideTest (Params p, int type)
{
    Engine e; e.prepare (SR, BS);
    unsigned s = 12345; float lp = 0, lp2 = 0, env = 0, kenv = 0, senv = 0, henv = 0, hp1 = 0; double ph = 0;
    std::vector<float> L, R; juce::AudioBuffer<float> b (2, BS); long n = 0;
    const double TP = 2 * 3.14159265358979;
    for (int k = 0; k < 600; ++k)
    {
        for (int i = 0; i < BS; ++i, ++n)
        {
            s = s * 1664525u + 1013904223u; float nz = ((s >> 8) / 8388608.0f - 1.0f); float vl = 0, vr = 0, v = 0; const double t = n / SR;
            if (type == 0) { lp += 0.25f * (nz - lp); lp2 += 0.05f * (lp - lp2); v = 0.18f * (lp + 2.0f * lp2); }
            else if (type == 1) v = 0.3f * (float) std::sin (TP * 100 * t);
            else if (type == 2) v = 0.3f * (float) std::sin (TP * 2000 * t);
            else if (type == 3) { if (n % 12000 == 0) env = 0.8f; env *= 0.9985f; v = env * nz * 0.6f; }
            else if (type == 4) v = 0.12f * (float) (std::sin (TP * 220 * t) + std::sin (TP * 277.2 * t) + std::sin (TP * 329.6 * t));
            else if (type == 5) { double f0 = 180.0 + 3.0 * std::sin (TP * 5 * t), x = 0; for (int h = 1; h <= 16; ++h) x += std::sin (TP * f0 * h * t) / h;
                                  hp1 += 0.3f * (nz - hp1); v = 0.12f * (float) x + 0.02f * (nz - hp1); }
            else if (type == 6) { double x1 = 0, x2 = 0; for (int h = 1; h <= 12; ++h) { x1 += std::sin (TP * 261.6 * 1.0006 * h * t) / h; x2 += std::sin (TP * 261.6 * 0.9994 * h * t + 0.7) / h; }
                                  vl = 0.14f * (float) x1; vr = 0.14f * (float) x2; }
            else { // master
                const double bt = std::fmod (t, 0.5);
                if (bt < 0.001) kenv = 1.0f; kenv *= 0.9996f; const float kick = 0.5f * kenv * (float) std::sin (TP * 55 * bt);
                const double st = std::fmod (t + 0.25, 0.5); if (st < 0.001) senv = 1.0f; senv *= 0.9993f; const float snare = 0.25f * senv * nz;
                const double ht = std::fmod (t, 0.125); if (ht < 0.0005) henv = 1.0f; henv *= 0.998f; hp1 += 0.6f * (nz - hp1); const float hat = 0.12f * henv * (nz - hp1);
                const float bass = 0.18f * (float) std::sin (TP * 45 * t) * (float) (std::fmod (t, 1.0) < 0.5);
                const float pad = 0.05f * (float) (std::sin (TP * 330 * t) + std::sin (TP * 415 * t + 1.0));
                const float pad2 = 0.05f * (float) (std::sin (TP * 332 * t) + std::sin (TP * 412 * t + 2.0));
                vl = kick + snare * 0.9f + hat + bass + pad; vr = kick + snare * 1.1f + hat * 0.8f + bass + pad2;
            }
            if (type < 6) { vl = vr = v; }
            b.setSample (0, i, vl); b.setSample (1, i, vr);
        }
        e.process (b, p);
        if (k >= 250) for (int i = 0; i < BS; ++i) { L.push_back (b.getSample (0, i)); R.push_back (b.getSample (1, i)); }
    }
    double ll = 0, rr = 0, lr = 0, mm = 0, ss = 0, pk = 0, bl = 0, br = 0, blr = 0, bs = 0, bm = 0; float f1 = 0, f2 = 0, f3 = 0, g1 = 0, g2 = 0, g3 = 0;
    const float ab = 1.0f - std::exp (-6.2831853f * 150.0f / (float) SR);
    for (size_t i = 0; i < L.size(); ++i)
    {
        ll += L[i] * L[i]; rr += R[i] * R[i]; lr += L[i] * R[i]; pk = std::max (pk, (double) std::max (std::abs (L[i]), std::abs (R[i])));
        double m = 0.5 * (L[i] + R[i]), sd = 0.5 * (L[i] - R[i]); mm += m * m; ss += sd * sd;
        f1 += ab * (L[i] - f1); f2 += ab * (f1 - f2); f3 += ab * (f2 - f3); g1 += ab * (R[i] - g1); g2 += ab * (g1 - g2); g3 += ab * (g2 - g3);
        bl += f3 * f3; br += g3 * g3; blr += f3 * g3; double bsd = 0.5 * (f3 - g3), bmd = 0.5 * (f3 + g3); bs += bsd * bsd; bm += bmd * bmd;
    }
    WideRes w; w.corr = lr / std::sqrt (ll * rr + 1e-12); w.sideMid = 10 * std::log10 ((ss + 1e-12) / (mm + 1e-12));
    w.monoDb = 10 * std::log10 (mm / L.size() + 1e-12); w.rmsDb = 10 * std::log10 ((ll + rr) / (2.0 * L.size()) + 1e-12);
    w.bassCorr = blr / std::sqrt (bl * br + 1e-12); w.bassSideDb = 10 * std::log10 ((bs + 1e-12) / (bm + 1e-12));
    w.crestDb = 20 * std::log10 (pk / std::sqrt ((ll + rr) / (2.0 * L.size())) + 1e-9);
    return w;
}

static double noiseRmsDb (Params p, float levelDb)
{
    Engine e; e.prepare (SR, BS);
    unsigned s = 777; float lp = 0, lp2 = 0; double sum = 0; long cnt = 0;
    juce::AudioBuffer<float> b (2, BS); const float A = std::pow (10.f, levelDb / 20.f);
    for (int k = 0; k < 300; ++k)
    {
        for (int i = 0; i < BS; ++i)
        { s = s * 1664525u + 1013904223u; float n = ((s >> 8) / 8388608.0f - 1.0f);
          lp += 0.3f * (n - lp); lp2 += 0.04f * (lp - lp2); float v = A * 2.2f * (0.6f * lp + 1.2f * lp2);
          b.setSample (0, i, v); b.setSample (1, i, v); }
        e.process (b, p);
        if (k >= 100) for (int i = 0; i < BS; ++i) { double v = b.getSample (0, i); sum += v * v; ++cnt; }
    }
    return 10 * std::log10 (sum / cnt + 1e-12);
}

int main (int argc, char** argv)
{
    if (argc > 1 && std::string (argv[1]) == "diag")
    {
        std::puts ("== DIAGNOSTIC WIDE (bruit mono, SILK) : copie doublée isolée vs mélange complet ==");
        for (float a : { 0.15f, 0.3f, 0.6f, 1.0f })
        {
            Params p; p.amount = a; p.character = 3; p.autoLink = false; p.wide = true;
            p.debugCopyOnly = true;  const auto c = wideTest (p, 0);
            p.debugCopyOnly = false; const auto m = wideTest (p, 0);
            std::printf ("  amount %.2f (g=%.2f) : copie seule side/mid %6.1f dB corr %.3f | melange side/mid %6.1f dB corr %.3f\n",
                         a, amountToGain (a), c.sideMid, c.corr, m.sideMid, m.corr);
        }
        return 0;
    }
    if (argc > 1 && std::string (argv[1]) == "loud")
    {
        const char* nm[] = { "SOFT", "TONE", "ROUND", "SILK" };
        for (float lv : { -24.f, -18.f, -12.f })
        { std::printf ("== gain de loudness (bruit rose-ish, rms entrée ~%.0f dB) : delta dB vs amount 0\n", lv);
          for (int ch = 0; ch < 4; ++ch)
          { Params p; p.character = ch; p.autoLink = (argc > 2); p.amount = 0; const double ref = noiseRmsDb (p, lv);
            std::printf ("  %-5s", nm[ch]);
            for (float a = 0.1f; a < 1.01f; a += 0.1f) { p.amount = a; std::printf (" %5.1f", noiseRmsDb (p, lv) - ref); }
            std::printf ("\n"); } }
        return 0;
    }
    bool ok = true;
    const char* names[] = { "SOFT", "TONE", "ROUND", "SILK" };
    std::puts ("== Sinus 1 kHz : niveau / THD+N / H2 / H3 / harmoniques>=H5 (%), pic ==");
    for (float inDb : { -18.f, -12.f, -6.f })
    for (int ch : { 0, 3 })
    {
        std::printf ("-- entrée %.0f dBFS, %s, AUTO off, Output 0 dB\n", inDb, names[ch]);
        for (float amt : { 0.f, 0.25f, 0.5f, 0.75f, 0.9f, 1.f })
        {
            Params p; p.amount = amt; p.character = ch; p.tone = 1; p.autoLink = false;
            auto r = sineTest (inDb, p);
            std::printf ("  amt %.2f  out %6.1f dBrms  THD+N %6.2f  H2 %5.2f  H3 %5.2f  H5+ %5.2f  pic %.3f\n", amt, r.rmsDb, r.thd, r.h2, r.h3, r.hi, r.peak);
            if (r.peak > 1.0) ok = false;
            if (amt == 0.f && r.thd > 1.0) { std::puts ("   !! amount 0 non transparent"); ok = false; }
        }
    }
    std::puts ("== WIDE : amount 0.3 puis 0.6 (SILK, AUTO LINK off) : corr, side/mid, bass corr, delta mono, delta niveau, delta crest ==");
    const char* sig[] = { "bruit", "sin100", "sin2k", "perc", "nappe", "voix", "synthe", "master" };
    for (float amt : { 0.3f, 0.6f })
    for (int ty = 0; ty < 8; ++ty)
    {
        Params p; p.amount = amt; p.character = 3; p.autoLink = false; p.wide = false;
        const auto off = wideTest (p, ty); p.wide = true;
        const auto on = wideTest (p, ty);
        std::printf ("  a%.1f %-7s corr %.2f -> %.2f | side/mid %6.1f -> %6.1f dB | basscorr %.3f | mono %+.2f dB | niveau %+.2f dB | crest %+.2f dB\n",
                     amt, sig[ty], off.corr, on.corr, off.sideMid, on.sideMid, on.bassCorr, on.monoDb - off.monoDb, on.rmsDb - off.rmsDb, on.crestDb - off.crestDb);
    }
    std::puts (ok ? "ALL OK" : "FAILED");
    return ok ? 0 : 1;
}
