#include "GuitarEditor.h"

namespace id = gparams::id;
using gparams::p;
using namespace randui;

namespace
{
juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

// étiquette : texte littéral UTF-8 ou juce::String
struct Lbl
{
    Lbl (const char* s) : str (juce::String::fromUTF8 (s)) {}
    Lbl (const juce::String& s) : str (s) {}
    juce::String str;
};

// icônes des familles de courbes (fonction de transfert, repère 26 × 14)
const char* kFamilyIcons[] = {
    "M1 12 C7 12 9 11 13 7 S19 2 25 2",                                       // saturation (tanh)
    "M1 12 L8 12 L18 2 L25 2",                                                // écrêtage
    "M1 7 L5 2 L9 12 L13 2 L17 12 L21 2 L25 7",                               // repli
    "M1 11 C8 11 10 10 13 7 S17 1 25 1",                                      // asymétrique
    "M1 12 C3 3 8 3 10 12 C12 3 17 3 19 12 C21 3 24 4 25 7",                  // redresseur
    "M1 12 L5 12 L5 10 L9 10 L9 8 L13 8 L13 6 L17 6 L17 4 L21 4 L21 2 L25 2", // bits / fréquence
    "M1 7 L25 7"                                                              // silence
};
// ---------------------------------------------------------------- écran du tampon granulaire
// Les 8 dernières secondes (crête par case, la plus récente à droite), la zone où les grains vont chercher
// (RECUL min / max), une tête de lecture par couche active, la tête d'écriture et l'état GEL.
class BufferScreen final : public Screen
{
public:
    BufferScreen (const RandGuitarProcessor& p, juce::RangedAudioParameter* lo, juce::RangedAudioParameter* hi)
        : proc (p), backLo (lo), backHi (hi) {}

    void tick() override
    {
        // l'aperçu avance d'une case toutes les 15,6 ms : on redessine à chaque tick
        repaint();
    }

    void drawContent (juce::Graphics& g, juce::Rectangle<float> b) override
    {
        const float secs = (float) rnd::RandGranular::kBufferSeconds;
        auto r = b.reduced (6.0f, 4.0f).withTrimmedTop (12.0f);
        const auto xOf = [&] (float agoS) { return r.getRight() - r.getWidth() * juce::jlimit (0.0f, 1.0f, agoS / secs); };
        // zone de recul (où les grains peuvent partir)
        auto val = [] (juce::RangedAudioParameter* q, float d) { return q != nullptr ? q->convertFrom0to1 (q->getValue()) : d; };
        const float lo = val (backLo, 0.05f), hi = val (backHi, 2.0f);
        const float x0 = xOf (juce::jmax (lo, hi)), x1 = xOf (juce::jmin (lo, hi));
        g.setColour (theme.accent.withAlpha (0.10f));
        g.fillRect (juce::Rectangle<float> (x0, r.getY(), juce::jmax (1.0f, x1 - x0), r.getHeight()));
        // graduations (une par seconde)
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        for (int s = 1; s < (int) secs; ++s)
            g.fillRect (xOf ((float) s), r.getY(), 1.0f, r.getHeight());
        // forme d'onde : crête par case, symétrique
        const int N = RandGuitarProcessor::kOverview, head = proc.overviewHead.load (std::memory_order_relaxed);
        const bool frozen = proc.frozenShown.load (std::memory_order_relaxed);
        const float cy = r.getCentreY(), hh = r.getHeight() * 0.5f;
        juce::Path wave;
        for (int i = 0; i < N; ++i)
        {
            const float v = juce::jlimit (0.0f, 1.0f, std::sqrt (proc.overview[(size_t) ((head + i) % N)].load (std::memory_order_relaxed)));
            const float x = r.getX() + r.getWidth() * (float) i / (float) (N - 1);
            wave.addRectangle (x, cy - v * hh, juce::jmax (0.6f, r.getWidth() / (float) N), juce::jmax (0.6f, 2.0f * v * hh));
        }
        g.setColour (frozen ? col::text2.withAlpha (0.75f) : col::text.withAlpha (0.55f));
        g.fillPath (wave);
        // têtes de lecture des grains (une par couche)
        const int nl = proc.layersShown.load (std::memory_order_relaxed);
        for (int k = 0; k < nl && k < rnd::RandGranular::kMaxLayers; ++k)
        {
            if (! proc.grainOn[(size_t) k].load (std::memory_order_relaxed)) continue;
            const float x = xOf (proc.grainAgo[(size_t) k].load (std::memory_order_relaxed));
            g.setColour (theme.accent.withAlpha (0.25f));
            g.fillRect (x - 2.0f, r.getY(), 5.0f, r.getHeight());
            g.setColour (theme.accent);
            g.fillRect (x - 0.75f, r.getY(), 1.5f, r.getHeight());
            g.setFont (font (Face::mono, 9.5f));
            g.drawText (juce::String (k + 1), juce::Rectangle<float> (x + 2.0f, r.getBottom() - 12.0f, 12.0f, 11.0f), juce::Justification::centredLeft, false);
        }
        // tête d'écriture (maintenant) et légendes
        g.setColour (frozen ? col::text3 : col::text);
        g.fillRect (r.getRight() - 1.0f, r.getY(), 1.5f, r.getHeight());
        g.setFont (font (Face::barlow600, 10.0f, 0.18f));
        g.setColour (col::text3);
        g.drawText (juce::String::fromUTF8 ("TAMPON · 8 S"), b.reduced (8.0f, 3.0f), juce::Justification::topLeft, false);
        g.setColour (frozen ? theme.accent : col::text3);
        g.drawText (frozen ? juce::String::fromUTF8 ("GEL") : juce::String::fromUTF8 ("MAINTENANT"), b.reduced (8.0f, 3.0f),
                    juce::Justification::topRight, false);
    }

private:
    const RandGuitarProcessor& proc;
    juce::RangedAudioParameter *backLo, *backHi;
};
} // namespace

