#include "Engine.h"

namespace pavillon
{
static inline float lerpf (float a, float b, float t) { return a + (b - a) * t; }
static inline float shape (float u, float bias, float tb, float invSlope)
{
    return (std::tanh (u + bias) - tb) * invSlope;      // légère asymétrie -> harmoniques paires (plus douces)
}
static inline float softClip (float x, float t0)
{
    const float ax = std::abs (x);
    if (ax <= t0) return x;
    const float r = 1.0f - t0;
    return std::copysign (t0 + r * std::tanh ((ax - t0) / r), x);
}
// courbe du potentiomètre : progression douce, grande finesse au milieu, plafond réduit (~ +6 dB)
float amountToGain (float a) { return 1.05f * std::pow (juce::jlimit (0.f, 1.f, a), 1.8f); }

// Compensation non linéaire (mesurée sur bruit large bande : le traitement monte de ~+11 dB à fond) :
// courbe en puissance 1,7, légèrement sous-compensée au maximum pour garder l'intérêt du traitement.
float autoLinkDb (float a) { return -11.2f * std::pow (juce::jlimit (0.f, 1.f, a), 1.7f); }

// Affinage interne (non affiché) : chaque caractère gagne un peu différemment en loudness (mesuré sur bruit),
// on corrige l'écart pour que AUTO LINK garde un volume perçu stable quel que soit le caractère.
static float charTrimDb (int ch, float a)
{
    static const float soft[11] = { 0, 0.2f, 0.4f, 0.6f, 0.6f, 0.5f, 0.4f, 0.1f, -0.2f, -0.4f, -0.6f };
    static const float rnd[11]  = { 0, 1.0f, 1.9f, 2.5f, 2.7f, 2.6f, 2.5f, 2.2f, 1.9f, 1.7f, 1.4f };
    static const float silk[11] = { 0, 0.5f, 1.0f, 1.5f, 1.6f, 1.5f, 1.3f, 1.1f, 0.8f, 0.5f, 0.3f };
    const float* t = ch == Round ? rnd : ch == Silk ? silk : soft;
    const float x = juce::jlimit (0.f, 1.f, a) * 10.0f; const int i = juce::jmin (9, (int) x);
    return t[i] + (t[i + 1] - t[i]) * (x - (float) i);
}

Engine::CharCfg Engine::configFor (int c)
{
    //                k     sat   tone  round  atk  rel
    switch (c)
    {
        case Soft:  return { 0.30f, 0.38f, 0.00f, 0.10f, 14.f, 150.f };
        case Tone:  return { 0.34f, 0.55f, 0.65f, 0.10f, 12.f, 130.f };
        case Round: return { 0.34f, 0.48f, 0.00f, 0.90f,  7.f, 110.f };
        default:    return { 0.40f, 0.42f, 0.30f, 0.40f, 10.f, 170.f };   // Silk
    }
}

void Engine::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate; osr = sr * 4.0;
    oversampler.initProcessing ((size_t) maxBlock);
    latency = (int) std::round (oversampler.getLatencyInSamples());
    mixBuf.setSize (3, maxBlock);

    dHp.a = dHp2.a = sHp.a = sHp2.a = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 250.0f / (float) sr);
    {
        const float fa[nAp] = { 230.f, 540.f, 1150.f, 2500.f, 5200.f, 9800.f }, fb[nAp] = { 310.f, 720.f, 1600.f, 3400.f, 7000.f, 12500.f };
        auto coef = [this] (float f) { const float t = std::tan (juce::MathConstants<float>::pi * juce::jmin (f, 0.45f * (float) sr) / (float) sr);
                                        return (1.0f - t) / (1.0f + t); };
        for (int i = 0; i < nAp; ++i) { apA[i].a = coef (fa[i]); apB[i].a = coef (fb[i]); }
        mdLen = (int) (0.040 * sr) + 4; mdBuf.assign ((size_t) mdLen, 0.0f); mdPos = 0;
        mdA = juce::jmax (1, (int) (0.0006 * sr)); mdB = juce::jmax (2, (int) (0.0013 * sr));   // 0,6 ms / 1,3 ms
    }
    psW = juce::jmax (16, (int) (0.050 * sr));                      // fenêtre de 50 ms (2 têtes, fondu sin²/cos²)
    psLen = 2 * psW + 16; psBuf.assign ((size_t) psLen, 0.0f); psPos = 0;
    room.prepare (sr);

    auto op = [this] (float fc_) { return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc_ / (float) osr); };
    for (int c = 0; c < maxCh; ++c)
    {
        lpLow[c].a = op (250.f); lpMidLo[c].a = op (500.f);
        lpMidHi[c].a = op (3000.f); lpHigh[c].a = op (3000.f);
    }
    dcR = 1.0f - juce::MathConstants<float>::twoPi * 12.0f / (float) osr;
    auto tc = [this] (float ms) { return 1.0f - std::exp (-1.0f / (ms * 0.001f * (float) osr)); };
    aFastA = tc (0.1f); aFastR = tc (3.0f); aSlowA = tc (5.0f); aSlowR = tc (40.0f);
    aTr   = 1.0f - std::exp (-1.0f / (0.0002f * (float) osr));

    gSmooth.reset (sr, 0.04); outSmooth.reset (sr, 0.03);
    gSmooth.setCurrentAndTargetValue (0.f); outSmooth.setCurrentAndTargetValue (1.f);
    reset();
}

