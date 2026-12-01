#include "SparkEditor.h"

namespace id = sparams::id;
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

// icônes des contours de cris (repère 26 × 14) : montée, descente, arche, trille, marches
const char* kContourIcons[] = { "M1 12 C8 12 16 9 25 2", "M1 2 C8 2 16 5 25 12", "M1 12 C6 -1 20 -1 25 12",
                                "M1 8 L3 4 L5 10 L7 4 L9 10 L11 4 L13 10 L15 4 L17 10 L19 4 L21 10 L23 5 L25 7",
                                "M1 12 L7 12 L7 9 L13 9 L13 6 L19 6 L19 3 L25 3" };

// ---------------------------------------------------------------- CONSTELLATION : 4 s d'événements
// Étincelles : gerbe de rayons à leur hauteur (−24..+24 dt), chevron vers la gauche si le fragment est lu à l'envers,
// points de bégaiement à droite. Cris : contour de hauteur (échelle log 100 Hz – 3 kHz) tracé sur leur durée.
class Constellation final : public Screen
{
public:
    explicit Constellation (const RandSparkProcessor& p) : proc (p) { evs.reserve (512); }

    void tick() override
    {
        rnd::SparkUiEvent tmp[64];
        int n;
        while ((n = proc.events().read (last, tmp, 64)) > 0)
            for (int i = 0; i < n; ++i)
            {
                if (evs.size() >= 400) evs.erase (evs.begin(), evs.begin() + 100);
                evs.push_back (tmp[i]);
            }
        now = proc.nowSeconds.load (std::memory_order_relaxed);
        // on ne garde que les 4 dernières secondes (plus la durée du plus long cri)
        while (! evs.empty() && evs.front().time + evs.front().len < now - kWindow)
            evs.erase (evs.begin());
        if (! evs.empty() || std::abs (now - shownNow) > 0.0) repaint();
        shownNow = now;
    }

