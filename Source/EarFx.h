#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

// Oreille "qui chauffe" : peau normale -> rouge/orange incandescent, halo, reflet de bord et fumée légère.
// Calculé en temps réel par un petit "shader" CPU (par pixel) à partir de l'image fournie (assets/ear.png).
class EarFx
{
public:
    void prepare (const juce::Image& earImage);
    // Dessine dans l'espace "design" (le Graphics est déjà mis à l'échelle). topLeft = coin haut-gauche de l'oreille.
    void paintEar (juce::Graphics& g, juce::Point<float> topLeft, float heat, float timeSec);
    void paintSmoke (juce::Graphics& g, juce::Rectangle<float> area, juce::Point<float> earTopLeft, float heat, float timeSec);

    int width() const noexcept { return w; }
    int height() const noexcept { return h; }

private:
    float noise2 (float x, float y) const;
    float fbm (float x, float y, int oct) const;

    int w = 0, h = 0;
    std::vector<float> R, G, B, A, edge;
    juce::Image frame;                  // image recalculée à chaque rafraîchissement
    juce::Image glowNear, glowFar;      // masques flous (SingleChannel) pour le halo
    int glowPadNear = 0, glowPadFar = 0;

    // fumée : image basse résolution
    static constexpr int sw = 112, sh = 150;
    juce::Image smoke;
    std::vector<float> emit;            // d'où part la fumée (silhouette de l'oreille, étirée vers le haut)
    bool smokeReady = false;
};
