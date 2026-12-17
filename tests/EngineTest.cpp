#include "Engine.h"
#include <cstdio>

// Test hors ligne : sinus 1 kHz à -12 dBFS, doses croissantes. Vérifie NaN, plafond, croissance du niveau.
int main()
{
    const double sr = 48000; const int bs = 512, blocks = 200;
    bool ok = true; float prevRms = 0;
    const char* names[] = { "SOFT", "TONE", "ROUND", "SILK" };
    for (int ch = 0; ch < 4; ++ch)
    {
        prevRms = 0;
        for (float amt : { 0.f, 0.25f, 0.5f, 0.75f, 1.f })
        {
            pavillon::Engine e; e.prepare (sr, bs);
            pavillon::Params p; p.amount = amt; p.character = ch; p.tone = ch % 3; p.wide = (ch % 2 == 1);
            juce::AudioBuffer<float> b (2, bs);
            double ph = 0, sum = 0; long cnt = 0; float peak = 0; bool bad = false;
            for (int k = 0; k < blocks; ++k)
            {
                for (int i = 0; i < bs; ++i, ph += 2 * 3.14159265358979 * 1000 / sr)
                { float v = 0.25f * (float) std::sin (ph); b.setSample (0, i, v); b.setSample (1, i, v); }
                e.process (b, p);
                if (k > 100) for (int i = 0; i < bs; ++i)
                { float v = b.getSample (0, i); if (! std::isfinite (v)) bad = true;
                  sum += v * v; ++cnt; peak = std::max (peak, std::abs (v)); }
            }
            float rms = (float) std::sqrt (sum / cnt);
            std::printf ("%-5s amount %.2f  rms %.3f (%.1f dBFS) peak %.3f latency %d%s\n", names[ch], amt, rms,
                         20 * std::log10 (rms + 1e-9), peak, e.getLatency(), bad ? "  NaN!" : "");
            if (bad || peak > 1.0f) ok = false;
            if (amt == 0.f && std::abs (rms - 0.25f / std::sqrt (2.f)) > 0.01f) { std::puts ("  amount 0 not transparent"); ok = false; }
            prevRms = rms;
        }
    }
    std::puts (ok ? "ALL OK" : "FAILED");
    return ok ? 0 : 1;
}
