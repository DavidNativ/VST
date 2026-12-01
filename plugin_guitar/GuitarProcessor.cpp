#include "GuitarProcessor.h"
#include "GuitarEditor.h"

using gparams::p;
#include "RandGuitarPresets.h"

namespace id = gparams::id;

static std::vector<rpreset::FactoryPreset> factoryPresets()
{
    return rpreset::readFactory (RandGuitarPresets::namedResourceListSize, RandGuitarPresets::namedResourceList,
                                 RandGuitarPresets::originalFilenames,
                                 [] (const char* n, int& sz) { return RandGuitarPresets::getNamedResource (n, sz); });
}

RandGuitarProcessor::RandGuitarProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RandGuitar", gparams::createLayout()),
      presets (*this, apvts, "RandGuitar", factoryPresets(), { id::reset })
{
    for (auto* prm : getParameters())
        if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm))
            raws[w->paramID].p = apvts.getRawParameterValue (w->paramID);
    for (auto& v : overview) v.store (0.0f);
    for (auto& v : grainAgo) v.store (0.0f);
    for (auto& v : grainOn) v.store (false);
    setLatencySamples (rnd::RandGuitar::kLatency);  // constante : 28 échantillons dans tous les modes
    presets.loadStartup();
}

RandGuitarProcessor::Raw& RandGuitarProcessor::raw (const juce::String& pid)
{
    auto it = raws.find (pid);
    jassert (it != raws.end());
    return it->second;
}

bool RandGuitarProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void RandGuitarProcessor::readParams()
{
    auto g = [this] (const juce::String& pid) { return raw (pid).get(); };
    gp.order = (int) std::lround (g (id::order));
    gp.outDb = g (id::outGain);
    gp.attackGateDb = g (id::atkGate);
    gp.attackSens = g (id::atkSens);
    auto clock = [&] (const char* pre, rnd::EventClockParams& c)
    {
        c.mode = (int) std::lround (g (p (pre, "mode")));
        c.durlo = g (p (pre, "durlo")); c.durhi = g (p (pre, "durhi"));
        c.durdist = g (p (pre, "durdist")); c.grid = g (p (pre, "grid"));
        c.smoothMs = g (p (pre, "smooth"));
        c.seed = std::round (g (p (pre, "seed"))); c.seedlock = g (p (pre, "seedlock"));
    };
    auto& d = gp.dist;
    d.enabled = g (p ("d_", "on")) > 0.5;
    clock ("d_", d.clock);
    for (int i = 0; i < rnd::DistFamilyCount; ++i)
        d.weights[i] = g (p ("d_", gparams::kFamilyIds[i]));
    d.driveLo = g (p ("d_", "drivelo")); d.driveHi = g (p ("d_", "drivehi"));
    d.biasMax = g (p ("d_", "bias"));
    d.toneLo = g (p ("d_", "tonelo")); d.toneHi = g (p ("d_", "tonehi"));
    d.levelComp = g (p ("d_", "comp")) > 0.5;
    d.mix = g (p ("d_", "mix")); d.outDb = g (p ("d_", "out"));
    const int osIdx = (int) std::lround (g (p ("d_", "os")));
    osWanted = osIdx == 0 ? 1 : osIdx == 1 ? 2 : 4;

    auto& r = gp.gran;
    r.enabled = g (p ("g_", "on")) > 0.5;
    clock ("g_", r.clock);
    r.backLo = g (p ("g_", "backlo")); r.backHi = g (p ("g_", "backhi"));
    r.speedLo = g (p ("g_", "speedlo")); r.speedHi = g (p ("g_", "speedhi"));
    r.harmonic = g (p ("g_", "harm")) > 0.5;
    r.reverseProb = g (p ("g_", "reverse"));
    r.envelope = (int) std::lround (g (p ("g_", "env")));
    r.gainLo = g (p ("g_", "gainlo")); r.gainHi = g (p ("g_", "gainhi"));
    r.silenceProb = g (p ("g_", "silence"));
    r.layers = (int) std::lround (g (p ("g_", "layers")));
    r.freeze = g (p ("g_", "freeze")) > 0.5;
    r.mix = g (p ("g_", "mix")); r.outDb = g (p ("g_", "out"));
    guitar.setParams (gp);
}

