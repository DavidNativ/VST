#include "FlamencoEditor.h"

namespace id = fparams::id;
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

// icônes des réponses de la segunda (repère 26 × 14) : tercera, sexta, octava, espejo, eco
const char* kAnswerIcons[] = { "M1 9 L9 9 L9 6 L17 6 L17 3 L25 3 M1 12 L9 12 L9 9 L17 9 L17 6 L25 6",
                               "M1 7 L9 7 L9 4 L17 4 L17 1 L25 1 M1 13 L9 13 L9 10 L17 10 L17 7 L25 7",
                               "M1 2 L25 2 M1 12 L25 12 M5 2 L5 12 M21 2 L21 12",
                               "M1 7 L7 2 L13 7 L19 12 L25 7",
                               "M3 2 L3 12 M9 3.5 L9 10.5 M15 5 L15 9 M21 6.2 L21 7.8" };

const char* kAnswerNames[] = { "TERCERA", "SEXTA", "OCTAVA", "ESPEJO", "ECO" };
const char* kJaleo[] = { "¡OLÉ!", "¡ESO!", "¡AGUA!" };

// ---------------------------------------------------------------- horloge du compás
// La roue des temps (12 en haut pour les palos de 12, 1 en haut pour les autres), accents du palo en grands points,
// aiguille qui suit la phase, éclairs des coups de percussion, points des attaques de la guitare, au centre le palo,
// le tempo et l'état du suivi (compás trouvé / à l'écoute), les jaleos et les réponses de la segunda.
class CompasClock final : public Screen
{
public:
    CompasClock (const RandFlamencoProcessor& p, juce::RangedAudioParameter* paloParam, juce::RangedAudioParameter* followParam)
        : proc (p), palo (paloParam), follow (followParam) {}

    void tick() override
    {
        rnd::FlamencoUiEvent tmp[64];
        int n;
        while ((n = proc.events().read (last, tmp, 64)) > 0)
            for (int i = 0; i < n; ++i)
            {
                const auto& e = tmp[i];
                if (e.kind == 0) hitAge[(size_t) juce::jlimit (0, 15, e.beat)] = 0.0f;
                else if (e.kind == 1) { onsets[(size_t) onsetHead++ % onsets.size()] = { e.beat, 0.0f }; }
                else if (e.kind == 4) { word = e.a; wordAge = 0.0f; }
                else if (e.kind == 3) { answer = e.a; answerAge = 0.0f; }
            }
        for (auto& a : hitAge) a += 1.0f / 30.0f;
        for (auto& o : onsets) o.age += 1.0f / 30.0f;
        wordAge += 1.0f / 30.0f;
        answerAge += 1.0f / 30.0f;
        // ne redessine que si quelque chose bouge (aiguille, éclairs, textes)
        bool anim = wordAge < 1.3f || answerAge < 1.6f;
        for (auto a : hitAge) anim = anim || a < 0.4f;
        for (auto& o : onsets) anim = anim || o.age < 2.1f;
        const int sig = proc.beat.load() * 1000 + juce::roundToInt (proc.phase.load() * 200.0f) + (proc.locked.load() ? 7 : 0)
                        + juce::roundToInt (proc.tempo.load()) * 100000 + juce::roundToInt (proc.confidence.load() * 50.0f) * 3;
        if (anim || sig != lastSig) repaint();
        lastSig = sig;
    }

