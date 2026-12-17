#include "Engine.h"

namespace pavillon
{
static inline float lerpf (float a, float b, float t) { return a + (b - a) * t; }
static inline float shape (float u, float bias, float tb, float invSlope)
{
    return (std::tanh (u + bias) - tb) * invSlope;      // légère asymétrie -> harmoniques paires
}
static inline float softClip (float x, float t0)
{
    const float ax = std::abs (x);
    if (ax <= t0) return x;
    const float r = 1.0f - t0;
    return std::copysign (t0 + r * std::tanh ((ax - t0) / r), x);
}

Engine::CharCfg Engine::configFor (int c)
{
    switch (c)
    {
        case Soft:  return { 0.45f, 0.55f, 0.00f, 0.10f, 12.f, 140.f };
        case Tone:  return { 0.50f, 0.85f, 0.70f, 0.10f, 10.f, 120.f };
        case Round: return { 0.50f, 0.75f, 0.00f, 1.00f,  6.f, 100.f };
        default:    return { 0.60f, 0.65f, 0.35f, 0.45f,  9.f, 160.f };   // Silk
    }
}

void Engine::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate; osr = sr * 2.0;
    oversampler.initProcessing ((size_t) maxBlock);
    latency = (int) std::round (oversampler.getLatencyInSamples());
    mixBuf.setSize (3, maxBlock);

    const float fcL[4] = { 200.f, 700.f, 2200.f, 6500.f };
    const float fcR[4] = { 320.f, 1100.f, 3400.f, 9500.f };
    for (int i = 0; i < 4; ++i)
    {
        auto coef = [this] (float fc) { const float t = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);
                                         return (1.0f - t) / (1.0f + t); };
        apL[0][i].a = coef (fcL[i]);
        apL[1][i].a = coef (fcR[i]);
    }
    auto op = [this] (float fc) { return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) osr); };
    for (int c = 0; c < maxCh; ++c)
    {
        lpLow[c].a = op (250.f); lpMidLo[c].a = op (500.f);
        lpMidHi[c].a = op (3000.f); lpHigh[c].a = op (3000.f);
    }
    dcR = 1.0f - juce::MathConstants<float>::twoPi * 12.0f / (float) osr;
    aFast = 1.0f - std::exp (-1.0f / (0.0004f * (float) osr));
    aSlow = 1.0f - std::exp (-1.0f / (0.015f * (float) osr));
    aTr   = 1.0f - std::exp (-1.0f / (0.0002f * (float) osr));

    gSmooth.reset (sr, 0.03); outSmooth.reset (sr, 0.03);
    gSmooth.setCurrentAndTargetValue (0.f); outSmooth.setCurrentAndTargetValue (1.f);
    reset();
}

void Engine::reset()
{
    oversampler.reset();
    for (auto& ch : apL) for (auto& a : ch) a.z = 0;
    for (int c = 0; c < maxCh; ++c)
    { lpLow[c].z = lpMidLo[c].z = lpMidHi[c].z = lpHigh[c].z = 0; dcX[c] = dcY[c] = 0; }
    env = grDb = fast = slow = 0; trGain = 1; wideMix = 0;
    cur = configFor (Silk); curAct = 0;
}

