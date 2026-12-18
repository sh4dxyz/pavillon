#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

namespace
{
    Image loadPng (const char* data, int size) { return ImageFileFormat::loadFrom (data, (size_t) size); }
    const Colour kCream { 0xffe9e0cf };
    inline Font uiFont (float h, bool bold = false)
    {
        return Font (FontOptions ("Avenir Next", h, bold ? Font::bold : Font::plain));   // repli automatique si absente
    }
    inline float sstep (float a, float b, float x) { const float t = jlimit (0.f, 1.f, (x - a) / (b - a)); return t * t * (3.f - 2.f * t); }
}

const Skin& Skin::get()
{
    static Skin s = []
    {
        Skin k;
        k.bg       = loadPng (BinaryData::bg_png, BinaryData::bg_pngSize);
        k.horn     = loadPng (BinaryData::horn_png, BinaryData::horn_pngSize);
        k.plateOff = loadPng (BinaryData::plate_off_png, BinaryData::plate_off_pngSize);
        k.plateOn  = loadPng (BinaryData::plate_on_png, BinaryData::plate_on_pngSize);
        k.chkOff   = loadPng (BinaryData::check_off_png, BinaryData::check_off_pngSize);
        k.chkOn    = loadPng (BinaryData::check_on_png, BinaryData::check_on_pngSize);
        k.disc     = loadPng (BinaryData::knob_disc_png, BinaryData::knob_disc_pngSize);
        k.ear      = loadPng (BinaryData::ear_sheet_png, BinaryData::ear_sheet_pngSize);
        return k;
    }();
    return s;
}

float ui::mouthXFor (float a) { return 600.f + 650.f * std::pow (jlimit (0.f, 1.f, a), 0.8f); }
float ui::amountForMouthX (float x) { return std::pow (jlimit (0.f, 1.f, (x - 600.f) / 650.f), 1.0f / 0.8f); }

// ---------------------------------------------------------------- LampButton
LampButton::LampButton (const String& text, Rectangle<float> p, const float& s, int seed) : Button (text), plate (p), scale (s), id (seed)
{
    setClickingTogglesState (false);
}
Rectangle<int> LampButton::boundsFor (float s) const { return plate.expanded (16.f).toFloat().transformedBy (AffineTransform::scale (s)).getSmallestIntegerContainer(); }

bool LampButton::tick (float dt)
{
    const bool on = getToggleState();
    if (on && ! wasOn) flash = 0.7f;                      // à l'allumage : petit coup de lumière
    wasOn = on;
    const float target = on ? 1.f : 0.f;
    const float old = glow;
    glow += (target - glow) * jmin (1.f, dt * (on ? 14.f : 9.f));
    if (std::abs (glow - target) < 0.002f) glow = target;
    flash = jmax (0.f, flash - dt * 2.4f);
    return std::abs (glow - old) > 1e-4f || flash > 0.f || glow > 0.f;     // vacillement continu tant qu'allumé
}

