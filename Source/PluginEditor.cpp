#include "PluginEditor.h"

using juce::Colour; using juce::Graphics; using juce::Rectangle;

namespace pal
{
    const Colour bgTop   { 0xff1b1612 }, bgBot { 0xff0e0b09 };
    const Colour brass   { 0xffd8a94b }, brassDk { 0xff8a6320 }, copper { 0xffc8703a };
    const Colour cream   { 0xfff1e4c6 }, dim { 0xff8d7e66 };
    const Colour hot     { 0xffe5482b };
}

void PavillonLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                     float a0, float a1, juce::Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);

    // arc de valeur
    juce::Path track, val;
    const float ar = r * 0.96f;
    track.addCentredArc (c.x, c.y, ar, ar, 0, a0, a1, true);
    val.addCentredArc (c.x, c.y, ar, ar, 0, a0, ang, true);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.strokePath (track, juce::PathStrokeType (r * 0.07f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (pal::copper.interpolatedWith (pal::hot, pos * pos));
    g.strokePath (val, juce::PathStrokeType (r * 0.07f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // corps du bouton (laiton)
    const float kr = r * 0.76f;
    g.setGradientFill (juce::ColourGradient (pal::brass.brighter (0.3f), c.x - kr * 0.5f, c.y - kr * 0.7f,
                                             pal::brassDk.darker (0.4f), c.x + kr * 0.6f, c.y + kr, true));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.5f);
    g.setGradientFill (juce::ColourGradient (pal::brassDk.darker (0.2f), c.x, c.y - kr * 0.5f,
                                             pal::brass.withAlpha (0.9f), c.x, c.y + kr * 0.6f, false));
    g.fillEllipse (c.x - kr * 0.68f, c.y - kr * 0.68f, kr * 1.36f, kr * 1.36f);

    // repère
    juce::Path tick;
    tick.addRoundedRectangle (-kr * 0.04f, -kr * 0.62f, kr * 0.08f, kr * 0.34f, kr * 0.03f);
    g.setColour (pal::cream);
    g.fillPath (tick, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    juce::ignoreUnused (s);
}

PavillonEditor::PavillonEditor (PavillonProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    look.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b221a));
    look.setColour (juce::TextButton::buttonOnColourId, pal::brass);
    look.setColour (juce::TextButton::textColourOffId, pal::cream);
    look.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff1b1612));
    look.setColour (juce::ToggleButton::textColourId, pal::cream);
    look.setColour (juce::ToggleButton::tickColourId, pal::copper);
    look.setColour (juce::ToggleButton::tickDisabledColourId, pal::dim);
    look.setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff2b221a));
    for (auto* s : { &amount, &output })
    {
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
        s->setPopupDisplayEnabled (true, true, this);
        addAndMakeVisible (*s);
    }
    amount.setTextValueSuffix ("");
    amount.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100)) + " %"; };
    output.setTextValueSuffix (" dB");
    amount.setDoubleClickReturnValue (true, 0.3);
    output.setDoubleClickReturnValue (true, 0.0);

    for (auto* b : { &wide, &autoGain })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    const char* cn[] = { "SOFT", "TONE", "ROUND", "SILK" };
    const char* tn[] = { "LOW", "MID", "HIGH" };
    for (int i = 0; i < 4; ++i)
    {
        charBox.addItem (cn[i], i + 1); charBtn[i].setButtonText (cn[i]);
        charBtn[i].onClick = [this, i] { charBox.setSelectedItemIndex (i); };
        addAndMakeVisible (charBtn[i]);
    }
    for (int i = 0; i < 3; ++i)
    {
        toneBox.addItem (tn[i], i + 1); toneBtn[i].setButtonText (tn[i]);
        toneBtn[i].onClick = [this, i] { toneBox.setSelectedItemIndex (i); };
        addAndMakeVisible (toneBtn[i]);
    }
    amountA = std::make_unique<SA> (proc.apvts, "amount", amount);
    outputA = std::make_unique<SA> (proc.apvts, "output", output);
    wideA   = std::make_unique<BA> (proc.apvts, "wide", wide);
    autoA   = std::make_unique<BA> (proc.apvts, "auto", autoGain);
    charA   = std::make_unique<CA> (proc.apvts, "character", charBox);
    toneA   = std::make_unique<CA> (proc.apvts, "tone", toneBox);
    charBox.onChange = toneBox.onChange = [this] { syncButtons(); repaint(); };
    wide.onStateChange = autoGain.onStateChange = [this] { repaint(); };
    syncButtons();

    setResizable (true, true);
    setResizeLimits (480, 315, 1600, 1050);
    getConstrainer()->setFixedAspectRatio ((double) baseW / baseH);
    setSize (proc.editorW, proc.editorH);
    startTimerHz (30);
}

