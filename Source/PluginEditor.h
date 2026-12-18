#pragma once
#include "PluginProcessor.h"
#include "EarFx.h"
#include "WideDebug.h"   // PAVILLON_WIDE_DEBUG

// Interface "image" : tous les visuels viennent de assets/*.png (BinaryData), dessinés dans un repère de 1672 x 941.
struct Skin
{
    juce::Image bg, horn, plateOff, plateOn, chkOff, chkOn, disc, ear;
    static const Skin& get();
};

namespace ui
{
    constexpr int DW = 1672, DH = 941;
    constexpr float hornThroatX = 97.f, hornAxisY = 376.f;      // gorge du pavillon (point d'ancrage de la déformation)
    constexpr float hornSrcX = 87.f, hornSrcY = 195.f;          // position du sprite horn.png dans le repère design
    constexpr float hornSrcMouthX = 1050.f;                     // bouche du sprite à l'échelle 1
    float mouthXFor (float amount);                             // amount (0..1) -> abscisse de la bouche
    float amountForMouthX (float x);
}

// Bouton à voyant : plaque réaliste, lampe intérieure qui s'allume progressivement (avec léger flash et vacillement)
class LampButton : public juce::Button
{
public:
    LampButton (const juce::String& text, juce::Rectangle<float> plateDesign, const float& scaleRef, int seed);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool tick (float dt);                                       // animation ; true si un repaint est nécessaire
    juce::Rectangle<int> boundsFor (float scale) const;
private:
    juce::Rectangle<float> plate; const float& scale; float glow = 0, flash = 0; bool wasOn = false; int id;
};

// Case à cocher à voyant (WIDE / AUTO LINK)
class CheckSwitch : public juce::ToggleButton
{
public:
    CheckSwitch (juce::Rectangle<float> boxDesign, juce::Rectangle<float> hitDesign, const float& scaleRef);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool tick (float dt);
    juce::Rectangle<int> boundsFor (float scale) const;
private:
    juce::Rectangle<float> box, hit; const float& scale; float glow = 0;
};

// Bouton OUTPUT : disque laiton + repère + arc lumineux
class KnobSlider : public juce::Slider
{
public:
    explicit KnobSlider (const float& scaleRef) : scale (scaleRef) {}
    void paint (juce::Graphics&) override;
    static juce::Rectangle<float> designBounds() { return { 1410.f, 575.f, 210.f, 210.f }; }
    bool dimmed = false;
private:
    const float& scale;
};

// Zone de saisie du cône : glisser horizontalement = tirer la bouche du pavillon
class HornArea : public juce::Component
{
public:
    HornArea (juce::RangedAudioParameter& p, const float& scaleRef, std::function<float()> shownMouthX);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); }
    static juce::Rectangle<float> designBounds() { return { 80.f, 170.f, 1530.f, 425.f }; }
private:
    void setFromMouthX (float mouthX);
    juce::RangedAudioParameter& param; const float& scale; std::function<float()> shownMouth;
    float grabOffset = 0; bool dragging = false;
};

class PavillonEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PavillonEditor (PavillonProcessor&);
    ~PavillonEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    // utilisé par l'outil de capture hors-écran (tests/Snapshot.cpp)
    void advance (float dt) { step (dt); }
    void setHeatForTest (float h) { heat = h; }

private:
    void timerCallback() override;
    void step (float dt);
    void syncButtons();
    void drawBeam (juce::Graphics&, float mouthX, float mouthHalf, float t);
    void drawMeter (juce::Graphics&);

    PavillonProcessor& proc;
    float scale = 0.5f;
    juce::Image bgScaled, beamImg;
    EarFx fx;

    juce::RangedAudioParameter* amountParam = nullptr;
    HornArea horn;
    KnobSlider output;
    CheckSwitch wide, autoLink;
#if PAVILLON_WIDE_DEBUG
    WideDebugPanel wideDbg;
#endif
    LampButton charBtn[4], toneBtn[3];
    juce::ComboBox charBox, toneBox;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SA> outputA; std::unique_ptr<BA> wideA, autoA; std::unique_ptr<CA> charA, toneA;

    float shownAmount = 0.5f, heat = 0, level = 0, sat = 0, gr = 0, time = 0, ledGlow = 0;
    double lastMs = 0;
};