    void drawContent (juce::Graphics& g, juce::Rectangle<float> b) override
    {
        const int pi = palo != nullptr ? juce::roundToInt (palo->convertFrom0to1 (palo->getValue())) : 0;
        const auto& pd = rnd::paloDef (pi);
        const auto c = b.getCentre();
        const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 14.0f;
        const int beatNow = proc.beat.load (std::memory_order_relaxed) % pd.beats;
        const float ph = proc.phase.load (std::memory_order_relaxed);
        const bool locked = proc.locked.load (std::memory_order_relaxed);
        // angle d'un temps du cycle : le compte « 12 » (ou « 1 ») en haut
        auto countOf = [&] (int beat) { return ((pd.firstCount - 1 + beat) % pd.beats) + 1; };
        auto angleOf = [&] (double beat)
        {
            const double cnt = (double) (pd.firstCount - 1) + beat;   // compte - 1, continu
            const double turn = pd.beats == 12 ? (cnt + 1.0) / 12.0 : cnt / (double) pd.beats;
            return (float) (turn * juce::MathConstants<double>::twoPi);
        };
        auto at = [&] (double beat, float r) { const float a = angleOf (beat); return juce::Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a)); };

        // anneaux
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawEllipse (juce::Rectangle<float> (2 * R, 2 * R).withCentre (c), 1.0f);
        g.drawEllipse (juce::Rectangle<float> (1.3f * R, 1.3f * R).withCentre (c), 1.0f);
        // sous-divisions (samba : doubles croches)
        for (int s = 0; s < pd.beats * pd.sub; ++s)
        {
            const auto p0 = at ((double) s / pd.sub, R + 6.0f), p1 = at ((double) s / pd.sub, R + (s % pd.sub ? 9.0f : 12.0f));
            g.setColour (juce::Colours::white.withAlpha (s % pd.sub ? 0.08f : 0.18f));
            g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.0f);
        }
        // attaques de la guitare (points intérieurs, qui s'éteignent)
        for (auto& o : onsets)
            if (o.age < 2.0f)
            {
                const auto p = at (o.beat, R * 0.5f);
                g.setColour (col::text.withAlpha (0.7f * (1.0f - o.age / 2.0f)));
                g.fillEllipse (juce::Rectangle<float> (4, 4).withCentre (p));
            }
        // temps du cycle
        for (int bi = 0; bi < pd.beats; ++bi)
        {
            const bool acc = (proc.accents (pi) >> bi) & 1u;
            const auto p = at (bi, R);
            const float r = acc ? 9.0f : 5.0f;
            const float hit = juce::jmax (0.0f, 1.0f - hitAge[(size_t) bi] / 0.35f);
            if (hit > 0)
            {
                g.setColour (theme.accent.withAlpha (0.35f * hit));
                g.fillEllipse (juce::Rectangle<float> (r * 4.0f, r * 4.0f).withCentre (p));
            }
            const bool cur = bi == beatNow && locked;
            g.setColour (acc ? theme.accent.withAlpha (cur ? 1.0f : 0.75f) : (cur ? col::text : col::text3));
            if (acc || cur) g.fillEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (p));
            else g.drawEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (p), 1.4f);
            // compte
            const auto pl = at (bi, R - 22.0f);
            g.setFont (font (Face::barlow600, acc ? 13.0f : 11.0f, 0.04f));
            g.setColour (acc ? col::text : col::text3);
            g.drawText (juce::String (countOf (bi)), juce::Rectangle<float> (24, 16).withCentre (pl), juce::Justification::centred, false);
        }
        // aiguille
        if (locked)
        {
            const auto tip = at (beatNow + ph, R - 8.0f);
            g.setColour (theme.accent.withAlpha (0.25f));
            g.drawLine (c.x, c.y, tip.x, tip.y, 5.0f);
            g.setColour (theme.accent);
            g.drawLine (c.x, c.y, tip.x, tip.y, 1.6f);
            g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (c));
        }
        // centre : palo, tempo, état
        const auto mid = juce::Rectangle<float> (R * 1.1f, R * 0.9f).withCentre (c);
        g.setColour (col::text);
        g.setFont (font (Face::barlow800, 19.0f, 0.06f));
        static const char* upper[] = { "SOLEÁ", "BULERÍA", "ALEGRÍAS", "SEGUIRIYA", "TANGOS", "RUMBA", "SAMBA", "PARTIDO ALTO" };
        g.drawText (U (upper[juce::jlimit (0, rnd::PaloCount - 1, pi)]), mid.withHeight (22.0f).withY (mid.getY() + 4.0f), juce::Justification::centred, false);
        g.setFont (font (Face::mono, 13.0f));
        g.setColour (theme.accent);
        g.drawText (juce::String (juce::roundToInt (proc.tempo.load())) + " bpm", mid.withHeight (16.0f).withY (mid.getY() + 28.0f), juce::Justification::centred, false);
        const int fm = follow != nullptr ? juce::roundToInt (follow->convertFrom0to1 (follow->getValue())) : 0;
        juce::String status = fm == 2 ? U ("MÉTRONOME") : fm == 1 ? U ("TEMPO DE LIVE") : locked ? U ("COMPÁS TROUVÉ") : U ("À L'ÉCOUTE…");
        g.setFont (font (Face::barlow600, 10.5f, 0.18f));
        g.setColour (locked || fm != 0 ? col::text2 : col::text3);
        g.drawText (status, mid.withHeight (14.0f).withY (mid.getY() + 48.0f), juce::Justification::centred, false);
        if (fm == 0 && ! locked)
        {
            // anneau de confiance
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, R * 0.62f, R * 0.62f, 0.0f, 0.0f, juce::MathConstants<float>::twoPi * juce::jlimit (0.0f, 1.0f, proc.confidence.load()), true);
            g.setColour (theme.accent.withAlpha (0.5f));
            g.strokePath (arc, juce::PathStrokeType (2.0f));
        }
        // jaleo / réponse de la segunda : apparaissent puis s'effacent
        if (wordAge < 1.2f)
        {
            g.setColour (theme.accent.withAlpha (1.0f - wordAge / 1.2f));
            g.setFont (font (Face::barlow800, 22.0f, 0.08f));
            g.drawText (U (kJaleo[juce::jlimit (0, 2, word)]), mid.withHeight (26.0f).withY (mid.getY() + 66.0f), juce::Justification::centred, false);
        }
        else if (answerAge < 1.5f && answer >= 0)
        {
            g.setColour (col::text.withAlpha (1.0f - answerAge / 1.5f));
            g.setFont (font (Face::barlow600, 11.0f, 0.2f));
            g.drawText (U ("SEGUNDA · ") + kAnswerNames[juce::jlimit (0, 4, answer)], mid.withHeight (16.0f).withY (mid.getY() + 70.0f),
                        juce::Justification::centred, false);
        }
    }