void LampButton::paintButton (Graphics& g, bool over, bool down)
{
    const auto& sk = Skin::get();
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.addTransform (AffineTransform::scale (scale));
    const float ox = 16.f, oy = 16.f;                                        // marge locale (repère design)
    const float pw = plate.getWidth(), ph = plate.getHeight();
    const Rectangle<float> dest (ox - 6.f, oy - 7.f + (down ? 1.5f : 0.f), pw + 12.f, ph + 14.f);

    auto nine = [&] (const Image& img, float alpha)
    {
        const int cap = 34, W = img.getWidth(), H = img.getHeight();
        g.setOpacity (alpha);
        g.drawImage (img, (int) dest.getX(), (int) dest.getY(), cap, (int) dest.getHeight(), 0, 0, cap, H);
        g.drawImage (img, (int) (dest.getRight() - cap), (int) dest.getY(), cap, (int) dest.getHeight(), W - cap, 0, cap, H);
        g.drawImage (img, (int) dest.getX() + cap, (int) dest.getY(), (int) dest.getWidth() - 2 * cap, (int) dest.getHeight(), cap, 0, W - 2 * cap, H);
    };
    nine (sk.plateOff, 1.f);
    const float flicker = 1.0f + 0.018f * std::sin ((float) Time::getMillisecondCounterHiRes() * 0.0071f + (float) id * 2.3f);
    const float lamp = jlimit (0.f, 1.f, glow * flicker);
    if (glow > 0.001f)
    {
        nine (sk.plateOn, lamp);
        // lampe intérieure : point chaud au centre de la plaque + diffusion sur les bords
        const auto c = plate.translated (-plate.getX() + ox, -plate.getY() + oy).getCentre();
        ColourGradient hot (Colour::fromFloatRGBA (1.f, 0.86f, 0.52f, 0.42f * glow + 0.3f * flash), c.x, c.y,
                            Colour::fromFloatRGBA (1.f, 0.7f, 0.3f, 0.f), c.x + pw * 0.5f, c.y, true);
        g.setGradientFill (hot);
        g.fillRoundedRectangle (Rectangle<float> (ox, oy, pw, ph).reduced (2.f), 9.f);
        // halo extérieur (la lumière "sort" de la plaque)
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (Colour::fromFloatRGBA (1.f, 0.72f, 0.28f, (0.035f + 0.05f * flash) * glow * (float) (4 - i)));
            g.drawRoundedRectangle (Rectangle<float> (ox, oy, pw, ph).expanded ((float) i * 2.2f), 10.f + (float) i, 2.5f);
        }
    }
    if (over && ! down) { g.setColour (Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (Rectangle<float> (ox, oy, pw, ph).reduced (2.f), 9.f); }

    // libellé : clair quand éteint, brun foncé quand la lampe est allumée
    const auto off = Colour (0xffd6cab2), on = Colour (0xff3a2610);
    g.setColour (off.interpolatedWith (on, glow));
    g.setFont (uiFont (27.f, true));
    g.drawText (getButtonText(), Rectangle<float> (ox, oy + (down ? 1.5f : 0.f), pw, ph), Justification::centred, false);
}

// ---------------------------------------------------------------- CheckSwitch
CheckSwitch::CheckSwitch (Rectangle<float> b, Rectangle<float> h, const float& s) : box (b), hit (h), scale (s) {}
Rectangle<int> CheckSwitch::boundsFor (float s) const { return hit.transformedBy (AffineTransform::scale (s)).getSmallestIntegerContainer(); }
bool CheckSwitch::tick (float dt)
{
    const float target = getToggleState() ? 1.f : 0.f, old = glow;
    glow += (target - glow) * jmin (1.f, dt * 12.f);
    if (std::abs (glow - target) < 0.002f) glow = target;
    return std::abs (glow - old) > 1e-4f;
}
void CheckSwitch::paintButton (Graphics& g, bool over, bool)
{
    const auto& sk = Skin::get();
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.addTransform (AffineTransform::scale (scale));
    const float ox = box.getX() - hit.getX() - 6.f, oy = box.getY() - hit.getY() - 5.f;   // le sprite déborde de la case de ~6 px
    g.drawImageAt (sk.chkOff, (int) ox, (int) oy);
    if (glow > 0.001f)
    {
        g.setOpacity (glow);
        g.drawImageAt (sk.chkOn, (int) ox, (int) oy);
        const auto c = Point<float> (ox + (float) sk.chkOn.getWidth() * 0.5f, oy + (float) sk.chkOn.getHeight() * 0.5f);
        g.setGradientFill (ColourGradient (Colour::fromFloatRGBA (1.f, 0.72f, 0.25f, 0.20f * glow), c.x, c.y, Colour::fromFloatRGBA (1.f, 0.6f, 0.2f, 0.f), c.x + 30.f, c.y, true));
        g.fillEllipse (c.x - 30.f, c.y - 30.f, 60.f, 60.f);
    }
    if (over) { g.setColour (Colours::white.withAlpha (0.04f)); g.fillRoundedRectangle (Rectangle<float> (ox + 6.f, oy + 5.f, box.getWidth(), box.getHeight()), 8.f); }
}

