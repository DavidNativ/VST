#include "PluginEditor.h"

namespace id = rsparams::id;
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

const char* routingHelp()
{
    return RandSynthProcessor::isFxVariant()
        ? "Variante effet : pose RandSynth FX sur la piste guitare. La guitare module le vocodeur et passe aussi en dry "
          "(GUITARE). Le synthé joue en Drone, ou en MIDI : sur une piste MIDI, « MIDI To » vers la piste guitare. "
          "Source Voyelles ou Bruit : le vocodeur se pilote seul, sans guitare. Formants : cible « Voc. Formants » "
          "d'un slot du LFO."
        : "Variante instrument : la guitare arrive par l'entrée sidechain du plugin (dans Live : panneau Sidechain du "
          "plugin, choisir la piste guitare). Si Live n'affiche pas ce panneau pour un instrument, utilise RandSynth FX. "
          "Source Voyelles ou Bruit : le vocodeur se pilote seul. Formants : cible « Voc. Formants » d'un slot du LFO.";
}

// icônes de formes (repère 26 × 14, maquette) : sinus, triangle, rampe ↗, rampe ↘, carré, silence
const char* kShapeIcons[] = { "M1 7 C4 -1 9 -1 13 7 S22 15 25 7", "M1 12 L7 2 L13 12 L19 2 L25 12", "M1 12 L12 2 L12 12 L24 2 L24 12",
                              "M1 2 L12 12 L12 2 L24 12 L24 2", "M1 12 L1 2 L9 2 L9 12 L17 12 L17 2 L25 2", "M1 7 L25 7" };