private:
    struct On { int beat = 0; float age = 9.0f; };
    const RandFlamencoProcessor& proc;
    juce::RangedAudioParameter *palo, *follow;
    uint32_t last = 0;
    std::array<float, 16> hitAge { 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9 };
    std::array<On, 24> onsets {};
    int onsetHead = 0, word = 0, answer = -1, lastSig = -1;
    float wordAge = 9.0f, answerAge = 9.0f;
};

// ---------------------------------------------------------------- éventail : une baleine par copie, qui s'allume
class FanScreen final : public Screen
{
public:
    FanScreen (const RandFlamencoProcessor& p, juce::RangedAudioParameter* amountParam) : proc (p), amount (amountParam) {}
    void tick() override
    {
        rnd::FlamencoUiEvent tmp[64];
        int n;
        bool ch = false;
        while ((n = proc.events().read (last, tmp, 64)) > 0)
            for (int i = 0; i < n; ++i)
                if (tmp[i].kind == 2) { copies = tmp[i].a; age = 0.0f; ch = true; }
        if (age < 1.0f) { age += 1.0f / 30.0f; ch = true; }
        if (ch) repaint();
    }
    void drawContent (juce::Graphics& g, juce::Rectangle<float> b) override
    {
        const int maxRibs = juce::jmax (1, amount != nullptr ? juce::roundToInt (amount->convertFrom0to1 (amount->getValue()) * 0.12f) : 6);
        const auto c = juce::Point<float> (b.getCentreX(), b.getBottom() - 6.0f);
        const float R = juce::jmin (b.getHeight() - 12.0f, b.getWidth() * 0.5f - 10.0f);
        const float a0 = -juce::MathConstants<float>::pi * 0.85f, span = juce::MathConstants<float>::pi * 0.7f;
        // toile de l'éventail (s'ouvre avec le nombre de copies)
        juce::Path leaf;
        leaf.startNewSubPath (c);
        const float open = (float) maxRibs / 12.0f;
        for (int i = 0; i <= 24; ++i)
        {
            const float a = a0 + span * (0.5f - 0.5f * open) + span * open * (float) i / 24.0f;
            const float rr = R * (0.97f + 0.03f * std::cos ((float) i * 3.14159f));
            leaf.lineTo (c.x + rr * std::cos (a), c.y + rr * std::sin (a));
        }
        leaf.closeSubPath();
        g.setColour (theme.accent.withAlpha (0.08f + 0.18f * juce::jmax (0.0f, 1.0f - age)));
        g.fillPath (leaf);
        for (int k = 0; k <= maxRibs; ++k)
        {
            const float a = a0 + span * (0.5f - 0.5f * open) + span * open * (float) k / (float) juce::jmax (1, maxRibs);
            // la baleine k s'allume quand sa copie part (l'ordre suit l'ouverture de l'éventail)
            const float lit = (k <= copies) ? juce::jmax (0.0f, 1.0f - age * 2.5f + (float) k * 0.04f) : 0.0f;
            g.setColour (lit > 0 ? theme.accent.withAlpha (0.35f + 0.65f * lit) : col::text3.withAlpha (0.5f));
            g.drawLine (c.x, c.y, c.x + R * std::cos (a), c.y + R * std::sin (a), lit > 0 ? 1.8f : 1.0f);
        }
        g.setColour (col::text3);
        g.setFont (font (Face::barlow600, 10.0f, 0.18f));
        g.drawText (U ("ABANICO"), b.reduced (8.0f, 4.0f), juce::Justification::topLeft, false);
    }

private:
    const RandFlamencoProcessor& proc;
    juce::RangedAudioParameter* amount;
    uint32_t last = 0;
    int copies = 0;
    float age = 9.0f;
};
// ---------------------------------------------------------------- éditeur de motifs (onglet MOTIFS)
// Une colonne par pas du cycle (croches, doubles croches en samba), une ligne d'ACCENTS (un bloc par temps) et une
// ligne par instrument. Clic : . -> x -> X -> ? ; clic droit (ou Ctrl) : en arrière ; glisser : peint la même valeur.
// Toute modification passe le palo en PERSO (le motif d'origine est d'abord copié).
class PatternGrid final : public juce::Component, public Themed
{
public:
    PatternGrid (RandFlamencoProcessor& p, juce::RangedAudioParameter* paloParam) : proc (p), palo (paloParam)
    {
        getProperties().set ("helpTitle", U ("MOTIF"));
        getProperties().set ("help", U ("Clic : . → x (faible) → X (fort) → ? (au hasard, selon VARIATION). Clic droit : en arrière. "
                                        "Glisser : peint. Ligne ACCENTS : temps forts (horloge, métronome, suivi du compás)."));
    }
    void themeChanged (const Theme& t) override { theme = t; repaint(); }
    int paloIndex() const { return palo != nullptr ? juce::roundToInt (palo->convertFrom0to1 (palo->getValue())) : 0; }