class RandGuitarEditor::Content final : public Chassis
{
public:
    explicit Content (RandGuitarProcessor& pr) : Chassis (Plugin::randGuitar), proc (pr)
    {
        P = [&pr] (const juce::String& pid) { return dynamic_cast<juce::RangedAudioParameter*> (pr.apvts.getParameter (pid)); };
        const int L = kMargin, LW = kW - 2 * kMargin - kGutter - kRightW;
        const int R = kW - kMargin - kRightW, RW = kRightW;
        const int Y0 = kMargin + kHeaderH + kGutter;
        const int barY = kH - kMargin - 28, Yend = barY - kGutter;
        const int K62 = Knob::heightFor (62), K52 = Knob::heightFor (52), K40 = Knob::heightFor (40);

        auto knob = [&] (int d, bool bip, juce::RangedAudioParameter* prm, const Lbl& label, juce::Rectangle<int> r) -> Knob&
        {
            auto& k = add (-1, std::make_unique<Knob> (d, bip, label.str), r);
            k.bind (prm);
            return k;
        };
        auto toggle = [&] (Toggle::Size sz, const Lbl& up, const Lbl& down, Toggle::Layout lay, juce::RangedAudioParameter* prm,
                           juce::Rectangle<int> r, bool upIsOne = true) -> Toggle&
        {
            auto& t = add (-1, std::make_unique<Toggle> (sz, up.str, down.str, lay), r);
            t.setUpIsOne (upIsOne);
            t.bind (prm);
            return t;
        };
        auto seg = [&] (juce::StringArray labels, juce::RangedAudioParameter* prm, juce::Rectangle<int> r) -> Segmented&
        {
            auto& s = add (-1, std::make_unique<Segmented> (labels), r);
            s.bind (prm);
            return s;
        };
        auto row = [] (int x, int y, int w, int h) { return juce::Rectangle<int> (x, y, w, h); };

        // ---------------- en-tête : graine de la distorsion ; RESET = nouvelles graines pour les deux modules
        header = &add (-1, std::make_unique<Header> (P (p ("d_", "seed")), P (p ("d_", "seedlock")), nullptr),
                       { kMargin, kMargin, kW - 2 * kMargin, kHeaderH });
        header->onReset = [this] { reseed(); };

        {
            // DISTORSION ALÉATOIRE
            const int y = Y0, h = 308;
            addPanel (0, { L, y, LW, h }, U ("DISTORSION ALÉATOIRE"), 214);
            toggle (Toggle::Size::compact, "ON", "", Toggle::Layout::right, P (p ("d_", "on")), { L + LW - 14 - 210, y + 4, 56, 50 });
            seg ({ "DIRTY", "X2", "X4" }, P (p ("d_", "os")), { L + LW - 14 - 150, y + 11, 150, 22 })
                .setTooltip (U ("Qualité : Dirty x1, Clean x2, Clean x4 (plus de choix que l'interrupteur CLEAN / DIRTY de la maquette)"));
            const auto r1 = row (L + 14, y + 38, LW - 28, K62);
            knob (62, false, P (p ("d_", "drivelo")), "DRIVE MIN", cell (r1, 7, 0));
            knob (62, false, P (p ("d_", "drivehi")), "DRIVE MAX", cell (r1, 7, 1));
            knob (62, true, P (p ("d_", "bias")), "BIAIS", cell (r1, 7, 2));
            knob (62, false, P (p ("d_", "tonelo")), "TON MIN", cell (r1, 7, 3));
            knob (62, false, P (p ("d_", "tonehi")), "TON MAX", cell (r1, 7, 4));
            knob (62, false, P (p ("d_", "smooth")), "LISSAGE", cell (r1, 7, 5));
            knob (62, false, P (p ("d_", "mix")), "DRY/WET", cell (r1, 7, 6));
            const int y2 = y + 38 + K62 + 6;
            addSubTitle (0, { L + 14, y2, 378, 14 }, "FAMILLES DE COURBES");
            const char* lf[] = { "TANH", "CLIP", "FOLD", "ASYM.", "REDRESS.", "BITS", "SILENCE" };
            for (int i = 0; i < 7; ++i)
            {
                auto& f = add (-1, std::make_unique<Fader> (lf[i], kFamilyIcons[i]), cell (row (L + 14, y2 + 18, 378, Fader::heightFor (true)), 7, i));
                f.bind (P (p ("d_", gparams::kFamilyIds[i])));
                // LED : allumée quand l'événement en cours a tiré cette famille (module allumé)
                f.setLedSource ([this, i]
                {
                    if (auto* on = P (p ("d_", "on")); on != nullptr && on->getValue() < 0.5f) return 0.0f;
                    return proc.curveView.family.load (std::memory_order_relaxed) == i ? 1.0f : 0.0f;
                });
            }
            addVRule (0, { L + 14 + 390, y2 + 4, 1, 150 });
            knob (52, false, P (p ("d_", "out")), "NIVEAU", { L + 14 + 404, y2 + 18, 80, K52 });
        }
        {
            // DÉCOUPEUR GRANULAIRE
            const int y = Y0 + 308 + kGutter, h = Yend - y;
            addPanel (0, { L, y, LW, h }, U ("DÉCOUPEUR GRANULAIRE"), 250);
            toggle (Toggle::Size::compact, "ON", "", Toggle::Layout::right, P (p ("g_", "on")), { L + LW - 14 - 246, y + 4, 56, 50 });
            toggle (Toggle::Size::compact, "HARM.", "LIBRE", Toggle::Layout::right, P (p ("g_", "harm")), { L + LW - 14 - 180, y + 4, 76, 50 })
                .setTooltip (U ("Vitesses harmoniques (octaves, quintes) ou libres"));
            toggle (Toggle::Size::compact, "GEL", "", Toggle::Layout::right, P (p ("g_", "freeze")), { L + LW - 14 - 92, y + 4, 64, 50 })
                .setTooltip (U ("Gel du tampon"));
            const auto r1 = row (L + 14, y + 38, LW - 28, K62);
            knob (62, false, P (p ("g_", "backlo")), "POS. MIN", cell (r1, 7, 0));
            knob (62, false, P (p ("g_", "backhi")), "POS. MAX", cell (r1, 7, 1));
            knob (62, false, nullptr, "LONGUEUR", cell (r1, 7, 2))
                .setTooltip (U ("Longueur du grain = durée de l'événement : voir DÉCLENCHEMENT, vue GRAN"));
            knob (62, true, P (p ("g_", "speedlo")), "VIT. MIN", cell (r1, 7, 3));
            knob (62, true, P (p ("g_", "speedhi")), "VIT. MAX", cell (r1, 7, 4));
            knob (62, false, P (p ("g_", "reverse")), "INVERSION", cell (r1, 7, 5));
            knob (62, false, P (p ("g_", "mix")), "DRY/WET", cell (r1, 7, 6));
            const int y2 = y + 38 + K62 + 4;
            addSubTitle (0, { L + 14, y2 + 4, 250, 12 }, "ENVELOPPE");
            seg ({ U ("ALÉA"), "PLATE", "HANN", "PERC.", "INV." }, P (p ("g_", "env")), { L + 14, y2 + 22, 250, 24 })
                .setTooltip (U ("Enveloppe des grains"));
            const auto r2 = row (L + 14 + 262, y2, LW - 28 - 262, K40);
            knob (40, false, P (p ("g_", "layers")), "COUCHES", cell (r2, 5, 0));
            knob (40, false, P (p ("g_", "gainlo")), "GAIN MIN", cell (r2, 5, 1));
            knob (40, false, P (p ("g_", "gainhi")), "GAIN MAX", cell (r2, 5, 2));
            knob (40, false, P (p ("g_", "silence")), "SILENCE", cell (r2, 5, 3));
            knob (40, false, P (p ("g_", "out")), "NIVEAU", cell (r2, 5, 4));
        }
        {
            // DÉCLENCHEMENT : une vue par module (les deux modules ont chacun leur horloge)
            const int y = Y0, h = 290;
            addPanel (0, { R, y, RW, h }, U ("DÉCLENCHEMENT"), 128);
            view = &add (-1, std::make_unique<ModeSwitch> (juce::StringArray { "DIST", "GRAN" }), { R + RW - 14 - 120, y + 10, 120, 22 });
            mode = &seg ({ "LIBRE", "TEMPO", "ATTAQUE" }, nullptr, { R + 14, y + 40, RW - 28, 24 });
            const auto r1 = row (R + 14, y + 72, RW - 28, K62);
            durLo = &knob (62, false, nullptr, U ("DURÉE MIN"), cell (r1, 4, 0));
            durHi = &knob (62, false, nullptr, U ("DURÉE MAX"), cell (r1, 4, 1));
            knob (62, false, P (id::atkSens), "SENSIB.", cell (r1, 4, 2)).setTooltip (U ("Sensibilité des attaques (mode ATTAQUE)"));
            dist = &knob (62, false, nullptr, "DISTRIB.", cell (r1, 4, 3));
            const int y3 = y + 72 + K62 + 2;
            grid = &seg ({ "1/32", "1/16", "1/8", "1/4", "1/2", "1 MES." }, nullptr, { R + 14, y3, RW - 28, 24 });
            grid->setTooltip (U ("Grille (mode TEMPO)"));
            const auto r4 = row (R + 14, y3 + 28, 210, K40);
            smooth = &knob (40, false, nullptr, "LISSAGE", cell (r4, 3, 0));
            knob (40, false, P (id::atkGate), "SEUIL", cell (r4, 3, 1)).setTooltip (U ("Seuil des attaques"));
            seedK = &knob (40, false, nullptr, "GRAINE", cell (r4, 3, 2));
            lock = &toggle (Toggle::Size::compact, "FIXE", "", Toggle::Layout::right, nullptr, { R + 14 + 222, y3 + 40, 80, 50 });
            lock->setTooltip (U ("Graine fixe du module affiché"));
        }
        {
            // ROUTAGE & SORTIE
            const int y = Y0 + 290 + kGutter, h = Yend - y;
            addPanel (0, { R, y, RW, h }, "TAMPON & SORTIE");
            buffer = &add (-1, std::make_unique<BufferScreen> (pr, P (p ("g_", "backlo")), P (p ("g_", "backhi"))), { R + 14, y + 38, RW - 28, 104 });
            buffer->getProperties().set ("helpTitle", U ("TAMPON GRANULAIRE"));
            buffer->getProperties().set ("help", U ("Les 8 dernières secondes de guitare (la plus récente à droite). Zone teintée : "
                                                    "où les grains vont chercher (POS. MIN / MAX). Traits : un grain en lecture par couche."));
            toggle (Toggle::Size::compact, U ("DIST → GRAN"), U ("GRAN → DIST"), Toggle::Layout::right, P (id::order), { R + 14, y + 152, 120, 50 }, false)
                .setTooltip (U ("Ordre des modules"));
            toggle (Toggle::Size::compact, "COMPENS.", "", Toggle::Layout::right, P (p ("d_", "comp")), { R + 14 + 136, y + 152, 100, 50 })
                .setTooltip (U ("Compensation du niveau de la distorsion"));
            knob (52, false, P (id::outGain), "VOLUME", { R + RW - 14 - 80, y + 146, 80, K52 });
        }

        // barre du bas : presets, apparence
        presets = &add (-1, std::make_unique<PresetBar> (pr.presets, *this), { kMargin, barY, 380, 28 });
        look = &add (-1, std::make_unique<ModeSwitch> (juce::StringArray { "SOBRE", "PSY" }), { kW - kMargin - 150, barY, 150, 28 });
        addHelpBar (barY, randhelp::guitar(), randhelp::guitarGeneral());
        view->onChange = [this] (int v) { setView (v); };
        setView (0);
    }

