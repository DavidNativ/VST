#include "TarafEditor.h"

namespace id = tparams::id;
using namespace randui;

namespace
{
juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

struct Lbl
{
    Lbl (const char* s) : str (juce::String::fromUTF8 (s)) {}
    Lbl (const juce::String& s) : str (s) {}
    juce::String str;
};

// nom de note à la française (Do3 = do central, MIDI 60)
juce::String noteName (double midi)
{
    static const char* n[] = { "Do", "Do#", "Ré", "Ré#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
    const int m = juce::roundToInt (midi);
    return U (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 2);
}

// ---------------------------------------------------------------- CORDES : une ligne par corde sympathique
class StringsScreen final : public Screen
{
public:
    explicit StringsScreen (const RandTarafProcessor& p) : proc (p) {}
    void tick() override
    {
        bool ch = false;
        n = proc.numStrings.load (std::memory_order_relaxed);
        for (int k = 0; k < n; ++k)
        {
            const float v = proc.level[(size_t) k].load (std::memory_order_relaxed);
            const float m = proc.midi[(size_t) k].load (std::memory_order_relaxed);
            ch = ch || std::abs (v - lv[(size_t) k]) > 1.0e-4f || std::abs (m - md[(size_t) k]) > 0.01f;
            lv[(size_t) k] = v;
            md[(size_t) k] = m;
            if (v > 1.0e-4f) ch = true;
        }
        t += 1.0f / 30.0f;
        if (ch || n != shownN) repaint();
        shownN = n;
    }
    void drawContent (juce::Graphics& g, juce::Rectangle<float> b) override
    {
        if (n <= 0) return;
        auto area = b.reduced (8.0f, 10.0f);
        auto names = area.removeFromLeft (52.0f);
        const float h = area.getHeight() / (float) n;
        for (int k = 0; k < n; ++k)
        {
            // la corde la plus grave en bas
            const float y = area.getBottom() - h * ((float) k + 0.5f);
            const float lvl = juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (lv[(size_t) k] + 1.0e-6f) + 60.0f) / 54.0f);
            g.setFont (font (Face::mono, 10.5f));
            g.setColour (lvl > 0.05f ? theme.accent : col::text3);
            g.drawText (noteName (md[(size_t) k]), juce::Rectangle<float> (names.getX(), y - 7.0f, names.getWidth(), 14.0f), juce::Justification::centredLeft, false);
            // corde au repos
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.fillRect (area.getX(), y, area.getWidth(), 1.0f);
            if (lvl <= 0.01f) continue;
            // onde stationnaire : nombre de ventres selon la hauteur, amplitude selon le niveau
            const float amp = lvl * h * 0.42f;
            const int modes = 1 + (k % 3);
            juce::Path p;
            for (int i = 0; i <= 80; ++i)
            {
                const float u = (float) i / 80.0f;
                const float yy = y + amp * std::sin (juce::MathConstants<float>::pi * (float) modes * u)
                                       * std::sin (t * (6.0f + (float) k * 1.3f));
                i == 0 ? p.startNewSubPath (area.getX(), yy) : p.lineTo (area.getX() + u * area.getWidth(), yy);
            }
            g.setColour (theme.accent.withAlpha (0.18f * lvl));
            g.strokePath (p, juce::PathStrokeType (5.0f));
            g.setColour (theme.accent.withAlpha (0.4f + 0.6f * lvl));
            g.strokePath (p, juce::PathStrokeType (1.3f));
        }
    }

private:
    const RandTarafProcessor& proc;
    std::array<float, rnd::RandTaraf::kMax> lv {}, md {};
    int n = 0, shownN = -1;
    float t = 0;
};
} // namespace