    struct Row { juce::String label; int inst; };   // inst -1 = accents
    std::vector<Row> rows() const
    {
        if (rnd::paloDef (paloIndex()).samba)
            return { { "ACCENTS", -1 }, { "SURDO", rnd::Surdo }, { "TAMBORIM", rnd::Tamborim }, { U ("GANZÁ"), rnd::Ganza }, { U ("AGOGÔ"), rnd::Agogo } };
        return { { "ACCENTS", -1 }, { "PALMAS CLARAS", rnd::PalmaClara }, { "PALMAS SORDAS", rnd::PalmaSorda },
                 { U ("CAJÓN GRAVE"), rnd::CajonGrave }, { U ("CAJÓN SLAP"), rnd::CajonSlap } };
    }
    static constexpr float kLabelW = 128.0f, kHeadH = 22.0f;
    float rowH() const { return ((float) getHeight() - kHeadH) / 5.0f; }
    float cellW() const { return ((float) getWidth() - kLabelW) / (float) rnd::FlamencoCustom::steps (paloIndex()); }

    void tick()
    {
        const auto& pd = rnd::paloDef (paloIndex());
        const int st = proc.locked.load() ? proc.beat.load() % pd.beats * pd.sub + (int) std::floor (proc.phase.load() * (float) pd.sub) : -1;
        if (st != shownStep || paloIndex() != shownPalo || proc.customOn (paloIndex()) != shownOn) repaint();
        shownStep = st;
        shownPalo = paloIndex();
        shownOn = proc.customOn (shownPalo);
    }

    void paint (juce::Graphics& g) override
    {
        const int pi = paloIndex();
        const auto& pd = rnd::paloDef (pi);
        const int steps = pd.beats * pd.sub;
        const float cw = cellW(), rh = rowH(), x0 = kLabelW;
        const bool perso = proc.customOn (pi);
        const uint32_t acc = proc.accents (pi);
        drawScreenFrame (g, getLocalBounds().toFloat());
        // pas en cours
        if (shownStep >= 0 && shownStep < steps)
        {
            g.setColour (theme.accent.withAlpha (0.13f));
            g.fillRect (x0 + cw * (float) shownStep, 2.0f, cw, (float) getHeight() - 4.0f);
        }
        // numéros des temps (compte du palo : le 12 en tête en bulería)
        for (int b = 0; b < pd.beats; ++b)
        {
            const int count = ((pd.firstCount - 1 + b) % pd.beats) + 1;
            const bool a = (acc >> b) & 1u;
            g.setFont (font (a ? Face::barlow800 : Face::barlow600, a ? 13.0f : 11.5f, 0.04f));
            g.setColour (a ? theme.accent : col::text3);
            g.drawText (juce::String (count), juce::Rectangle<float> (x0 + cw * (float) (b * pd.sub), 3.0f, cw * (float) pd.sub, kHeadH - 4.0f),
                        juce::Justification::centred, false);
        }
        // séparateurs de temps
        for (int b = 0; b <= pd.beats; ++b)
        {
            g.setColour (juce::Colours::white.withAlpha (b == 0 || b == pd.beats ? 0.0f : 0.09f));
            g.fillRect (x0 + cw * (float) (b * pd.sub) - 0.5f, kHeadH, 1.0f, (float) getHeight() - kHeadH - 4.0f);
        }
        const auto rs = rows();
        for (int ri = 0; ri < (int) rs.size(); ++ri)
        {
            const float y = kHeadH + rh * (float) ri;
            g.setFont (font (Face::barlow600, 11.0f, 0.14f));
            g.setColour (ri == 0 ? col::text : col::text2);
            g.drawText (rs[(size_t) ri].label, juce::Rectangle<float> (12.0f, y, kLabelW - 16.0f, rh), juce::Justification::centredLeft, false);
            if (ri == 0)
            {
                for (int b = 0; b < pd.beats; ++b)
                {
                    auto r = juce::Rectangle<float> (x0 + cw * (float) (b * pd.sub), y, cw * (float) pd.sub, rh).reduced (4.0f, rh * 0.22f);
                    if ((acc >> b) & 1u) { g.setColour (theme.accent.withAlpha (perso ? 0.9f : 0.55f)); g.fillRoundedRectangle (r, 4.0f); }
                    else { g.setColour (col::text3.withAlpha (0.5f)); g.drawRoundedRectangle (r, 4.0f, 1.0f); }
                }
                g.setColour (juce::Colours::white.withAlpha (0.07f));
                g.fillRect (12.0f, y + rh - 0.5f, (float) getWidth() - 24.0f, 1.0f);
                continue;
            }
            for (int st = 0; st < steps; ++st)
            {
                const int v = proc.cell (pi, rs[(size_t) ri].inst, st);
                auto r = juce::Rectangle<float> (x0 + cw * (float) st, y, cw, rh).reduced (juce::jmin (5.0f, cw * 0.16f), rh * 0.2f);
                const float a = perso ? 1.0f : 0.55f;
                switch (v)
                {
                    case 2: g.setColour (theme.accent.withAlpha (0.95f * a)); g.fillRoundedRectangle (r, 3.0f); break;
                    case 1: g.setColour (theme.accent.withAlpha (0.38f * a)); g.fillRoundedRectangle (r, 3.0f);
                            g.setColour (theme.accent.withAlpha (0.7f * a)); g.drawRoundedRectangle (r, 3.0f, 1.0f); break;
                    case 3: g.setColour (theme.accent.withAlpha (0.8f * a)); g.drawRoundedRectangle (r, 3.0f, 1.2f);
                            g.setFont (font (Face::barlow800, 12.0f, 0.0f)); g.drawText ("?", r, juce::Justification::centred, false); break;
                    default: g.setColour (col::text3.withAlpha (0.35f)); g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (r.getCentre())); break;
                }
            }
        }
        // état du motif, dans la case vide en haut à gauche (au-dessus des noms de lignes)
        g.setFont (font (Face::barlow600, 10.5f, 0.18f));
        g.setColour (perso ? theme.accent : col::text3);
        g.drawText (perso ? U ("MOTIF PERSO") : U ("MOTIF D'ORIGINE"), juce::Rectangle<float> (12.0f, 3.0f, kLabelW - 14.0f, kHeadH - 4.0f),
                    juce::Justification::centredLeft, false);
    }

    bool hit (juce::Point<float> p, int& row, int& col) const
    {
        const int pi = paloIndex();
        const auto& pd = rnd::paloDef (pi);
        if (p.x < kLabelW || p.y < kHeadH) return false;
        row = juce::jlimit (0, 4, (int) ((p.y - kHeadH) / rowH()));
        col = juce::jlimit (0, pd.beats * pd.sub - 1, (int) ((p.x - kLabelW) / cellW()));
        if (row == 0) col /= pd.sub;   // ligne des accents : un bloc par temps
        return true;
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        int row, col;
        if (! hit (e.position, row, col)) { paintRow = -1; return; }
        const int pi = paloIndex();
        const bool back = e.mods.isPopupMenu() || e.mods.isCtrlDown();
        paintRow = row;
        if (row == 0)
        {
            paintVal = ((proc.accents (pi) >> col) & 1u) ? 0 : 1;
            proc.setAccent (pi, col, paintVal == 1);
        }
        else
        {
            const int inst = rows()[(size_t) row].inst;
            paintVal = (proc.cell (pi, inst, col) + (back ? 3 : 1)) % 4;
            proc.setCell (pi, inst, col, paintVal);
        }
        lastCol = col;
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        int row, col;
        if (paintRow < 0 || ! hit (e.position, row, col) || col == lastCol) return;
        lastCol = col;
        const int pi = paloIndex();
        if (paintRow == 0) proc.setAccent (pi, col, paintVal == 1);
        else proc.setCell (pi, rows()[(size_t) paintRow].inst, col, paintVal);
        repaint();
    }

