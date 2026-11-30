#include "FlamencoProcessor.h"
#include "FlamencoEditor.h"
#include "RandFlamencoPresets.h"

namespace id = fparams::id;

static std::vector<rpreset::FactoryPreset> factoryPresets()
{
    return rpreset::readFactory (RandFlamencoPresets::namedResourceListSize, RandFlamencoPresets::namedResourceList,
                                 RandFlamencoPresets::originalFilenames,
                                 [] (const char* n, int& sz) { return RandFlamencoPresets::getNamedResource (n, sz); });
}

RandFlamencoProcessor::RandFlamencoProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RandFlamenco", fparams::createLayout()),
      presets (*this, apvts, "RandFlamenco", factoryPresets(), { id::reset, id::uno })
{
    presets.loadStartup();
}

bool RandFlamencoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

rnd::FlamencoParams RandFlamencoProcessor::readParams (juce::AudioProcessorValueTreeState& s)
{
    auto g = [&s] (const char* pid)
    {
        auto* v = s.getRawParameterValue (pid);
        return v != nullptr ? std::round ((double) v->load (std::memory_order_relaxed) * 1.0e4) * 1.0e-4 : 0.0;
    };
    auto b = [&g] (const char* pid) { return g (pid) > 0.5; };
    auto i = [&g] (const char* pid) { return (int) std::lround (g (pid)); };
    rnd::FlamencoParams p;
    p.palo = i (id::palo); p.follow = i (id::follow); p.bpm = g (id::bpm); p.sens = g (id::sens);
    p.waitLock = b (id::wait); p.unoPressed = b (id::uno);
    p.seed = std::round (g (id::seed)); p.seedlock = b (id::seedlock);
    p.percOn = b (id::percOn); p.sound = i (id::sound); p.palmeros = g (id::palmeros);
    p.variation = g (id::variation); p.remate = g (id::remate); p.humano = g (id::humano); p.percLevelDb = g (id::percLevel);
    p.jaleo = g (id::jaleo); p.jaleoLevelDb = g (id::jaleoLevel);
    p.abOn = b (id::abOn); p.abMode = i (id::abMode); p.abAmount = g (id::abAmount); p.abSpread = g (id::abSpread);
    p.abLenMs = g (id::abLen); p.abDetune = g (id::abDetune); p.abWidth = g (id::abWidth); p.abLevelDb = g (id::abLevel);
    p.sgOn = b (id::sgOn); p.sgScale = i (id::sgScale); p.sgRoot = i (id::sgRoot);
    for (int k = 0; k < 5; ++k) p.sgWeights[k] = g (id::sgW[k]);
    p.sgDelay = i (id::sgDelay); p.sgProb = g (id::sgProb); p.sgTone = g (id::sgTone); p.sgLevelDb = g (id::sgLevel);
    // « Off » en bas de course : niveau nul
    auto lvl = [] (double v, double lo) { return v <= lo + 0.05 ? -240.0 : v; };
    p.percLevelDb = lvl (p.percLevelDb, -36); p.jaleoLevelDb = lvl (p.jaleoLevelDb, -36);
    p.abLevelDb = lvl (p.abLevelDb, -36); p.sgLevelDb = lvl (p.sgLevelDb, -36);
    p.dryDb = lvl (g (id::dry), -60); p.outDb = g (id::out);
    return p;
}

void RandFlamencoProcessor::prepareToPlay (double sampleRate, int)
{
    if (! juce::exactlyEqual (sampleRate, sr))
    {
        sr = sampleRate;
        engine.setParams (readParams (apvts));
        engine.prepare (sr);
    }
    engine.setParams (readParams (apvts));
}

void RandFlamencoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    engine.setParams (readParams (apvts));
    const int n = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();

    rnd::FlamencoContext ctx;
    double ppq0 = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            ctx.playing = pos->getIsPlaying();
            if (auto bp = pos->getBpm()) ctx.bpm = *bp;
            if (auto q = pos->getPpqPosition()) ppq0 = *q;
            else ctx.playing = false;
        }
    if (ctx.playing && ! lastPlaying)
        engine.transportStarted();
    lastPlaying = ctx.playing;
    const bool rs = apvts.getRawParameterValue (id::reset)->load() > 0.5f;
    if (rs && ! lastReset)
        engine.reseed();
    lastReset = rs;

    float* L = buffer.getWritePointer (0);
    float* R = nch > 1 ? buffer.getWritePointer (1) : nullptr;
    const double ppqPerSample = ctx.bpm / 60.0 / sr;
    for (int k = 0; k < n; ++k)
    {
        const double inL = L[k], inR = R != nullptr ? R[k] : L[k];
        ctx.ppq = ppq0 + k * ppqPerSample;
        double oL, oR;
        engine.process (inL, inR, oL, oR, ctx);
        if (R != nullptr) { L[k] = (float) oL; R[k] = (float) oR; }
        else L[k] = (float) (0.5 * (oL + oR));
    }
    nowSeconds.store (engine.timeSeconds(), std::memory_order_relaxed);
    beat.store (engine.currentBeat(), std::memory_order_relaxed);
    phase.store ((float) engine.beatPhase(), std::memory_order_relaxed);
    tempo.store ((float) engine.tempoBpm(), std::memory_order_relaxed);
    confidence.store ((float) engine.lockConfidence(), std::memory_order_relaxed);
    locked.store (engine.isLocked(), std::memory_order_relaxed);
    answering.store (engine.answering(), std::memory_order_relaxed);
}

void RandFlamencoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 1, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void RandFlamencoProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.markClean();
        }
}

juce::AudioProcessorEditor* RandFlamencoProcessor::createEditor() { return new RandFlamencoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RandFlamencoProcessor(); }
