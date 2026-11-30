#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/MakamPresets.h"

MakamShifterProcessor::MakamShifterProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int pc = 0; pc < 12; ++pc)
        offsetParams[(size_t) pc] = apvts.getRawParameterValue (offsetId (pc));
    manualParam      = apvts.getRawParameterValue ("manual");
    manualCentsParam = apvts.getRawParameterValue ("manualCents");
    aRefParam        = apvts.getRawParameterValue ("aref");
    gateParam        = apvts.getRawParameterValue ("gate");
    natAttackParam   = apvts.getRawParameterValue ("natAttack");
    xfadeParam       = apvts.getRawParameterValue ("xfade");
    lookaheadParam   = apvts.getRawParameterValue ("lookaheadMs");
    attackMsParam    = apvts.getRawParameterValue ("attackMs");
    attackDepthParam = apvts.getRawParameterValue ("attackDepth");
    attackToneParam  = apvts.getRawParameterValue ("attackToneStart");
    attackHoldParam  = apvts.getRawParameterValue ("attackHoldUntilDecision");
    glideParam       = apvts.getRawParameterValue ("glideMs");
    onsetSensParam   = apvts.getRawParameterValue ("onsetSensitivity");
    rangeLowParam    = apvts.getRawParameterValue ("rangeLow");
    rangeHighParam   = apvts.getRawParameterValue ("rangeHigh");
    tuningParam      = apvts.getRawParameterValue ("tuningPreset");
    repeatParam      = apvts.getRawParameterValue ("repeatMemory");
    oudParam         = apvts.getRawParameterValue ("oudColour");
    oudMixParam      = apvts.getRawParameterValue ("oudMix");
    courseParam      = apvts.getRawParameterValue ("courseDetune");
    sustainParam     = apvts.getRawParameterValue ("sustain");
    startTimerHz (10);
}

juce::AudioProcessorValueTreeState::ParameterLayout MakamShifterProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto centsAttr = AudioParameterFloatAttributes().withLabel ("c");

    for (int pc = 0; pc < 12; ++pc)
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { offsetId (pc), 1 },
                                                           String ("Decalage ") + makam::noteName (pc),
                                                           NormalisableRange<float> (-100.f, 100.f, 1.f), 0.f, centsAttr));

    layout.add (std::make_unique<AudioParameterBool>  (ParameterID { "manual", 1 }, "Pedale (decalage manuel)", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "manualCents", 1 }, "Decalage manuel",
                                                       NormalisableRange<float> (-100.f, 100.f, 1.f), -50.f, centsAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "aref", 1 }, "La de reference",
                                                       NormalisableRange<float> (415.f, 466.f, 0.1f), 440.f,
                                                       AudioParameterFloatAttributes().withLabel ("Hz")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "gate", 1 }, "Seuil de detection",
                                                       NormalisableRange<float> (-80.f, -20.f, 0.5f), -50.f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")));
    // v0.1 : conservés pour rouvrir les sessions, sans effet en v0.2 (masqués dans l'interface)
    layout.add (std::make_unique<AudioParameterBool>  (ParameterID { "natAttack", 1 }, "Attaque naturelle (v0.1)", true));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "xfade", 1 }, "Fondu (v0.1)",
                                                       NormalisableRange<float> (1.f, 40.f, 0.5f), 8.f,
                                                       AudioParameterFloatAttributes().withLabel ("ms")));

    // ---- v0.2 ----
    auto ms = AudioParameterFloatAttributes().withLabel ("ms");
    auto db = AudioParameterFloatAttributes().withLabel ("dB");
    // L'anticipation change la latence annoncée à l'hôte : non automatisable.
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "lookaheadMs", 2 }, String::fromUTF8 ("Anticipation"),
                                                       NormalisableRange<float> (0.f, 12.f, 0.1f), 5.f,
                                                       AudioParameterFloatAttributes().withLabel ("ms").withAutomatable (false)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "attackMs", 2 }, String::fromUTF8 ("Attaque douce"),
                                                       NormalisableRange<float> (0.f, 60.f, 0.5f), 20.f, ms));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "attackDepth", 2 }, String::fromUTF8 ("Profondeur d'attaque"),
                                                       NormalisableRange<float> (-40.f, 0.f, 0.5f), -18.f, db));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "attackToneStart", 2 }, String::fromUTF8 ("Couleur de départ"),
                                                       NormalisableRange<float> (500.f, 8000.f, 1.f, 0.4f), 1500.f,
                                                       AudioParameterFloatAttributes().withLabel ("Hz")));
    layout.add (std::make_unique<AudioParameterBool>  (ParameterID { "attackHoldUntilDecision", 2 }, String::fromUTF8 ("Attendre la décision"), true));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "glideMs", 2 }, String::fromUTF8 ("Glissement"),
                                                       NormalisableRange<float> (0.f, 40.f, 0.5f), 12.f, ms));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "onsetSensitivity", 2 }, String::fromUTF8 ("Sensibilité d'attaque"),
                                                       NormalisableRange<float> (3.f, 12.f, 0.5f), 6.f, db));
    layout.add (std::make_unique<AudioParameterInt>   (ParameterID { "rangeLow", 2 }, String::fromUTF8 ("Note la plus grave"), 33, 64, 40));
    layout.add (std::make_unique<AudioParameterInt>   (ParameterID { "rangeHigh", 2 }, String::fromUTF8 ("Note la plus aiguë"), 60, 100, 88));
    {
        StringArray names;
        for (const auto& t : makam::tunings()) names.add (String::fromUTF8 (t.name));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "tuningPreset", 2 }, String::fromUTF8 ("Accordage"), names, 0));
    }
    layout.add (std::make_unique<AudioParameterBool>  (ParameterID { "repeatMemory", 2 }, String::fromUTF8 ("Mémoire de note répétée"), true));
    layout.add (std::make_unique<AudioParameterBool>  (ParameterID { "oudColour", 2 }, String::fromUTF8 ("Couleur oud"), false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "oudMix", 2 }, String::fromUTF8 ("Mélange oud"),
                                                       NormalisableRange<float> (0.f, 1.f, 0.01f), 1.f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "courseDetune", 2 }, String::fromUTF8 ("Chœur (cordes doublées)"),
                                                       NormalisableRange<float> (0.f, 15.f, 0.1f), 5.f,
                                                       AudioParameterFloatAttributes().withLabel ("c")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "sustain", 2 }, String::fromUTF8 ("Sustain"),
                                                       NormalisableRange<float> (0.f, 1.f, 0.01f), 0.5f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                       {
                                                           if (v >= 0.98f) return String::fromUTF8 ("long (guitare)");
                                                           return String (v < 0.25f ? "court" : (v < 0.75f ? "moyen" : "long")) + " (" + String (v, 2) + ")";
                                                       })));
    return layout;
}