private:
    RandFlamencoProcessor& proc;
    juce::RangedAudioParameter* palo;
    Theme theme;
    int shownStep = -2, shownPalo = -1, paintRow = -1, paintVal = 0, lastCol = -1;
    bool shownOn = false;
};

// légende des cases
class PatternLegend final : public juce::Component, public Themed
{
public:
    void themeChanged (const Theme& t) override { theme = t; repaint(); }
    void paint (juce::Graphics& g) override
    {
        struct It { int v; const char* t; };
        const It items[] = { { 0, "rien" }, { 1, "x  faible" }, { 2, "X  fort" }, { 3, "?  au hasard (VARIATION)" } };
        float x = 0.0f;
        for (auto& it : items)
        {
            auto r = juce::Rectangle<float> (x, 4.0f, 22.0f, 16.0f);
            switch (it.v)
            {
                case 2: g.setColour (theme.accent); g.fillRoundedRectangle (r, 3.0f); break;
                case 1: g.setColour (theme.accent.withAlpha (0.38f)); g.fillRoundedRectangle (r, 3.0f); g.setColour (theme.accent.withAlpha (0.7f)); g.drawRoundedRectangle (r, 3.0f, 1.0f); break;
                case 3: g.setColour (theme.accent.withAlpha (0.8f)); g.drawRoundedRectangle (r, 3.0f, 1.2f); g.setFont (font (Face::barlow800, 12.0f, 0.0f)); g.drawText ("?", r, juce::Justification::centred, false); break;
                default: g.setColour (col::text3.withAlpha (0.5f)); g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (r.getCentre())); break;
            }
            g.setColour (col::text2);
            g.setFont (font (Face::barlow600, 12.0f, 0.06f));
            const auto txt = U (it.t);
            g.drawText (txt, juce::Rectangle<float> (x + 30.0f, 0.0f, 220.0f, 24.0f), juce::Justification::centredLeft, false);
            x += 30.0f + textWidth (font (Face::barlow600, 12.0f, 0.06f), txt) + 30.0f;
        }
    }

private:
    Theme theme;
};
} // namespace