    void setView (int v)
    {
        const char* pre = v == 0 ? "d_" : "g_";
        mode->bind (P (p (pre, "mode")));
        durLo->bind (P (p (pre, "durlo")));
        durHi->bind (P (p (pre, "durhi")));
        dist->bind (P (p (pre, "durdist")));
        grid->bind (P (p (pre, "grid")));
        smooth->bind (P (p (pre, "smooth")));
        seedK->bind (P (p (pre, "seed")));
        lock->bind (P (p (pre, "seedlock")));
        durLo->setLabel (v == 0 ? U ("DURÉE MIN") : U ("GRAIN MIN"));
        durHi->setLabel (v == 0 ? U ("DURÉE MAX") : U ("GRAIN MAX"));
        view->setIndex (v);
        applyTheme (*this);
    }

    // nouvelles graines (formule de la maquette) pour les deux modules, puis relance des événements
    void reseed()
    {
        auto next = [this] (const char* pre)
        {
            if (auto* s = P (p (pre, "seed")))
            {
                const int cur = juce::roundToInt (s->convertFrom0to1 (s->getValue()));
                s->beginChangeGesture();
                s->setValueNotifyingHost (s->convertTo0to1 ((float) ((cur * 7919 + 1013) % 10000)));
                s->endChangeGesture();
            }
        };
        next ("d_");
        next ("g_");
        if (auto* r = P (id::reset))
        {
            r->beginChangeGesture();
            r->setValueNotifyingHost (1.0f);
            resetHold = 3;   // relâché après 3 ticks (~100 ms) : le moteur relance sur le front montant
        }
    }