PavillonEditor::~PavillonEditor()
{
    proc.editorW = getWidth(); proc.editorH = getHeight();
    setLookAndFeel (nullptr);
}

void PavillonEditor::syncButtons()
{
    for (int i = 0; i < 4; ++i) charBtn[i].setToggleState (charBox.getSelectedItemIndex() == i, juce::dontSendNotification);
    for (int i = 0; i < 3; ++i) toneBtn[i].setToggleState (toneBox.getSelectedItemIndex() == i, juce::dontSendNotification);
}

void PavillonEditor::timerCallback()
{
    auto smooth = [] (float& v, float target, float rel) { v = target > v ? target : v + (target - v) * rel; };
    smooth (meterLevel, proc.engine.meterPeak.load(), 0.12f);
    smooth (meterSat, proc.engine.meterSat.load() * (float) amount.getValue() * 3.0f, 0.10f);
    smooth (meterGR, proc.engine.meterGR.load(), 0.12f);
    hornPulse = juce::jmax (hornPulse * 0.9f, meterLevel);
    repaint();
}

void PavillonEditor::resized()
{
    scale = (float) getWidth() / (float) baseW;
    auto S = [this] (float v) { return juce::roundToInt (v * scale); };
    auto R = [&] (float x, float y, float w, float h) { return juce::Rectangle<int> (S (x), S (y), S (w), S (h)); };

    amount.setBounds (R (372, 78, 190, 190));
    output.setBounds (R (580, 214, 46, 46));
    wide.setBounds (R (386, 282, 80, 28));
    autoGain.setBounds (R (472, 282, 80, 28));
    for (int i = 0; i < 4; ++i) charBtn[i].setBounds (R (372.f + i * 48.f, 330, 44, 26));
    for (int i = 0; i < 3; ++i) toneBtn[i].setBounds (R (372.f + i * 64.f, 362, 60, 24));

}

void PavillonEditor::drawHorn (Graphics& g, Rectangle<float> a)
{
    // pavillon : col étroit à gauche, évasement exponentiel vers la droite
    const float cy = a.getCentreY();
    juce::Path horn;
    const int steps = 40;
    auto half = [&] (float t) { return a.getHeight() * 0.5f * (0.07f + 0.93f * (std::exp (3.0f * t) - 1.0f) / (std::exp (3.0f) - 1.0f)); };
    for (int i = 0; i <= steps; ++i)
    { const float t = (float) i / steps; const float x = a.getX() + t * a.getWidth();
      if (i == 0) horn.startNewSubPath (x, cy - half (t)); else horn.lineTo (x, cy - half (t)); }
    for (int i = steps; i >= 0; --i)
    { const float t = (float) i / steps; horn.lineTo (a.getX() + t * a.getWidth(), cy + half (t)); }
    horn.closeSubPath();

    const auto heat = juce::jlimit (0.f, 1.f, meterSat);
    g.setGradientFill (juce::ColourGradient (pal::brassDk.darker (0.5f), a.getX(), cy - a.getHeight() * 0.5f,
                       pal::brass.interpolatedWith (pal::hot, heat * 0.7f), a.getRight(), cy, false));
    g.fillPath (horn);
    g.setColour (pal::cream.withAlpha (0.35f));
    g.strokePath (horn, juce::PathStrokeType (1.6f * scale));

    // anneaux de la trompette
    for (int i = 1; i < 5; ++i)
    {
        const float t = i / 5.0f * 0.9f;
        const float x = a.getX() + t * a.getWidth();
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawLine (x, cy - half (t), x, cy + half (t), 1.2f * scale);
    }
    // ouverture (bouche)
    const float mx = a.getRight(), mh = half (1.0f);
    g.setColour (pal::cream.withAlpha (0.55f));
    g.drawEllipse (mx - 8.f * scale, cy - mh, 16.f * scale, mh * 2.f, 2.f * scale);

    // ondes sonores : intensité = niveau, couleur = saturation
    const auto wave = pal::cream.interpolatedWith (pal::hot, heat);
    for (int i = 0; i < 4; ++i)
    {
        const float f = (float) i / 4.0f;
        const float amp = juce::jlimit (0.f, 1.f, hornPulse * 1.6f - f * 0.35f);
        g.setColour (wave.withAlpha (0.65f * amp));
        const float rr = (22.f + 28.f * i) * scale;
        juce::Path arc;
        arc.addCentredArc (mx + 6.f * scale, cy, rr, rr * 1.35f, 0, juce::degreesToRadians (35.f), juce::degreesToRadians (145.f), true);
        g.strokePath (arc, juce::PathStrokeType (2.4f * scale));
    }
}