void Engine::reset()
{
    oversampler.reset();
    dHp.z = dHp2.z = sHp.z = sHp2.z = 0; std::fill (psBuf.begin(), psBuf.end(), 0.0f); psPos = 0; room.reset();
    for (auto& x : apA) x.z = 0; for (auto& x : apB) x.z = 0; std::fill (mdBuf.begin(), mdBuf.end(), 0.0f); mdPos = 0;
    for (int c = 0; c < maxCh; ++c)
    { lpLow[c].z = lpMidLo[c].z = lpMidHi[c].z = lpHigh[c].z = hLp[c].z = 0; dcX[c] = dcY[c] = 0; }
    env = grDb = fast = slow = 0; trGain = 1; wideMix = 0; wideComp = 1;
    cur = configFor (Silk); curAct = 0;
}

// tête de pitch shifter : deux lectures (en quinconce) d'une ligne à retard dont le retard dérive => rapport de hauteur
float Engine::shiftTap (int k)
{
    auto read = [this] (float d)
    {
        const float pos = (float) psPos - d;
        const int i1 = ((int) std::floor (pos) % psLen + psLen) % psLen;
        const float f = pos - std::floor (pos);
        const float ym1 = psBuf[(size_t) ((i1 - 1 + psLen) % psLen)], y0 = psBuf[(size_t) i1],
                    y1 = psBuf[(size_t) ((i1 + 1) % psLen)], y2 = psBuf[(size_t) ((i1 + 2) % psLen)];
        const float c1 = 0.5f * (y1 - ym1), c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    };
    float p = psPhase[k]; const float p2 = p + 0.5f - std::floor (p + 0.5f);
    const float w1 = std::sin (juce::MathConstants<float>::pi * p), w2 = std::sin (juce::MathConstants<float>::pi * p2);
    const float out = w1 * w1 * read (p * (float) psW + 2.0f) + w2 * w2 * read (p2 * (float) psW + 2.0f);
    p += psInc[k]; psPhase[k] = p - std::floor (p);
    return out;
}

