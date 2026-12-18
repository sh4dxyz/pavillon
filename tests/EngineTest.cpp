#include "Engine.h"
#include <cstdio>
#include <vector>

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

struct WideRes { double corr, sideMid, monoDb, rmsDb; };
static WideRes wideTest (Params p)
{
    Engine e; e.prepare (SR, BS);
    unsigned s = 12345; float lp = 0, lp2 = 0;
    std::vector<float> L, R; juce::AudioBuffer<float> b (2, BS);
    for (int k = 0; k < 400; ++k)
    {
        for (int i = 0; i < BS; ++i)
        { s = s * 1664525u + 1013904223u; float n = ((s >> 8) / 8388608.0f - 1.0f);
          lp += 0.25f * (n - lp); lp2 += 0.05f * (lp - lp2); float v = 0.18f * (lp + 2.0f * lp2);   // bruit mono large bande
          b.setSample (0, i, v); b.setSample (1, i, v); }
        e.process (b, p);
        if (k >= 100) for (int i = 0; i < BS; ++i) { L.push_back (b.getSample (0, i)); R.push_back (b.getSample (1, i)); }
    }
    double ll = 0, rr = 0, lr = 0, mm = 0, ss = 0;
    for (size_t i = 0; i < L.size(); ++i) { ll += L[i] * L[i]; rr += R[i] * R[i]; lr += L[i] * R[i];
        double m = 0.5 * (L[i] + R[i]), sd = 0.5 * (L[i] - R[i]); mm += m * m; ss += sd * sd; }
    WideRes w; w.corr = lr / std::sqrt (ll * rr + 1e-12); w.sideMid = 10 * std::log10 ((ss + 1e-12) / (mm + 1e-12));
    w.monoDb = 10 * std::log10 (mm / L.size() + 1e-12); w.rmsDb = 10 * std::log10 ((ll + rr) / (2.0 * L.size()) + 1e-12);
    return w;
}

int main()
{
    bool ok = true;
    const char* names[] = { "SOFT", "TONE", "ROUND", "SILK" };
    std::puts ("== Sinus 1 kHz : niveau / THD+N / H2 / H3 / harmoniques>=H5 (%), pic ==");
    for (float inDb : { -18.f, -12.f, -6.f })
    for (int ch : { 0, 3 })
    {
        std::printf ("-- entrée %.0f dBFS, %s, AUTO off, Output 0 dB\n", inDb, names[ch]);
        for (float amt : { 0.f, 0.25f, 0.5f, 0.75f, 0.9f, 1.f })
        {
            Params p; p.amount = amt; p.character = ch; p.tone = 1; p.autoGain = false;
            auto r = sineTest (inDb, p);
            std::printf ("  amt %.2f  out %6.1f dBrms  THD+N %6.2f  H2 %5.2f  H3 %5.2f  H5+ %5.2f  pic %.3f\n", amt, r.rmsDb, r.thd, r.h2, r.h3, r.hi, r.peak);
            if (r.peak > 1.0) ok = false;
            if (amt == 0.f && r.thd > 1.0) { std::puts ("   !! amount 0 non transparent"); ok = false; }
        }
    }
    std::puts ("== WIDE (bruit mono, amount 0.6, SILK) ==");
    Params p; p.amount = 0.6f; p.character = 3; p.autoGain = false;
    p.wide = false; auto w0 = wideTest (p); p.wide = true; auto w1 = wideTest (p);
    std::printf ("  WIDE off: corr L/R %.3f  side/mid %.1f dB  mono %.1f dB  total %.1f dB\n", w0.corr, w0.sideMid, w0.monoDb, w0.rmsDb);
    std::printf ("  WIDE on : corr L/R %.3f  side/mid %.1f dB  mono %.1f dB  total %.1f dB\n", w1.corr, w1.sideMid, w1.monoDb, w1.rmsDb);
    std::printf ("  perte mono (on-off): %.2f dB\n", w1.monoDb - w0.monoDb);
    std::puts (ok ? "ALL OK" : "FAILED");
    return ok ? 0 : 1;
}
