#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/MakamEngine.h"

class MakamShifterProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    MakamShifterProcessor();
    ~MakamShifterProcessor() override { stopTimer(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;   // version double : celle de JUCE

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Makam Shifter"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Applique un preset de makam (écrit les 12 paramètres de décalage)
    void applyPreset (int presetIndex, int rootPitchClass);

    static juce::String offsetId (int pc) { return "off" + juce::String (pc); }

    juce::AudioProcessorValueTreeState apvts;
    makam::MakamEngine engine;
    std::atomic<bool> midiPedal { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;   // latence annoncée (thread de messages)
    int latencyFor (float ms) const noexcept;
    makam::Settings readSettings() const noexcept;

    std::array<std::atomic<float>*, 12> offsetParams {};
    std::atomic<float>* manualParam = nullptr;
    std::atomic<float>* manualCentsParam = nullptr;
    std::atomic<float>* aRefParam = nullptr;
    std::atomic<float>* gateParam = nullptr;
    std::atomic<float>* natAttackParam = nullptr;
    std::atomic<float>* xfadeParam = nullptr;
    // v0.2
    std::atomic<float>* lookaheadParam = nullptr;
    std::atomic<float>* attackMsParam = nullptr;
    std::atomic<float>* attackDepthParam = nullptr;
    std::atomic<float>* attackToneParam = nullptr;
    std::atomic<float>* attackHoldParam = nullptr;
    std::atomic<float>* glideParam = nullptr;
    std::atomic<float>* onsetSensParam = nullptr;
    std::atomic<float>* rangeLowParam = nullptr;
    std::atomic<float>* rangeHighParam = nullptr;
    std::atomic<float>* tuningParam = nullptr;
    std::atomic<float>* repeatParam = nullptr;
    std::atomic<float>* oudParam = nullptr;
    std::atomic<float>* oudMixParam = nullptr;
    std::atomic<float>* courseParam = nullptr;
    std::atomic<float>* sustainParam = nullptr;
    std::atomic<double> preparedRate { 0.0 };

    std::vector<float> mono, out;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MakamShifterProcessor)
};
