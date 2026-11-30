#include "SparkProcessor.h"
#include "SparkEditor.h"
#include "RandSparkPresets.h"

namespace id = sparams::id;

static std::vector<rpreset::FactoryPreset> factoryPresets()
{
    return rpreset::readFactory (RandSparkPresets::namedResourceListSize, RandSparkPresets::namedResourceList,
                                 RandSparkPresets::originalFilenames,
                                 [] (const char* n, int& sz) { return RandSparkPresets::getNamedResource (n, sz); });
}

RandSparkProcessor::RandSparkProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RandSpark", sparams::createLayout()),
      presets (*this, apvts, "RandSpark", factoryPresets(), { id::reset })
{
    for (auto& d : drift) d.store (0.0f);
    presets.loadStartup();
}

bool RandSparkProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

rnd::SparkParams RandSparkProcessor::readParams (juce::AudioProcessorValueTreeState& s)
{
    // valeur ramenée à 1e-4 près : même rendu quel que soit l'aller-retour normalisé de l'hôte
    auto g = [&s] (const char* pid)
    {
        auto* v = s.getRawParameterValue (pid);
        return v != nullptr ? std::round ((double) v->load (std::memory_order_relaxed) * 1.0e4) * 1.0e-4 : 0.0;
    };
    auto b = [&g] (const char* pid) { return g (pid) > 0.5; };
    auto i = [&g] (const char* pid) { return (int) std::lround (g (pid)); };
    rnd::SparkParams p;
    p.mix = g (id::mix); p.outDb = g (id::out); p.width = g (id::width);
    p.seed = std::round (g (id::seed)); p.seedlock = b (id::seedlock);
    p.mode = i (id::mode); p.grid = i (id::grid); p.atkGateDb = g (id::atkGate);
    p.sOn = b (id::sOn); p.sRate = g (id::sRate); p.sBurst = g (id::sBurst);
    p.sLenLo = g (id::sLenLo); p.sLenHi = g (id::sLenHi); p.sBack = g (id::sBack);
    p.sReverse = g (id::sReverse); p.sPitchLo = g (id::sPitchLo); p.sPitchHi = g (id::sPitchHi);
    p.sHarm = b (id::sHarm); p.sStutter = i (id::sStutter); p.sCrush = g (id::sCrush);
    p.sDecay = g (id::sDecay); p.sLevelDb = g (id::sLevel);
    p.cOn = b (id::cOn); p.cRate = g (id::cRate); p.cLenLo = g (id::cLenLo); p.cLenHi = g (id::cLenHi);
    p.cPitchLo = g (id::cPitchLo); p.cPitchHi = g (id::cPitchHi); p.cRange = g (id::cRange);
    for (int k = 0; k < 5; ++k) p.cWeights[k] = g (id::cWeights[k]);
    p.cRough = g (id::cRough); p.cSize = g (id::cSize); p.cLevelDb = g (id::cLevel);
    p.vOn = b (id::vOn); p.vSource = i (id::vSource); p.vRate = g (id::vRate);
    static const int bands[] = { 8, 16, 24, 32 };
    p.vBands = bands[juce::jlimit (0, 3, i (id::vBands))];
    p.vFormant = g (id::vFormant); p.vReleaseMs = g (id::vRelease); p.vMix = g (id::vMix); p.vSib = g (id::vSib);
    p.mDepth = g (id::mDepth); p.mSpeed = g (id::mSpeed);
    return p;
}

void RandSparkProcessor::prepareToPlay (double sampleRate, int)
{
    // tampon alloué ici seulement (jamais dans processBlock)
    if (! juce::exactlyEqual (sampleRate, sr))
    {
        sr = sampleRate;
        engine.setParams (readParams (apvts));
        engine.prepare (sr);
    }
    engine.setParams (readParams (apvts));
}

void RandSparkProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    engine.setParams (readParams (apvts));
    const int n = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();

    rnd::SparkContext ctx;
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
    float peak = 0.0f;
    for (int k = 0; k < n; ++k)
    {
        const double inL = L[k], inR = R != nullptr ? R[k] : L[k];
        ctx.ppq = ppq0 + k * ppqPerSample;
        double oL, oR;
        engine.process (inL, inR, oL, oR, ctx);
        if (R != nullptr)
        {
            L[k] = (float) oL;
            R[k] = (float) oR;
        }
        else
            L[k] = (float) (0.5 * (oL + oR));
        peak = std::max (peak, (float) std::max (std::fabs (oL), std::fabs (oR)));
    }
    nowSeconds.store (engine.timeSeconds(), std::memory_order_relaxed);
    for (int d = 0; d < 3; ++d) drift[(size_t) d].store ((float) engine.driftValue (d), std::memory_order_relaxed);
    outLevel.store (peak, std::memory_order_relaxed);
    sparksActive.store (engine.activeSparks(), std::memory_order_relaxed);
    criesActive.store (engine.activeCries(), std::memory_order_relaxed);
}

void RandSparkProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 1, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void RandSparkProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.markClean();
        }
}

juce::AudioProcessorEditor* RandSparkProcessor::createEditor() { return new RandSparkEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RandSparkProcessor(); }