void Engine::process (juce::AudioBuffer<float>& buffer, const Params& p)
{
    const int total = buffer.getNumSamples();
    const int nch = juce::jmin (maxCh, buffer.getNumChannels());
    if (nch == 0) return;
    const int maxBlock = mixBuf.getNumSamples();

    // ---- cibles (par bloc) ----
    const float a = juce::jlimit (0.f, 1.f, p.amount);
    const float gT = amountToGain (a);
    gSmooth.setTargetValue (gT);
    const float kD = 1.1f * p.width;                                   // A. niveau du side détuné
    const float kF = 1.0f * p.width;                                   // B. niveau du side diffusé
    const bool legacy = p.wideAlgo == WLegacy;
    const float cents = legacy ? 5.0f + 4.0f * p.width : p.detuneCents;
    const float spaceG = 1.6f * p.space;                               // C. early reflections + room
    const float rUp = std::pow (2.0f, cents / 1200.0f), rDn = std::pow (2.0f, -cents / 1200.0f);
    psInc[0] = (1.0f - rUp) / (float) psW; psInc[1] = (1.0f - rDn) / (float) psW;
    // l'overlay spatial ne dépend PAS du gain de doublage g : sinon WIDE serait dilué quand AMOUNT est modéré
    const float wideAct = legacy ? std::pow (juce::jmin (1.0f, a * 4.0f), 1.5f) : 1.0f;
    {   const float lc = juce::jlimit (20.0f, 1000.0f, p.lowCutHz);
        const float ac = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * lc / (float) sr);
        dHp.a = dHp2.a = sHp.a = sHp2.a = ac; }
    const int haasN = juce::jlimit (1, mdLen - 2, (int) (p.haasMs * 0.001f * (float) sr));
    const float stz = juce::jlimit (0.f, 1.f, p.stereoize), boost = juce::jlimit (0.f, 2.f, p.wideBoost);
    outSmooth.setTargetValue (juce::Decibels::decibelsToGain (p.autoLink ? autoLinkDb (a) + charTrimDb (p.character, a) : p.outputDb));
    const float actT = juce::jmin (1.0f, a * 3.0f);
    const float wideT = (p.wide && nch > 1) ? 1.0f : 0.0f;

    const CharCfg t = configFor (p.character);
    float bwT[3] = { 0, 0, 0 };
    if (p.character == Tone) bwT[juce::jlimit (0, 2, p.tone)] = 1.0f;
    else if (p.character == Silk) { bwT[0] = 0.5f; bwT[1] = 0.6f; bwT[2] = 0.4f; }

    const float thr = -9.0f, kneeW = 10.0f;   // seuil Vari-Mu (dBFS, niveau interne après doublage), genou doux de 10 dB

    for (int off = 0; off < total; off += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - off);

        const float sm = 0.25f;
        cur.k = lerpf (cur.k, t.k, sm); cur.sat = lerpf (cur.sat, t.sat, sm);
        cur.toneAmt = lerpf (cur.toneAmt, t.toneAmt, sm); cur.round = lerpf (cur.round, t.round, sm);
        cur.attackMs = lerpf (cur.attackMs, t.attackMs, sm); cur.releaseMs = lerpf (cur.releaseMs, t.releaseMs, sm);
        curAct = lerpf (curAct, actT, 0.5f);
        for (int i = 0; i < 3; ++i) bw[i] = lerpf (bw[i], bwT[i], sm);
        const float aEnvA = 1.0f - std::exp (-1.0f / (cur.attackMs * 0.001f * (float) osr));
        const float aEnvR = 1.0f - std::exp (-1.0f / (cur.releaseMs * 0.001f * (float) osr));
        const float hFc = lerpf (6500.f, 12000.f, bw[2]);
        const float aH = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hFc / (float) osr);
        for (auto& f : hLp) f.a = aH;

        // ---- 1. signal doublé (+WIDE mid/side) et dosage ----
        float* g = mixBuf.getWritePointer (2);
        for (int i = 0; i < n; ++i) g[i] = gSmooth.getNextValue();
        const float* inL = buffer.getReadPointer (0) + off;
        const float* inR = nch > 1 ? buffer.getReadPointer (1) + off : inL;
        float* mL = mixBuf.getWritePointer (0);
        float* mR = mixBuf.getWritePointer (1);
        float wm = wideMix; double eNo = 0, eWith = 0;
        for (int i = 0; i < n; ++i)
        {
            const float l = inL[i], r = inR[i];
            wm += 0.002f * (wideT - wm);
            float oL = 0, oR = 0;                                              // overlay spatial (side-only + room)
            if (nch > 1)
            {
                const float M = 0.5f * (l + r);
                const float h1 = M - dHp.lp (M);
                const float Mh = h1 - dHp2.lp (h1);                             // médiums/aigus du mid (passe-haut 2 pôles)
                const float gg = 1.0f + g[i];
                const float S = 0.5f * gg * (l - r);
                const float s1 = S - sHp.lp (S);
                const float Sh = s1 - sHp2.lp (s1);                             // side passe-haut : les basses restent stables
                psBuf[(size_t) psPos] = Mh; psPos = (psPos + 1) % psLen;
                mdBuf[(size_t) mdPos] = Mh;
                const int al = p.wideAlgo;
                float side = boost * Sh, rl = 0, rr = 0;                         // width : side*(1+boost) au-dessus de lowCut
                if (al == WDetune || al == WLegacy)
                {
                    const float det = 0.5f * (shiftTap (0) - shiftTap (1));
                    side += (legacy ? kD : 1.1f * stz) * det;
                }
                if (al == WDecorr || al == WLegacy || al == WImager)
                {
                    float dl = mdBuf[(size_t) ((mdPos - mdA + mdLen) % mdLen)], dr = mdBuf[(size_t) ((mdPos - mdB + mdLen) % mdLen)];
                    for (auto& ap : apA) dl = ap.tick (dl);
                    for (auto& ap : apB) dr = ap.tick (dr);
                    side += (legacy ? kF : stz) * 0.5f * (dl - dr);
                }
                if (al == WHaas) side += stz * mdBuf[(size_t) ((mdPos - haasN + mdLen) % mdLen)];
                if (al == WRoom || al == WLegacy)
                {
                    float xl, xr; room.process (Mh, xl, xr);
                    const float sg = legacy ? spaceG : 1.6f * stz;
                    rl = sg * xl; rr = sg * xr;
                }
                mdPos = (mdPos + 1) % mdLen;
                const float k = wm * wideAct;
                oL = k * (side + rl); oR = k * (-side + rr);
            }
            if (p.debugCopyOnly) { mL[i] = l + oL; if (nch > 1) mR[i] = r + oR; continue; }
            mL[i] = l + g[i] * l + oL;
            if (nch > 1) mR[i] = r + g[i] * r + oR;
            { const float a0 = (1.0f + g[i]) * l, b0 = (1.0f + g[i]) * r;   // énergie sans / avec l'overlay WIDE
              eNo += (double) a0 * a0 + (double) b0 * b0; eWith += (double) mL[i] * mL[i] + (double) (nch > 1 ? mR[i] : 0.f) * (nch > 1 ? mR[i] : 0.f); }
        }
        {   // niveau compensé : WIDE ne doit pas simplement rendre le signal plus fort (A/B honnête)
            const float ratio = juce::jmin (1.0f, (float) std::sqrt ((eNo + 1e-9) / (eWith + 1e-9)));
            const float target = lerpf (1.0f, std::pow (juce::jmax (0.5f, ratio), 0.75f), juce::jlimit (0.f, 1.f, wm));   // compensation partielle : compromis niveau / compatibilité mono
            wideComp += 0.2f * (target - wideComp);
        }
        wideMix = wm;
        if (nch == 1) mixBuf.copyFrom (1, 0, mixBuf, 0, 0, n);

        // ---- 2. étages non linéaires en 4x ----
        juce::dsp::AudioBlock<float> blk (mixBuf);
        auto sub = blk.getSubsetChannelBlock (0, (size_t) nch).getSubBlock (0, (size_t) n);
        auto up = oversampler.processSamplesUp (sub);
        const int N = (int) up.getNumSamples();
        float* d0 = up.getChannelPointer (0);
        float* d1 = nch > 1 ? up.getChannelPointer (1) : nullptr;

        const float bias = 0.10f, tb = std::tanh (bias), invSlope = 1.0f / (1.0f - tb * tb);
        const float cg = 1.0f + 1.0f * a * a * a;
        const float t0 = 1.0f - curAct * (0.08f + 0.58f * std::pow (a, 3.0f));
        const float hm = juce::jlimit (0.f, 1.f, (a - 0.7f) / 0.3f);
        const float hardLim = 1.0f - 0.3f * hm * hm * (3.f - 2.f * hm);
        float blkSat = 0, blkGR = 0;

        for (int j = 0; j < N; ++j)
        {
            float x[2] = { d0[j], d1 ? d1[j] : d0[j] };

            // Vari-Mu : genou doux quadratique, ratio qui augmente avec le dépassement
            const float pk = juce::jmax (std::abs (x[0]), std::abs (x[1]));
            env += (pk > env ? aEnvA : aEnvR) * (pk - env);
            const float lvl = juce::Decibels::gainToDecibels (env, -100.0f);
            const float xo = lvl - thr;
            const float over = xo <= -0.5f * kneeW ? 0.0f
                             : xo >= 0.5f * kneeW ? xo
                             : (xo + 0.5f * kneeW) * (xo + 0.5f * kneeW) / (2.0f * kneeW);
            const float ratio = 1.0f + cur.k * curAct * over;
            grDb = over * (1.0f - 1.0f / ratio);
            const float gain = juce::Decibels::decibelsToGain (-grDb * 0.55f);   // makeup partiel : la compression gagne en densité/loudness
            x[0] *= gain; x[1] *= gain;
            blkGR = juce::jmax (blkGR, grDb);

            // saturation harmonique progressive (commence très bas et très doucement, s^1.6)
            float s = juce::jlimit (0.f, 1.f, (lvl + 16.0f) / 16.0f);
            s = std::pow (s * s * (3.0f - 2.0f * s), 1.6f);
            const float satMix = cur.sat * curAct * s;
            const float drive = 1.0f + 1.6f * s;           // drive interne borné
            blkSat = juce::jmax (blkSat, s * curAct);
            for (int c = 0; c < nch; ++c)
            {
                const float lo = lpLow[c].lp (x[c]);
                const float mid = lpMidHi[c].lp (x[c]) - lpMidLo[c].lp (x[c]);
                const float hi = x[c] - lpHigh[c].lp (x[c]);
                const float band = bw[0] * lo + bw[1] * mid + bw[2] * hi;
                const float xs = (1.0f - cur.toneAmt) * x[c] + cur.toneAmt * band * 1.3f;
                float h = shape (drive * xs, bias, tb, invSlope) / drive - xs;
                h = hLp[c].lp (h);                             // retire la partie "criarde" des harmoniques
                x[c] += satMix * h;
            }

            // ROUND : arrondit les transitoires
            const float pk2 = juce::jmax (std::abs (x[0]), std::abs (x[1]));
            fast += (pk2 > fast ? aFastA : aFastR) * (pk2 - fast); slow += (pk2 > slow ? aSlowA : aSlowR) * (pk2 - slow);
            const float tr = juce::jmax (0.f, fast - slow) / (slow + 1.0e-3f);
            trGain += aTr * (1.0f / (1.0f + cur.round * curAct * 2.0f * tr) - trGain);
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
            const float o = outSmooth.getNextValue() * wideComp;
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