class RandFlamencoEditor::Content final : public Chassis
{
public:
    explicit Content (RandFlamencoProcessor& pr) : Chassis (Plugin::randFlamenco), proc_ (pr)
    {
        P = [&pr] (const juce::String& pid) { return dynamic_cast<juce::RangedAudioParameter*> (pr.apvts.getParameter (pid)); };
        const int L = kMargin, LW = kW - 2 * kMargin - kGutter - kRightW;
        const int R = kW - kMargin - kRightW, RW = kRightW;
        const int Y0 = kMargin + kHeaderH + kGutter;
        const int barY = kH - kMargin - 28, Yend = barY - kGutter;
        const int K62 = Knob::heightFor (62), K40 = Knob::heightFor (40);

        auto knob = [&] (int d, bool bip, const char* pid, const Lbl& label, juce::Rectangle<int> r) -> Knob&
        {
            auto& k = add (0, std::make_unique<Knob> (d, bip, label.str), r);
            k.bind (P (pid));
            return k;
        };
        auto knob1 = [&] (int d, const char* pid, const Lbl& label, juce::Rectangle<int> r) -> Knob&
        {
            auto& k = add (1, std::make_unique<Knob> (d, false, label.str), r);
            k.bind (P (pid));
            return k;
        };
        auto toggle = [&] (const Lbl& up, const Lbl& down, const char* pid, juce::Rectangle<int> r, bool upIsOne = true) -> Toggle&
        {
            auto& t = add (0, std::make_unique<Toggle> (Toggle::Size::compact, up.str, down.str, Toggle::Layout::right), r);
            t.setUpIsOne (upIsOne);
            t.bind (P (pid));
            return t;
        };
        auto seg = [&] (juce::StringArray labels, const char* pid, juce::Rectangle<int> r) -> Segmented&
        {
            auto& s = add (0, std::make_unique<Segmented> (labels), r);
            s.bind (P (pid));
            return s;
        };
        auto row = [] (int x, int y, int w, int h) { return juce::Rectangle<int> (x, y, w, h); };

        header = &add (-1, std::make_unique<Header> (P (id::seed), P (id::seedlock), nullptr), { kMargin, kMargin, kW - 2 * kMargin, kHeaderH });
        header->onReset = [this] { reseed(); };

        // ---------------- COMPÁS
        const int hC = 300;
        {
            const int y = Y0;
            addPanel (0, { L, y, LW, hC }, U ("COMPÁS"));
            clock = &add (0, std::make_unique<CompasClock> (pr, P (id::palo), P (id::follow)), { L + 14, y + 38, 250, 250 });
            const int x = L + 14 + 262, w = LW - 28 - 262;
            addSubTitle (0, { x, y + 40, w, 12 }, "PALO");
            add (0, std::make_unique<Choice> (P (id::palo)), { x, y + 56, w, 26 });
            addSubTitle (0, { x, y + 92, w, 12 }, U ("SUIVI DU COMPÁS"));
            seg ({ "SEGUIR", "LIVE", "FIJO" }, id::follow, { x, y + 108, w, 24 })
                .setTooltip (U ("SEGUIR : d'après tes attaques · LIVE : tempo de l'hôte · FIJO : métronome flamenco"));
            knob (62, false, id::bpm, "TEMPO", { x, y + 140, 100, K62 }).setTooltip (U ("Tempo du mode FIJO (métronome)"));
            knob (62, false, id::sens, "SENSIB.", { x + 100, y + 140, 100, K62 }).setTooltip (U ("Sensibilité aux attaques (golpes, rasgueados)"));
            auto& uno = add (0, std::make_unique<ActionButton> ("UNO", true), { x + 214, y + 160, w - 214, 40 });
            uno.setTooltip (U ("Le temps en cours devient le premier compté (le 12 en bulería, le 1 ailleurs)"));
            uno.onClick = [this] { pulse (id::uno, unoHold); };
            toggle ("ATTENDRE", "", id::wait, { x + 196, y + 214, w - 196, 50 })
                .setTooltip (U ("SEGUIR : silence tant que le compás n'est pas trouvé"));
        }
        // ---------------- PERCUSIÓN
        {
            const int y = Y0 + hC + kGutter, h = Yend - y;
            addPanel (0, { L, y, LW, h }, U ("PERCUSIÓN"), 330);
            toggle ("ON", "", id::percOn, { L + LW - 14 - 326, y + 4, 56, 50 });
            seg ({ "CONJUNTO", "PALMAS", U ("CAJÓN"), "CLIC" }, id::sound, { L + LW - 14 - 262, y + 10, 262, 22 })
                .setTooltip (U ("CONJUNTO : palmas + cajón (samba : batucada) · CLIC : métronome classique"));
            const auto r1 = row (L + 14, y + 38, LW - 28, K62);
            knob (62, false, id::palmeros, "PALMEROS", cell (r1, 6, 0));
            knob (62, false, id::variation, "VARIATION", cell (r1, 6, 1)).setTooltip (U ("Coups ajoutés ou retirés au hasard"));
            knob (62, false, id::remate, "REMATE", cell (r1, 6, 2)).setTooltip (U ("Chance d'un remate (fin de compás doublée)"));
            knob (62, false, id::humano, "HUMAIN", cell (r1, 6, 3)).setTooltip (U ("Décalages et nuances de jeu"));
            knob (62, false, id::jaleo, "JALEO", cell (r1, 6, 4)).setTooltip (U ("Part des compases terminés par un « ¡olé! », « ¡eso! » ou « ¡agua! »"));
            knob (62, false, id::percLevel, "NIVEAU", cell (r1, 6, 5));
            const auto r2 = row (L + 14, y + 38 + K62 + 2, LW - 28, K40);
            add (0, std::make_unique<InfoText> (U ("Micro dans la caisse : les golpes et les rasgueados guident le suivi. "
                                                     "UNO recale le premier temps à la main.")), cell (r2, 6, 0).withWidth (cell (r2, 6, 0).getWidth() * 3 - 8).reduced (0, 10));
            knob (40, false, id::jaleoLevel, "NIV. JALEO", cell (r2, 6, 3));
            knob (40, false, id::dry, "DIRECT", cell (r2, 6, 4));
            knob (40, false, id::out, "SORTIE", cell (r2, 6, 5));
        }
        // ---------------- ABANICO
        const int hA = 200;
        {
            const int y = Y0;
            addPanel (0, { R, y, RW, hA }, "ABANICO", 168);
            toggle ("ON", "", id::abOn, { R + RW - 14 - 164, y + 4, 56, 50 });
            toggle ("RASGUEADO", "TODO", id::abMode, { R + RW - 14 - 104, y + 4, 104, 50 }, false)
                .setTooltip (U ("Éventail sur les rasgueados seulement, ou sur toutes les attaques"));
            fan = &add (0, std::make_unique<FanScreen> (pr, P (id::abAmount)), { R + 14, y + 56, RW - 28, 60 });
            const auto r1 = row (R + 14, y + 38 + 80, RW - 28, K40);
            knob (40, false, id::abAmount, "COPIES", cell (r1, 6, 0));
            knob (40, false, id::abSpread, "OUVERT.", cell (r1, 6, 1)).setTooltip (U ("Écart entre les copies"));
            knob (40, false, id::abLen, "LONG.", cell (r1, 6, 2));
            knob (40, false, id::abDetune, U ("DÉSACC."), cell (r1, 6, 3));
            knob (40, false, id::abWidth, "LARGEUR", cell (r1, 6, 4));
            knob (40, false, id::abLevel, "NIVEAU", cell (r1, 6, 5));
        }
        // ---------------- SEGUNDA
        {
            const int y = Y0 + hA + kGutter, h = Yend - y;
            addPanel (0, { R, y, RW, h }, "SEGUNDA", 64);
            toggle ("ON", "", id::sgOn, { R + RW - 14 - 60, y + 4, 60, 50 });
            seg ({ "ANDALUZ", "FRIGIO", "MAYOR", "MENOR" }, id::sgScale, { R + 14, y + 38, 236, 24 }).setTooltip (U ("Gamme des réponses"));
            add (0, std::make_unique<Choice> (P (id::sgRoot)), { R + 14 + 242, y + 38, RW - 28 - 242, 24 });
            seg ({ U ("1 COMPÁS"), U ("½ COMPÁS"), "2 COMPASES" }, id::sgDelay, { R + 14, y + 68, RW - 28, 24 })
                .setTooltip (U ("Délai de la réponse"));
            const juce::String names[] = { "TERCERA", "SEXTA", "OCTAVA", "ESPEJO", "ECO" };
            for (int i = 0; i < 5; ++i)
                add (0, std::make_unique<Fader> (names[i], kAnswerIcons[i]), cell (row (R + 14, y + 98, RW - 28, Fader::heightFor()), 5, i))
                    .bind (P (id::sgW[i]));
            const auto r2 = row (R + 14, y + 98 + Fader::heightFor() + 2, RW - 28, K40);
            knob (40, false, id::sgProb, U ("PROBABILITÉ"), cell (r2, 3, 0)).setTooltip (U ("Part des falsetas qui reçoivent une réponse"));
            knob (40, false, id::sgTone, "TIMBRE", cell (r2, 3, 1));
            knob (40, false, id::sgLevel, "NIVEAU", cell (r2, 3, 2));
        }

        presets = &add (-1, std::make_unique<PresetBar> (pr.presets, *this), { kMargin, barY, 380, 28 });
        look = &add (-1, std::make_unique<ModeSwitch> (juce::StringArray { "SOBRE", "PSY" }), { kW - kMargin - 150, barY, 150, 28 });

        // ---------------- page 1 : MOTIFS (motifs rythmiques personnalisables)
        {
            const int y = Y0, W = kW - 2 * kMargin, h = Yend - Y0;
            addPanel (1, { L, y, W, h }, U ("MOTIF RYTHMIQUE DU PALO"));
            addSubTitle (1, { L + 14, y + 40, 170, 12 }, "PALO");
            add (1, std::make_unique<Choice> (P (id::palo)), { L + 14, y + 56, 170, 26 });
            addSubTitle (1, { L + 196, y + 40, 190, 12 }, "MOTIF");
            perso = &add (1, std::make_unique<ModeSwitch> (juce::StringArray { "ORIGINE", "PERSO" }), { L + 196, y + 56, 190, 26 });
            perso->getProperties().set ("helpTitle", "MOTIF");
            perso->getProperties().set ("help", U ("ORIGINE : le motif du palo. PERSO : ton motif (enregistré avec la session et les presets)."));
            perso->onChange = [this, &pr] (int i) { pr.setCustomOn (paloIdx(), i == 1); grid->repaint(); };
            auto& cp = add (1, std::make_unique<ActionButton> (U ("COPIER L'ORIGINE"), false), { L + 398, y + 56, 150, 26 });
            cp.setTooltip (U ("Remplace le motif perso par le motif d'origine du palo"));
            cp.onClick = [this, &pr] { pr.copyFactory (paloIdx()); pr.setCustomOn (paloIdx(), true); grid->repaint(); };
            auto& clr = add (1, std::make_unique<ActionButton> ("TOUT EFFACER", false), { L + 556, y + 56, 120, 26 });
            clr.setTooltip (U ("Motif perso vide : écris-le case par case"));
            clr.onClick = [this, &pr] { pr.clearPattern (paloIdx()); grid->repaint(); };
            addSubTitle (1, { L + 688, y + 40, W - 702, 12 }, "SON");
            add (1, std::make_unique<Segmented> (juce::StringArray { "CONJUNTO", "PALMAS", U ("CAJÓN"), "CLIC" }), { L + 688, y + 56, W - 702, 26 })
                .bind (P (id::sound));
            grid = &add (1, std::make_unique<PatternGrid> (pr, P (id::palo)), { L + 14, y + 96, W - 28, 222 });
            add (1, std::make_unique<PatternLegend>(), { L + 14, y + 330, 560, 24 });
            add (1, std::make_unique<InfoText> (U ("Chaque palo garde son motif. La ligne ACCENTS donne les temps forts au métronome, à l'horloge et "
                                                   "au suivi du compás (SEGUIR). CLIC suit les temps et leurs accents. PALMEROS, VARIATION, REMATE "
                                                   "et HUMAIN s'appliquent aussi au motif perso.")),
                 { L + 14, y + 366, 520, 80 });
            const auto r1 = row (L + 560, y + 360, W - 574, K62);
            knob1 (62, id::palmeros, "PALMEROS", cell (r1, 4, 0));
            knob1 (62, id::variation, "VARIATION", cell (r1, 4, 1));
            knob1 (62, id::remate, "REMATE", cell (r1, 4, 2));
            knob1 (62, id::humano, "HUMAIN", cell (r1, 4, 3));
        }
        setupTabs (*header, juce::StringArray { U ("COMPÁS"), "MOTIFS" });
        addHelpBar (barY, randhelp::flamenco(), randhelp::flamencoGeneral());
    }

