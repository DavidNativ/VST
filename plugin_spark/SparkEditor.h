// Interface de RandSpark selon la charte de la gamme Rand (Shared/RandUI) : attracteur de Halvorsen,
// accents ambre (sobre) / acide (psy), fond psy « éclairs », écran CONSTELLATION des événements.
#pragma once

#include "SparkProcessor.h"
#include "../Shared/RandUI/RandChassis.h"
#include "../Shared/RandUI/RandPresetBar.h"

class RandSparkEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RandSparkEditor (RandSparkProcessor&);
    ~RandSparkEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr int kBaseW = randui::kW, kBaseH = randui::kH;

    void showPage (int) {}          // une seule page
    void setPsy (bool psy);
    juce::Image snapshot (bool psy, float scale = 2.0f);

    class Content;

private:
    void timerCallback() override;
    void parentHierarchyChanged() override { resized(); }

    RandSparkProcessor& proc;
    randui::RandLookAndFeel lnf;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltips { this, 700 };
};
