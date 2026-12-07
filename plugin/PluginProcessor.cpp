#include "PluginProcessor.h"
#include "RandSynthPresets.h"

static std::vector<rpreset::FactoryPreset> factoryPresets()
{
    return rpreset::readFactory (RandSynthPresets::namedResourceListSize, RandSynthPresets::namedResourceList,
                                 RandSynthPresets::originalFilenames,
                                 [] (const char* n, int& sz) { return RandSynthPresets::getNamedResource (n, sz); });
}
#include "PluginEditor.h"

juce::AudioProcessor::BusesProperties RandSynthProcessor::makeBuses()
{
#if RANDSYNTH_FX
    // effet audio : l'entrée de la piste (guitare) sert de modulateur au vocodeur, et passe aussi en dry
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
#else
    // instrument : entrée principale inutilisée (désactivée), modulateur par l'entrée sidechain (bus auxiliaire)
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), false)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
#endif
}

RandSynthProcessor::RandSynthProcessor()
    : AudioProcessor (makeBuses()),
      apvts (*this, nullptr, "RandSynth", rsparams::createLayout()),
      presets (*this, apvts, "RandSynth", factoryPresets(), { rsparams::id::lfoReset })
{
    auto bind = [this] (Raw& r, const char* pid)
    {
        r.p = apvts.getRawParameterValue (pid);
        jassert (r.p != nullptr);
    };
    namespace id = rsparams::id;
    bind (durlo, id::durlo);       bind (durhi, id::durhi);   bind (durdist, id::durdist); bind (intper, id::intper);
    bind (spread, id::spread);     bind (harm, id::harm);     bind (amplo, id::amplo);     bind (amphi, id::amphi);
    bind (pull, id::pull);         bind (startmode, id::startmode);                        bind (smoo, id::smoo);
    bind (atk, id::atk);           bind (rel, id::rel);
    bind (wsin, id::wsin);         bind (wtri, id::wtri);     bind (wsaw, id::wsaw);       bind (wramp, id::wramp);
    bind (wsqr, id::wsqr);         bind (wsil, id::wsil);
    bind (vol, id::vol);           bind (seed, id::seed);     bind (seedlock, id::seedlock);
    bind (clean, id::clean);       bind (oversample, id::oversample);
    bind (drone, id::drone);       bind (width, id::width);   bind (dpitch, id::dpitch);   bind (detune, id::detune);
    bind (dvoices, id::dvoices);   bind (hpf, id::hpf);
    bind (lDurlo, id::lfoDurlo);   bind (lDurhi, id::lfoDurhi);   bind (lDurdist, id::lfoDurdist); bind (lSync, id::lfoSync);
    bind (lGrid, id::lfoGrid);     bind (lFrqmode, id::lfoFrqmode); bind (lFrqlo, id::lfoFrqlo);   bind (lFrqhi, id::lfoFrqhi);
    bind (lCyclo, id::lfoCyclo);   bind (lCychi, id::lfoCychi);   bind (lAmplo, id::lfoAmplo);     bind (lAmphi, id::lfoAmphi);
    bind (lStartmode, id::lfoStartmode); bind (lPull, id::lfoPull); bind (lSmoo, id::lfoSmoo);
    bind (lWsin, id::lfoWsin);     bind (lWtri, id::lfoWtri);     bind (lWsaw, id::lfoWsaw);       bind (lWramp, id::lfoWramp);
    bind (lWsqr, id::lfoWsqr);     bind (lWsil, id::lfoWsil);     bind (lSeed, id::lfoSeed);       bind (lSeedlock, id::lfoSeedlock);
    bind (lReset, id::lfoReset);   bind (lMode, id::lfoMode);     bind (lOn, id::lfoOn);
    bind (vOn, id::vocOn);         bind (vBands, id::vocBands);   bind (vFmin, id::vocFmin);       bind (vFmax, id::vocFmax);
    bind (vWidth, id::vocWidth);   bind (vAttack, id::vocAttack); bind (vRelease, id::vocRelease); bind (vFormant, id::vocFormant);
    bind (vFlatten, id::vocFlatten); bind (vSib, id::vocSib);     bind (vMix, id::vocMix);         bind (vGain, id::vocGain);
    bind (vDry, id::vocDry);       bind (vAuto, id::vocAuto);
    bind (vSrc, id::vocSource);    bind (vVowel, id::vocVowel);   bind (vVRate, id::vocVowelRate); bind (vVDepth, id::vocVowelDepth);
    bind (vVShape, id::vocVowelShape); bind (vNRate, id::vocNoiseRate); bind (vNDens, id::vocNoiseDensity);
    bind (tOn, id::trkOn);         bind (tSens, id::trkSens);     bind (tConf, id::trkConf);       bind (tLegato, id::trkLegato);
    bind (tGlide, id::trkGlide);   bind (tQuant, id::trkQuant);   bind (tOct, id::trkOct);         bind (tTransp, id::trkTransp);
    for (auto& e : vocEnv)
        e.store (0.0f);
    for (int i = 0; i < 3; ++i)
    {
        mTarget[i].p = apvts.getRawParameterValue (id::modTarget (i));
        mDepth[i].p = apvts.getRawParameterValue (id::modDepth (i));
        mOffset[i].p = apvts.getRawParameterValue (id::modOffset (i));
    }

    for (auto& e : voiceEnv)
        e.store (0.0f);

    startTimerHz (10);  // report de latence (fil de messages)
    presets.loadStartup();   // preset choisi pour les nouvelles instances (l'hôte peut ensuite restaurer sa session)
}

