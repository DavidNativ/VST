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
    engine.setCustom (&custom);
    // les motifs perso voyagent avec les presets (élément PATTERNS) ; un preset sans motifs = motifs d'origine
    presets.saveExtra = [this] (juce::XmlElement& x) { x.addChildElement (patternsXml().release()); };
    presets.loadExtra = [this] (const juce::XmlElement& x) { patternsFromXml (x.getChildByName ("PATTERNS")); };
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
    {
        xml->addChildElement (patternsXml().release());   // motifs perso (hors paramètres)
        copyXmlToBinary (*xml, dest);
    }
}

// ---------------------------------------------------------------- motifs perso
void RandFlamencoProcessor::edited() { presets.extraDirty.store (true); }

void RandFlamencoProcessor::setCustomOn (int palo, bool on)
{
    palo = clampPalo (palo);
    if (on && custom.isEmpty (palo)) custom.loadFactory (palo);
    custom.palo[palo].on.store (on);
    edited();
}

int RandFlamencoProcessor::cell (int palo, int inst, int step) const
{
    palo = clampPalo (palo);
    if (inst < 0 || inst >= rnd::InstCount || step < 0 || step >= rnd::FlamencoCustom::kSteps) return 0;
    if (custom.palo[palo].on.load()) return custom.palo[palo].cells[inst][step].load();
    const char* line = rnd::paloPattern (palo).line[inst];
    const int len = line != nullptr ? (int) std::strlen (line) : 0;
    return len > 0 && step < rnd::FlamencoCustom::steps (palo) ? rnd::FlamencoCustom::fromChar (line[step % len]) : 0;
}

void RandFlamencoProcessor::setCell (int palo, int inst, int step, int v)
{
    palo = clampPalo (palo);
    if (inst < 0 || inst >= rnd::InstCount || step < 0 || step >= rnd::FlamencoCustom::kSteps) return;
    if (! customOn (palo)) setCustomOn (palo, true);
    custom.palo[palo].cells[inst][step].store ((int8_t) juce::jlimit (0, 3, v));
    edited();
}

uint32_t RandFlamencoProcessor::accents (int palo) const
{
    palo = clampPalo (palo);
    return custom.palo[palo].on.load() ? custom.palo[palo].accents.load() : rnd::paloDef (palo).accents;
}

void RandFlamencoProcessor::setAccent (int palo, int beat, bool on)
{
    palo = clampPalo (palo);
    if (beat < 0 || beat >= rnd::paloDef (palo).beats) return;
    if (! customOn (palo)) setCustomOn (palo, true);
    auto a = custom.palo[palo].accents.load();
    a = on ? (a | (1u << beat)) : (a & ~(1u << beat));
    custom.palo[palo].accents.store (a);
    edited();
}

void RandFlamencoProcessor::copyFactory (int palo) { custom.loadFactory (clampPalo (palo)); edited(); }
void RandFlamencoProcessor::clearPattern (int palo)
{
    palo = clampPalo (palo);
    custom.clear (palo);
    custom.palo[palo].on.store (true);
    edited();
}

// <PATTERNS><PALO i="0" on="1" accents="2340"><INST k="0" cells="..X.x..."/>…</PALO></PATTERNS>
std::unique_ptr<juce::XmlElement> RandFlamencoProcessor::patternsXml() const
{
    auto x = std::make_unique<juce::XmlElement> ("PATTERNS");
    for (int p = 0; p < rnd::PaloCount; ++p)
    {
        if (! custom.palo[p].on.load() && custom.isEmpty (p)) continue;
        auto* e = x->createNewChildElement ("PALO");
        e->setAttribute ("i", p);
        e->setAttribute ("on", custom.palo[p].on.load() ? 1 : 0);
        e->setAttribute ("accents", (int) custom.palo[p].accents.load());
        const int n = rnd::FlamencoCustom::steps (p);
        for (int k = 0; k < rnd::InstCount; ++k)
        {
            juce::String line;
            for (int st = 0; st < n; ++st) line << rnd::FlamencoCustom::toChar (custom.palo[p].cells[k][st].load());
            if (line.containsAnyOf ("xX?"))
            {
                auto* c = e->createNewChildElement ("INST");
                c->setAttribute ("k", k);
                c->setAttribute ("cells", line);
            }
        }
    }
    return x;
}

void RandFlamencoProcessor::patternsFromXml (const juce::XmlElement* x)
{
    for (int p = 0; p < rnd::PaloCount; ++p)
    {
        custom.palo[p].on.store (false);
        custom.clear (p);
    }
    if (x != nullptr)
        for (auto* e : x->getChildWithTagNameIterator ("PALO"))
        {
            const int p = e->getIntAttribute ("i", -1);
            if (p < 0 || p >= rnd::PaloCount) continue;
            custom.palo[p].accents.store ((uint32_t) e->getIntAttribute ("accents", 0));
            for (auto* c : e->getChildWithTagNameIterator ("INST"))
            {
                const int k = c->getIntAttribute ("k", -1);
                if (k < 0 || k >= rnd::InstCount) continue;
                const auto line = c->getStringAttribute ("cells");
                for (int st = 0; st < line.length() && st < rnd::FlamencoCustom::kSteps; ++st)
                    custom.palo[p].cells[k][st].store (rnd::FlamencoCustom::fromChar ((char) line[st]));
            }
            custom.palo[p].on.store (e->getIntAttribute ("on", 0) != 0);
        }
}

void RandFlamencoProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            patternsFromXml (xml->getChildByName ("PATTERNS"));
            if (auto* pt = xml->getChildByName ("PATTERNS")) xml->removeChildElement (pt, true);   // hors de l'état des paramètres
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.markClean();
        }
}

juce::AudioProcessorEditor* RandFlamencoProcessor::createEditor() { return new RandFlamencoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RandFlamencoProcessor(); }
