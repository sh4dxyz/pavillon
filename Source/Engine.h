#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <vector>
#include "ShortRoom.h"

// Moteur audio PAVILLON :
//  entrée -> copie doublée (+WIDE) -> Vari-Mu -> saturation harmonique (LOW/MID/HIGH)
//  -> transient shaper (ROUND) -> soft clipper -> hard clipper -> sortie.
// Les étages non linéaires tournent en 2x suréchantillonné.
namespace pavillon
{
enum Character { Soft = 0, Tone, Round, Silk };
enum ToneBand  { Low = 0, Mid, High };
// Algorithmes WIDE : 0 Imager (Ozone-like) 1 Haas 2 M/S width 3 Decorrelateur allpass 4 Detune 5 Room 6 Legacy
enum WideAlgo { WImager = 0, WHaas, WMidSide, WDecorr, WDetune, WRoom, WLegacy };

struct Params
{
    float amount = 0.0f;      // 0..1 : dosage du signal doublé
    int   character = Silk;
    int   tone = Mid;
    bool  wide = false;
    bool  autoLink = true;    // OUTPUT suit AMOUNT (compensation automatique)
    float width = 0.85f;       // WIDE (Legacy/Decorr) : dosage detune + diffusion (0..1)
    int   wideAlgo = WImager;
    float wideBoost = 0.15f;   // elargissement du side (0.15 = +15 %), 0..2
    float stereoize = 0.5f;    // niveau de la couche de stereoisation de l'algo (0..1)
    float lowCutHz = 250.f;    // le side/effet reste mono sous cette frequence
    float haasMs = 12.f;       // retard Haas (ms)
    float detuneCents = 7.f;   // detune (cents)
    float space = 0.6f;       // WIDE : dosage de la petite room (0..1)
    float outputDb = 0.0f;
    bool  debugCopyOnly = false;   // mesure : sort la copie doublée seule (sans le signal original)
};

// Compensation de sortie (dB, <= 0) appliquée quand AUTO LINK est actif.
float autoLinkDb (float amount);
float amountToGain (float amount);

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const Params& p);
    int  getLatency() const noexcept { return latency; }

    // lecture UI (thread-safe)
    std::atomic<float> meterPeak { 0.f }, meterSat { 0.f }, meterGR { 0.f };

private:
    struct CharCfg { float k, sat, toneAmt, round, attackMs, releaseMs; };
    static CharCfg configFor (int character);

    struct AP1 { float a = 0, z = 0; float tick (float x) { float y = a * x + z; z = x - a * y; return y; } };
    struct OnePole { float a = 0, z = 0; float lp (float x) { z += a * (x - z); return z; } };

    double sr = 44100.0, osr = 176400.0;   // étages non linéaires en 4x
    int latency = 0;
    juce::dsp::Oversampling<float> oversampler { 2, 2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    juce::AudioBuffer<float> mixBuf;
    juce::SmoothedValue<float> gSmooth, outSmooth, compSmooth;

    static constexpr int maxCh = 2;
    // WIDE (agit uniquement sur la copie doublée, en "overlay" side-only : la somme mono reste intacte)
    //  A. detune stéréo +/-c cents  B. diffusion (micro-délais asymétriques + allpass L/R)  C. early reflections + room courte
    OnePole sHp, sHp2;                 // passe-haut du side (width)
    OnePole dHp, dHp2;                 // passe-haut 250 Hz (2 pôles) : le bas du spectre reste au centre
    std::vector<float> psBuf; int psPos = 0, psLen = 1, psW = 1;
    float psPhase[2] { 0.0f, 0.37f }, psInc[2] { 0, 0 };
    float shiftTap (int k);
    static constexpr int nAp = 6;
    AP1 apA[nAp], apB[nAp];
    std::vector<float> mdBuf; int mdPos = 0, mdLen = 1, mdA = 1, mdB = 1;     // micro-délais asymétriques
    ShortRoom room;
    OnePole hLp[maxCh];     // adoucit les harmoniques aiguës de la saturation
    OnePole lpLow[maxCh], lpMidLo[maxCh], lpMidHi[maxCh], lpHigh[maxCh];
    float dcX[maxCh] {}, dcY[maxCh] {};
    float dcR = 0.999f;

    // état dynamique (liés stéréo)
    float env = 0, grDb = 0, preEnv = 0, fast = 0, slow = 0, trGain = 1;
    float aEnvA = 0, aEnvR = 0, aFastA = 0, aFastR = 0, aSlowA = 0, aSlowR = 0, aTr = 0;
    CharCfg cur { 0.8f, 0.6f, 0.3f, 0.4f, 10.f, 120.f };
    float curAct = 0, bw[3] {}, wideMix = 0, wideComp = 1;
};
}