RandSynthProcessor::~RandSynthProcessor()
{
    stopTimer();
}

bool RandSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
#if RANDSYNTH_FX
    const auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == out;
#else
    auto monoStereoOrOff = [] (const juce::AudioChannelSet& s)
    { return s.isDisabled() || s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };
    for (int b = 0; b < layouts.inputBuses.size(); ++b)
        if (! monoStereoOrOff (layouts.getChannelSet (true, b)))
            return false;
    return true;
#endif
}

void RandSynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Graine, options et état : on ne réinitialise le moteur que si la fréquence change
    // (certains hôtes rappellent prepareToPlay sans raison, il ne faut pas couper le son).
    updateEngineParams();
    synth.options().oversample = oversample.get() > 0.5;
    if (! juce::exactlyEqual (sampleRate, lastSampleRate))
    {
        lastSampleRate = sampleRate;
        synth.prepare (sampleRate);
    }
    for (auto* s : { &sVol, &sWidth, &sPitch, &sDetune, &sClean, &sDry })
        s->reset (sampleRate, 0.02);
    sDry.setCurrentAndTargetValue (vDry.get() * 0.01);
    sHpf.reset (sampleRate, 0.03);
    sHpf.setCurrentAndTargetValue (hpf.get());
    hpfIc1[0] = hpfIc1[1] = hpfIc2[0] = hpfIc2[1] = 0.0;
    hpfWasOn = hpf.get() > 20.5;
    modBuf.setSize (1, juce::jmax (1, samplesPerBlock), false, true, true);
    dryBuf.setSize (2, juce::jmax (1, samplesPerBlock), false, true, true);
    vocoder.prepare (sampleRate);
    updateVocoderParams();
    tracker.prepare (sampleRate);
    updateTrackerParams();
    sVol.setCurrentAndTargetValue (vol.get());
    sWidth.setCurrentAndTargetValue (width.get());
    sPitch.setCurrentAndTargetValue (dpitch.get());
    sDetune.setCurrentAndTargetValue (detune.get());
    sClean.setCurrentAndTargetValue (clean.get());
    auto& P = synth.params();
    P.vol = sVol.getCurrentValue(); P.width = sWidth.getCurrentValue(); P.dpitch = sPitch.getCurrentValue();
    P.detune = sDetune.getCurrentValue(); P.clean = sClean.getCurrentValue();
}