    int engineSeed() const override { return header->seedValue(); }
    void tickScreens() override
    {
        header->tick();
        presets->tick();
        buffer->tick();
        if (resetHold > 0 && --resetHold == 0)
            if (auto* r = P (id::reset))
            {
                r->setValueNotifyingHost (0.0f);
                r->endChangeGesture();
            }
    }

    ModeSwitch* look = nullptr;

private:
    RandGuitarProcessor& proc;
    std::function<juce::RangedAudioParameter* (const juce::String&)> P;
    Header* header = nullptr;
    PresetBar* presets = nullptr;
    ModeSwitch* view = nullptr;
    Segmented *mode = nullptr, *grid = nullptr;
    Knob *durLo = nullptr, *durHi = nullptr, *dist = nullptr, *smooth = nullptr, *seedK = nullptr;
    Toggle* lock = nullptr;
    BufferScreen* buffer = nullptr;
    int resetHold = 0;
};

RandGuitarEditor::RandGuitarEditor (RandGuitarProcessor& pr)
    : AudioProcessorEditor (&pr), proc (pr), lnf (makeTheme (Plugin::randGuitar, false))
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

RandGuitarEditor::~RandGuitarEditor()
{
    stopTimer();
    content = nullptr;
    setLookAndFeel (nullptr);
}

void RandGuitarEditor::showPage (int v) { content->setView (v); }

void RandGuitarEditor::setPsy (bool psy)
{
    proc.apvts.state.setProperty ("appearance", psy ? "psy" : "sobre", nullptr);
    lnf.setTheme (makeTheme (Plugin::randGuitar, psy));
    content->setPsy (psy);
    content->look->setIndex (psy ? 1 : 0);
    content->sendLookAndFeelChange();
}

void RandGuitarEditor::resized()
{
    const float scale = (float) getWidth() / (float) kBaseW;
    content->setTransform (juce::AffineTransform::scale (scale));
    float display = 1.0f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        display = (float) d->scale;
    content->setPixelScale (scale * display);
}

void RandGuitarEditor::timerCallback() { content->tick(); }

juce::Image RandGuitarEditor::snapshot (bool psy, float scale)
{
    const bool was = content->isPsy();
    setPsy (psy);
    content->renderNow (scale);
    content->tickScreens();
    auto img = content->createComponentSnapshot (content->getLocalBounds(), true, scale);
    setPsy (was);
    return img;
}
