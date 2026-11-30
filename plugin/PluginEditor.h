// Interface de RandSynth / RandSynth FX selon la charte de la gamme Rand (Shared/RandUI).
// Page SYNTHÉ : disposition de la maquette (MOTEUR, LFO INTERNE, VOIX, SUIVI GUITARE).
// Pages LFO et VOCODEUR : réglages qui n'ont pas de place dans la maquette, dans le même style.
#pragma once

#include "PluginProcessor.h"
#include "../Shared/RandUI/RandChassis.h"
#include "../Shared/RandUI/RandPresetBar.h"

class RandSynthEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RandSynthEditor (RandSynthProcessor&);
    ~RandSynthEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr int kBaseW = randui::kW, kBaseH = randui::kH;

    void showPage (int page);   // 0 = Synthé, 1 = LFO, 2 = Vocodeur
    void setPsy (bool psy);     // apparence (enregistrée dans l'état du plugin)
    // capture @2x sans fenêtre (option --snapshot de la Standalone et tests)
    juce::Image snapshot (bool psy, float scale = 2.0f);

    class Content;

private:
    void timerCallback() override;
    void parentHierarchyChanged() override { resized(); }

    RandSynthProcessor& proc;
    randui::RandLookAndFeel lnf;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltips { this, 700 };
};
