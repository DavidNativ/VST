#pragma once

#include "../engine/RandSynth.h"
#include "../engine/RandVocoder.h"
#include "../engine/RandTrackDriver.h"
#include "Parameters.h"
#include "../Shared/RandUI/RandPresets.h"

#include <atomic>

#ifndef RANDSYNTH_FX
 #define RANDSYNTH_FX 0  // 1 = variante effet audio « RandSynth FX »
#endif
#include <juce_audio_processors/juce_audio_processors.h>

// Tampon circulaire pour l'oscilloscope : un seul écrivain (audio), lecteurs tolérants (interface).
class ScopeBuffer
{
public:
    static constexpr int kSize = 8192;  // puissance de 2

    void push (float v) noexcept
    {
        const int w = writePos.load (std::memory_order_relaxed);
        data[(size_t) w] = v;
        writePos.store ((w + 1) & (kSize - 1), std::memory_order_release);
    }

    // Copie les `n` derniers échantillons (n <= kSize). Un léger déchirement est sans conséquence pour un affichage.
    void copyLatest (float* dest, int n) const noexcept
    {
        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i)
            dest[i] = data[(size_t) ((w - n + i) & (kSize - 1))];
    }

private:
    std::array<float, kSize> data {};
    std::atomic<int> writePos { 0 };
};

class RandSynthProcessor final : public juce::AudioProcessor,
                                 private juce::Timer
{
public:
    RandSynthProcessor();
    ~RandSynthProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }  // release max

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    rpreset::PresetManager presets;   // après apvts

    // Lecture par l'interface
    const ScopeBuffer& scope() const noexcept { return scopeBuffer; }
    const ScopeBuffer& lfoScope() const noexcept { return lfoBuffer; }  // 1 point / 64 échantillons
    static constexpr int kLfoDecim = 64;
    float voiceLevel (int v) const noexcept { return voiceEnv[(size_t) v].load (std::memory_order_relaxed); }
    double currentSampleRate() const noexcept { return lastSampleRate; }
    // vocodeur : enveloppes des bandes et niveau du modulateur, pour l'affichage
    int vocoderBands() const noexcept { return vocBandsShown.load (std::memory_order_relaxed); }
    std::atomic<int> vocSourceShown { 0 };      // source de pilotage du vocodeur (affichage)
    std::atomic<float> vocVowelShown { 0.0f };  // position de voyelle 0..4 (affichage)
    float vocoderBand (int b) const noexcept { return vocEnv[(size_t) b].load (std::memory_order_relaxed); }
    float modulatorLevel() const noexcept { return modLevel.load (std::memory_order_relaxed); }
    static constexpr bool isFxVariant() noexcept { return RANDSYNTH_FX != 0; }
    // suivi de hauteur, pour l'affichage
    bool trackingOn() const noexcept { return trkEnabled.load (std::memory_order_relaxed); }
    bool trackActive() const noexcept { return trkActiveShown.load (std::memory_order_relaxed); }
    float trackPitch() const noexcept { return trkPitchShown.load (std::memory_order_relaxed); }
    float trackConfidence() const noexcept { return trkConfShown.load (std::memory_order_relaxed); }
    // formes tirées depuis la dernière lecture (bit i = forme i : sinus, tri, rampe ↗, rampe ↘, carré, silence)
    uint32_t takeShapeHits() noexcept { return shapeHits.exchange (0, std::memory_order_relaxed); }
    uint32_t takeLfoShapeHits() noexcept { return lfoShapeHits.exchange (0, std::memory_order_relaxed); }

private:
    static BusesProperties makeBuses();
    void timerCallback() override;
    void updateEngineParams();
    void updateVocoderParams();
    void updateTrackerParams();
    void renderRange (juce::AudioBuffer<float>& buffer, int start, int end);
    void handleMidi (const juce::MidiMessage& m);

    rnd::RandSynth synth;
    double lastSampleRate = 0.0;

    // pointeurs vers les valeurs brutes (lecture atomique, sans allocation)
    struct Raw
    {
        std::atomic<float>* p = nullptr;
        // Valeur ramenée à 1e-4 près dans son unité : supprime le bruit de l'aller-retour normalisé (float)
        // de l'hôte et de l'APVTS (ex. 30 % stocké 30,0000019). Une même graine donne ainsi la même courbe
        // quel que soit l'hôte.
        double get() const noexcept { return std::round ((double) p->load (std::memory_order_relaxed) * 1.0e4) * 1.0e-4; }
    };
    Raw durlo, durhi, durdist, intper, spread, harm, amplo, amphi, pull, startmode, smoo, atk, rel,
        wsin, wtri, wsaw, wramp, wsqr, wsil, vol, seed, seedlock, clean, oversample, drone, width, dpitch, detune, dvoices, hpf;
    Raw lDurlo, lDurhi, lDurdist, lSync, lGrid, lFrqmode, lFrqlo, lFrqhi, lCyclo, lCychi, lAmplo, lAmphi, lStartmode,
        lPull, lSmoo, lWsin, lWtri, lWsaw, lWramp, lWsqr, lWsil, lSeed, lSeedlock, lReset, lMode, lOn;
    Raw mTarget[3], mDepth[3], mOffset[3];
    Raw vOn, vBands, vFmin, vFmax, vWidth, vAttack, vRelease, vFormant, vFlatten, vSib, vMix, vGain, vDry, vAuto;
    Raw vSrc, vVowel, vVRate, vVDepth, vVShape, vNRate, vNDens;
    rnd::RandVocoder vocoder;
    Raw tOn, tSens, tConf, tLegato, tGlide, tQuant, tOct, tTransp;
    rnd::TrackDriver tracker;
    bool trkWasOn = false;
    int trkOctBase = 0;   // potard Octave du suivi (avant la modulation du LFO)
    std::atomic<uint32_t> shapeHits { 0 }, lfoShapeHits { 0 };
    uint32_t lfoShapeAcc = 0;
    std::atomic<bool> trkEnabled { false }, trkActiveShown { false };
    std::atomic<float> trkPitchShown { 0.0f }, trkConfShown { 0.0f };
    juce::AudioBuffer<float> modBuf, dryBuf;   // copies de l'entrée (modulateur mono, guitare stéréo)
    juce::SmoothedValue<double> sDry;
    // coupe-bas de sortie : SVF (TPT) 2e ordre Butterworth, stable si la fréquence bouge
    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Multiplicative> sHpf;
    double hpfIc1[2] {}, hpfIc2[2] {};
    bool hpfWasOn = false;
    void hpfProcess (double& l, double& r) noexcept;
    bool vocActive = false;
    std::array<std::atomic<float>, rnd::RandVocoder::kMaxBands> vocEnv {};
    std::atomic<int> vocBandsShown { 16 };
    std::atomic<float> modLevel { 0.0f };
    bool lastReset = false, lastPlaying = false;
    int lfoDecimCount = 0;
    ScopeBuffer lfoBuffer;

    // paramètres continus lissés (20 ms) : appliqués à chaque échantillon
    juce::SmoothedValue<double> sVol, sWidth, sPitch, sDetune, sClean;

    ScopeBuffer scopeBuffer;
    std::array<std::atomic<float>, rnd::RandSynth::kVoices> voiceEnv {};
    std::atomic<int> reportedLatency { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RandSynthProcessor)
};
