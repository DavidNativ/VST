#include "PluginEditor.h"
#include "dsp/MakamPresets.h"

namespace
{
    const juce::Colour bg     { 0xff1d1b22 };
    const juce::Colour panel  { 0xff2a2731 };
    const juce::Colour accent { 0xffe0a64a };   // laiton / oud
    const juce::Colour text   { 0xffece6da };
    const juce::Colour dim    { 0xff8e8798 };

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    juce::String midiName (int m)
    {
        return u8 (makam::noteName (m % 12)) + juce::String (m / 12 - 1);
    }

    void styleToggle (juce::ToggleButton& b, const char* caption, juce::Component& parent)
    {
        b.setButtonText (u8 (caption));
        b.setColour (juce::ToggleButton::textColourId, text);
        b.setColour (juce::ToggleButton::tickColourId, accent);
        parent.addAndMakeVisible (b);
    }
}

void MakamShifterEditor::addKnob (Knob& k, const char* paramId, const char* caption, const char* suffix)
{
    auto& s = k.slider;
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
    s.setColour (juce::Slider::rotarySliderFillColourId, accent);
    s.setColour (juce::Slider::textBoxTextColourId, text);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.label.setText (u8 (caption), juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, dim);
    k.label.setFont (juce::FontOptions (12.5f));
    addAndMakeVisible (s);
    addAndMakeVisible (k.label);
    k.att = std::make_unique<SliderAtt> (proc.apvts, paramId, s);
    s.setTextValueSuffix (u8 (suffix));
}

MakamShifterEditor::MakamShifterEditor (MakamShifterProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    title.setText ("MAKAM SHIFTER", juce::dontSendNotification);
    title.setFont (juce::FontOptions (20.f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, accent);
    addAndMakeVisible (title);

    noteDisplay.setFont (juce::FontOptions (24.f));
    noteDisplay.setJustificationType (juce::Justification::centred);
    noteDisplay.setColour (juce::Label::textColourId, text);
    addAndMakeVisible (noteDisplay);

    decisionDisplay.setFont (juce::FontOptions (14.f));
    decisionDisplay.setJustificationType (juce::Justification::centredRight);
    decisionDisplay.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (decisionDisplay);

    const auto& ps = makam::presets();
    for (int i = 0; i < (int) ps.size(); ++i) presetBox.addItem (u8 (ps[(size_t) i].name), i + 1);
    for (int pc = 0; pc < 12; ++pc) rootBox.addItem (u8 (makam::noteName (pc)), pc + 1);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0) rootBox.setSelectedItemIndex (makam::presets()[(size_t) idx].defaultRoot, juce::dontSendNotification);
    };
    presetBox.setSelectedItemIndex (1, juce::sendNotification);   // Bayati sur Ré
    applyButton.onClick = [this]
    {
        proc.applyPreset (presetBox.getSelectedItemIndex(), rootBox.getSelectedItemIndex());
    };
    applyButton.setColour (juce::TextButton::buttonColourId, accent.darker (0.4f));
    addAndMakeVisible (presetBox);
    addAndMakeVisible (rootBox);
    addAndMakeVisible (applyButton);

    for (int pc = 0; pc < 12; ++pc)
    {
        auto& s = offsetSliders[(size_t) pc];
        s.setSliderStyle (juce::Slider::LinearBarVertical);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 46, 18);
        s.setColour (juce::Slider::trackColourId, accent.withAlpha (0.75f));
        s.setColour (juce::Slider::backgroundColourId, panel.brighter (0.08f));
        s.setColour (juce::Slider::textBoxTextColourId, text);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setDoubleClickReturnValue (true, 0.0);
        addAndMakeVisible (s);
        offsetAtts[(size_t) pc] = std::make_unique<SliderAtt> (proc.apvts, MakamShifterProcessor::offsetId (pc), s);

        auto& l = offsetLabels[(size_t) pc];
        l.setText (u8 (makam::noteName (pc)), juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setColour (juce::Label::textColourId, dim);
        addAndMakeVisible (l);
    }

    // ---- Jeu ----
    styleToggle (manualButton, "Pédale (manuel)", *this);
    styleToggle (repeatButton, "Mémoire de note répétée", *this);
    manualAtt = std::make_unique<ButtonAtt> (proc.apvts, "manual", manualButton);
    repeatAtt = std::make_unique<ButtonAtt> (proc.apvts, "repeatMemory", repeatButton);
    addKnob (manualCents, "manualCents", "Manuel", " c");
    addKnob (aRef, "aref", "La réf.", " Hz");
    addKnob (gate, "gate", "Seuil", " dB");
    addKnob (onsetSens, "onsetSensitivity", "Sens. attaque", " dB");
    for (const auto& t : makam::tunings()) tuningBox.addItem (u8 (t.name), tuningBox.getNumItems() + 1);
    addAndMakeVisible (tuningBox);
    tuningAtt = std::make_unique<ComboAtt> (proc.apvts, "tuningPreset", tuningBox);
    tuningLabel.setText (u8 ("Accordage (note la plus grave)"), juce::dontSendNotification);
    tuningLabel.setColour (juce::Label::textColourId, dim);
    tuningLabel.setFont (juce::FontOptions (12.5f));
    addAndMakeVisible (tuningLabel);
    addKnob (rangeLow, "rangeLow", "Grave (personnalisé)");
    addKnob (rangeHigh, "rangeHigh", "Aigu");
    for (auto* k : { &rangeLow, &rangeHigh })
        k->slider.textFromValueFunction = [] (double v) { return midiName ((int) std::lround (v)); };
    rangeLow.slider.updateText(); rangeHigh.slider.updateText();

    // ---- Attaque ----
    addKnob (attackMs, "attackMs", "Durée", " ms");
    addKnob (attackDepth, "attackDepth", "Profondeur", " dB");
    addKnob (attackTone, "attackToneStart", "Couleur de départ", " Hz");
    addKnob (glide, "glideMs", "Glissement", " ms");
    addKnob (lookahead, "lookaheadMs", "Anticipation", " ms");
    styleToggle (holdButton, "Attendre la décision", *this);
    holdAtt = std::make_unique<ButtonAtt> (proc.apvts, "attackHoldUntilDecision", holdButton);

    // ---- Oud ----
    styleToggle (oudButton, "Couleur oud", *this);
    oudAtt = std::make_unique<ButtonAtt> (proc.apvts, "oudColour", oudButton);
    addKnob (oudMix, "oudMix", "Mélange");
    addKnob (course, "courseDetune", "Chœur", " c");
    addKnob (sustain, "sustain", "Sustain");

    setSize (960, 650);
    startTimerHz (30);
}