// ---------------------------------------------------------------- KnobSlider
void KnobSlider::paint (Graphics& g)
{
    const auto& sk = Skin::get();
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.addTransform (AffineTransform::scale (scale));
    const Point<float> c (1515.f - designBounds().getX(), 680.f - designBounds().getY());
    const float start = degreesToRadians (225.f), sweep = degreesToRadians (270.f);
    const float pos = (float) valueToProportionOfLength (getValue());
    const float ang = start + pos * sweep;

    Path track; track.addCentredArc (c.x, c.y, 70.f, 70.f, 0.f, start, start + sweep, true);
    g.setColour (Colour (0xff070605)); g.strokePath (track, PathStrokeType (7.f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colour (0xff2a2622)); g.strokePath (track, PathStrokeType (1.2f));
    Path val; val.addCentredArc (c.x, c.y, 70.f, 70.f, 0.f, start, ang, true);
    const float k = dimmed ? 0.75f : 1.f;
    for (float w : { 18.f, 12.f, 8.f })
    { g.setColour (Colour::fromFloatRGBA (1.f, 0.42f, 0.15f, 0.07f * k)); g.strokePath (val, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded)); }
    g.setColour (Colour::fromFloatRGBA (0.95f, 0.50f, 0.22f, k)); g.strokePath (val, PathStrokeType (4.6f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colour::fromFloatRGBA (1.f, 0.78f, 0.55f, 0.55f * k)); g.strokePath (val, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));

    g.setOpacity (1.f);
    g.drawImageAt (sk.disc, (int) (c.x - (float) sk.disc.getWidth() * 0.5f), (int) (c.y - (float) sk.disc.getHeight() * 0.5f));
    const Point<float> p0 (c.x + 24.f * std::sin (ang), c.y - 24.f * std::cos (ang)), p1 (c.x + 40.f * std::sin (ang), c.y - 40.f * std::cos (ang));
    g.setColour (Colours::black.withAlpha (0.35f)); g.drawLine (p0.x + 1, p0.y + 1.5f, p1.x + 1, p1.y + 1.5f, 4.f);
    g.setColour (Colour (0xfff3ead6)); g.drawLine (p0.x, p0.y, p1.x, p1.y, 3.f);
}

// ---------------------------------------------------------------- HornArea
HornArea::HornArea (RangedAudioParameter& p, const float& s, std::function<float()> m) : param (p), scale (s), shownMouth (std::move (m)) {}
void HornArea::setFromMouthX (float mouthX)
{
    const float a = ui::amountForMouthX (mouthX);
    param.setValueNotifyingHost (param.convertTo0to1 (a));
}
void HornArea::mouseDown (const MouseEvent& e)
{
    dragging = true; param.beginChangeGesture();
    const float x = (float) e.x / scale + designBounds().getX();
    grabOffset = shownMouth() - x;                                          // la bouche reste "accrochée" au pointeur
    if (std::abs (grabOffset) > 140.f) { grabOffset = 0.f; setFromMouthX (x); }   // clic loin de la bouche : elle vient au clic
}
void HornArea::mouseDrag (const MouseEvent& e) { setFromMouthX ((float) e.x / scale + designBounds().getX() + grabOffset); }
void HornArea::mouseUp (const MouseEvent&) { if (dragging) { param.endChangeGesture(); dragging = false; } }
void HornArea::mouseDoubleClick (const MouseEvent&)
{
    param.beginChangeGesture(); param.setValueNotifyingHost (param.getDefaultValue()); param.endChangeGesture();
}
void HornArea::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& d)
{
    param.beginChangeGesture();
    param.setValueNotifyingHost (jlimit (0.f, 1.f, param.getValue() + d.deltaY * 0.15f));
    param.endChangeGesture();
}