class RandTarafEditor::Content final : public Chassis
{
public:
    explicit Content (RandTarafProcessor& pr) : Chassis (Plugin::randTaraf)
    {
        P = [&pr] (const juce::String& pid) { return dynamic_cast<juce::RangedAudioParameter*> (pr.apvts.getParameter (pid)); };
        const int L = kMargin, LW = kW - 2 * kMargin - kGutter - kRightW;
        const int R = kW - kMargin - kRightW, RW = kRightW;
        const int Y0 = kMargin + kHeaderH + kGutter;
        const int barY = kH - kMargin - 28, Yend = barY - kGutter;
        const int K62 = Knob::heightFor (62), K40 = Knob::heightFor (40);

        auto knob = [&] (int d, bool bip, const char* pid, const Lbl& label, juce::Rectangle<int> r) -> Knob&
        {
            auto& k = add (-1, std::make_unique<Knob> (d, bip, label.str), r);
            k.bind (P (pid));
            return k;
        };
        auto seg = [&] (juce::StringArray labels, const char* pid, juce::Rectangle<int> r) -> Segmented&
        {
            auto& s = add (-1, std::make_unique<Segmented> (labels), r);
            s.bind (P (pid));
            return s;
        };
        auto row = [] (int x, int y, int w, int h) { return juce::Rectangle<int> (x, y, w, h); };

        header = &add (-1, std::make_unique<Header> (P (id::seed), P (id::seedlock), nullptr), { kMargin, kMargin, kW - 2 * kMargin, kHeaderH });
        header->onReset = [this] { reseed(); };

        const int hS = 312;
        addPanel (0, { L, Y0, LW, hS }, "CORDES");
        strings = &add (-1, std::make_unique<StringsScreen> (pr), { L + 14, Y0 + 38, LW - 28, hS - 50 });
        {
            const int y = Y0 + hS + kGutter, h = Yend - y;
            addPanel (0, { L, y, LW, h }, U ("RÉSONANCE"));
            const auto r1 = row (L + 14, y + 38, LW - 28, K62);
            knob (62, false, id::sympathy, "SYMPATHIE", cell (r1, 6, 0)).setTooltip (U ("Sensibilité des cordes à la guitare"));
            knob (62, false, id::sustain, U ("RÉSONANCE"), cell (r1, 6, 1)).setTooltip (U ("Durée de résonance des cordes (T60)"));
            knob (62, false, id::bright, "BRILLANCE", cell (r1, 6, 2));
            knob (62, false, id::chorus, U ("CHŒUR"), cell (r1, 6, 3)).setTooltip (U ("Cordes doublées, désaccordées (couleur d'oud, de 12 cordes)"));
            knob (62, false, id::jawari, "JAWARI", cell (r1, 6, 4)).setTooltip (U ("Grésillement du chevalet du sitar"));
            knob (62, false, id::mix, "MIX", cell (r1, 6, 5));
            const auto r2 = row (L + 14, y + 38 + K62 + 2, LW - 28, K40);
            add (-1, std::make_unique<InfoText> (U ("Les cordes ne s'éveillent que si la guitare joue près de leur hauteur : "
                                                     "accorde-les sur la gamme du morceau.")),
                 cell (r2, 6, 0).withWidth (cell (r2, 6, 0).getWidth() * 4 - 8).reduced (0, 10));
            knob (40, false, id::width, "LARGEUR", cell (r2, 6, 4));
            knob (40, false, id::out, "VOLUME", cell (r2, 6, 5));
        }
        const int hT = 216;
        {
            const int y = Y0;
            addPanel (0, { R, y, RW, hT }, "ACCORDAGE");
            seg ({ "ANDALOU", "PHRYG.", "MAJEUR", "MINEUR", "PENTA", "ACCORD" }, id::scale, { R + 14, y + 40, RW - 28, 24 })
                .setTooltip (U ("Gamme des cordes sympathiques"));
            add (-1, std::make_unique<Choice> (P (id::root)), { R + 14, y + 72, 100, 24 });
            seg ({ "GRAVE", U ("MÉDIUM"), "AIGU" }, id::reg, { R + 14 + 108, y + 72, RW - 28 - 108, 24 }).setTooltip ("Registre");
            knob (62, false, id::strings, "CORDES", { R + 14 + (RW - 28 - 100) / 2, y + 104, 100, K62 });
        }
        {
            const int y = Y0 + hT + kGutter, h = Yend - y;
            addPanel (0, { R, y, RW, h }, "MOUVEMENT");
            const auto r1 = row (R + 14, y + 38, RW - 28, K62);
            knob (62, false, id::drift, U ("DÉRIVE"), cell (r1, 2, 0)).setTooltip (U ("Chaque corde dérive lentement autour de sa hauteur"));
            knob (62, false, id::driftSpeed, "VITESSE", cell (r1, 2, 1));
            addSubTitle (0, { R + 14, y + 38 + K62 + 6, RW - 28, 12 }, "PLUIE");
            const auto r2 = row (R + 14, y + 38 + K62 + 22, RW - 28, K62);
            knob (62, false, id::rain, U ("DENSITÉ"), cell (r2, 2, 0)).setTooltip (U ("Cordes effleurées seules, au hasard, par seconde"));
            knob (62, false, id::rainLevel, "NIVEAU", cell (r2, 2, 1));
        }

        presets = &add (-1, std::make_unique<PresetBar> (pr.presets, *this), { kMargin, barY, 380, 28 });
        look = &add (-1, std::make_unique<ModeSwitch> (juce::StringArray { "SOBRE", "PSY" }), { kW - kMargin - 150, barY, 150, 28 });
        addHelpBar (barY, randhelp::taraf(), randhelp::tarafGeneral());
    }

