// Processeur JUCE de RandFlamenco (effet audio stéréo sur la piste guitare, sans latence).
#pragma once

#include "../engine/RandFlamenco.h"
#include "FlamencoParameters.h"
#include "../Shared/RandUI/RandPresets.h"
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>

class RandFlamencoProcessor final : public juce::AudioProcessor
{
public:
    RandFlamencoProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    rpreset::PresetManager presets;   // après apvts

    // ---- affichage (lecture sans verrou)
    const rnd::FlamencoUiFifo& events() const noexcept { return engine.uiEvents(); }
    std::atomic<double> nowSeconds { 0.0 };
    std::atomic<int> beat { 0 };
    std::atomic<float> phase { 0.0f }, tempo { 120.0f }, confidence { 0.0f };
    std::atomic<bool> locked { false };
    std::atomic<int> answering { -1 };

    static rnd::FlamencoParams readParams (juce::AudioProcessorValueTreeState&);

    // ---- motifs perso (édités depuis l'onglet MOTIFS, fil de messages ; lus sans verrou par le moteur)
    // cases : 0 '.', 1 'x', 2 'X', 3 '?'
    bool customOn (int palo) const noexcept { return custom.palo[clampPalo (palo)].on.load(); }
    void setCustomOn (int palo, bool on);              // passage en PERSO : copie du motif d'origine si vide
    int cell (int palo, int inst, int step) const;     // motif en vigueur (perso, sinon d'origine)
    void setCell (int palo, int inst, int step, int v); // passe en PERSO si besoin
    uint32_t accents (int palo) const;                  // accents en vigueur
    void setAccent (int palo, int beat, bool on);
    void copyFactory (int palo);
    void clearPattern (int palo);
    std::unique_ptr<juce::XmlElement> patternsXml() const;
    void patternsFromXml (const juce::XmlElement* e);

private:
    static int clampPalo (int p) noexcept { return juce::jlimit (0, rnd::PaloCount - 1, p); }
    void edited();
    rnd::FlamencoCustom custom;   // avant engine (le moteur garde un pointeur)
    rnd::RandFlamenco engine;
    double sr = 0.0;
    bool lastPlaying = false, lastReset = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RandFlamencoProcessor)
};