// Paramètres lus par le moteur à la création d'un événement ou au note-on : mis à jour une fois par bloc.
void RandSynthProcessor::updateEngineParams()
{
    auto& P = synth.params();
    P.durlo = durlo.get();       P.durhi = durhi.get();     P.durdist = durdist.get();  P.intper = intper.get();
    P.spread = spread.get();     P.harm = harm.get();       P.amplo = amplo.get();      P.amphi = amphi.get();
    P.pull = pull.get();         P.startmode = startmode.get();                         P.smoo = smoo.get();
    P.atk = atk.get();           P.rel = rel.get();
    P.wsin = wsin.get();         P.wtri = wtri.get();       P.wsaw = wsaw.get();        P.wramp = wramp.get();
    P.wsqr = wsqr.get();         P.wsil = wsil.get();
    P.seed = std::round (seed.get());
    P.seedlock = seedlock.get();
    P.drone = drone.get();
    P.dvoices = dvoices.get();

    auto& L = synth.lfoParams();
    L.durlo = lDurlo.get();   L.durhi = lDurhi.get();   L.durdist = lDurdist.get();
    L.sync = lSync.get();     L.grid = lGrid.get();
    L.frqmode = lFrqmode.get(); L.frqlo = lFrqlo.get(); L.frqhi = lFrqhi.get();
    L.cyclo = lCyclo.get();   L.cychi = lCychi.get();
    L.amplo = lAmplo.get();   L.amphi = lAmphi.get();   L.startmode = lStartmode.get();
    L.pull = lPull.get();     L.smoo = lSmoo.get();
    L.wsin = lWsin.get();     L.wtri = lWtri.get();     L.wsaw = lWsaw.get();     L.wramp = lWramp.get();
    L.wsqr = lWsqr.get();     L.wsil = lWsil.get();
    L.seed = std::round (lSeed.get());
    L.seedlock = lSeedlock.get();

    auto& M = synth.modParams();
    M.perVoice = lMode.get() > 0.5;
    const bool lfoOn = lOn.get() > 0.5;   // LFO coupé : aucun slot n'agit (les réglages restent en place)
    for (int i = 0; i < 3; ++i)
        M.slots[i] = { lfoOn ? (int) std::lround (mTarget[i].get()) : (int) rnd::ModNone, mDepth[i].get(), mOffset[i].get() };
}

void RandSynthProcessor::updateVocoderParams()
{
    rnd::VocoderParams v;
    v.enabled = vOn.get() > 0.5;
    v.bands = 8 * (1 + (int) std::lround (vBands.get()));
    v.fmin = vFmin.get(); v.fmax = vFmax.get(); v.width = vWidth.get();
    v.attackMs = vAttack.get(); v.releaseMs = vRelease.get(); v.formant = vFormant.get();
    v.flatten = vFlatten.get(); v.sibilance = vSib.get(); v.mix = vMix.get(); v.gainDb = vGain.get();
    v.autoLevel = vAuto.get() > 0.5;
    v.source = (int) std::lround (vSrc.get());
    v.vowel = vVowel.get(); v.vowelRate = vVRate.get(); v.vowelDepth = vVDepth.get();
    v.vowelShape = (int) std::lround (vVShape.get());
    v.noiseRate = vNRate.get(); v.noiseDensity = vNDens.get();
    // les sources internes suivent la graine du LFO (Graine fixe, Reset, lancement du transport)
    v.seed = std::round (lSeed.get()); v.seedlock = lSeedlock.get() > 0.5;
    vocoder.update (v);
    if (v.enabled && ! vocActive)
        vocoder.reset();  // on repart propre à chaque mise en marche (et les sources internes de la graine)
    vocActive = v.enabled;
}

void RandSynthProcessor::updateTrackerParams()
{
    rnd::TrackDriverParams t;
    t.enabled = tOn.get() > 0.5;
    t.tracker.gateDb = tSens.get();
    t.tracker.confidence = tConf.get();
    t.tracker.legatoRetrigger = tLegato.get() < 0.5;
    t.glideMs = tGlide.get();
    t.quantize = tQuant.get() > 0.5;
    t.octave = (int) std::lround (tOct.get());
    trkOctBase = t.octave;
    t.transpose = (int) std::lround (tTransp.get());
    if (t.enabled && ! trkWasOn)
        tracker.reset();
    if (! t.enabled && trkWasOn)
        tracker.release (synth);  // suivi coupé en cours de note : on relâche la note
    trkWasOn = t.enabled;
    trkEnabled.store (t.enabled, std::memory_order_relaxed);
    tracker.setParams (t);
}

void RandSynthProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (trkWasOn && (m.isNoteOn() || m.isNoteOff()))
        return;  // le suivi de hauteur remplace le MIDI
    if (m.isNoteOn())
        synth.noteOn (m.getNoteNumber(), m.getVelocity());
    else if (m.isNoteOff())
        synth.noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        synth.allNotesOff();
}

void RandSynthProcessor::hpfProcess (double& l, double& r) noexcept
{
    const double fc = sHpf.getNextValue();
    const bool on = fc > 20.5 || sHpf.isSmoothing();
    if (! on)
    {
        if (hpfWasOn)
            hpfIc1[0] = hpfIc1[1] = hpfIc2[0] = hpfIc2[1] = 0.0;
        hpfWasOn = false;
        return;
    }
    hpfWasOn = true;
    const double g = std::tan (rnd::kPi * juce::jmin (fc, 0.45 * lastSampleRate) / lastSampleRate);
    constexpr double k = 1.4142135623730951;   // 1/Q, Q = 0,707
    const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
    double* x[2] = { &l, &r };
    for (int c = 0; c < 2; ++c)
    {
        const double v0 = *x[c];
        const double v3 = v0 - hpfIc2[c];
        const double v1 = a1 * hpfIc1[c] + a2 * v3;
        const double v2 = hpfIc2[c] + a2 * hpfIc1[c] + a3 * v3;
        hpfIc1[c] = 2.0 * v1 - hpfIc1[c];
        hpfIc2[c] = 2.0 * v2 - hpfIc2[c];
        *x[c] = v0 - k * v1 - v2;   // sortie passe-haut
    }
}

void RandSynthProcessor::renderRange (juce::AudioBuffer<float>& buffer, int start, int end)
{
    auto& P = synth.params();
    const int nch = buffer.getNumChannels();
    float* L = buffer.getWritePointer (0);
    float* R = nch > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int i = start; i < end; ++i)
    {
        P.vol = sVol.getNextValue();
        P.width = sWidth.getNextValue();
        P.dpitch = sPitch.getNextValue();
        P.detune = sDetune.getNextValue();
        P.clean = sClean.getNextValue();
        if (trkWasOn)
        {
            if (synth.trkOctModActive())
            {
                // octave modulée par le LFO (valeur de l'échantillon précédent), arrondie à l'octave entière
                const double n = juce::jlimit (0.0, 1.0, (trkOctBase + 2) / 4.0 + synth.trkOctMod());
                tracker.setOctave ((int) std::lround (n * 4.0 - 2.0));
            }
            else
                tracker.setOctave (trkOctBase);
            tracker.process (modBuf.getSample (0, i), synth);  // la guitare joue le synthé
        }
        double l, r;
        synth.renderSample (l, r);
        const double dry = sDry.getNextValue();
        if (vocActive)
        {
            vocoder.setFormantMod (synth.vocFormantMod());   // RandLFO -> formants (0 si la cible n'est pas utilisée)
            vocoder.process (modBuf.getSample (0, i), l, r, l, r);
        }
        hpfProcess (l, r);   // coupe-bas sur la sortie du synthé (avant le mélange guitare/sidechain)
        if (dry > 0.0)
        {
            l += dry * dryBuf.getSample (0, i);
            r += dry * dryBuf.getSample (1, i);
        }
        if (R != nullptr)
        {
            L[i] = (float) l;
            R[i] = (float) r;
        }
        else
            L[i] = (float) (0.5 * (l + r));
        scopeBuffer.push ((float) (0.5 * (l + r)));
        lfoShapeAcc |= 1u << (unsigned) synth.lfoDisplayShape();
        if (++lfoDecimCount >= kLfoDecim)
        {
            lfoDecimCount = 0;
            lfoBuffer.push ((float) synth.lfoDisplayValue());
        }
    }
}

void RandSynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int ns = buffer.getNumSamples();

    // ---- copie de l'entrée (avant d'écraser le tampon) : modulateur mono + signal dry stéréo
    modBuf.setSize (1, ns, false, false, true);
    dryBuf.setSize (2, ns, false, false, true);
    modBuf.clear();
    dryBuf.clear();
    {
#if RANDSYNTH_FX
        const int inBus = 0;
#else
        const int inBus = 1;  // sidechain
#endif
        if (getBusCount (true) > inBus && getBus (true, inBus)->isEnabled())
        {
            auto in = getBusBuffer (buffer, true, inBus);
            const int nch = in.getNumChannels();
            float peak = 0.0f;
            for (int c = 0; c < juce::jmin (2, nch); ++c)
            {
                dryBuf.copyFrom (c, 0, in, c, 0, ns);
                modBuf.addFrom (0, 0, in, c, 0, ns, nch > 1 ? 0.5f : 1.0f);
            }
            if (nch == 1)
                dryBuf.copyFrom (1, 0, in, 0, 0, ns);
            peak = modBuf.getMagnitude (0, 0, ns);
            modLevel.store (juce::jmax (peak, modLevel.load() * 0.9f));
        }
    }
    buffer.clear();

    updateEngineParams();
    synth.options().oversample = oversample.get() > 0.5;

    // Transport de l'hôte : tempo pour Sync ; reset du LFO au lancement si Graine fixe ou Sync (comme RandLFO)
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto bpm = pos->getBpm())
                synth.lfoParams().tempo = *bpm;
        }
    if (playing && ! lastPlaying && (synth.lfoParams().seedlock > 0.5 || synth.lfoParams().sync > 0.5))
    {
        synth.resetLfo();
        vocoder.reseed();
    }
    lastPlaying = playing;
    // bouton Reset : front montant
    const bool rs = lReset.get() > 0.5;
    if (rs && ! lastReset)
    {
        synth.resetLfo();
        vocoder.reseed();
    }
    lastReset = rs;

    sVol.setTargetValue (vol.get());
    sWidth.setTargetValue (width.get());
    sPitch.setTargetValue (dpitch.get());
    sDetune.setTargetValue (detune.get());
    sClean.setTargetValue (clean.get());
    sDry.setTargetValue (vDry.get() * 0.01);
    sHpf.setTargetValue (hpf.get());
    updateVocoderParams();
    updateTrackerParams();

    // MIDI précis à l'échantillon : on découpe le bloc à chaque message
    int pos = 0;
    const int n = buffer.getNumSamples();
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos)
        {
            renderRange (buffer, pos, at);
            pos = at;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < n)
        renderRange (buffer, pos, n);

    shapeHits.fetch_or (synth.takeShapeMask(), std::memory_order_relaxed);
    lfoShapeHits.fetch_or (lfoShapeAcc, std::memory_order_relaxed);
    lfoShapeAcc = 0;
    for (int v = 0; v < rnd::RandSynth::kVoices; ++v)
        voiceEnv[(size_t) v].store ((float) synth.voiceEnvelope (v), std::memory_order_relaxed);
    vocBandsShown.store (vocoder.numBands(), std::memory_order_relaxed);
    vocSourceShown.store ((int) std::lround (vSrc.get()), std::memory_order_relaxed);
    vocVowelShown.store ((float) vocoder.currentVowel(), std::memory_order_relaxed);
    trkActiveShown.store (trkWasOn && tracker.trackerState().active(), std::memory_order_relaxed);
    trkPitchShown.store ((float) tracker.trackerState().pitch(), std::memory_order_relaxed);
    trkConfShown.store ((float) tracker.trackerState().confidenceValue(), std::memory_order_relaxed);
    for (int b = 0; b < vocoder.numBands(); ++b)
        vocEnv[(size_t) b].store (vocActive ? (float) vocoder.bandEnvelope (b) : 0.0f, std::memory_order_relaxed);
}

// Latence du décimateur (x2) : signalée à l'hôte depuis le fil de messages.
void RandSynthProcessor::timerCallback()
{
    const int lat = oversample.get() > 0.5 ? rnd::RandSynth::kOversampleLatency : 0;
    if (lat != reportedLatency.load())
    {
        reportedLatency.store (lat);
        setLatencySamples (lat);
    }
}

void RandSynthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 1, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RandSynthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.markClean();
        }
}

juce::AudioProcessorEditor* RandSynthProcessor::createEditor()
{
    return new RandSynthEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RandSynthProcessor();
}