    void reseed()
    {
        if (auto* s = P (id::seed))
        {
            const int cur = juce::roundToInt (s->convertFrom0to1 (s->getValue()));
            s->beginChangeGesture();
            s->setValueNotifyingHost (s->convertTo0to1 ((float) ((cur * 7919 + 1013) % 10000)));
            s->endChangeGesture();
        }
        if (auto* r = P (id::reset)) { r->beginChangeGesture(); r->setValueNotifyingHost (1.0f); resetHold = 3; }
    }

    int engineSeed() const override { return header->seedValue(); }
    void tickScreens() override
    {
        header->tick();
        presets->tick();
        strings->tick();
        if (resetHold > 0 && --resetHold == 0)
            if (auto* r = P (id::reset)) { r->setValueNotifyingHost (0.0f); r->endChangeGesture(); }
    }

    ModeSwitch* look = nullptr;

private:
    std::function<juce::RangedAudioParameter* (const juce::String&)> P;
    Header* header = nullptr;
    PresetBar* presets = nullptr;
    StringsScreen* strings = nullptr;
    int resetHold = 0;
};

RandTarafEditor::RandTarafEditor (RandTarafProcessor& pr)
    : AudioProcessorEditor (&pr), proc (pr), lnf (makeTheme (Plugin::randTaraf, false))
{
    setLookAndFeel (&lnf);
    content = std::make_unique<Content> (pr);
    addAndMakeVisible (*content);
    content->setSize (kBaseW, kBaseH);
    content->look->onChange = [this] (int i) { setPsy (i == 1); };
    setPsy (pr.apvts.state.getProperty ("appearance").toString() == "psy");
    setResizable (true, true);
    setResizeLimits (kBaseW * 3 / 4, kBaseH * 3 / 4, kBaseW * 3 / 2, kBaseH * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) kBaseW / (double) kBaseH);
    setSize (kBaseW, kBaseH);
    startTimerHz (30);
}

RandTarafEditor::~RandTarafEditor()
{
    stopTimer();
    content = nullptr;
    setLookAndFeel (nullptr);
}

void RandTarafEditor::setPsy (bool psy)
{
    proc.apvts.state.setProperty ("appearance", psy ? "psy" : "sobre", nullptr);
    lnf.setTheme (makeTheme (Plugin::randTaraf, psy));
    content->setPsy (psy);
    content->look->setIndex (psy ? 1 : 0);
    content->sendLookAndFeelChange();
}

void RandTarafEditor::resized()
{
    const float scale = (float) getWidth() / (float) kBaseW;
    content->setTransform (juce::AffineTransform::scale (scale));
    float display = 1.0f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        display = (float) d->scale;
    content->setPixelScale (scale * display);
}

void RandTarafEditor::timerCallback() { content->tick(); }

juce::Image RandTarafEditor::snapshot (bool psy, float scale)
{
    const bool was = content->isPsy();
    setPsy (psy);
    content->renderNow (scale);
    content->tickScreens();
    auto img = content->createComponentSnapshot (content->getLocalBounds(), true, scale);
    setPsy (was);
    return img;
}
