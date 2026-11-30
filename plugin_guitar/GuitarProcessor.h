#pragma once

#include "../engine/RandGuitar.h"
#include "GuitarParameters.h"
#include "../Shared/RandUI/RandPresets.h"

#include <array>
#include <atomic>
#include <map>
#include <juce_audio_processors/juce_audio_processors.h>

class RandGuitarProcessor final : public juce::AudioProcessor
{
public:
    RandGuitarProcessor();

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
    double getTailLengthSeconds() const override { return 1.0; }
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
    struct CurveView { std::atomic<int> family { rnd::DistSilence }; std::atomic<float> drive { 1 }, bias { 0 }, aux { 0 }, bits { 8 }, comp { 1 }; };
    CurveView curveView;
    std::atomic<int> distEvents { 0 };
    static constexpr int kOverview = 512;  // aperçu du tampon de 8 s : crête par case
    std::array<std::atomic<float>, kOverview> overview {};
    std::atomic<int> overviewHead { 0 };  // prochaine case écrite = la plus ancienne
    std::array<std::atomic<float>, rnd::RandGranular::kMaxLayers> grainAgo {};  // position de lecture, en s avant « maintenant »
    std::array<std::atomic<bool>, rnd::RandGranular::kMaxLayers> grainOn {};
    std::atomic<int> layersShown { 1 };
    std::atomic<bool> frozenShown { false };

private:
    struct Raw
    {
        std::atomic<float>* p = nullptr;
        double get() const noexcept { return std::round ((double) p->load (std::memory_order_relaxed) * 1.0e4) * 1.0e-4; }
    };
    Raw& raw (const juce::String& pid);
    void readParams();
    void updateViews();

    std::map<juce::String, Raw> raws;
    rnd::RandGuitar guitar;
    rnd::GuitarParams gp;
    double sr = 0.0;
    int osWanted = 4, osPending = 0;
    double switchGain = 1.0;
    int switchPhase = 0;  // 0 : rien ; 1 : fondu de sortie ; 2 : fondu d'entrée
    bool lastPlaying = false, lastReset = false;
    int overviewCursor = 0;
    float overviewPeak = 0.0f;
    int64_t overviewCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RandGuitarProcessor)
};
