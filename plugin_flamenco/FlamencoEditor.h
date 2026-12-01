// Interface de RandFlamenco selon la charte de la gamme Rand (Shared/RandUI), avec une iconographie flamenca :
// horloge du compás, éventail (abanico), lunares et abanicos du fond psy, accents or / œillet.
#pragma once

#include "FlamencoProcessor.h"
#include "../Shared/RandUI/RandChassis.h"
#include "../Shared/RandUI/RandPresetBar.h"

class RandFlamencoEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RandFlamencoEditor (RandFlamencoProcessor&);
    ~RandFlamencoEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr int kBaseW = randui::kW, kBaseH = randui::kH;

    void showPage (int page);   // 0 = COMPÁS, 1 = MOTIFS
    void setPsy (bool psy);
    juce::Image snapshot (bool psy, float scale = 2.0f);

    class Content;

private:
    void timerCallback() override;
    void parentHierarchyChanged() override { resized(); }

    RandFlamencoProcessor& proc;
    randui::RandLookAndFeel lnf;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltips { this, 700 };
};
