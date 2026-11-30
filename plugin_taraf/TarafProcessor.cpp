#include "TarafProcessor.h"
#include "TarafEditor.h"
#include "RandTarafPresets.h"

namespace id = tparams::id;

static std::vector<rpreset::FactoryPreset> factoryPresets()
{
    return rpreset::readFactory (RandTarafPresets::namedResourceListSize, RandTarafPresets::namedResourceList,
                                 RandTarafPresets::originalFilenames,
                                 [] (const char* n, int& sz) { return RandTarafPresets::getNamedResource (n, sz); });
}

RandTarafProcessor::RandTarafProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RandTaraf", tparams::createLayout()),
      presets (*this, apvts, "RandTaraf", factoryPresets(), { id::reset })
{
    for (auto& v : level) v.store (0.0f);
    for (auto& v : midi) v.store (0.0f);
    presets.loadStartup();
}

bool RandTarafProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

rnd::TarafParams RandTarafProcessor::readParams (juce::AudioProcessorValueTreeState& s)
{
    auto g = [&s] (const char* pid)
    {
        auto* v = s.getRawParameterValue (pid);
        return v != nullptr ? std::round ((double) v->load (std::memory_order_relaxed) * 1.0e4) * 1.0e-4 : 0.0;
    };
    auto i = [&g] (const char* pid) { return (int) std::lround (g (pid)); };
    rnd::TarafParams p;
    p.strings = i (id::strings); p.scale = i (id::scale); p.root = i (id::root); p.reg = i (id::reg);
    p.sympathy = g (id::sympathy); p.sustain = g (id::sustain); p.bright = g (id::bright); p.chorus = g (id::chorus);
    p.jawari = g (id::jawari); p.drift = g (id::drift); p.driftSpeed = g (id::driftSpeed);
    p.rain = g (id::rain); p.rainLevelDb = g (id::rainLevel); p.mix = g (id::mix); p.width = g (id::width); p.outDb = g (id::out);
    p.seed = std::round (g (id::seed)); p.seedlock = g (id::seedlock) > 0.5;
    return p;
}

void RandTarafProcessor::prepareToPlay (double sampleRate, int)
{
    if (! juce::exactlyEqual (sampleRate, sr))
    {
        sr = sampleRate;
        engine.setParams (readParams (apvts));
        engine.prepare (sr);
    }
    engine.setParams (readParams (apvts));
}

void RandTarafProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiBuf)
{
    juce::ScopedNoDenormals noDenormals;
    midiBuf.clear();
    engine.setParams (readParams (apvts));
    const int n = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) playing = pos->getIsPlaying();
    if (playing && ! lastPlaying) engine.transportStarted();
    lastPlaying = playing;
    const bool rs = apvts.getRawParameterValue (id::reset)->load() > 0.5f;
    if (rs && ! lastReset) engine.reseed();
    lastReset = rs;

    float* L = buffer.getWritePointer (0);
    float* R = nch > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int k = 0; k < n; ++k)
    {
        const double inL = L[k], inR = R != nullptr ? R[k] : L[k];
        double oL, oR;
        engine.process (inL, inR, oL, oR);
        if (R != nullptr) { L[k] = (float) oL; R[k] = (float) oR; }
        else L[k] = (float) (0.5 * (oL + oR));
    }
    const int ns = engine.numStrings();
    numStrings.store (ns, std::memory_order_relaxed);
    for (int k = 0; k < ns; ++k)
    {
        level[(size_t) k].store ((float) engine.stringLevel (k), std::memory_order_relaxed);
        midi[(size_t) k].store ((float) engine.stringMidi (k), std::memory_order_relaxed);
    }
}

void RandTarafProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 1, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void RandTarafProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.markClean();
        }
}

juce::AudioProcessorEditor* RandTarafProcessor::createEditor() { return new RandTarafEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RandTarafProcessor(); }
