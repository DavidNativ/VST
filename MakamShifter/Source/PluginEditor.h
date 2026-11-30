#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class MakamShifterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MakamShifterEditor (MakamShifterProcessor&);
    ~MakamShifterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    // potard + légende
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };

    void addKnob (Knob& k, const char* paramId, const char* caption, const char* suffix = "");

    MakamShifterProcessor& proc;

    juce::Label title, noteDisplay, decisionDisplay;
    juce::ComboBox presetBox, rootBox;
    juce::TextButton applyButton { "Appliquer" };

    std::array<juce::Slider, 12> offsetSliders;
    std::array<juce::Label, 12>  offsetLabels;
    std::array<std::unique_ptr<SliderAtt>, 12> offsetAtts;

    // Jeu
    juce::ToggleButton manualButton, repeatButton;
    std::unique_ptr<ButtonAtt> manualAtt, repeatAtt;
    Knob manualCents, aRef, gate, onsetSens;
    juce::ComboBox tuningBox;
    juce::Label tuningLabel;
    std::unique_ptr<ComboAtt> tuningAtt;
    Knob rangeLow, rangeHigh;

    // Attaque
    Knob attackMs, attackDepth, attackTone, glide, lookahead;
    juce::ToggleButton holdButton;
    std::unique_ptr<ButtonAtt> holdAtt;

    // Oud
    juce::ToggleButton oudButton;
    std::unique_ptr<ButtonAtt> oudAtt;
    Knob oudMix, course, sustain;

    juce::Rectangle<int> secJeu, secAttaque, secOud;
    int lastPc = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MakamShifterEditor)
};
