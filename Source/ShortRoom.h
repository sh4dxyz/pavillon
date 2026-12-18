#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

// Petite room stéréo : réflexions précoces + FDN 4 lignes très diffus, queue courte (~0,3 s), amortie.
// Entrée mono (déjà filtrée passe-haut), sortie stéréo décorrélée.
namespace pavillon
{
class ShortRoom
{
public:
    void prepare (double sr)
    {
        auto ms = [sr] (double v) { return std::max (1, (int) std::lround (v * 0.001 * sr)); };
        const double erL[nEr] = { 3.1, 7.9, 13.3, 19.7, 26.9 }, erR[nEr] = { 4.3, 9.1, 15.7, 22.3, 29.9 };
        for (int i = 0; i < nEr; ++i) { dL[i] = ms (erL[i]); dR[i] = ms (erR[i]); }
        erBuf.assign ((size_t) ms (40.0) + 2, 0.f); erPos = 0;
        const double fl[4] = { 23.1, 29.7, 37.3, 43.1 };
        const double t60 = 0.30;
        for (int i = 0; i < 4; ++i)
        {
            len[i] = ms (fl[i]); line[i].assign ((size_t) len[i], 0.f); pos[i] = 0; lp[i] = 0;
            fb[i] = (float) std::pow (10.0, -3.0 * (len[i] / sr) / t60);
        }
        const double al[2] = { 5.3, 7.9 };
        for (int i = 0; i < 2; ++i) { apLen[i] = ms (al[i]); ap[i].assign ((size_t) apLen[i], 0.f); apPos[i] = 0; }
        damp = 0.45f;
    }
    void reset() { std::fill (erBuf.begin(), erBuf.end(), 0.f); for (auto& l : line) std::fill (l.begin(), l.end(), 0.f);
                   for (auto& a : ap) std::fill (a.begin(), a.end(), 0.f); for (float& v : lp) v = 0; }

    void process (float in, float& outL, float& outR)
    {
        // réflexions précoces
        erBuf[(size_t) erPos] = in;
        const int n = (int) erBuf.size();
        const float gE[nEr] = { 0.70f, -0.55f, 0.45f, -0.35f, 0.28f };
        float eL = 0, eR = 0;
        for (int i = 0; i < nEr; ++i)
        {
            eL += gE[i] * erBuf[(size_t) ((erPos - dL[i] + n) % n)];
            eR += gE[i] * erBuf[(size_t) ((erPos - dR[i] + n) % n)];
        }
        erPos = (erPos + 1) % n;

        // diffusion d'entrée (2 allpass)
        float x = in;
        for (int i = 0; i < 2; ++i)
        {
            const float d = ap[i][(size_t) apPos[i]];
            const float v = x - 0.6f * d;
            ap[i][(size_t) apPos[i]] = v;
            x = d + 0.6f * v;
            apPos[i] = (apPos[i] + 1) % apLen[i];
        }

        // FDN (matrice de Hadamard)
        float y[4];
        for (int i = 0; i < 4; ++i) y[i] = line[i][(size_t) pos[i]];
        const float m[4] = { 0.5f * (y[0] + y[1] + y[2] + y[3]), 0.5f * (y[0] - y[1] + y[2] - y[3]),
                             0.5f * (y[0] + y[1] - y[2] - y[3]), 0.5f * (y[0] - y[1] - y[2] + y[3]) };
        for (int i = 0; i < 4; ++i)
        {
            lp[i] += damp * (m[i] - lp[i]);                   // amortissement des aigus dans la boucle
            line[i][(size_t) pos[i]] = 0.35f * x + fb[i] * lp[i];
            pos[i] = (pos[i] + 1) % len[i];
        }
        outL = 0.35f * eL + 0.45f * (y[0] + y[1] - y[2] - y[3]);
        outR = 0.35f * eR + 0.45f * (y[0] - y[1] - y[2] + y[3]);
    }

private:
    static constexpr int nEr = 5;
    int dL[nEr] {}, dR[nEr] {}, erPos = 0; std::vector<float> erBuf;
    int len[4] {}, pos[4] {}; std::vector<float> line[4]; float lp[4] {}, fb[4] {}, damp = 0.45f;
    int apLen[2] {}, apPos[2] {}; std::vector<float> ap[2];
};
}