void PavillonEditor::drawMeter (Graphics& g, Rectangle<float> a)
{
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (a, 3.f * scale);
    const float db = juce::Decibels::gainToDecibels (meterLevel, -60.f);
    const float t = juce::jlimit (0.f, 1.f, (db + 36.f) / 36.f);
    auto fill = a.reduced (2.f * scale);
    fill.setWidth (fill.getWidth() * t);
    g.setGradientFill (juce::ColourGradient (pal::brass, a.getX(), 0, pal::hot, a.getRight(), 0, false));
    g.fillRoundedRectangle (fill, 2.f * scale);
    // repères -6 / -3 / 0 dB
    g.setColour (pal::cream.withAlpha (0.5f));
    g.setFont (juce::Font (juce::FontOptions (9.f * scale)));
    for (float m : { -18.f, -6.f, -3.f, 0.f })
    {
        const float x = a.getX() + (m + 36.f) / 36.f * a.getWidth();
        g.drawLine (x, a.getY(), x, a.getBottom(), 1.f);
        g.drawText (juce::String ((int) m), (int) x - (int) (12 * scale), (int) a.getBottom() + 1, (int) (24 * scale), (int) (11 * scale), juce::Justification::centred);
    }
    // voyant de saturation
    const float sat = juce::jlimit (0.f, 1.f, meterSat);
    const float d = 12.f * scale;
    auto led = Rectangle<float> (a.getRight() + 8.f * scale, a.getCentreY() - d * 0.5f, d, d);
    g.setColour (pal::hot.withAlpha (0.15f + 0.85f * sat));
    g.fillEllipse (led);
    g.setColour (pal::cream.withAlpha (0.6f));
    g.drawEllipse (led, 1.f);
}

void PavillonEditor::paint (Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (pal::bgTop, 0, 0, pal::bgBot, 0, (float) getHeight(), false));
    g.fillAll();
    g.setColour (pal::brassDk.withAlpha (0.6f));
    g.drawRect (getLocalBounds(), juce::jmax (1, juce::roundToInt (2 * scale)));

    auto S = [this] (float v) { return v * scale; };
    drawHorn (g, { S (24), S (70), S (330), S (230) });

    g.setColour (pal::cream);
    g.setFont (juce::Font (juce::FontOptions (S (30.f), juce::Font::bold)));
    g.drawText ("PAVILLON", juce::roundToInt (S (24)), juce::roundToInt (S (14)), juce::roundToInt (S (300)), juce::roundToInt (S (36)), juce::Justification::left);
    g.setColour (pal::dim);
    g.setFont (juce::Font (juce::FontOptions (S (11.f))));
    g.drawText ("natural amplifier", juce::roundToInt (S (26)), juce::roundToInt (S (46)), juce::roundToInt (S (200)), juce::roundToInt (S (16)), juce::Justification::left);

    // étiquettes
    g.setColour (pal::cream);
    g.setFont (juce::Font (juce::FontOptions (S (12.f), juce::Font::bold)));
    g.drawText ("DOUBLE", juce::roundToInt (S (372)), juce::roundToInt (S (58)), juce::roundToInt (S (190)), juce::roundToInt (S (18)), juce::Justification::centred);
    g.setColour (pal::dim);
    g.setFont (juce::Font (juce::FontOptions (S (10.f))));
    g.drawText ("OUTPUT", juce::roundToInt (S (570)), juce::roundToInt (S (262)), juce::roundToInt (S (66)), juce::roundToInt (S (14)), juce::Justification::centred);
    g.drawText ("CHARACTER", juce::roundToInt (S (372)), juce::roundToInt (S (316)), juce::roundToInt (S (190)), juce::roundToInt (S (13)), juce::Justification::left);
    g.drawText ("TONE", juce::roundToInt (S (570)), juce::roundToInt (S (368)), juce::roundToInt (S (50)), juce::roundToInt (S (13)), juce::Justification::left);

    drawMeter (g, { S (24), S (330), S (310), S (14) });
    g.setColour (pal::dim);
    g.drawText ("OUT dB", juce::roundToInt (S (24)), juce::roundToInt (S (312)), juce::roundToInt (S (80)), juce::roundToInt (S (14)), juce::Justification::left);

    // copyright
    g.setColour (pal::dim.withAlpha (0.8f));
    g.setFont (juce::Font (juce::FontOptions (S (9.f))));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xa9 Big Mah")), 0, getHeight() - juce::roundToInt (S (16)), getWidth(), juce::roundToInt (S (12)), juce::Justification::centred);
}