void RandGuitarProcessor::prepareToPlay (double sampleRate, int)
{
    readParams();
    if (! juce::exactlyEqual (sampleRate, sr))
    {
        sr = sampleRate;
        guitar.prepare (sr, osWanted);
        guitar.setParams (gp);
        guitar.resetEvents();
    }
    switchGain = 1.0;
    switchPhase = 0;
}

void RandGuitarProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    readParams();
    const int n = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();

    // transport : position, tempo ; reset au lancement (Graine fixe ou Tempo)
    rnd::EventContext ctx;
    double ppq0 = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            ctx.playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) ctx.bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq0 = *q;
            else ctx.playing = false;
        }
    if (ctx.playing && ! lastPlaying)
        guitar.transportStarted();
    lastPlaying = ctx.playing;
    const bool rs = raw (id::reset).get() > 0.5;
    if (rs && ! lastReset)
        guitar.resetEvents();
    lastReset = rs;

    // changement de qualité (x1/x2/x4) : fondu de sortie 5 ms, bascule, fondu d'entrée (la latence ne change pas)
    if (osWanted != guitar.oversampling() && switchPhase == 0)
        switchPhase = 1;
    const double step = 1.0 / std::max (1.0, 0.005 * sr);

    float* L = buffer.getWritePointer (0);
    float* R = nch > 1 ? buffer.getWritePointer (1) : nullptr;
    const double ppqPerSample = ctx.bpm / 60.0 / sr;
    for (int i = 0; i < n; ++i)
    {
        double l = L[i], r = R != nullptr ? R[i] : L[i];
        const float inPeak = (float) std::max (std::fabs (l), std::fabs (r));   // ce que le tampon enregistre
        ctx.ppq = ppq0 + i * ppqPerSample;
        guitar.process (l, r, ctx);
        if (switchPhase == 1)
        {
            switchGain -= step;
            if (switchGain <= 0.0) { switchGain = 0.0; guitar.setOversampling (osWanted); switchPhase = 2; }
        }
        else if (switchPhase == 2)
        {
            switchGain += step;
            if (switchGain >= 1.0) { switchGain = 1.0; switchPhase = 0; }
        }
        l *= switchGain; r *= switchGain;
        L[i] = (float) l;
        if (R != nullptr) R[i] = (float) r;

        // aperçu du tampon : crête de l'entrée par case (8 s / kOverview)
        overviewPeak = std::max (overviewPeak, inPeak);
        if (++overviewCount >= (int64_t) (rnd::RandGranular::kBufferSeconds * sr / kOverview) && ! gp.gran.freeze)
        {
            overview[(size_t) overviewCursor].store (overviewPeak, std::memory_order_relaxed);
            overviewCursor = (overviewCursor + 1) % kOverview;
            overviewHead.store (overviewCursor, std::memory_order_relaxed);
            overviewPeak = 0.0f;
            overviewCount = 0;
        }
    }
    updateViews();
}

void RandGuitarProcessor::updateViews()
{
    const auto& c = guitar.distortion().currentCurve();
    curveView.family.store (c.family, std::memory_order_relaxed);
    curveView.drive.store ((float) c.drive, std::memory_order_relaxed);
    curveView.bias.store ((float) c.bias, std::memory_order_relaxed);
    curveView.aux.store ((float) c.aux, std::memory_order_relaxed);
    curveView.bits.store ((float) c.crushBits, std::memory_order_relaxed);
    curveView.comp.store ((float) c.comp, std::memory_order_relaxed);
    distEvents.store ((int) guitar.distortion().eventCount(), std::memory_order_relaxed);
    const auto& g = guitar.granular();
    const int nl = std::max (1, std::min (rnd::RandGranular::kMaxLayers, gp.gran.layers));
    layersShown.store (nl, std::memory_order_relaxed);
    frozenShown.store (gp.gran.freeze, std::memory_order_relaxed);
    for (int k = 0; k < rnd::RandGranular::kMaxLayers; ++k)
    {
        const double ago = ((double) g.writeHead() - g.grainReadPos (k)) / sr;
        grainAgo[(size_t) k].store ((float) ago, std::memory_order_relaxed);
        grainOn[(size_t) k].store (k < nl && gp.gran.enabled && ! g.grainSilent (k), std::memory_order_relaxed);
    }
}

void RandGuitarProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 1, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void RandGuitarProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.markClean();
        }
}

juce::AudioProcessorEditor* RandGuitarProcessor::createEditor() { return new RandGuitarEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RandGuitarProcessor(); }