MakamShifterEditor::~MakamShifterEditor() { stopTimer(); }

void MakamShifterEditor::timerCallback()
{
    const int note = proc.engine.uiNote.load();
    const float cents = proc.engine.uiCents.load();
    const float hz = proc.engine.uiHz.load();

    if (note < 0)
        noteDisplay.setText ("--", juce::dontSendNotification);
    else
    {
        juce::String s = midiName (note);
        if (std::abs (cents) >= 0.5f) s << "  " << (cents > 0 ? "+" : "") << juce::String (cents, 0) << " c";
        s << "   (" << juce::String (hz, 1) << " Hz)";
        noteDisplay.setText (s, juce::dontSendNotification);
    }
    noteDisplay.setColour (juce::Label::textColourId, std::abs (cents) >= 0.5f ? accent : text);

    // temps de décision de la dernière note (depuis l'attaque), et par quel chemin
    const float dms = proc.engine.uiDecisionMs.load();
    const int kind = proc.engine.uiDecisionKind.load();
    juce::String d;
    switch (kind)
    {
        case makam::DbgDecideEarly:    d = u8 ("rapide"); break;
        case makam::DbgDecideShortcut: d = u8 ("rapide (raccourci)"); break;
        case makam::DbgDecideRepeat:   d = u8 ("note répétée"); break;
        case makam::DbgDecideFallback: d = u8 ("YIN (secours)"); break;
        case makam::DbgLegato:         d = u8 ("legato (YIN)"); break;
        default: break;
    }
    if (dms >= 0.f) decisionDisplay.setText (u8 ("décision ") + juce::String (dms, 1) + " ms  " + d, juce::dontSendNotification);
    else decisionDisplay.setText (d, juce::dontSendNotification);

    const int pc = note < 0 ? -1 : note % 12;
    if (pc != lastPc)
    {
        for (int i = 0; i < 12; ++i)
            offsetLabels[(size_t) i].setColour (juce::Label::textColourId, i == pc ? accent : dim);
        lastPc = pc;
    }
    // la note la plus grave ne sert qu'en accordage « Personnalisé »
    const bool custom = tuningBox.getSelectedItemIndex() == (int) makam::tunings().size() - 1;
    rangeLow.slider.setEnabled (custom);
    rangeLow.slider.setAlpha (custom ? 1.f : 0.4f);
}

void MakamShifterEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto r = getLocalBounds().reduced (12);
    g.setColour (panel);
    g.fillRoundedRectangle (r.removeFromTop (56).toFloat(), 8.f);
    r.removeFromTop (8);
    g.fillRoundedRectangle (r.removeFromTop (240).toFloat(), 8.f);
    for (auto s : { secJeu, secAttaque, secOud }) g.fillRoundedRectangle (s.toFloat(), 8.f);

    g.setColour (dim);
    g.setFont (juce::FontOptions (12.f));
    g.drawText (u8 ("Décalage par note (cents) : les notes jouées sur la frette sont décalées de cette valeur"),
                24, 82, 600, 16, juce::Justification::left);
    g.setColour (accent);
    g.setFont (juce::FontOptions (13.f, juce::Font::bold));
    g.drawText (u8 ("JEU"), secJeu.reduced (12, 6).removeFromTop (18), juce::Justification::left);
    g.drawText (u8 ("ATTAQUE"), secAttaque.reduced (12, 6).removeFromTop (18), juce::Justification::left);
    g.drawText (u8 ("OUD"), secOud.reduced (12, 6).removeFromTop (18), juce::Justification::left);
}

void MakamShifterEditor::resized()
{
    auto r = getLocalBounds().reduced (12);

    auto top = r.removeFromTop (56).reduced (12, 8);
    title.setBounds (top.removeFromLeft (190));
    decisionDisplay.setBounds (top.removeFromRight (260));
    noteDisplay.setBounds (top);
    r.removeFromTop (8);

    auto mid = r.removeFromTop (240).reduced (12, 8);
    auto presetRow = mid.removeFromTop (28);
    applyButton.setBounds (presetRow.removeFromRight (100));
    presetRow.removeFromRight (8);
    rootBox.setBounds (presetRow.removeFromRight (90));
    presetRow.removeFromRight (8);
    presetBox.setBounds (presetRow.removeFromRight (210));
    mid.removeFromTop (28);
    const int w = mid.getWidth() / 12;
    for (int pc = 0; pc < 12; ++pc)
    {
        auto col = mid.removeFromLeft (w).reduced (4, 0);
        offsetLabels[(size_t) pc].setBounds (col.removeFromBottom (18));
        offsetSliders[(size_t) pc].setBounds (col);
    }
    r.removeFromTop (8);

    // trois sections
    const int gap = 8;
    const int wJeu = (int) (r.getWidth() * 0.40f), wAtt = (int) (r.getWidth() * 0.35f);
    secJeu = r.removeFromLeft (wJeu); r.removeFromLeft (gap);
    secAttaque = r.removeFromLeft (wAtt - gap); r.removeFromLeft (gap);
    secOud = r;

    auto placeKnob = [] (Knob& k, juce::Rectangle<int> cell)
    {
        k.label.setBounds (cell.removeFromTop (16));
        k.slider.setBounds (cell);
    };
    auto row = [] (juce::Rectangle<int>& area, int h) { auto x = area.removeFromTop (h); return x; };

    {
        auto a = secJeu.reduced (10, 6);
        a.removeFromTop (20);
        auto toggles = row (a, 24);
        manualButton.setBounds (toggles.removeFromLeft (toggles.getWidth() / 2));
        repeatButton.setBounds (toggles);
        auto r1 = row (a, 112);
        const int kw = r1.getWidth() / 4;
        for (auto* k : { &manualCents, &aRef, &gate, &onsetSens }) placeKnob (*k, r1.removeFromLeft (kw));
        auto r2 = row (a, 112);
        auto tcol = r2.removeFromLeft (r2.getWidth() / 2);
        tcol.removeFromTop (20);
        tuningLabel.setBounds (tcol.removeFromTop (18));
        tuningBox.setBounds (tcol.removeFromTop (26).reduced (0, 1));
        const int kw2 = r2.getWidth() / 2;
        placeKnob (rangeLow, r2.removeFromLeft (kw2));
        placeKnob (rangeHigh, r2);
    }
    {
        auto a = secAttaque.reduced (10, 6);
        a.removeFromTop (20);
        holdButton.setBounds (row (a, 24));
        auto r1 = row (a, 112);
        const int kw = r1.getWidth() / 3;
        for (auto* k : { &attackMs, &attackDepth, &attackTone }) placeKnob (*k, r1.removeFromLeft (kw));
        auto r2 = row (a, 112);
        for (auto* k : { &glide, &lookahead }) placeKnob (*k, r2.removeFromLeft (kw));
    }
    {
        auto a = secOud.reduced (10, 6);
        a.removeFromTop (20);
        oudButton.setBounds (row (a, 24));
        auto r1 = row (a, 112);
        const int kw = r1.getWidth() / 2;
        placeKnob (oudMix, r1.removeFromLeft (kw));
        placeKnob (course, r1);
        auto r2 = row (a, 112);
        placeKnob (sustain, r2.removeFromLeft (kw));
    }
}
