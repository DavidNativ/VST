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

private:
    rnd::RandFlamenco engine;
    double sr = 0.0;
    bool lastPlaying = false, lastReset = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RandFlamencoProcessor)
};