// ---------------------------------------------------------------- voyants des 4 voix (en-tête de VOIX)
class VoiceLeds final : public juce::Component, public Themed
{
public:
    explicit VoiceLeds (const RandSynthProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void themeChanged (const Theme& t) override { theme = t; repaint(); }
    void tick()
    {
        bool ch = false;
        for (int v = 0; v < 4; ++v)
        {
            const bool on = proc.voiceLevel (v) > 0.02f;
            ch = ch || on != lit[(size_t) v];
            lit[(size_t) v] = on;
        }
        if (ch) repaint();
    }
    void paint (juce::Graphics& g) override
    {
        for (int v = 0; v < 4; ++v)
            drawLed (g, theme, { 8.0f + (float) v * 16.0f, (float) getHeight() * 0.5f }, lit[(size_t) v]);
    }

private:
    const RandSynthProcessor& proc;
    Theme theme;
    std::array<bool, 4> lit {};
};

// ---------------------------------------------------------------- note suivie (en-tête de SUIVI GUITARE)
class TrackReadout final : public juce::Component, public Themed
{
public:
    explicit TrackReadout (const RandSynthProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void themeChanged (const Theme& t) override { theme = t; repaint(); }
    void tick()
    {
        juce::String s;
        if (proc.trackingOn() && proc.trackActive())
        {
            const float pitch = proc.trackPitch();
            const int n = juce::roundToInt (pitch);
            const int cents = juce::roundToInt ((pitch - (float) n) * 100.0f);
            s = juce::MidiMessage::getMidiNoteName (n, true, true, 3) + " " + (cents >= 0 ? "+" : "") + juce::String (cents) + " c";
            s = frenchValue (s);
        }
        else
            s = proc.trackingOn() ? U ("—") : juce::String();
        if (s != text) { text = s; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (theme.accent);
        g.setFont (font (Face::mono, 11.0f));
        g.drawText (text, getLocalBounds(), juce::Justification::centredRight, false);
    }

private:
    const RandSynthProcessor& proc;
    Theme theme;
    juce::String text;
};

// ---------------------------------------------------------------- COURBE du LFO : 3 s de passé
class LfoScreen final : public Screen
{
public:
    LfoScreen (const RandSynthProcessor& p, juce::RangedAudioParameter* onParam) : proc (p), on (onParam) {}
    void tick() override
    {
        proc.lfoScope().copyLatest (buf.data(), kMax);
        repaint();
    }
    void drawContent (juce::Graphics& g, juce::Rectangle<float> b) override
    {
        // grille : 8 divisions verticales, ligne médiane
        for (int i = 1; i < 8; ++i)
        {
            g.setColour (juce::Colours::white.withAlpha (i % 2 == 0 ? 0.09f : 0.04f));
            g.fillRect (b.getX() + b.getWidth() * (float) i / 8.0f, b.getY(), 1.0f, b.getHeight());
        }
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (b.getX(), b.getCentreY(), b.getWidth(), 1.0f);
        g.setColour (col::text3);
        g.setFont (font (Face::barlow600, 11.0f, 0.18f));
        g.drawText (U ("3 S · MAINTENANT →"), b.reduced (10.0f, 6.0f), juce::Justification::topRight, false);
        const bool off = on != nullptr && on->getValue() < 0.5f;
        if (off)
            g.drawText (U ("LFO COUPÉ · AUCUNE MODULATION"), b.reduced (10.0f, 6.0f), juce::Justification::topLeft, false);

        const double sr = proc.currentSampleRate() > 0 ? proc.currentSampleRate() : 48000.0;
        const int n = juce::jlimit (16, kMax, (int) (3.0 * sr / RandSynthProcessor::kLfoDecim));
        const auto area = b.reduced (4.0f, 14.0f);
        juce::Path path;
        for (int i = 0; i < n; ++i)
        {
            const float x = area.getX() + area.getWidth() * (float) i / (float) (n - 1);
            const float y = area.getCentreY() - juce::jlimit (-1.0f, 1.0f, buf[(size_t) (kMax - n + i)]) * area.getHeight() * 0.5f;
            i == 0 ? path.startNewSubPath (x, y) : path.lineTo (x, y);
        }
        // trait plein dans l'accent, léger halo
        g.setColour (theme.accent.withAlpha (off ? 0.05f : 0.18f));
        g.strokePath (path, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (off ? theme.accent.withAlpha (0.3f) : theme.accent);
        g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    static constexpr int kMax = 4096;
    const RandSynthProcessor& proc;
    juce::RangedAudioParameter* on = nullptr;
    std::array<float, kMax> buf {};
};

// ---------------------------------------------------------------- bandes du vocodeur + niveau d'entrée
class VocoderScreen final : public Screen
{
public:
    explicit VocoderScreen (const RandSynthProcessor& p) : proc (p) {}
    void tick() override
    {
        nb = proc.vocoderBands();
        bool ch = nb != shownBands;
        for (int i = 0; i < nb; ++i)
        {
            const float v = proc.vocoderBand (i);
            ch = ch || std::abs (v - lv[(size_t) i]) > 1.0e-4f;
            lv[(size_t) i] = v;
        }
        const float in = proc.modulatorLevel();
        ch = ch || std::abs (in - inLevel) > 1.0e-4f;
        inLevel = in;
        src = proc.vocSourceShown.load (std::memory_order_relaxed);
        vowel = proc.vocVowelShown.load (std::memory_order_relaxed);
        shownBands = nb;
        if (ch) repaint();
    }
    void drawContent (juce::Graphics& g, juce::Rectangle<float> b) override
    {
        juce::String s = RandSynthProcessor::isFxVariant() ? U ("ENTRÉE DE LA PISTE") : U ("ENTRÉE SIDECHAIN");
        if (src == 1)
        {
            static const char* n[] = { "A", "E", "I", "O", "U" };
            const int i = juce::jlimit (0, 3, (int) vowel);
            const float t = vowel - (float) i;
            s = U ("VOYELLES · ") + (t < 0.15f ? n[i] : t > 0.85f ? n[i + 1] : juce::String (n[i]) + "-" + n[i + 1]);
        }
        else if (src == 2)
            s = U ("BRUIT ALÉATOIRE");
        g.setColour (col::text3);
        g.setFont (font (Face::barlow600, 11.0f, 0.18f));
        g.drawText (U ("BANDES · ") + s, b.reduced (10.0f, 6.0f), juce::Justification::topLeft, false);

        auto area = b.reduced (10.0f, 8.0f).withTrimmedTop (16.0f);
        auto meter = area.removeFromRight (10.0f);
        area.removeFromRight (10.0f);
        const float lin = juce::jlimit (0.0f, 1.0f, inLevel);
        const float db = lin > 0 ? 20.0f * std::log10 (lin) : -100.0f;
        const float fill = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (meter, 3.0f);
        g.setColour (theme.accent);
        g.fillRoundedRectangle (meter.withTrimmedTop (meter.getHeight() * (1.0f - fill)), 3.0f);

        const int n = juce::jmax (1, nb);
        const float w = area.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float e = lv[(size_t) i];
            const float d = e > 0 ? 20.0f * std::log10 (e) : -100.0f;
            const float h = juce::jlimit (0.0f, 1.0f, (d + 70.0f) / 60.0f) * area.getHeight();
            const auto col = juce::Rectangle<float> (area.getX() + (float) i * w + 1.0f, area.getY(), w - 2.0f, area.getHeight());
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.fillRect (col);
            g.setColour (theme.accent);
            g.fillRect (col.withTrimmedTop (col.getHeight() - h));
        }
    }

private:
    const RandSynthProcessor& proc;
    std::array<float, rnd::RandVocoder::kMaxBands> lv {};
    int nb = 16, shownBands = -1, src = 0;
    float inLevel = 0.0f, vowel = 0.0f;
};
} // namespace

// ================================================================= contenu (repère 1000 × 700)
class RandSynthEditor::Content final : public Chassis
{
public:
    explicit Content (RandSynthProcessor& p) : Chassis (Plugin::randSynth), proc (p)
    {
        auto P = [&p] (const juce::String& pid) { return dynamic_cast<juce::RangedAudioParameter*> (p.apvts.getParameter (pid)); };
        const int L = kMargin, LW = kW - 2 * kMargin - kGutter - kRightW;   // 16, 596
        const int R = kW - kMargin - kRightW, RW = kRightW;                 // 624, 360
        const int Y0 = kMargin + kHeaderH + kGutter;                        // 92
        const int barY = kH - kMargin - 28;                                 // 656
        const int Yend = barY - kGutter;                                    // 644
        const int K62 = Knob::heightFor (62), K52 = Knob::heightFor (52), K40 = Knob::heightFor (40);

        auto knob = [&] (int pg, int d, bool bip, juce::RangedAudioParameter* prm, const Lbl& label, juce::Rectangle<int> r) -> Knob&
        {
            auto& k = add (pg, std::make_unique<Knob> (d, bip, label.str), r);
            k.bind (prm);
            return k;
        };
        auto toggle = [&] (int pg, Toggle::Size sz, const Lbl& up, const Lbl& down, Toggle::Layout lay,
                           juce::RangedAudioParameter* prm, juce::Rectangle<int> r, bool upIsOne = true) -> Toggle&
        {
            auto& t = add (pg, std::make_unique<Toggle> (sz, up.str, down.str, lay), r);
            t.setUpIsOne (upIsOne);
            t.bind (prm);
            return t;
        };
        auto seg = [&] (int pg, juce::StringArray labels, juce::RangedAudioParameter* prm, juce::Rectangle<int> r,
                        juce::Array<int> off = {}) -> Segmented&
        {
            auto& s = add (pg, std::make_unique<Segmented> (labels, off), r);
            s.bind (prm);
            return s;
        };
        auto row = [] (int x, int y, int w, int h) { return juce::Rectangle<int> (x, y, w, h); };

        // ---------------- en-tête
        header = &add (-1, std::make_unique<Header> (P (id::seed), P (id::seedlock), nullptr), { kMargin, kMargin, kW - 2 * kMargin, kHeaderH });
        header->onReset = [this, P]
        {
            // nouvelle graine (formule de la maquette) : relance le moteur, le fond se redessine au prochain tick
            if (auto* s = P (id::seed))
            {
                const int cur = juce::roundToInt (s->convertFrom0to1 (s->getValue()));
                const int nxt = (cur * 7919 + 1013) % 10000;
                s->beginChangeGesture();
                s->setValueNotifyingHost (s->convertTo0to1 ((float) nxt));
                s->endChangeGesture();
            }
        };

        // ================= page 0 : SYNTHÉ (maquette)
        {
            // MOTEUR
            const int y = Y0, h = 314;
            addPanel (0, { L, y, LW, h }, U ("MOTEUR"), 84);
            toggle (0, Toggle::Size::compact, "CLEAN", "DIRTY", Toggle::Layout::right, P (id::clean), { L + LW - 14 - 74, y + 4, 74, 50 })
                .setTooltip (U ("Dirty/Clean : 0 % ou 100 % (réglage fin sur le potard DIRTY/CLEAN de VOIX)"));
            const auto r1 = row (L + 14, y + 38, LW - 28, K62);
            const char* l1[] = { "PÉR. MIN", "PÉR. MAX", "DISPERSION", "AMP MIN", "AMP MAX", "DISTRIB." };
            const char* p1[] = { id::durlo, id::durhi, id::spread, id::amplo, id::amphi, id::durdist };
            for (int i = 0; i < 6; ++i)
                knob (0, 62, false, P (p1[i]), l1[i], cell (r1, 6, i));
            const int y2 = y + 38 + K62 + 6;
            addSubTitle (0, { L + 14, y2, 300, 14 }, U ("POIDS DES FORMES"));
            const char* lf[] = { "SINUS", "TRI", "RAMPE ↗", "RAMPE ↘", "CARRÉ", "SILENCE" };
            const char* pf[] = { id::wsin, id::wtri, id::wsaw, id::wramp, id::wsqr, id::wsil };
            for (int i = 0; i < 6; ++i)
            {
                auto& f = add (0, std::make_unique<Fader> (U (lf[i]), kShapeIcons[i]), cell (row (L + 14, y2 + 18, 318, Fader::heightFor (true)), 6, i));
                f.bind (P (pf[i]));
                // LED : allumée quand une voix vient de tirer cette forme (s'éteint en ~0,2 s)
                f.setLedSource ([this, i] { return shapeLed[(size_t) i]; });
            }
            addVRule (0, { L + 14 + 324, y2 + 4, 1, 150 });
            const int gx = L + 14 + 334;
            knob (0, 40, false, P (id::smoo), "LISSAGE", { gx, y2, 76, K40 });
            knob (0, 40, false, P (id::pull), "RAPPEL", { gx + 76, y2, 76, K40 });
            knob (0, 40, false, P (id::startmode), U ("DÉPART"), { gx, y2 + K40, 76, K40 }).setTooltip (U ("Départ : décalé / phase"));
            knob (0, 40, false, nullptr, "GLISSE", { gx + 76, y2 + K40, 76, K40 })
                .setTooltip (U ("Pas de glissement entre événements dans le moteur (voir GLISSE du suivi guitare)"));
            toggle (0, Toggle::Size::compact, "HARM.", "", Toggle::Layout::right, P (id::harm), { gx + 154, y2 + 12, 96, 50 });
            toggle (0, Toggle::Size::compact, U ("ENTIÈRES"), "", Toggle::Layout::right, P (id::intper), { gx + 154, y2 + K40 + 12, 96, 50 })
                .setTooltip (U ("Périodes entières"));
        }
        {
            // LFO INTERNE (le moteur a un LFO et trois slots de modulation)
            const int y = Y0 + 314 + kGutter, h = Yend - y;
            addPanel (0, { L, y, LW, h }, U ("LFO INTERNE"), 74);
            toggle (0, Toggle::Size::compact, "ON", "", Toggle::Layout::right, P (id::lfoOn), { L + LW - 14 - 60, y + 4, 60, 50 })
                .setTooltip (U ("LFO : marche / arrêt. Coupé, les slots n'agissent plus (leurs réglages sont gardés)"));
            const auto r1 = row (L + 14, y + 38, 304, K40);
            knob (0, 40, false, P (id::lfoDurlo), U ("DURÉE MIN"), cell (r1, 4, 0));
            knob (0, 40, false, P (id::lfoDurhi), U ("DURÉE MAX"), cell (r1, 4, 1));
            knob (0, 40, false, P (id::lfoSmoo), "LISSAGE", cell (r1, 4, 2));
            knob (0, 40, false, P (id::lfoSeed), "GRAINE", cell (r1, 4, 3));
            toggle (0, Toggle::Size::compact, "GLOBAL", "PAR VOIX", Toggle::Layout::right, P (id::lfoMode), { L + 14 + 320, y + 48, 90, 50 }, false);
            toggle (0, Toggle::Size::compact, "SYNC", "", Toggle::Layout::right, P (id::lfoSync), { L + 14 + 420, y + 48, 70, 50 });
            const int ys = y + 38 + K40 + 6;
            for (int i = 0; i < 3; ++i)
            {
                const int gx = L + 14 + i * 190;
                addSubTitle (0, { gx, ys + 6, 88, 12 }, "SLOT " + juce::String (i + 1));
                add (0, std::make_unique<Choice> (P (id::modTarget (i))), { gx, ys + 24, 88, 24 });
                knob (0, 40, true, P (id::modDepth (i)), "PROF.", { gx + 90, ys, 48, K40 });
                knob (0, 40, false, P (id::modOffset (i)), "OFFSET", { gx + 138, ys, 48, K40 });
            }
        }
        {
            // VOIX
            const int y = Y0, h = 326;
            addPanel (0, { R, y, RW, h }, "VOIX", 76);
            voices = &add (0, std::make_unique<VoiceLeds> (proc), { R + RW - 14 - 64, y + 12, 64, 18 });
            const auto r1 = row (R + 14, y + 38, RW - 28, K62);
            knob (0, 62, false, P (id::atk), "ATTAQUE", cell (r1, 4, 0));
            knob (0, 62, false, P (id::rel), "RELEASE", cell (r1, 4, 1));
            knob (0, 62, false, P (id::width), "LARGEUR", cell (r1, 4, 2));
            knob (0, 62, false, P (id::vol), "VOLUME", cell (r1, 4, 3));
            const int y2 = y + 38 + K62 + 4;
            toggle (0, Toggle::Size::normal, "DRONE", "", Toggle::Layout::below, P (id::drone), { R + 14, y2, 62, 92 })
                .setTooltip (U ("Drone : le synthé joue sans MIDI"));
            const auto r2 = row (R + 14 + 64, y2, RW - 28 - 64, K52);
            knob (0, 52, false, P (id::dvoices), "VOIX", cell (r2, 4, 0));
            knob (0, 52, false, P (id::dpitch), "HAUTEUR", cell (r2, 4, 1));
            knob (0, 52, false, P (id::detune), U ("DÉSACC."), cell (r2, 4, 2));
            knob (0, 52, false, nullptr, "SPREAD", cell (r2, 4, 3))
                .setTooltip (U ("Pas de réglage dédié : la dispersion des hauteurs est DISPERSION (MOTEUR)"));
            const int y3 = y2 + K52 + 4;
            knob (0, 40, false, P (id::clean), "DIRTY/CLEAN", { R + 14, y3, 80, K40 });
            knob (0, 40, false, P (id::hpf), "COUPE-BAS", { R + 14 + 80, y3, 80, K40 });
            addSubTitle (0, { R + 14 + 176, y3 + 4, 140, 12 }, U ("SURÉCH."));
            toggle (0, Toggle::Size::compact, "X2", "X1", Toggle::Layout::right, P (id::oversample), { R + 14 + 176, y3 + 20, 70, 50 });
            knob (0, 40, false, P (id::seed), "GRAINE", { R + RW - 14 - 70, y3, 70, K40 });
        }
        {
            // SUIVI GUITARE
            const int y = Y0 + 326 + kGutter, h = Yend - y;
            addPanel (0, { R, y, RW, h }, "SUIVI GUITARE", 196);
            readout = &add (0, std::make_unique<TrackReadout> (proc), { R + RW - 14 - 190, y + 12, 112, 18 });
            toggle (0, Toggle::Size::compact, "SUIVI", "", Toggle::Layout::right, P (id::trkOn), { R + RW - 14 - 72, y + 4, 72, 50 });
            const auto r1 = row (R + 14, y + 38, RW - 28, K40);
            knob (0, 40, false, P (id::trkSens), "SENSIB.", cell (r1, 5, 0));
            knob (0, 40, false, P (id::trkConf), "CONFIANCE", cell (r1, 5, 1));
            knob (0, 40, false, P (id::trkGlide), "GLISSE", cell (r1, 5, 2));
            knob (0, 40, true, P (id::trkOct), "OCTAVE", cell (r1, 5, 3));
            knob (0, 40, false, P (id::vocDry), "DRY/WET", cell (r1, 5, 4))
                .setTooltip (RandSynthProcessor::isFxVariant() ? U ("Guitare (dry) : niveau de la guitare non traitée")
                                                               : U ("Sidechain (dry) : niveau du sidechain non traité"));
            const int y2 = y + 38 + K40 + 4;
            addSubTitle (0, { R + 14, y2 + 6, 170, 12 }, "QUANTIF.");
            seg (0, { "OFF", "DEMI-TON", "GAMME" }, P (id::trkQuant), { R + 14, y2 + 24, 170, 24 }, { 2 })
                .setTooltip (U ("GAMME : pas de quantification sur une gamme dans le moteur (grisé)"));
            toggle (0, Toggle::Size::compact, "GLISSE", "REJOUE", Toggle::Layout::right, P (id::trkLegato), { R + 14 + 182, y2 + 10, 82, 50 })
                .setTooltip (U ("Legato : glisse ou rejoue"));
            knob (0, 40, true, P (id::trkTransp), "TRANSPO", { R + RW - 14 - 64, y2, 64, K40 });
        }

        // ================= page 1 : LFO
        {
            const int y = Y0, h = 226;
            addPanel (1, { L, y, LW, h }, "COURBE", 74);
            toggle (1, Toggle::Size::compact, "ON", "", Toggle::Layout::right, P (id::lfoOn), { L + LW - 14 - 60, y + 4, 60, 50 })
                .setTooltip (U ("LFO : marche / arrêt. Coupé, les slots n'agissent plus (leurs réglages sont gardés)"));
            lfoScreen = &add (1, std::make_unique<LfoScreen> (proc, P (id::lfoOn)), { L + 14, y + 38, LW - 28, 176 });
        }
        {
            const int y = Y0 + 226 + kGutter, h = Yend - y;
            addPanel (1, { L, y, LW, h }, "FORME", 206);
            toggle (1, Toggle::Size::compact, "HZ", "CYCLES", Toggle::Layout::right, P (id::lfoFrqmode), { L + LW - 14 - 200, y + 4, 84, 50 }, false);
            toggle (1, Toggle::Size::compact, U ("DÉCALAGE"), "PHASE", Toggle::Layout::right, P (id::lfoStartmode), { L + LW - 14 - 104, y + 4, 104, 50 }, false);
            const auto r1 = row (L + 14, y + 38, LW - 28, K62);
            freqLo = &knob (1, 62, false, nullptr, U ("FRÉQ. MIN"), cell (r1, 6, 0));
            freqHi = &knob (1, 62, false, nullptr, U ("FRÉQ. MAX"), cell (r1, 6, 1));
            knob (1, 62, false, P (id::lfoAmplo), "AMP MIN", cell (r1, 6, 2));
            knob (1, 62, false, P (id::lfoAmphi), "AMP MAX", cell (r1, 6, 3));
            knob (1, 62, false, P (id::lfoSmoo), "LISSAGE", cell (r1, 6, 4));
            knob (1, 62, false, P (id::lfoPull), "RAPPEL", cell (r1, 6, 5));
            const int y2 = y + 38 + K62 + 6;
            addSubTitle (1, { L + 14, y2, 420, 14 }, U ("POIDS DES FORMES"));
            const char* lf[] = { "SINUS", "TRI", "RAMPE ↗", "RAMPE ↘", "CARRÉ", "SILENCE" };
            const char* pf[] = { id::lfoWsin, id::lfoWtri, id::lfoWsaw, id::lfoWramp, id::lfoWsqr, id::lfoWsil };
            for (int i = 0; i < 6; ++i)
            {
                auto& f = add (1, std::make_unique<Fader> (U (lf[i]), kShapeIcons[i]), cell (row (L + 14, y2 + 18, 420, Fader::heightFor (true)), 6, i));
                f.bind (P (pf[i]));
                // LED : forme de l'événement en cours du LFO (éteinte si le LFO est coupé)
                f.setLedSource ([this, i] { return lfoShapeLed[(size_t) i]; });
            }
            addVRule (1, { L + 14 + 432, y2 + 4, 1, 150 });
            addSubTitle (1, { L + 14 + 446, y2, 122, 14 }, "GRAINE LFO");
            knob (1, 40, false, P (id::lfoSeed), "VALEUR", { L + 14 + 446, y2 + 18, 60, K40 });
            toggle (1, Toggle::Size::compact, "FIXE", "", Toggle::Layout::right, P (id::lfoSeedlock), { L + 14 + 504, y2 + 26, 72, 50 });
            toggle (1, Toggle::Size::compact, "RESET", "", Toggle::Layout::right, P (id::lfoReset), { L + 14 + 446, y2 + 18 + K40 + 4, 80, 50 })
                .setTooltip (U ("Reset du LFO : tant qu'il est levé, le LFO repart de sa graine"));
        }
        {
            const int y = Y0, h = 192;
            addPanel (1, { R, y, RW, h }, "TEMPS", 84);
            toggle (1, Toggle::Size::compact, "SYNC", "", Toggle::Layout::right, P (id::lfoSync), { R + RW - 14 - 72, y + 4, 72, 50 });
            const auto r1 = row (R + 14, y + 38, RW - 28, K62);
            knob (1, 62, false, P (id::lfoDurlo), U ("DURÉE MIN"), cell (r1, 4, 0));
            knob (1, 62, false, P (id::lfoDurhi), U ("DURÉE MAX"), cell (r1, 4, 1));
            knob (1, 62, false, P (id::lfoDurdist), "DISTRIB.", cell (r1, 4, 2));
            knob (1, 62, false, nullptr, "AVANCE", cell (r1, 4, 3)).setTooltip (U ("Le LFO interne n'a pas de tampon d'avance"));
            const int y2 = y + 38 + K62 + 2;
            seg (1, { "1/32", "1/16", "1/8", "1/4", "1/2", "1 MES." }, P (id::lfoGrid), { R + 14, y2, RW - 28, 24 })
                .setTooltip (U ("Grille (avec SYNC)"));
        }
        {
            const int y = Y0 + 192 + kGutter, h = Yend - y;
            addPanel (1, { R, y, RW, h }, "SORTIES", 100);
            toggle (1, Toggle::Size::compact, "GLOBAL", "PAR VOIX", Toggle::Layout::right, P (id::lfoMode), { R + RW - 14 - 92, y + 4, 92, 50 }, false);
            for (int i = 0; i < 3; ++i)
            {
                const int yy = y + 38 + i * (K40 + 4);
                add (1, std::make_unique<InfoText> (juce::String (i + 1)), { R + 14, yy + 18, 16, 20 });
                add (1, std::make_unique<Choice> (P (id::modTarget (i))), { R + 30, yy + 14, 118, 24 });
                auto& map = add (1, std::make_unique<ActionButton> ("MAP", false), { R + 30, yy + 44, 46, 20 });
                map.setEnabled (false);
                map.setTooltip (U ("MAP (Max for Live) : sans objet dans le plugin, les cibles sont internes"));
                const auto rk = row (R + 152, yy, RW - 14 - 152, K40);
                knob (1, 40, true, P (id::modDepth (i)), "PROF.", cell (rk, 4, 0));
                knob (1, 40, false, P (id::modOffset (i)), "OFFSET", cell (rk, 4, 1));
                knob (1, 40, false, nullptr, "MIN", cell (rk, 4, 2));
                knob (1, 40, false, nullptr, "MAX", cell (rk, 4, 3));
            }
        }

        // ================= page 2 : VOCODEUR
        {
            const int y = Y0, h = 226;
            addPanel (2, { L, y, LW, h }, "VOCODEUR", 206);
            toggle (2, Toggle::Size::compact, "ON", "", Toggle::Layout::right, P (id::vocOn), { L + LW - 14 - 200, y + 4, 60, 50 });
            toggle (2, Toggle::Size::compact, "NIVEAU AUTO", "", Toggle::Layout::right, P (id::vocAuto), { L + LW - 14 - 128, y + 4, 128, 50 });
            vocScreen = &add (2, std::make_unique<VocoderScreen> (proc), { L + 14, y + 38, LW - 28, 176 });
        }
        {
            const int y = Y0 + 226 + kGutter, h = Yend - y;
            addPanel (2, { L, y, LW, h }, "BANC DE FILTRES", 196);
            seg (2, { "8", "16", "24", "32" }, P (id::vocBands), { L + LW - 14 - 186, y + 10, 186, 22 }).setTooltip ("Bandes");
            const auto r1 = row (L + 14, y + 38, LW - 28, K62);
            knob (2, 62, false, P (id::vocFmin), U ("FRÉQ. MIN"), cell (r1, 6, 0));
            knob (2, 62, false, P (id::vocFmax), U ("FRÉQ. MAX"), cell (r1, 6, 1));
            knob (2, 62, false, P (id::vocWidth), "LARGEUR", cell (r1, 6, 2));
            knob (2, 62, false, P (id::vocAttack), "ATTAQUE", cell (r1, 6, 3));
            knob (2, 62, false, P (id::vocRelease), "RELEASE", cell (r1, 6, 4));
            knob (2, 62, true, P (id::vocFormant), "FORMANTS", cell (r1, 6, 5));
            const auto r2 = row (L + 14, y + 38 + K62 + 8, LW - 28, K52);
            knob (2, 52, false, P (id::vocFlatten), "APLATISS.", cell (r2, 5, 0));
            knob (2, 52, false, P (id::vocSib), "SIBILANCES", cell (r2, 5, 1));
            knob (2, 52, false, P (id::vocMix), "MIX", cell (r2, 5, 2));
            knob (2, 52, true, P (id::vocGain), "GAIN", cell (r2, 5, 3));
            knob (2, 52, false, P (id::vocDry), RandSynthProcessor::isFxVariant() ? "GUITARE" : "SIDECHAIN", cell (r2, 5, 4));
        }
        {
            const int y = Y0, h = 360;
            addPanel (2, { R, y, RW, h }, "PILOTAGE");
            seg (2, { "GUITARE", "VOYELLES", "BRUIT" }, P (id::vocSource), { R + 14, y + 40, RW - 28, 24 }).setTooltip (U ("Source des enveloppes"));
            addSubTitle (2, { R + 14, y + 74, RW - 28, 12 }, "VOYELLES");
            const auto r1 = row (R + 14, y + 90, RW - 28, K52);
            knob (2, 52, false, P (id::vocVowel), "VOYELLE", cell (r1, 3, 0));
            knob (2, 52, false, P (id::vocVowelRate), "VITESSE", cell (r1, 3, 1));
            knob (2, 52, false, P (id::vocVowelDepth), "PROF.", cell (r1, 3, 2));
            seg (2, { "SINUS", "TRIANGLE", U ("ALÉA") }, P (id::vocVowelShape), { R + 14, y + 90 + K52 + 2, RW - 28, 24 })
                .setTooltip (U ("Forme du balayage des voyelles"));
            const int y2 = y + 90 + K52 + 36;
            addSubTitle (2, { R + 14, y2, RW - 28, 12 }, "BRUIT");
            const auto r2 = row (R + 14, y2 + 16, RW - 28, K52);
            knob (2, 52, false, P (id::vocNoiseRate), "VITESSE", cell (r2, 3, 0));
            knob (2, 52, false, P (id::vocNoiseDensity), U ("DENSITÉ"), cell (r2, 3, 1));
        }
        {
            const int y = Y0 + 360 + kGutter, h = Yend - y;
            addPanel (2, { R, y, RW, h }, "ROUTAGE");
            add (2, std::make_unique<InfoText> (U (routingHelp())), { R + 14, y + 38, RW - 28, h - 48 });
        }

        // ================= barre du bas : pages, presets, apparence
        // pages : onglets en haut à gauche (dans l'en-tête)
        setupTabs (*header, juce::StringArray { U ("SYNTHÉ"), "LFO", "VOCODEUR" });
        presets = &add (-1, std::make_unique<PresetBar> (p.presets, *this), { kMargin, barY, 380, 28 });
        look = &add (-1, std::make_unique<ModeSwitch> (juce::StringArray { "SOBRE", "PSY" }), { kW - kMargin - 150, barY, 150, 28 });
        addHelpBar (barY, randhelp::synth(), randhelp::synthGeneral (RandSynthProcessor::isFxVariant()));

        // potards ciblés par le LFO : ils affichent la valeur modulée (repère : la valeur réglée)
        setupModulation (P);

        P_lfoOn = P (id::lfoOn);
        P_frqmode = P (id::lfoFrqmode);
        P_frqlo = P (id::lfoFrqlo); P_frqhi = P (id::lfoFrqhi);
        P_cyclo = P (id::lfoCyclo); P_cychi = P (id::lfoCychi);
        updateFreqBinding();
    }

    int engineSeed() const override { return header->seedValue(); }

    void tickScreens() override
    {
        header->tick();
        presets->tick();
        updateShapeLeds();
        if (page == 0) { voices->tick(); readout->tick(); }
        if (page == 1) lfoScreen->tick();
        if (page == 2) vocScreen->tick();
        updateFreqBinding();
    }

    // FRÉQ. MIN / MAX : fréquences en Hz ou en cycles selon le mode
    void updateFreqBinding()
    {
        const bool cycles = P_frqmode != nullptr && P_frqmode->getValue() > 0.5f;
        if (cycles == freqCycles && freqLo->getParam() != nullptr) return;
        freqCycles = cycles;
        freqLo->bind (cycles ? P_cyclo : P_frqlo);
        freqHi->bind (cycles ? P_cychi : P_frqhi);
        freqLo->setLabel (cycles ? "CYCLES MIN" : U ("FRÉQ. MIN"));
        freqHi->setLabel (cycles ? "CYCLES MAX" : U ("FRÉQ. MAX"));
    }

    ModeSwitch* look = nullptr;

    // voyants des formes : allumés au tirage, puis extinction progressive (lisible même pour des événements de quelques ms)
    void updateShapeLeds()
    {
        const uint32_t hits = proc.takeShapeHits();
        const uint32_t lhits = proc.takeLfoShapeHits();
        const bool lfoOn = P_lfoOn == nullptr || P_lfoOn->getValue() > 0.5f;
        for (size_t i = 0; i < 6; ++i)
        {
            shapeLed[i] = (hits >> i) & 1u ? 1.0f : (shapeLed[i] < 0.05f ? 0.0f : shapeLed[i] * 0.6f);
            lfoShapeLed[i] = lfoOn && ((lhits >> i) & 1u) ? 1.0f : (lfoShapeLed[i] < 0.05f ? 0.0f : lfoShapeLed[i] * 0.6f);
        }
    }
    std::array<float, 6> shapeLed {}, lfoShapeLed {};
    juce::RangedAudioParameter* P_lfoOn = nullptr;

    // cible du LFO -> paramètre affiché ; valeur modulée calculée comme dans RandSynth::applyMod (espace de la cible)
    void setupModulation (std::function<juce::RangedAudioParameter* (const juce::String&)> P)
    {
        static const std::pair<int, const char*> targets[] = {
            { rnd::ModPitch, id::dpitch }, { rnd::ModSpread, id::spread }, { rnd::ModDurLo, id::durlo }, { rnd::ModDurHi, id::durhi },
            { rnd::ModAmpLo, id::amplo }, { rnd::ModAmpHi, id::amphi }, { rnd::ModWSin, id::wsin }, { rnd::ModWTri, id::wtri },
            { rnd::ModWSaw, id::wsaw }, { rnd::ModWRamp, id::wramp }, { rnd::ModWSqr, id::wsqr }, { rnd::ModWSil, id::wsil },
            { rnd::ModPull, id::pull }, { rnd::ModSmoo, id::smoo }, { rnd::ModVol, id::vol }, { rnd::ModWidth, id::width },
            { rnd::ModClean, id::clean }, { rnd::ModDetune, id::detune }, { rnd::ModVocFormant, id::vocFormant },
            { rnd::ModTrkOct, id::trkOct } };
        for (int i = 0; i < rnd::ModParams::kSlots; ++i)
        {
            slotTarget[i] = P (id::modTarget (i));
            slotDepth[i] = P (id::modDepth (i));
            slotOffset[i] = P (id::modOffset (i));
        }
        forEachOwned ([&] (juce::Component& c)
        {
            auto* pc = dynamic_cast<ParamControl*> (&c);
            if (pc == nullptr || pc->getParam() == nullptr) return;
            auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (pc->getParam());
            if (w == nullptr) return;
            for (auto& t : targets)
                if (w->paramID == t.second)
                {
                    auto* prm = pc->getParam();
                    const int tgt = t.first;
                    pc->setModulationSource ([this, prm, tgt] { return modulatedNorm (prm, tgt); });
                }
        });
    }
    float modulatedNorm (juce::RangedAudioParameter* prm, int tgt) const
    {
        if (P_lfoOn != nullptr && P_lfoOn->getValue() < 0.5f) return -1.0f;   // LFO coupé
        double acc = 0.0;
        bool has = false;
        for (int i = 0; i < rnd::ModParams::kSlots; ++i)
        {
            if (slotTarget[i] == nullptr || slotDepth[i] == nullptr || slotOffset[i] == nullptr) continue;
            if (juce::roundToInt (slotTarget[i]->convertFrom0to1 (slotTarget[i]->getValue())) != tgt) continue;
            const double depth = slotDepth[i]->convertFrom0to1 (slotDepth[i]->getValue());
            if (std::abs (depth) < 1.0e-9) continue;
            float y = 0.0f;
            proc.lfoScope().copyLatest (&y, 1);
            acc += slotOffset[i]->convertFrom0to1 (slotOffset[i]->getValue()) * 0.01 + depth * 0.01 * 0.5 * (double) y - 0.5;
            has = true;
        }
        if (! has) return -1.0f;
        const auto rg = rnd::modRange (tgt);
        const double base = prm->convertFrom0to1 (prm->getValue());
        const double n = juce::jlimit (0.0, 1.0, rnd::modToNorm (rg, base) + acc);
        double v = rnd::modFromNorm (rg, n);
        if (tgt == rnd::ModTrkOct) v = std::round (v);   // l'octave du suivi est entière
        return prm->convertTo0to1 ((float) v);
    }
    juce::RangedAudioParameter* slotTarget[rnd::ModParams::kSlots] {};
    juce::RangedAudioParameter* slotDepth[rnd::ModParams::kSlots] {};
    juce::RangedAudioParameter* slotOffset[rnd::ModParams::kSlots] {};

private:
    RandSynthProcessor& proc;
    Header* header = nullptr;
    VoiceLeds* voices = nullptr;
    TrackReadout* readout = nullptr;
    LfoScreen* lfoScreen = nullptr;
    VocoderScreen* vocScreen = nullptr;
    PresetBar* presets = nullptr;
    Knob* freqLo = nullptr;
    Knob* freqHi = nullptr;
    juce::RangedAudioParameter *P_frqmode = nullptr, *P_frqlo = nullptr, *P_frqhi = nullptr, *P_cyclo = nullptr, *P_cychi = nullptr;
    bool freqCycles = false;
};

// ================================================================= éditeur
RandSynthEditor::RandSynthEditor (RandSynthProcessor& p)
    : AudioProcessorEditor (&p), proc (p), lnf (makeTheme (Plugin::randSynth, false))
{
    setLookAndFeel (&lnf);
    content = std::make_unique<Content> (p);
    addAndMakeVisible (*content);
    content->setSize (kBaseW, kBaseH);
    content->onPageChosen = [this] (int i) { showPage (i); };
    content->look->onChange = [this] (int i) { setPsy (i == 1); };
    // apparence : réglage de session (propriété de l'état, non automatisable)
    setPsy (p.apvts.state.getProperty ("appearance").toString() == "psy");
    setResizable (true, true);
    setResizeLimits (kBaseW * 3 / 4, kBaseH * 3 / 4, kBaseW * 3 / 2, kBaseH * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) kBaseW / (double) kBaseH);
    setSize (kBaseW, kBaseH);
    startTimerHz (30);   // le seul Timer de l'interface
}

RandSynthEditor::~RandSynthEditor()
{
    stopTimer();
    content = nullptr;
    setLookAndFeel (nullptr);
}

void RandSynthEditor::showPage (int page)
{
    content->setPage (page);
}

void RandSynthEditor::setPsy (bool psy)
{
    proc.apvts.state.setProperty ("appearance", psy ? "psy" : "sobre", nullptr);
    lnf.setTheme (makeTheme (Plugin::randSynth, psy));
    content->setPsy (psy);
    content->look->setIndex (psy ? 1 : 0);
    content->sendLookAndFeelChange();
}

void RandSynthEditor::resized()
{
    const float scale = (float) getWidth() / (float) kBaseW;
    content->setTransform (juce::AffineTransform::scale (scale));
    float display = 1.0f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        display = (float) d->scale;
    content->setPixelScale (scale * display);
}

void RandSynthEditor::timerCallback() { content->tick(); }

juce::Image RandSynthEditor::snapshot (bool psy, float scale)
{
    const bool was = content->isPsy();
    setPsy (psy);
    content->renderNow (scale);
    content->tickScreens();
    auto img = content->createComponentSnapshot (content->getLocalBounds(), true, scale);
    setPsy (was);
    return img;
}
