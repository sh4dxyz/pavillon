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
    amount.setSliderStyle (juce::Slider::LinearHorizontal);
    amount.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    amount.setPopupDisplayEnabled (true, true, this);
    amount.setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    addAndMakeVisible (amount);
    for (auto* s : { &output })
    {
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
        s->setPopupDisplayEnabled (true, true, this);
        addAndMakeVisible (*s);
    }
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
    autoA   = std::make_unique<BA> (proc.apvts, "autolink", autoGain);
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

    // AUTO LINK : le bouton OUTPUT affiche (et suit) la compensation appliquée ; sinon il retrouve sa valeur manuelle
    const bool link = autoGain.getToggleState();
    if (link)
        output.setValue (pavillon::autoLinkDb ((float) amount.getValue()), juce::dontSendNotification);
    else if (! output.isMouseButtonDown())
    {
        const double manual = (double) proc.apvts.getRawParameterValue ("output")->load();
        if (std::abs (output.getValue() - manual) > 0.001) output.setValue (manual, juce::dontSendNotification);
    }
    output.setEnabled (! link);
    output.setAlpha (link ? 0.75f : 1.0f);
    repaint();
}

void PavillonEditor::resized()
{
    scale = (float) getWidth() / (float) baseW;
    auto S = [this] (float v) { return juce::roundToInt (v * scale); };
    auto R = [&] (float x, float y, float w, float h) { return juce::Rectangle<int> (S (x), S (y), S (w), S (h)); };

    amount.setBounds (R (24, 70, 592, 190));
    output.setBounds (R (562, 280, 54, 54));
    wide.setBounds (R (24, 280, 80, 28));
    autoGain.setBounds (R (110, 280, 100, 28));
    for (int i = 0; i < 4; ++i) charBtn[i].setBounds (R (24.f + i * 52.f, 334, 48, 26));
    for (int i = 0; i < 3; ++i) toneBtn[i].setBounds (R (24.f + i * 64.f, 366, 60, 24));
}

