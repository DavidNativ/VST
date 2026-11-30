// Interface de RandGuitar selon la charte de la gamme Rand (Shared/RandUI).
#pragma once

#include "GuitarProcessor.h"
#include "../Shared/RandUI/RandChassis.h"
#include "../Shared/RandUI/RandPresetBar.h"

class RandGuitarEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RandGuitarEditor (RandGuitarProcessor&);
    ~RandGuitarEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr int kBaseW = randui::kW, kBaseH = randui::kH;

    void showPage (int view);   // vue du DÉCLENCHEMENT : 0 = distorsion, 1 = granulaire
    void setPsy (bool psy);
    juce::Image snapshot (bool psy, float scale = 2.0f);

    class Content;

private:
    void timerCallback() override;
    void parentHierarchyChanged() override { resized(); }

    RandGuitarProcessor& proc;
    randui::RandLookAndFeel lnf;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltips { this, 700 };
};
