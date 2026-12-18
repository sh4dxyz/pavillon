#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout PavillonProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "amount", 1 }, "Amount",
           NormalisableRange<float> (0.f, 1.f, 0.001f), 0.5f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "character", 1 }, "Character",
           StringArray { "SOFT", "TONE", "ROUND", "SILK" }, 3));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "tone", 1 }, "Tone",
           StringArray { "LOW", "MID", "HIGH" }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "wide", 1 }, "Wide", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "autolink", 1 }, "Auto Link", true));
    // réglages internes de WIDE (indépendants, non affichés dans l'interface pour l'instant)
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, "Wide Width",
           NormalisableRange<float> (0.f, 1.f, 0.001f), 0.85f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "space", 1 }, "Wide Space",
           NormalisableRange<float> (0.f, 1.f, 0.001f), 0.6f));
    // reglages de debug WIDE (panneau WideDebug.h, a retirer avant commercialisation)
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "walgo", 1 }, "Wide Algo",
           StringArray { "IMAGER (Ozone-like)", "HAAS", "M/S WIDTH", "DECORRELATOR", "DETUNE", "ROOM", "LEGACY" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wboost", 1 }, "Wide Boost",
           NormalisableRange<float> (0.f, 200.f, 0.1f), 15.f, AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wstz", 1 }, "Wide Stereoize",
           NormalisableRange<float> (0.f, 100.f, 0.1f), 50.f, AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wlow", 1 }, "Wide Low Cut",
           NormalisableRange<float> (20.f, 1000.f, 1.f, 0.4f), 250.f, AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "whaas", 1 }, "Wide Haas",
           NormalisableRange<float> (0.f, 30.f, 0.1f), 12.f, AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wdet", 1 }, "Wide Detune",
           NormalisableRange<float> (0.f, 20.f, 0.1f), 7.f, AudioParameterFloatAttributes().withLabel ("cents")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
           NormalisableRange<float> (-18.f, 12.f, 0.1f), 0.f, AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

PavillonProcessor::PavillonProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PAVILLON", createLayout())
{
}

bool PavillonProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void PavillonProcessor::prepareToPlay (double sr, int bs)
{
    engine.prepare (sr, bs);
    setLatencySamples (engine.getLatency());
}

void PavillonProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    pavillon::Params p;
    p.amount    = apvts.getRawParameterValue ("amount")->load();
    p.character = (int) apvts.getRawParameterValue ("character")->load();
    p.tone      = (int) apvts.getRawParameterValue ("tone")->load();
    p.wide      = apvts.getRawParameterValue ("wide")->load() > 0.5f;
    p.autoLink  = apvts.getRawParameterValue ("autolink")->load() > 0.5f;
    p.width     = apvts.getRawParameterValue ("width")->load();
    p.space     = apvts.getRawParameterValue ("space")->load();
    p.wideAlgo  = (int) apvts.getRawParameterValue ("walgo")->load();
    p.wideBoost = apvts.getRawParameterValue ("wboost")->load() * 0.01f;
    p.stereoize = apvts.getRawParameterValue ("wstz")->load() * 0.01f;
    p.lowCutHz  = apvts.getRawParameterValue ("wlow")->load();
    p.haasMs    = apvts.getRawParameterValue ("whaas")->load();
    p.detuneCents = apvts.getRawParameterValue ("wdet")->load();
    p.outputDb  = apvts.getRawParameterValue ("output")->load();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buf.clear (c, 0, buf.getNumSamples());
    engine.process (buf, p);
}

void PavillonProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("w", editorW, nullptr); state.setProperty ("h", editorH, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void PavillonProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            editorW = juce::jlimit (557, 2508, (int) s.getProperty ("w", 836));
            editorH = juce::jlimit (313, 1411, (int) s.getProperty ("h", 470));
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* PavillonProcessor::createEditor() { return new PavillonEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PavillonProcessor(); }
