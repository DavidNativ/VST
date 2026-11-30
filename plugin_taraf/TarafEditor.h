// Interface de RandTaraf selon la charte de la gamme Rand (Shared/RandUI) : attracteur de Dadras, accents indigo /
// safran, fond psy « cordes », écran CORDES (chaque corde sympathique vibre à l'écran quand elle résonne).
#pragma once

#include "TarafProcessor.h"
#include "../Shared/RandUI/RandChassis.h"
#include "../Shared/RandUI/RandPresetBar.h"

class RandTarafEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RandTarafEditor (RandTarafProcessor&);
    ~RandTarafEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr int kBaseW = randui::kW, kBaseH = randui::kH;

    void showPage (int) {}
    void setPsy (bool psy);
    juce::Image snapshot (bool psy, float scale = 2.0f);

    class Content;

private:
    void timerCallback() override;
    void parentHierarchyChanged() override { resized(); }

    RandTarafProcessor& proc;
    randui::RandLookAndFeel lnf;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltips { this, 700 };
};