    void drawContent (juce::Graphics& g, juce::Rectangle<float> b) override
    {
        // repères : secondes, ligne 0 dt
        for (int s = 1; s < (int) kWindow; ++s)
        {
            const float x = b.getRight() - b.getWidth() * (float) s / (float) kWindow;
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.fillRect (x, b.getY(), 1.0f, b.getHeight());
        }
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRect (b.getX(), b.getCentreY(), b.getWidth(), 1.0f);
        g.setColour (col::text3);
        g.setFont (font (Face::barlow600, 10.5f, 0.18f));
        g.drawText (U ("4 S · ÉTINCELLES ✶  CRIS ∿  ENVERS ‹"), b.reduced (8.0f, 4.0f), juce::Justification::topLeft, false);
        g.drawText (U ("MAINTENANT"), b.reduced (8.0f, 4.0f), juce::Justification::topRight, false);

        const auto area = b.reduced (6.0f, 14.0f);
        auto xAt = [&] (double t) { return (float) (area.getRight() - (now - t) / kWindow * area.getWidth()); };
        for (auto& e : evs)
        {
            const float age = (float) juce::jlimit (0.0, 1.0, (now - e.time) / kWindow);
            const float alpha = 1.0f - 0.8f * age;
            if (e.kind == 2)
            {
                // cri : contour sur sa durée
                juce::Path p;
                const int steps = 24;
                for (int i = 0; i <= steps; ++i)
                {
                    const double t = (double) i / steps;
                    double st = 0;
                    const double r = std::abs (e.range);
                    switch (e.contour)
                    {
                        case 0: st = r * std::pow (t, 0.7); break;
                        case 1: st = r * (1.0 - std::pow (t, 0.7)) - r; break;
                        case 2: st = r * std::sin (juce::MathConstants<double>::pi * t); break;
                        case 3: st = 0.3 * r * std::sin (juce::MathConstants<double>::twoPi * 6.0 * t) + 0.15 * r * t; break;
                        default: st = r * std::floor (t * 4.0) / 3.0; break;
                    }
                    const double f = e.pitch * std::pow (2.0, st / 12.0);
                    const float y = area.getBottom() - area.getHeight() * (float) juce::jlimit (0.0, 1.0, std::log (f / 100.0) / std::log (30.0));
                    const float x = xAt (e.time + t * e.len);
                    i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
                }
                g.setColour (theme.accent.withAlpha (0.18f * alpha));
                g.strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (col::text.withAlpha (0.85f * alpha));
                g.strokePath (p, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            else
            {
                // étincelle : gerbe (le nombre de rayons et leur longueur dépendent de la durée)
                const float x = xAt (e.time);
                const float y = area.getCentreY() - area.getHeight() * 0.5f * juce::jlimit (-1.0f, 1.0f, e.pitch / 24.0f);
                const int rays = 5 + ((int) (e.time * 977.0) % 4);
                const float len = 3.0f + 9.0f * juce::jlimit (0.0f, 1.0f, std::log10 (1.0f + 1000.0f * e.len / (1.0f + (float) e.contour)) / 2.5f);
                g.setColour (theme.accent.withAlpha (alpha));
                for (int k = 0; k < rays; ++k)
                {
                    const float a = (float) k / (float) rays * juce::MathConstants<float>::twoPi + (float) e.time;
                    g.drawLine (x + std::cos (a) * 1.5f, y + std::sin (a) * 1.5f, x + std::cos (a) * len, y + std::sin (a) * len, 1.1f);
                }
                g.setColour (juce::Colours::white.withAlpha (alpha));
                g.fillEllipse (x - 1.6f, y - 1.6f, 3.2f, 3.2f);
                if (e.kind == 1)
                {
                    juce::Path chev;   // lu à l'envers
                    chev.startNewSubPath (x - len - 2.0f, y - 3.0f);
                    chev.lineTo (x - len - 6.0f, y);
                    chev.lineTo (x - len - 2.0f, y + 3.0f);
                    g.setColour (theme.accent.withAlpha (0.8f * alpha));
                    g.strokePath (chev, juce::PathStrokeType (1.2f));
                }
                // bégaiement : un point par répétition
                const float step = juce::jmax (2.5f, (float) (e.len / (1.0 + e.contour) / kWindow * area.getWidth()));
                for (int k = 1; k <= e.contour; ++k)
                {
                    g.setColour (theme.accent.withAlpha (alpha * std::pow (0.74f, (float) k)));
                    g.fillEllipse (x + step * (float) k - 1.0f, y - 1.0f, 2.0f, 2.0f);
                }
            }
        }
    }

private:
    static constexpr double kWindow = 4.0;
    const RandSparkProcessor& proc;
    std::vector<rnd::SparkUiEvent> evs;
    uint32_t last = 0;
    double now = 0, shownNow = -1;
};

// ---------------------------------------------------------------- dérives (MOUVEMENT) : trois aiguilles centrées
class DriftScreen final : public Screen
{
public:
    explicit DriftScreen (const RandSparkProcessor& p) : proc (p) {}
    void tick() override
    {
        bool ch = false;
        for (int i = 0; i < 3; ++i)
        {
            const float v = proc.drift[(size_t) i].load (std::memory_order_relaxed);
            ch = ch || std::abs (v - val[(size_t) i]) > 0.002f;
            val[(size_t) i] = v;
        }
        if (ch) repaint();
    }
    void drawContent (juce::Graphics& g, juce::Rectangle<float> b) override
    {
        static const char* names[] = { "DENS.", "HAUT.", "FORM." };
        auto r = b.reduced (6.0f, 5.0f);
        const float h = r.getHeight() / 3.0f;
        for (int i = 0; i < 3; ++i)
        {
            auto row = r.removeFromTop (h);
            g.setColour (col::text3);
            g.setFont (font (Face::barlow600, 10.0f, 0.12f));
            g.drawText (names[i], row.removeFromLeft (34.0f), juce::Justification::centredLeft, false);
            const auto bar = row.withSizeKeepingCentre (row.getWidth(), 3.0f);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRoundedRectangle (bar, 1.5f);
            const float cx = bar.getCentreX(), x = cx + bar.getWidth() * 0.5f * val[(size_t) i];
            g.setColour (theme.accent);
            g.fillRect (juce::Rectangle<float> (juce::jmin (cx, x), bar.getY(), std::abs (x - cx), bar.getHeight()));
            g.fillEllipse (x - 3.0f, bar.getCentreY() - 3.0f, 6.0f, 6.0f);
        }
    }

private:
    const RandSparkProcessor& proc;
    std::array<float, 3> val {};
};
} // namespace

class RandSparkEditor::Content final : public Chassis
{
public:
    explicit Content (RandSparkProcessor& pr) : Chassis (Plugin::randSpark)
    {
        P = [&pr] (const juce::String& pid) { return dynamic_cast<juce::RangedAudioParameter*> (pr.apvts.getParameter (pid)); };
        const int L = kMargin, LW = kW - 2 * kMargin - kGutter - kRightW;
        const int R = kW - kMargin - kRightW, RW = kRightW;
        const int Y0 = kMargin + kHeaderH + kGutter;
        const int barY = kH - kMargin - 28, Yend = barY - kGutter;
        const int K62 = Knob::heightFor (62), K52 = Knob::heightFor (52), K40 = Knob::heightFor (40);

        auto knob = [&] (int d, bool bip, const char* pid, const Lbl& label, juce::Rectangle<int> r) -> Knob&
        {
            auto& k = add (-1, std::make_unique<Knob> (d, bip, label.str), r);
            k.bind (P (pid));
            return k;
        };
        auto toggle = [&] (const Lbl& up, const Lbl& down, const char* pid, juce::Rectangle<int> r) -> Toggle&
        {
            auto& t = add (-1, std::make_unique<Toggle> (Toggle::Size::compact, up.str, down.str, Toggle::Layout::right), r);
            t.bind (P (pid));
            return t;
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

        // ---------------- CONSTELLATION
        const int hC = 166, hE = 240;
        addPanel (0, { L, Y0, LW, hC }, "CONSTELLATION");
        constellation = &add (-1, std::make_unique<Constellation> (pr), { L + 14, Y0 + 38, LW - 28, hC - 50 });

        // ---------------- ÉTINCELLES
        {
            const int y = Y0 + hC + kGutter;
            addPanel (0, { L, y, LW, hE }, U ("ÉTINCELLES"), 176);
            toggle ("ON", "", id::sOn, { L + LW - 14 - 172, y + 4, 56, 50 });
            toggle ("HARM.", "LIBRE", id::sHarm, { L + LW - 14 - 96, y + 4, 96, 50 })
                .setTooltip (U ("Hauteurs harmoniques (octaves, quintes, quartes) ou libres"));
            const auto r1 = row (L + 14, y + 38, LW - 28, K62);
            knob (62, false, id::sRate, U ("DENSITÉ"), cell (r1, 6, 0)).setTooltip (U ("Étincelles par seconde, en moyenne"));
            knob (62, false, id::sBurst, "RAFALE", cell (r1, 6, 1)).setTooltip (U ("Taille des rafales (jusqu'à 9 étincelles serrées)"));
            knob (62, false, id::sLenLo, "LONG. MIN", cell (r1, 6, 2));
            knob (62, false, id::sLenHi, "LONG. MAX", cell (r1, 6, 3));
            knob (62, false, id::sBack, "PROFONDEUR", cell (r1, 6, 4)).setTooltip (U ("Jusqu'où les fragments vont chercher dans le passé"));
            knob (62, false, id::sReverse, "ENVERS", cell (r1, 6, 5)).setTooltip (U ("Part de fragments lus à l'envers"));
            const auto r2 = row (L + 14, y + 38 + K62 + 2, LW - 28, K52);
            knob (52, true, id::sPitchLo, "HAUT. MIN", cell (r2, 6, 0));
            knob (52, true, id::sPitchHi, "HAUT. MAX", cell (r2, 6, 1));
            knob (52, false, id::sStutter, U ("BÉGAIEMENT"), cell (r2, 6, 2)).setTooltip (U ("Répétitions maximales d'un fragment"));
            knob (52, false, id::sCrush, "CRAQUEMENT", cell (r2, 6, 3)).setTooltip (U ("Part de fragments écrasés (bits, fréquence)"));
            knob (52, false, id::sDecay, U ("ÉCLAT"), cell (r2, 6, 4)).setTooltip (U ("0 % : fragment plat ; 100 % : étincelle très percussive"));
            knob (52, false, id::sLevel, "NIVEAU", cell (r2, 6, 5));
        }
        // ---------------- MOUVEMENT & SORTIE
        {
            const int y = Y0 + hC + kGutter + hE + kGutter, h = Yend - y;
            addPanel (0, { L, y, LW, h }, "MOUVEMENT", 404);
            seg ({ "LIBRE", "TEMPO", "ATTAQUE" }, id::mode, { L + LW - 14 - 400, y + 10, 190, 22 }).setTooltip (U ("Déclenchement des étincelles"));
            seg ({ "1/32", "1/16", "1/8", "1/4", "1/2", "1M" }, id::grid, { L + LW - 14 - 204, y + 10, 204, 22 }).setTooltip (U ("Grille (mode TEMPO)"));
            const auto r1 = row (L + 14, y + 36, LW - 28 - 136, K40);
            knob (40, false, id::mDepth, U ("DÉRIVE"), cell (r1, 6, 0)).setTooltip (U ("Profondeur des trois dérives aléatoires (densité, hauteur, formants)"));
            knob (40, false, id::mSpeed, "VITESSE", cell (r1, 6, 1));
            knob (40, false, id::atkGate, "SEUIL", cell (r1, 6, 2)).setTooltip (U ("Seuil des attaques (mode ATTAQUE)"));
            knob (40, false, id::mix, "DRY/WET", cell (r1, 6, 3));
            knob (40, false, id::width, "LARGEUR", cell (r1, 6, 4));
            knob (40, false, id::out, "VOLUME", cell (r1, 6, 5));
            drift = &add (-1, std::make_unique<DriftScreen> (pr), { L + LW - 14 - 128, y + 42, 128, 62 });
        }
        // ---------------- CRIS
        {
            const int y = Y0, h = 358;
            addPanel (0, { R, y, RW, h }, "CRIS", 64);
            toggle ("ON", "", id::cOn, { R + RW - 14 - 60, y + 4, 60, 50 });
            const auto r1 = row (R + 14, y + 38, RW - 28, K40);
            knob (40, false, id::cRate, U ("FRÉQUENCE"), cell (r1, 5, 0)).setTooltip (U ("Cris par seconde, en moyenne (une créature répond parfois)"));
            knob (40, false, id::cLenLo, U ("DURÉE MIN"), cell (r1, 5, 1));
            knob (40, false, id::cLenHi, U ("DURÉE MAX"), cell (r1, 5, 2));
            knob (40, false, id::cPitchLo, "HAUT. MIN", cell (r1, 5, 3));
            knob (40, false, id::cPitchHi, "HAUT. MAX", cell (r1, 5, 4));
            const auto r2 = row (R + 14, y + 38 + K40 + 2, RW - 28, K40);
            knob (40, false, id::cRange, U ("ÉTENDUE"), cell (r2, 4, 0)).setTooltip (U ("Amplitude des contours de hauteur"));
            knob (40, false, id::cRough, U ("RAUCITÉ"), cell (r2, 4, 1));
            knob (40, false, id::cSize, "TAILLE", cell (r2, 4, 2)).setTooltip (U ("Échelle des formants : au-dessus de 100 %, petite créature"));
            knob (40, false, id::cLevel, "NIVEAU", cell (r2, 4, 3));
            const int y3 = y + 38 + 2 * (K40 + 2);
            addSubTitle (0, { R + 14, y3, RW - 28, 14 }, "CONTOURS (POIDS)");
            const juce::String labels[] = { U ("MONTÉE"), "DESCENTE", "ARCHE", "TRILLE", "MARCHES" };
            for (int i = 0; i < 5; ++i)
                add (-1, std::make_unique<Fader> (labels[i], kContourIcons[i]), cell (row (R + 14, y3 + 18, RW - 28, Fader::heightFor()), 5, i))
                    .bind (P (id::cWeights[i]));
        }
        // ---------------- VOIX HUMANOÏDE
        {
            const int y = Y0 + 358 + kGutter, h = Yend - y;
            addPanel (0, { R, y, RW, h }, U ("VOIX HUMANOÏDE"), 196);
            toggle ("ON", "", id::vOn, { R + RW - 14 - 196, y + 4, 56, 50 });
            seg ({ "8", "16", "24", "32" }, id::vBands, { R + RW - 14 - 132, y + 10, 132, 22 }).setTooltip ("Bandes du vocodeur");
            seg ({ "BABIL", U ("ENTRÉE"), "VOYELLES", "BRUIT" }, id::vSource, { R + 14, y + 40, RW - 28, 24 })
                .setTooltip (U ("Modulateur : babil synthétique (syllabes), entrée, voyelles ou bruit"));
            const auto r1 = row (R + 14, y + 70, RW - 28, K40);
            knob (40, false, id::vRate, U ("DÉBIT"), cell (r1, 5, 0)).setTooltip (U ("Syllabes par seconde"));
            knob (40, true, id::vFormant, "FORMANTS", cell (r1, 5, 1));
            knob (40, false, id::vRelease, "RELEASE", cell (r1, 5, 2));
            knob (40, false, id::vSib, "SIBIL.", cell (r1, 5, 3));
            knob (40, false, id::vMix, "MIX", cell (r1, 5, 4));
        }

        presets = &add (-1, std::make_unique<PresetBar> (pr.presets, *this), { kMargin, barY, 380, 28 });
        look = &add (-1, std::make_unique<ModeSwitch> (juce::StringArray { "SOBRE", "PSY" }), { kW - kMargin - 150, barY, 150, 28 });
        addHelpBar (barY, randhelp::spark(), randhelp::sparkGeneral());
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
        if (auto* r = P (id::reset))
        {
            r->beginChangeGesture();
            r->setValueNotifyingHost (1.0f);
            resetHold = 3;
        }
    }

    int engineSeed() const override { return header->seedValue(); }
    void tickScreens() override
    {
        header->tick();
        presets->tick();
        constellation->tick();
        drift->tick();
        if (resetHold > 0 && --resetHold == 0)
            if (auto* r = P (id::reset))
            {
                r->setValueNotifyingHost (0.0f);
                r->endChangeGesture();
            }
    }

    ModeSwitch* look = nullptr;

private:
    std::function<juce::RangedAudioParameter* (const juce::String&)> P;
    Header* header = nullptr;
    PresetBar* presets = nullptr;
    Constellation* constellation = nullptr;
    DriftScreen* drift = nullptr;
    int resetHold = 0;
};

RandSparkEditor::RandSparkEditor (RandSparkProcessor& pr)
    : AudioProcessorEditor (&pr), proc (pr), lnf (makeTheme (Plugin::randSpark, false))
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

RandSparkEditor::~RandSparkEditor()
{
    stopTimer();
    content = nullptr;
    setLookAndFeel (nullptr);
}

void RandSparkEditor::setPsy (bool psy)
{
    proc.apvts.state.setProperty ("appearance", psy ? "psy" : "sobre", nullptr);
    lnf.setTheme (makeTheme (Plugin::randSpark, psy));
    content->setPsy (psy);
    content->look->setIndex (psy ? 1 : 0);
    content->sendLookAndFeelChange();
}

void RandSparkEditor::resized()
{
    const float scale = (float) getWidth() / (float) kBaseW;
    content->setTransform (juce::AffineTransform::scale (scale));
    float display = 1.0f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        display = (float) d->scale;
    content->setPixelScale (scale * display);
}

void RandSparkEditor::timerCallback() { content->tick(); }

juce::Image RandSparkEditor::snapshot (bool psy, float scale)
{
    const bool was = content->isPsy();
    setPsy (psy);
    content->renderNow (scale);
    content->tickScreens();
    auto img = content->createComponentSnapshot (content->getLocalBounds(), true, scale);
    setPsy (was);
    return img;
}
