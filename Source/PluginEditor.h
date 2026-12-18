#pragma once
#include "PluginProcessor.h"

// Look & feel : laiton, cuivre, bois sombre
class PavillonLook : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class PavillonEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PavillonEditor (PavillonProcessor&);
    ~PavillonEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawHorn (juce::Graphics&, juce::Rectangle<float> area);
    void drawMeter (juce::Graphics&, juce::Rectangle<float> area);
    void syncButtons();

    PavillonProcessor& proc;
    PavillonLook look;
    struct HornSlider : juce::Slider { void paint (juce::Graphics&) override {} };   // zone de saisie invisible : le cône
    HornSlider amount;
    juce::Slider output;
    juce::ToggleButton wide { "WIDE" }, autoGain { "AUTO LINK" };
    juce::TextButton charBtn[4], toneBtn[3];
    juce::ComboBox charBox, toneBox;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SA> amountA, outputA;
    std::unique_ptr<BA> wideA, autoA;
    std::unique_ptr<CA> charA, toneA;

    float meterLevel = 0, meterSat = 0, meterGR = 0, hornPulse = 0;
    float scale = 1.0f;
    static constexpr int baseW = 640, baseH = 420;
};