void Engine::process (juce::AudioBuffer<float>& buffer, const Params& p)
{
    const int total = buffer.getNumSamples();
    const int nch = juce::jmin (maxCh, buffer.getNumChannels());
    if (nch == 0) return;
    const int maxBlock = mixBuf.getNumSamples();

    // ---- cibles (par bloc) ----
    const float a = juce::jlimit (0.f, 1.f, p.amount);
    gSmooth.setTargetValue (a + a * a * a);                 // 0..2 : +6 dB max pour le doublage, + poussée
    const float gT = a + a * a * a;
    outSmooth.setTargetValue (juce::Decibels::decibelsToGain (p.outputDb) * (p.autoGain ? 1.0f / (1.0f + 0.3f * gT) : 1.0f));
    const float actT = juce::jmin (1.0f, a * 3.0f);
    const float wideT = (p.wide && nch > 1) ? 0.5f : 0.0f;

    const CharCfg t = configFor (p.character);
    float bwT[3] = { 0, 0, 0 };
    if (p.character == Tone) bwT[juce::jlimit (0, 2, p.tone)] = 1.0f;
    else if (p.character == Silk) { bwT[0] = 0.55f; bwT[1] = 0.7f; bwT[2] = 0.55f; }

    const float thr = -6.0f, knee = 3.0f;   // seuil Vari-Mu (dBFS), niveau interne après doublage

    for (int off = 0; off < total; off += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - off);

        // interpolation douce du caractère entre blocs
        const float sm = 0.25f;
        cur.k = lerpf (cur.k, t.k, sm); cur.sat = lerpf (cur.sat, t.sat, sm);
        cur.toneAmt = lerpf (cur.toneAmt, t.toneAmt, sm); cur.round = lerpf (cur.round, t.round, sm);
        cur.attackMs = lerpf (cur.attackMs, t.attackMs, sm); cur.releaseMs = lerpf (cur.releaseMs, t.releaseMs, sm);
        curAct = lerpf (curAct, actT, 0.5f);
        for (int i = 0; i < 3; ++i) bw[i] = lerpf (bw[i], bwT[i], sm);
        const float aEnvA = 1.0f - std::exp (-1.0f / (cur.attackMs * 0.001f * (float) osr));
        const float aEnvR = 1.0f - std::exp (-1.0f / (cur.releaseMs * 0.001f * (float) osr));

        // ---- 1. signal doublé (+WIDE) et dosage ----
        float* g = mixBuf.getWritePointer (2);
        for (int i = 0; i < n; ++i) g[i] = gSmooth.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            const float* in = buffer.getReadPointer (c) + off;
            float* m = mixBuf.getWritePointer (c);
            float wm = wideMix;
            for (int i = 0; i < n; ++i)
            {
                wm += 0.002f * (wideT - wm);
                float y = in[i];
                for (auto& ap : apL[c]) y = ap.tick (y);
                const float copy = lerpf (in[i], y, wm * 2.0f);       // WIDE : déphasage dépendant de la fréquence
                m[i] = in[i] + g[i] * copy;
            }
            if (c == nch - 1) wideMix = wm;
        }
        if (nch == 1) mixBuf.copyFrom (1, 0, mixBuf, 0, 0, n);

        // ---- 2. étages non linéaires en 2x ----
        juce::dsp::AudioBlock<float> blk (mixBuf);
        auto sub = blk.getSubsetChannelBlock (0, (size_t) nch).getSubBlock (0, (size_t) n);
        auto up = oversampler.processSamplesUp (sub);
        const int N = (int) up.getNumSamples();
        float* d0 = up.getChannelPointer (0);
        float* d1 = nch > 1 ? up.getChannelPointer (1) : nullptr;

        const float bias = 0.12f, tb = std::tanh (bias), invSlope = 1.0f / (1.0f - tb * tb);
        const float cg = 1.0f + 2.0f * a * a * a;
        const float t0 = 1.0f - curAct * (0.2f + 0.45f * a * a);
        const float hm = juce::jlimit (0.f, 1.f, (a - 0.55f) / 0.45f);
        const float hardLim = 1.0f - 0.25f * hm * hm * (3.f - 2.f * hm);
        float blkSat = 0, blkGR = 0;

        for (int j = 0; j < N; ++j)
        {
            float x[2] = { d0[j], d1 ? d1[j] : d0[j] };

            // Vari-Mu : ratio qui augmente progressivement avec le dépassement
            const float pk = juce::jmax (std::abs (x[0]), std::abs (x[1]));
            env += (pk > env ? aEnvA : aEnvR) * (pk - env);
            const float lvl = juce::Decibels::gainToDecibels (env, -100.0f);
            const float over = knee * std::log1p (std::exp (juce::jlimit (-30.f, 30.f, (lvl - thr) / knee)));
            const float ratio = 1.0f + cur.k * curAct * over;
            grDb = over * (1.0f - 1.0f / ratio);
            const float gain = juce::Decibels::decibelsToGain (-grDb);
            x[0] *= gain; x[1] *= gain;
            blkGR = juce::jmax (blkGR, grDb);

            // saturation harmonique progressive (démarre ~ -12 dB, pleine vers 0 dB)
            float s = juce::jlimit (0.f, 1.f, (lvl + 12.0f) / 12.0f);
            s = s * s * (3.0f - 2.0f * s);
            const float satMix = cur.sat * curAct * (0.15f + 0.85f * s);
            const float drive = 1.0f + 3.0f * s;
            blkSat = juce::jmax (blkSat, satMix / juce::jmax (0.01f, cur.sat));
            for (int c = 0; c < nch; ++c)
            {
                const float lo = lpLow[c].lp (x[c]);
                const float mid = lpMidHi[c].lp (x[c]) - lpMidLo[c].lp (x[c]);
                const float hi = x[c] - lpHigh[c].lp (x[c]);
                const float band = bw[0] * lo + bw[1] * mid + bw[2] * hi;
                const float xs = (1.0f - cur.toneAmt) * x[c] + cur.toneAmt * band * 1.6f;
                const float h = shape (drive * xs, bias, tb, invSlope) / drive - xs;
                x[c] += satMix * h;
            }

            // ROUND : arrondit les transitoires
            const float pk2 = juce::jmax (std::abs (x[0]), std::abs (x[1]));
            fast += aFast * (pk2 - fast); slow += aSlow * (pk2 - slow);
            const float tr = juce::jmax (0.f, fast - slow) / (slow + 1.0e-3f);
            trGain += aTr * (1.0f / (1.0f + cur.round * curAct * 2.5f * tr) - trGain);
            x[0] *= trGain; x[1] *= trGain;

            // SOFT CLIPPER -> HARD CLIPPER, puis blocage DC
            for (int c = 0; c < nch; ++c)
            {
                float y = softClip (x[c] * cg, t0);
                y = juce::jlimit (-hardLim, hardLim, y);
                const float o = y - dcX[c] + dcR * dcY[c];
                dcX[c] = y; dcY[c] = o;
                (c == 0 ? d0 : d1)[j] = o;
            }
        }
        oversampler.processSamplesDown (sub);

        // ---- 3. sortie : niveau + compensation, plafond ----
        float peak = 0;
        for (int i = 0; i < n; ++i)
        {
            const float o = outSmooth.getNextValue();
            for (int c = 0; c < nch; ++c)
            {
                const float y = juce::jlimit (-0.999f, 0.999f, mixBuf.getSample (c, i) * o);
                buffer.setSample (c, off + i, y);
                peak = juce::jmax (peak, std::abs (y));
            }
        }
        meterPeak.store (peak); meterSat.store (blkSat); meterGR.store (blkGR);
    }
}
}