    // bouton momentané : paramètre à 1, relâché après 3 ticks (~100 ms)
    void pulse (const char* pid, int& hold)
    {
        if (auto* r = P (pid))
        {
            r->beginChangeGesture();
            r->setValueNotifyingHost (1.0f);
            hold = 3;
        }
    }
    void release (const char* pid, int& hold)
    {
        if (hold > 0 && --hold == 0)
            if (auto* r = P (pid))
            {
                r->setValueNotifyingHost (0.0f);
                r->endChangeGesture();
            }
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
        pulse (id::reset, resetHold);
    }

    int engineSeed() const override { return header->seedValue(); }
    void tickScreens() override
    {
        header->tick();
        presets->tick();
        if (page == 0) { clock->tick(); fan->tick(); }
        if (page == 1)
        {
            grid->tick();
            const int want = proc_.customOn (paloIdx()) ? 1 : 0;
            if (perso->getIndex() != want) perso->setIndex (want);
        }
        release (id::reset, resetHold);
        release (id::uno, unoHold);
    }

    ModeSwitch* look = nullptr;

    int paloIdx() const
    {
        auto* p = P (id::palo);
        return p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : 0;
    }

private:
    RandFlamencoProcessor& proc_;
    PatternGrid* grid = nullptr;
    ModeSwitch* perso = nullptr;
    std::function<juce::RangedAudioParameter* (const juce::String&)> P;
    Header* header = nullptr;
    PresetBar* presets = nullptr;
    CompasClock* clock = nullptr;
    FanScreen* fan = nullptr;
    int resetHold = 0, unoHold = 0;
};

