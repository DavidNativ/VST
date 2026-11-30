// Processeur JUCE de RandSpark (effet audio stéréo, sans latence).
#pragma once

#include "../engine/RandSpark.h"
#include "SparkParameters.h"
#include "../Shared/RandUI/RandPresets.h"
#include <atomic>
#include <map>
#include <juce_audio_processors/juce_audio_processors.h>

class RandSparkProcessor final : public juce::AudioProcessor
{
public:
    RandSparkProcessor();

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

    // ---- affichage (lecture sans verrou depuis l'interface)
    const rnd::SparkUiFifo& events() const noexcept { return engine.uiEvents(); }
    std::atomic<double> nowSeconds { 0.0 };        // horloge du moteur (s)
    std::array<std::atomic<float>, 3> drift {};    // dérives : densité, hauteur, formants (-1..1)
    std::atomic<float> outLevel { 0.0f };          // crête de sortie du dernier bloc
    std::atomic<int> sparksActive { 0 }, criesActive { 0 };

    // paramètres lus par le moteur (tests)
    static rnd::SparkParams readParams (juce::AudioProcessorValueTreeState&);

private:
    rnd::RandSpark engine;
    double sr = 0.0;
    bool lastPlaying = false, lastReset = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RandSparkProcessor)
};