// ---------------------------------------------------------------- Editor
PavillonEditor::PavillonEditor (PavillonProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      amountParam (p.apvts.getParameter ("amount")),
      horn (*p.apvts.getParameter ("amount"), scale, [this] { return ui::mouthXFor (shownAmount); }),
      output (scale), wide (Rectangle<float> (96.f, 631.f, 40.f, 41.f), Rectangle<float> (86.f, 620.f, 170.f, 64.f), scale),
      autoLink (Rectangle<float> (344.f, 631.f, 40.f, 41.f), Rectangle<float> (334.f, 620.f, 220.f, 64.f), scale),
#if PAVILLON_WIDE_DEBUG
      wideDbg (p.apvts),
#endif
      charBtn { LampButton ("SOFT",  { 97.f, 738.f, 116.f, 54.f }, scale, 1), LampButton ("TONE",  { 229.f, 738.f, 116.f, 54.f }, scale, 2),
                LampButton ("ROUND", { 360.f, 738.f, 116.f, 54.f }, scale, 3), LampButton ("SILK",  { 491.f, 738.f, 116.f, 54.f }, scale, 4) },
      toneBtn { LampButton ("LOW",  { 97.f, 808.f, 144.f, 52.f }, scale, 5), LampButton ("MID",  { 257.f, 808.f, 145.f, 52.f }, scale, 6),
                LampButton ("HIGH", { 418.f, 808.f, 149.f, 52.f }, scale, 7) }
{
    const auto& sk = Skin::get();
    fx.prepare (sk.ear);

    addAndMakeVisible (horn);
    output.setSliderStyle (Slider::RotaryVerticalDrag);
    output.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    output.setRotaryParameters (degreesToRadians (225.f), degreesToRadians (495.f), true);
    output.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (output);
    wide.setButtonText ("WIDE"); autoLink.setButtonText ("AUTO LINK");
    addAndMakeVisible (wide); addAndMakeVisible (autoLink);
#if PAVILLON_WIDE_DEBUG
    addChildComponent (wideDbg);
    wide.onClick = [this] { wideDbg.setVisible (wide.getToggleState()); resized(); };
#endif
    for (int i = 0; i < 4; ++i) { charBox.addItem (charBtn[i].getButtonText(), i + 1); charBtn[i].onClick = [this, i] { charBox.setSelectedItemIndex (i); }; addAndMakeVisible (charBtn[i]); }
    for (int i = 0; i < 3; ++i) { toneBox.addItem (toneBtn[i].getButtonText(), i + 1); toneBtn[i].onClick = [this, i] { toneBox.setSelectedItemIndex (i); }; addAndMakeVisible (toneBtn[i]); }

    outputA = std::make_unique<SA> (proc.apvts, "output", output);
    wideA   = std::make_unique<BA> (proc.apvts, "wide", wide);
    autoA   = std::make_unique<BA> (proc.apvts, "autolink", autoLink);
    charA   = std::make_unique<CA> (proc.apvts, "character", charBox);
    toneA   = std::make_unique<CA> (proc.apvts, "tone", toneBox);
    charBox.onChange = toneBox.onChange = [this] { syncButtons(); };
    syncButtons();
    shownAmount = proc.apvts.getRawParameterValue ("amount")->load();

    setResizable (true, true);
    setResizeLimits (557, 313, 2508, 1411);
    getConstrainer()->setFixedAspectRatio ((double) ui::DW / ui::DH);
    setSize (jlimit (557, 2508, proc.editorW), jlimit (313, 1411, proc.editorH));
    lastMs = Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

PavillonEditor::~PavillonEditor() { proc.editorW = getWidth(); proc.editorH = getHeight(); }

void PavillonEditor::syncButtons()
{
    for (int i = 0; i < 4; ++i) charBtn[i].setToggleState (charBox.getSelectedItemIndex() == i, dontSendNotification);
    for (int i = 0; i < 3; ++i) toneBtn[i].setToggleState (toneBox.getSelectedItemIndex() == i, dontSendNotification);
}

void PavillonEditor::resized()
{
    scale = (float) getWidth() / (float) ui::DW;
    bgScaled = Image();
    horn.setBounds (HornArea::designBounds().transformedBy (AffineTransform::scale (scale)).getSmallestIntegerContainer());
    output.setBounds (KnobSlider::designBounds().transformedBy (AffineTransform::scale (scale)).getSmallestIntegerContainer());
#if PAVILLON_WIDE_DEBUG
    wideDbg.setBounds (getLocalBounds().removeFromRight (juce::jmin (330, getWidth() / 2)).removeFromTop (juce::jmin (getHeight() - 8, 270)).reduced (4));
    wideDbg.toFront (false);
#endif
    wide.setBounds (wide.boundsFor (scale)); autoLink.setBounds (autoLink.boundsFor (scale));
    for (auto& b : charBtn) b.setBounds (b.boundsFor (scale));
    for (auto& b : toneBtn) b.setBounds (b.boundsFor (scale));
}

void PavillonEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const float dt = jlimit (0.001f, 0.1f, (float) ((now - lastMs) * 0.001)); lastMs = now;
    step (dt);
    repaint();
}

void PavillonEditor::step (float dt)
{
    time += dt;
    const float amt = proc.apvts.getRawParameterValue ("amount")->load();
    // le cône suit le paramètre avec un peu d'inertie (mouvement fluide, y compris en automation)
    shownAmount += (amt - shownAmount) * jmin (1.f, dt * 16.f);

    auto smooth = [dt] (float& v, float target, float up, float down) { v += (target - v) * jmin (1.f, dt * (target > v ? up : down)); };
    smooth (level, proc.engine.meterPeak.load(), 40.f, 5.f);
    smooth (sat, proc.engine.meterSat.load(), 20.f, 3.f);
    smooth (gr, proc.engine.meterGR.load(), 20.f, 4.f);

    // chaleur de l'oreille : monte avec le dosage (et les pointes de saturation), inertie thermique lente
    const float target = jlimit (0.f, 1.f, std::pow (sstep (0.06f, 1.0f, amt), 1.1f) * 0.92f + 0.22f * sat * sstep (0.1f, 0.5f, amt));
    smooth (heat, target, 1.6f, 0.9f);

    const bool link = autoLink.getToggleState();
    if (link) output.setValue (pavillon::autoLinkDb (amt), dontSendNotification);
    else if (! output.isMouseButtonDown())
    {
        const double manual = (double) proc.apvts.getRawParameterValue ("output")->load();
        if (std::abs (output.getValue() - manual) > 0.001) output.setValue (manual, dontSendNotification);
    }
    output.dimmed = link;
    output.repaint();

    smooth (ledGlow, jlimit (0.f, 1.f, sat * 1.6f + gr / 12.f), 25.f, 4.f);
    for (auto& b : charBtn) if (b.tick (dt)) b.repaint();
    for (auto& b : toneBtn) if (b.tick (dt)) b.repaint();
    if (wide.tick (dt)) wide.repaint();
    if (autoLink.tick (dt)) autoLink.repaint();
}

void PavillonEditor::drawBeam (Graphics& g, float mouthX, float mouthHalf, float t)
{
    juce::ignoreUnused (t);
    const float cy = ui::hornAxisY, earX = 1335.f, earHalf = 215.f;
    const float x0 = mouthX - 6.f, h0 = mouthHalf * 0.80f;
    const float bx = std::floor (x0), by = std::floor (cy - earHalf) - 2.f;
    const int W2 = jmax (2, (int) ((earX - bx) / 2.f)), H2 = (int) ((earHalf * 2.f + 4.f) / 2.f);

    // rendu demi-résolution avec tramage (évite les marches visibles sur les dégradés très sombres)
    if (beamImg.getWidth() != W2 || beamImg.getHeight() != H2) beamImg = Image (Image::ARGB, W2, H2, true);
    Image::BitmapData bd (beamImg, Image::BitmapData::writeOnly);
    const Colour tint = Colour (150, 142, 130).interpolatedWith (Colour (255, 150, 95), heat * 0.55f);
    const float tr = tint.getFloatRed(), tg = tint.getFloatGreen(), tb = tint.getFloatBlue();
    const float aStart = 0.30f + 0.10f * level, aEnd = 0.075f;
    uint32 rng = 12345u;
    for (int j = 0; j < H2; ++j)
    {
        auto* line = (PixelARGB*) bd.getLinePointer (j);
        const float y = by + (float) j * 2.f + 1.f;
        for (int i = 0; i < W2; ++i)
        {
            const float x = bx + (float) i * 2.f + 1.f;
            const float u = jlimit (0.f, 1.f, (x - x0) / (earX - x0));
            const float half = h0 + (earHalf - h0) * u;
            const float d = std::abs (y - cy) / half;
            float al = 0.f;
            if (d < 1.f && x > x0)
                al = (aStart + (aEnd - aStart) * u) * sstep (1.0f, 0.45f, d) * (1.f - sstep (0.80f, 1.0f, u)) * (0.92f + 0.08f * std::sin (d * 23.f));
            rng = rng * 1664525u + 1013904223u;
            const float dither = (float) (rng >> 8) / 16777216.f;
            const int a8 = jlimit (0, 255, (int) (al * 255.f + dither));
            const float k = (float) a8 / 255.f;
            line[i].setARGB ((uint8) a8, (uint8) jlimit (0.f, 255.f, tr * k * 255.f + dither), (uint8) jlimit (0.f, 255.f, tg * k * 255.f + dither), (uint8) jlimit (0.f, 255.f, tb * k * 255.f + dither));
        }
    }
    g.setOpacity (1.f);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (beamImg, Rectangle<float> (bx, by, (float) W2 * 2.f, (float) H2 * 2.f));
}

void PavillonEditor::drawMeter (Graphics& g)
{
    const float db = Decibels::gainToDecibels (level, -60.f);
    const float x0 = 702.f, x1 = 1337.f + 18.2f * jmin (0.f, db);
    if (x1 > x0)
    {
        Rectangle<float> r (x0, 781.f, jmin (1334.f, x1) - x0, 24.f);
        g.setGradientFill (ColourGradient (Colour (0xffb8863a), x0, 0.f, Colour (0xffe5482b), 1337.f, 0.f, false));
        g.setOpacity (0.78f); g.fillRoundedRectangle (r, 2.f);
        g.setColour (Colours::white.withAlpha (0.10f)); g.fillRect (r.removeFromTop (6.f));
    }
    g.setColour (Colour (0xffe9e0cf)); // repères (par-dessus le remplissage)
    for (float x : { 1010.f, 1225.f, 1283.f, 1337.f }) g.fillRect (x - 1.f, 778.f, 2.f, 30.f);
    // voyant de saturation
    if (ledGlow > 0.01f)
    {
        const Point<float> c (1377.f, 793.f);
        g.setGradientFill (ColourGradient (Colour::fromFloatRGBA (1.f, 0.38f, 0.14f, 0.85f * ledGlow), c.x, c.y, Colour::fromFloatRGBA (1.f, 0.3f, 0.1f, 0.f), c.x + 34.f, c.y, true));
        g.fillEllipse (c.x - 34.f, c.y - 34.f, 68.f, 68.f);
        g.setColour (Colour::fromFloatRGBA (1.f, 0.55f, 0.25f, 0.9f * ledGlow)); g.fillEllipse (c.x - 9.f, c.y - 9.f, 18.f, 18.f);
    }
}

void PavillonEditor::paint (Graphics& g)
{
    const auto& sk = Skin::get();
    {
        // fond rendu a la resolution PHYSIQUE (retina) puis reduit par paliers de 2 : texte et bords nets
        const float ps = (float) g.getInternalContext().getPhysicalPixelScaleFactor();
        const int pw = jmax (1, roundToInt (getWidth() * ps)), ph = jmax (1, roundToInt (getHeight() * ps));
        if (bgScaled.getWidth() != pw || bgScaled.getHeight() != ph)
        {
            Image cur = sk.bg;
            while (cur.getWidth() > pw * 2)
            {
                Image half (Image::ARGB, (cur.getWidth() + 1) / 2, (cur.getHeight() + 1) / 2, false);
                Graphics hg (half);
                hg.setImageResamplingQuality (Graphics::highResamplingQuality);
                hg.drawImage (cur, half.getBounds().toFloat());
                cur = half;
            }
            bgScaled = Image (Image::ARGB, pw, ph, false);
            Graphics bg (bgScaled);
            bg.setImageResamplingQuality (Graphics::highResamplingQuality);
            bg.drawImage (cur, bgScaled.getBounds().toFloat());
        }
        g.saveState();
        g.addTransform (AffineTransform::scale (1.0f / ps));
        g.drawImageAt (bgScaled, 0, 0);
        g.restoreState();
    }
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.addTransform (AffineTransform::scale (scale));

    // --- pavillon : étirement depuis la gorge ; la bouche (poignée) suit amount
    const float mouthX = ui::mouthXFor (shownAmount);
    const float sx = (mouthX - ui::hornThroatX) / (ui::hornSrcMouthX - ui::hornThroatX);
    const float sy = std::pow (sx, 0.5f);
    const auto T = AffineTransform::translation (-ui::hornThroatX, -ui::hornAxisY).scaled (sx, sy).translated (ui::hornThroatX, ui::hornAxisY);
    const float mouthHalf = 168.f * sy;

    drawBeam (g, mouthX, mouthHalf, time);

    // ombre portée douce du pavillon sur la plaque
    {
        g.saveState();
        g.setColour (Colours::black.withAlpha (0.42f));
        g.drawImageTransformed (sk.horn, AffineTransform::translation (ui::hornSrcX, ui::hornSrcY).followedBy (T).translated (10.f, 26.f), true);
        g.restoreState();
    }
    g.setOpacity (1.f);
    g.drawImageTransformed (sk.horn, AffineTransform::translation (ui::hornSrcX, ui::hornSrcY).followedBy (T));

    // --- oreille qui chauffe + fumée
    g.setOpacity (1.f);
    const Point<float> earTL (1459.f - (float) fx.width() * 0.5f, 378.f - (float) fx.height() * 0.5f);
    fx.paintEar (g, earTL, heat, time);
    fx.paintSmoke (g, Rectangle<float> (1230.f, 30.f, 420.f, 560.f), earTL, heat, time);

    // --- textes dynamiques
    g.setColour (kCream);
    g.setFont (uiFont (30.f));
    g.drawText ("AMOUNT", Rectangle<float> (1380.f, 82.f, 140.f, 40.f), Justification::centredLeft, false);
    g.setFont (uiFont (30.f, true));
    g.drawText (String (roundToInt (shownAmount * 100.f)) + " %", Rectangle<float> (1500.f, 82.f, 88.f, 40.f), Justification::centredRight, false);
    const bool link = autoLink.getToggleState();
    g.setColour (Colour (0xffd9cfba)); g.setFont (uiFont (26.f));
    g.drawText ((link ? "AUTO " : "OUT ") + String (output.getValue(), 1) + " dB", Rectangle<float> (1420.f, 750.f, 180.f, 40.f), Justification::centred, false);

    drawMeter (g);
}
