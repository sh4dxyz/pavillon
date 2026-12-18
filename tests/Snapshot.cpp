// Outil de développement : rend l'éditeur hors-écran en PNG (sans fenêtre) pour vérifier l'interface.
// Usage : PavillonShot out.png width amount heat character tone wide autolink [frames]
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String out = argc > 1 ? argv[1] : "shot.png";
    const int width = argc > 2 ? std::atoi (argv[2]) : 836;
    const float amount = argc > 3 ? (float) std::atof (argv[3]) : 0.5f;
    const float heat = argc > 4 ? (float) std::atof (argv[4]) : -1.f;
    const int character = argc > 5 ? std::atoi (argv[5]) : 0;
    const int tone = argc > 6 ? std::atoi (argv[6]) : 0;
    const bool wide = argc > 7 && std::atoi (argv[7]) != 0;
    const bool link = argc > 8 ? std::atoi (argv[8]) != 0 : true;
    const int frames = argc > 9 ? std::atoi (argv[9]) : 150;

    if (const char* ff = std::getenv ("PAVILLON_FONT")) { juce::MemoryBlock mb; juce::File (ff).loadFileAsData (mb); juce::LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypeface (juce::Typeface::createSystemTypefaceFor (mb.getData(), mb.getSize())); }
    std::printf ("fonts: %d, defaultSans=%s\n", juce::Font::findAllTypefaceNames().size(), juce::Font::getDefaultSansSerifFontName().toRawUTF8());
    PavillonProcessor proc;
    proc.prepareToPlay (48000, 512);
    auto set = [&] (const char* id, float v) { auto* p = proc.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("amount", amount); set ("character", (float) character); set ("tone", (float) tone); set ("wide", wide ? 1.f : 0.f); set ("autolink", link ? 1.f : 0.f);

    // un peu de signal pour alimenter les indicateurs
    juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m;
    for (int k = 0; k < 40; ++k)
    {
        for (int i = 0; i < 512; ++i) { const float v = 0.35f * std::sin (0.13f * (float) (i + k * 512)); b.setSample (0, i, v); b.setSample (1, i, v); }
        proc.processBlock (b, m);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (width, (int) std::lround (width * 941.0 / 1672.0));
    auto* e = dynamic_cast<PavillonEditor*> (ed.get());
    for (int i = 0; i < frames; ++i) { e->advance (1.f / 30.f); if (heat >= 0) e->setHeatForTest (heat); }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File f (out); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
    std::printf ("ecrit %s (%dx%d)\n", out.toRawUTF8(), img.getWidth(), img.getHeight());
    return 0;
}
