#pragma once
// ===== PANNEAU DEBUG WIDE : temporaire, a retirer avant commercialisation =====
// Pour le retirer : mettre PAVILLON_WIDE_DEBUG a 0 (ou supprimer ce fichier + les lignes marquees PAVILLON_WIDE_DEBUG).
#ifndef PAVILLON_WIDE_DEBUG
#define PAVILLON_WIDE_DEBUG 1
#endif
#if PAVILLON_WIDE_DEBUG
#include "PluginProcessor.h"

class WideDebugPanel : public juce::Component
{
public:
    explicit WideDebugPanel (juce::AudioProcessorValueTreeState& s) : apvts (s)
    {
        title.setText ("WIDE DEBUG", juce::dontSendNotification); title.setFont (juce::FontOptions (13.f, juce::Font::bold));
        title.setColour (juce::Label::textColourId, juce::Colours::orange); addAndMakeVisible (title);
        algoBox.addItemList (dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("walgo"))->choices, 1);
        addAndMakeVisible (algoBox);
        algoA = std::make_unique<CA> (apvts, "walgo", algoBox);
        add ("wboost", "Width boost"); add ("wstz", "Stereoize"); add ("wlow", "Low cut");
        add ("whaas", "Haas ms"); add ("wdet", "Detune"); add ("width", "Diffusion (legacy)"); add ("space", "Room (legacy)");
        exportBtn.setButtonText ("Exporter .txt + copier"); addAndMakeVisible (exportBtn);
        exportBtn.onClick = [this] { exportValues(); };
        closeBtn.setButtonText ("x"); closeBtn.onClick = [this] { setVisible (false); }; addAndMakeVisible (closeBtn);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colour (0xe0101010)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.f);
        g.setColour (juce::Colours::orange.withAlpha (0.6f)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.f, 1.f);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (6);
        const int rows = 2 + (int) rowsV.size() + 1;
        const int h = juce::jmin (24, r.getHeight() / rows);
        auto top = r.removeFromTop (h); closeBtn.setBounds (top.removeFromRight (h)); title.setBounds (top);
        algoBox.setBounds (r.removeFromTop (h).reduced (0, 1));
        for (auto& rw : rowsV) { auto b = r.removeFromTop (h); rw->label.setBounds (b.removeFromLeft (100)); rw->slider.setBounds (b); }
        exportBtn.setBounds (r.removeFromTop (h).reduced (0, 1));
    }
private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    struct Row { juce::Label label; juce::Slider slider; std::unique_ptr<SA> att; };
    void add (const juce::String& id, const juce::String& name)
    {
        auto r = std::make_unique<Row>();
        r->label.setText (name, juce::dontSendNotification); r->label.setFont (juce::FontOptions (12.f));
        r->slider.setSliderStyle (juce::Slider::LinearHorizontal);
        r->slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 18);
        addAndMakeVisible (r->label); addAndMakeVisible (r->slider);
        if (id == "width" || id == "space") r->slider.setNumDecimalPlacesToDisplay (3);
        r->att = std::make_unique<SA> (apvts, id, r->slider);
        rowsV.push_back (std::move (r));
    }
    void exportValues()
    {
        juce::String t = "PAVILLON wide debug\n";
        for (auto id : { "walgo", "wboost", "wstz", "wlow", "whaas", "wdet", "width", "space" })
        {
            auto* p = apvts.getParameter (id);
            t << id << " (" << p->getName (64) << ") = " << p->getCurrentValueAsText() << "  [raw " << apvts.getRawParameterValue (id)->load() << "]\n";
        }
        auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("PAVILLON_wide_settings.txt");
        const bool ok = f.replaceWithText (t);
        juce::SystemClipboard::copyTextToClipboard (t);
        exportBtn.setButtonText (ok ? "OK -> Documents/PAVILLON_wide_settings.txt" : "Copie presse-papier (fichier impossible)");
    }
    juce::AudioProcessorValueTreeState& apvts;
    juce::Label title; juce::ComboBox algoBox; std::unique_ptr<CA> algoA;
    std::vector<std::unique_ptr<Row>> rowsV;
    juce::TextButton exportBtn, closeBtn;
};
#endif