RandFlamencoEditor::RandFlamencoEditor (RandFlamencoProcessor& pr)
    : AudioProcessorEditor (&pr), proc (pr), lnf (makeTheme (Plugin::randFlamenco, false))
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

RandFlamencoEditor::~RandFlamencoEditor()
{
    stopTimer();
    content = nullptr;
    setLookAndFeel (nullptr);
}

void RandFlamencoEditor::showPage (int page) { content->setPage (page); }

void RandFlamencoEditor::setPsy (bool psy)
{
    proc.apvts.state.setProperty ("appearance", psy ? "psy" : "sobre", nullptr);
    lnf.setTheme (makeTheme (Plugin::randFlamenco, psy));
    content->setPsy (psy);
    content->look->setIndex (psy ? 1 : 0);
    content->sendLookAndFeelChange();
}

void RandFlamencoEditor::resized()
{
    const float scale = (float) getWidth() / (float) kBaseW;
    content->setTransform (juce::AffineTransform::scale (scale));
    float display = 1.0f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        display = (float) d->scale;
    content->setPixelScale (scale * display);
}

void RandFlamencoEditor::timerCallback() { content->tick(); }

juce::Image RandFlamencoEditor::snapshot (bool psy, float scale)
{
    const bool was = content->isPsy();
    setPsy (psy);
    content->renderNow (scale);
    content->tickScreens();
    auto img = content->createComponentSnapshot (content->getLocalBounds(), true, scale);
    setPsy (was);
    return img;
}