void PavillonEditor::drawHorn (Graphics& g, Rectangle<float> a)
{
    // Le cône EST le curseur AMOUNT : sa longueur et son ouverture suivent le dosage ; la bouche est la poignée.
    const float amt = (float) amount.getValue();                  // 0..1 (valeur réelle du paramètre)
    const float cy = a.getCentreY();
    const float len = a.getWidth() * (0.04f + 0.96f * amt);       // gorge -> bouche (suit le curseur)
    const float maxHalf = a.getHeight() * 0.5f;
    const float bellHalf = maxHalf * (0.16f + 0.84f * amt);       // ouverture de la bouche
    auto half = [&] (float t) { return 0.05f * maxHalf + (bellHalf - 0.05f * maxHalf) * (std::exp (3.0f * t) - 1.0f) / (std::exp (3.0f) - 1.0f); };

    // rail : gabarit du cône à pleine ouverture (cible visuelle)
    {
        juce::Path guide;
        for (int i = 0; i <= 40; ++i) { const float t = i / 40.0f; const float h = 0.05f * maxHalf + 0.95f * maxHalf * (std::exp (3.f * t) - 1.f) / (std::exp (3.f) - 1.f);
            const float x = a.getX() + t * a.getWidth(); if (i == 0) guide.startNewSubPath (x, cy - h); else guide.lineTo (x, cy - h); }
        for (int i = 40; i >= 0; --i) { const float t = i / 40.0f; const float h = 0.05f * maxHalf + 0.95f * maxHalf * (std::exp (3.f * t) - 1.f) / (std::exp (3.f) - 1.f);
            guide.lineTo (a.getX() + t * a.getWidth(), cy + h); }
        guide.closeSubPath();
        g.setColour (pal::dim.withAlpha (0.28f));
        g.strokePath (guide, juce::PathStrokeType (1.0f * scale, juce::PathStrokeType::curved), {});
        const float dash[] = { 3.f * scale, 4.f * scale };
        juce::Path d; juce::PathStrokeType (1.0f * scale).createDashedStroke (d, guide, dash, 2);
        g.setColour (pal::dim.withAlpha (0.45f)); g.fillPath (d);
    }

    juce::Path horn;
    const int steps = 48;
    for (int i = 0; i <= steps; ++i)
    { const float t = (float) i / steps; const float x = a.getX() + t * len;
      if (i == 0) horn.startNewSubPath (x, cy - half (t)); else horn.lineTo (x, cy - half (t)); }
    for (int i = steps; i >= 0; --i)
    { const float t = (float) i / steps; horn.lineTo (a.getX() + t * len, cy + half (t)); }
    horn.closeSubPath();

    const auto heat = juce::jlimit (0.f, 1.f, meterSat);
    g.setGradientFill (juce::ColourGradient (pal::brassDk.darker (0.5f), a.getX(), cy - maxHalf,
                       pal::brass.interpolatedWith (pal::hot, heat * 0.7f), a.getX() + len, cy, false));
    g.fillPath (horn);
    g.setColour (pal::cream.withAlpha (0.35f));
    g.strokePath (horn, juce::PathStrokeType (1.6f * scale));

    // anneaux
    for (int i = 1; i < 5; ++i)
    {
        const float t = i / 5.0f * 0.9f, x = a.getX() + t * len;
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawLine (x, cy - half (t), x, cy + half (t), 1.2f * scale);
    }
    // bouche = poignée de glissement
    const float mx = a.getX() + len, mh = half (1.0f);
    const bool active = amount.isMouseOverOrDragging();
    g.setColour (pal::cream.withAlpha (active ? 0.95f : 0.6f));
    g.drawEllipse (mx - 7.f * scale, cy - mh, 14.f * scale, mh * 2.f, (active ? 3.f : 2.f) * scale);

    // ondes sonores : intensité = niveau de sortie, couleur = saturation
    const auto wave = pal::cream.interpolatedWith (pal::hot, heat);
    for (int i = 0; i < 4; ++i)
    {
        const float f = (float) i / 4.0f;
        const float amp = juce::jlimit (0.f, 1.f, hornPulse * 1.6f - f * 0.35f);
        g.setColour (wave.withAlpha (0.65f * amp));
        const float rr = (22.f + 28.f * i) * scale * (0.5f + 0.5f * amt);
        juce::Path arc;
        arc.addCentredArc (mx + 8.f * scale, cy, rr, rr * (0.6f + 0.9f * amt), 0, juce::degreesToRadians (35.f), juce::degreesToRadians (145.f), true);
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
    auto I = [this] (float v) { return juce::roundToInt (v * scale); };
    drawHorn (g, { S (24), S (70), S (592), S (190) });

    g.setColour (pal::cream);
    g.setFont (juce::Font (juce::FontOptions (S (30.f), juce::Font::bold)));
    g.drawText ("PAVILLON", I (24), I (14), I (300), I (36), juce::Justification::left);
    g.setColour (pal::dim);
    g.setFont (juce::Font (juce::FontOptions (S (11.f))));
    g.drawText ("natural amplifier", I (26), I (46), I (200), I (16), juce::Justification::left);

    // AMOUNT : étiquette + valeur
    g.setColour (pal::cream);
    g.setFont (juce::Font (juce::FontOptions (S (12.f), juce::Font::bold)));
    g.drawText ("AMOUNT  " + juce::String (juce::roundToInt ((float) amount.getValue() * 100)) + " %", I (400), I (30), I (216), I (18), juce::Justification::right);
    g.setColour (pal::dim);
    g.setFont (juce::Font (juce::FontOptions (S (9.5f))));
    g.drawText ("glisser le cone / double-clic = reset", I (360), I (46), I (256), I (14), juce::Justification::right);

    g.setColour (pal::dim);
    g.setFont (juce::Font (juce::FontOptions (S (10.f))));
    g.drawText ((autoGain.getToggleState() ? "AUTO " : "OUT ") + juce::String (output.getValue(), 1) + " dB", I (544), I (336), I (90), I (14), juce::Justification::centred);
    g.drawText ("CHARACTER", I (24), I (318), I (190), I (13), juce::Justification::left);
    g.drawText ("TONE", I (24 + 3 * 64 + 6), I (370), I (50), I (13), juce::Justification::left);

    drawMeter (g, { S (260), S (350), S (270), S (14) });
    g.drawText ("OUT dB", I (260), I (332), I (80), I (14), juce::Justification::left);

    g.setColour (pal::dim.withAlpha (0.8f));
    g.setFont (juce::Font (juce::FontOptions (S (9.f))));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xa9 Big Mah")), 0, getHeight() - I (16), getWidth(), I (12), juce::Justification::centred);
}