int MakamShifterProcessor::latencyFor (float ms) const noexcept
{
    // même formule que MakamEngine::lookaheadSamples
    return (int) std::lround (juce::jlimit (0.f, makam::MakamEngine::kMaxLookaheadMs, ms) * 0.001 * preparedRate.load());
}

void MakamShifterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate.store (sampleRate);
    engine.setSettings (readSettings());
    engine.prepare (sampleRate);
    mono.assign ((size_t) std::max (samplesPerBlock, 512), 0.f);
    out.assign (mono.size(), 0.f);
    // un seul flux, retardé de l'anticipation (sec et décalé) : c'est la latence réelle
    setLatencySamples (latencyFor (lookaheadParam->load()));
}

void MakamShifterProcessor::timerCallback()
{
    if (preparedRate.load() <= 0.0) return;
    const int want = latencyFor (lookaheadParam->load());
    if (want != getLatencySamples()) setLatencySamples (want);
}

makam::Settings MakamShifterProcessor::readSettings() const noexcept
{
    makam::Settings st;
    for (int pc = 0; pc < 12; ++pc) st.offsetsCents[(size_t) pc] = offsetParams[(size_t) pc]->load();
    st.manualOn      = manualParam->load() > 0.5f || midiPedal.load();
    st.manualCents   = manualCentsParam->load();
    st.aRefHz        = aRefParam->load();
    st.gateDb        = gateParam->load();
    st.naturalAttack = natAttackParam->load() > 0.5f;
    st.xfadeMs       = xfadeParam->load();
    st.lookaheadMs   = lookaheadParam->load();
    st.attackMs      = attackMsParam->load();
    st.attackDepthDb = attackDepthParam->load();
    st.attackToneStartHz = attackToneParam->load();
    st.attackHoldUntilDecision = attackHoldParam->load() > 0.5f;
    st.glideMs       = glideParam->load();
    st.onsetSensitivityDb = onsetSensParam->load();
    st.rangeLow      = (int) std::lround (rangeLowParam->load());
    st.rangeHigh     = (int) std::lround (rangeHighParam->load());
    st.tuningPreset  = (int) std::lround (tuningParam->load());
    st.repeatMemory  = repeatParam->load() > 0.5f;
    st.oudColour     = oudParam->load() > 0.5f;
    st.oudMix        = oudMixParam->load();
    st.courseDetune  = courseParam->load();
    st.sustain       = sustainParam->load();
    return st;
}

bool MakamShifterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), o = layouts.getMainOutputChannelSet();
    const bool okIn  = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool okOut = o  == juce::AudioChannelSet::mono() || o  == juce::AudioChannelSet::stereo();
    return okIn && okOut;
}

void MakamShifterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    // Pédale MIDI : CC64 (sustain) >= 64 -> décalage manuel actif
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (msg.isController() && msg.getControllerNumber() == 64)
            midiPedal.store (msg.getControllerValue() >= 64);
    }

    engine.setSettings (readSettings());

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    if (numIn == 0) { buffer.clear(); return; }

    // Traite par morceaux si l'hôte envoie un bloc plus grand que prévu (pas d'allocation ici)
    const int chunk = (int) mono.size();
    for (int start = 0; start < n; start += chunk)
    {
        const int len = std::min (chunk, n - start);
        const float g = 1.f / (float) numIn;
        for (int i = 0; i < len; ++i)
        {
            float s = 0.f;
            for (int ch = 0; ch < numIn; ++ch) s += buffer.getReadPointer (ch)[start + i];
            mono[(size_t) i] = s * g;
        }
        engine.process (mono.data(), out.data(), len);
        for (int ch = 0; ch < numOut; ++ch)
            juce::FloatVectorOperations::copy (buffer.getWritePointer (ch) + start, out.data(), len);
    }
}

void MakamShifterProcessor::applyPreset (int presetIndex, int rootPitchClass)
{
    const auto& p = makam::presets()[(size_t) juce::jlimit (0, (int) makam::presets().size() - 1, presetIndex)];
    for (int i = 0; i < 12; ++i)
    {
        const int pc = (rootPitchClass + i) % 12;
        if (auto* param = apvts.getParameter (offsetId (pc)))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (p.rel[(size_t) i]));
            param->endChangeGesture();
        }
    }
}

void MakamShifterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MakamShifterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MakamShifterProcessor::createEditor() { return new MakamShifterEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MakamShifterProcessor(); }
