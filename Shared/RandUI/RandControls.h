// Contrôles de la gamme Rand : potard, fader, interrupteur, sélecteur segmenté, liste, bouton.
// Liaison aux paramètres par juce::ParameterAttachment (la classe sur laquelle reposent SliderAttachment et
// ButtonAttachment) : gestes d'automation corrects, mise à jour sur le fil de messages, aucun accès au fil audio.
// Un contrôle sans paramètre (élément de la maquette qui n'a pas d'équivalent dans le moteur) reste visible,
// grisé, avec « — » comme valeur.
#pragma once

#include "RandLookAndFeel.h"

namespace randui
{
// composant qui suit le thème (accent et filmstrips changent avec l'apparence sobre / psy)
struct Themed
{
    virtual ~Themed() = default;
    virtual void themeChanged (const Theme&) = 0;
};

// ---------------------------------------------------------------- base : liaison à un paramètre
class ParamControl : public juce::Component, public juce::SettableTooltipClient, public Themed
{
public:
    void bind (juce::RangedAudioParameter* p)
    {
        param = p;
        attachment.reset();
        if (p != nullptr)
        {
            attachment = std::make_unique<juce::ParameterAttachment> (*p, [this] (float) { valueChanged(); });
            attachment->sendInitialUpdate();
            setTooltip (p->getName (64));
        }
        setEnabled (p != nullptr);
        repaint();
    }
    juce::RangedAudioParameter* getParam() const noexcept { return param; }
    float norm() const { return param != nullptr ? param->getValue() : 0.0f; }

    // Modulation affichée (LFO interne) : source qui rend la valeur modulée normalisée (0..1), ou < 0 si la
    // cible n'est pas modulée. Le contrôle montre la valeur modulée ; un repère marque la valeur réglée.
    void setModulationSource (std::function<float()> f) { modSource = std::move (f); }
    bool hasModulationSource() const noexcept { return (bool) modSource; }
    // appelé par le Timer de l'éditeur : redessine si la valeur modulée a bougé
    void tickModulation()
    {
        const float m = modSource ? modSource() : -1.0f;
        if (std::abs (m - shownMod) > 0.002f || ((m < 0) != (shownMod < 0))) { shownMod = m; repaint(); }
    }
    bool isModulated() const noexcept { return shownMod >= 0.0f && param != nullptr; }
    float displayNorm() const noexcept { return isModulated() ? shownMod : norm(); }
    void themeChanged (const Theme& t) override { theme = t; reloadImages(); repaint(); }

    juce::String valueText() const
    {
        if (param == nullptr) return juce::String::fromUTF8 ("—");
        return frenchValue (param->getCurrentValueAsText());
    }

protected:
    virtual void valueChanged() { repaint(); }
    virtual void reloadImages() {}

    void begin() { if (attachment) attachment->beginGesture(); }
    void setNorm (float n)
    {
        if (attachment != nullptr && param != nullptr)
            attachment->setValueAsPartOfGesture (param->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n)));
    }
    void end() { if (attachment) attachment->endGesture(); }
    void setNormComplete (float n)
    {
        if (attachment != nullptr && param != nullptr)
            attachment->setValueAsCompleteGesture (param->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n)));
    }
    // pas d'un paramètre discret (choix, entier, booléen), 0 pour un paramètre continu
    float discreteStep() const
    {
        if (param == nullptr) return 0.0f;
        const int n = param->getNumSteps();
        return (n > 1 && n < 200 && param->isDiscrete()) ? 1.0f / (float) (n - 1) : 0.0f;
    }

    Theme theme;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    std::function<float()> modSource;
    float shownMod = -1.0f;
};

// glisser vertical relatif (≈ 150 px pour toute la course, Maj = × 1/8), double-clic = défaut, molette
class DragControl : public ParamControl
{
public:
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (param == nullptr) return;
        lastY = e.position.y;
        acc = norm();
        begin();
        dragging = true;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const float dy = lastY - e.position.y;
        lastY = e.position.y;
        acc = juce::jlimit (0.0f, 1.0f, acc + dy / 150.0f * (e.mods.isShiftDown() ? 0.125f : 1.0f));
        const float st = discreteStep();
        setNorm (st > 0 ? std::round (acc / st) * st : acc);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging) end();
        dragging = false;
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (param != nullptr) setNormComplete (param->getDefaultValue());
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (param == nullptr) return;
        const float st = discreteStep();
        const float d = (std::abs (w.deltaY) > 1.0e-6f ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
        if (std::abs (d) < 1.0e-6f) return;
        const float inc = st > 0 ? st * (d > 0 ? 1.0f : -1.0f) : d * (e.mods.isShiftDown() ? 0.02f : 0.12f);
        setNormComplete (norm() + inc);
    }

private:
    float lastY = 0, acc = 0;
    bool dragging = false;
};

// texte d'étiquette (Barlow 600, capitales) et de valeur (JetBrains Mono, accent) centrés
inline void drawLabelValue (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& label, const juce::String& value,
                            const Theme& t, bool enabled, float labelPx = 12.0f, float spacing = 0.14f)
{
    g.setFont (font (Face::barlow600, labelPx, spacing));
    g.setColour (enabled ? col::text : col::text3);
    g.drawText (label, r.removeFromTop (14.0f).expanded (8.0f, 0), juce::Justification::centred, false);
    g.setFont (font (Face::mono, 11.0f));
    g.setColour (enabled ? t.accent : col::text3);
    g.drawText (value, r.removeFromTop (13.0f).expanded (8.0f, 0), juce::Justification::centred, false);
}

// dessine l'image n° i d'une filmstrip verticale (images carrées ou de hauteur frameH) dans dest
inline void drawFrame (juce::Graphics& g, const juce::Image& strip, int frames, int i, juce::Rectangle<float> dest)
{
    if (! strip.isValid()) return;
    const int fw = strip.getWidth(), fh = strip.getHeight() / frames;
    i = juce::jlimit (0, frames - 1, i);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (strip, juce::roundToInt (dest.getX()), juce::roundToInt (dest.getY()), juce::roundToInt (dest.getWidth()),
                 juce::roundToInt (dest.getHeight()), 0, i * fh, fw, fh);
}

// ---------------------------------------------------------------- LED (image 0 = éteinte, 1 = allumée)
inline void drawLed (juce::Graphics& g, const Theme& t, juce::Point<float> c, bool on)
{
    const auto img = image ("led_" + t.accentFile + "@2x.png");
    drawFrame (g, img, 2, on ? 1 : 0, juce::Rectangle<float> (12, 12).withCentre (c));
}

// ---------------------------------------------------------------- potard
class Knob final : public DragControl
{
public:
    // diamètres de la charte : 76, 62, 52, 40 ; bipolaire : valeurs signées (les LED partent du centre)
    Knob (int diameter, bool bipolar, juce::String labelText) : d (diameter), bip (bipolar), label (std::move (labelText))
    {
        setRepaintsOnMouseActivity (false);
    }
    static int heightFor (int diameter) { return diameter + 40; }
    int frameSize() const { return d + 24; }
    void setLabel (const juce::String& l) { label = l; repaint(); }

    void paint (juce::Graphics& g) override
    {
        const float fs = (float) frameSize();
        const auto fr = juce::Rectangle<float> (((float) getWidth() - fs) * 0.5f, 0, fs, fs);
        {
            juce::Graphics::ScopedSaveState s (g);
            if (! isEnabled()) g.setOpacity (0.35f);
            drawFrame (g, strip, 101, param != nullptr ? juce::roundToInt (displayNorm() * 100.0f) : (bip ? 50 : 0), fr);
        }
        if (isModulated())
        {
            // repère de la valeur réglée : petit triangle sur le bord de la couronne, pointé vers le centre
            const float a = juce::degreesToRadians (-135.0f + 270.0f * norm());
            const auto c = fr.getCentre();
            const float r0 = (float) d * 0.5f + 7.0f;
            juce::Path tri;
            tri.addTriangle (0.0f, -r0 + 1.0f, -3.2f, -r0 - 5.0f, 3.2f, -r0 - 5.0f);
            g.setColour (col::text);
            g.fillPath (tri, juce::AffineTransform::rotation (a).translated (c.x, c.y));
        }
        drawLabelValue (g, juce::Rectangle<float> (0, 12.0f + (float) d + 1.0f, (float) getWidth(), 27.0f), label, valueText(),
                        theme, isEnabled(), d <= 40 ? 11.0f : 12.0f);
    }

private:
    void reloadImages() override
    {
        strip = image ("potard_" + juce::String (d) + "_" + theme.accentFile + (bip ? "_bipolaire" : "") + "@2x.png");
    }
    int d;
    bool bip;
    juce::String label;
    juce::Image strip;
};

// ---------------------------------------------------------------- fader (poids relatifs) avec icône de forme
class Fader final : public DragControl
{
public:
    // icon : tracé dans un repère 26 × 14 (icônes de la maquette)
    Fader (juce::String labelText, juce::String svgPath) : label (std::move (labelText))
    {
        icon = juce::Drawable::parseSVGPath (svgPath);
    }
    static int heightFor (bool withLed = false) { return withLed ? 142 : 140; }
    // LED d'état (0 = éteinte … 1 = allumée), lue à chaque tick ; tickLed() redessine si elle change
    void setLedSource (std::function<float()> f) { ledSource = std::move (f); }
    void tickLed()
    {
        if (! ledSource) return;
        const float v = ledSource();
        if (std::abs (v - shownLed) > 0.02f) { shownLed = v; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto fr = juce::Rectangle<float> (((float) getWidth() - 40.0f) * 0.5f, 0, 40, 100);
        {
            juce::Graphics::ScopedSaveState s (g);
            if (! isEnabled()) g.setOpacity (0.35f);
            drawFrame (g, strip, 101, juce::roundToInt (displayNorm() * 100.0f), fr);
        }
        if (isModulated())
        {
            // repère de la valeur réglée, à gauche du rail (même course que le curseur de la filmstrip)
            const float y = 24.0f + (1.0f - norm()) * 60.0f;   // centre du curseur dans le cadre 40 × 100
            juce::Path tri;
            tri.addTriangle (fr.getX() + 6.0f, y - 3.5f, fr.getX() + 6.0f, y + 3.5f, fr.getX() + 11.0f, y);
            g.setColour (col::text);
            g.fillPath (tri);
        }
        // icône : allumée si le poids n'est pas nul (la lumière indique l'état)
        const bool lit = isEnabled() && norm() > 0.001f;
        // avec LED : icône un peu plus basse et plus plate, LED dessous, étiquette décalée de 2 px (hauteur 142)
        auto ib = ledSource ? juce::Rectangle<float> (((float) getWidth() - 24.0f) * 0.5f, 91.0f, 24.0f, 10.0f)
                            : juce::Rectangle<float> (((float) getWidth() - 26.0f) * 0.5f, 96.0f, 26.0f, 14.0f);
        if (ledSource)
        {
            // LED d'état sous l'icône : allumée quand le moteur a tiré cette forme pour l'événement en cours
            const float lv = juce::jlimit (0.0f, 1.0f, ledSource());
            drawLed (g, theme, { (float) getWidth() * 0.5f, 108.0f }, false);
            if (lv > 0.0f)
            {
                juce::Graphics::ScopedSaveState s (g);
                g.setOpacity (lv);
                drawLed (g, theme, { (float) getWidth() * 0.5f, 108.0f }, true);
            }
        }
        g.setColour (lit ? theme.accent : col::text3);
        g.strokePath (icon, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      icon.getTransformToScaleToFit (ib.reduced (1.0f), false));
        drawLabelValue (g, juce::Rectangle<float> (0, ledSource ? 114.0f : 112.0f, (float) getWidth(), 28.0f), label, valueText(), theme, isEnabled(), 11.0f, 0.06f);
    }

private:
    void reloadImages() override { strip = image ("fader_" + theme.accentFile + "@2x.png"); }
    juce::String label;
    juce::Path icon;
    juce::Image strip;
    std::function<float()> ledSource;
    float shownLed = -1.0f;
};

// ---------------------------------------------------------------- interrupteur à levier
// Lié à un booléen ou à un choix à deux valeurs. « Haut » = valeur 1 (ou l'inverse avec upIsOne = false).
// Deux étiquettes : haute et basse, l'étiquette active en accent. Une étiquette : LED + texte à côté.
class Toggle final : public ParamControl
{
public:
    enum class Size { normal, compact };
    enum class Layout { below, right };   // position des étiquettes
    Toggle (Size s, juce::String upLabel, juce::String downLabel = {}, Layout l = Layout::below)
        : size (s), layout (l), up (std::move (upLabel)), down (std::move (downLabel))
    {
    }
    void setUpIsOne (bool b) { upIsOne = b; repaint(); }

    juce::Rectangle<float> leverRect() const
    {
        const float w = size == Size::normal ? 46.0f : 30.0f, h = size == Size::normal ? 76.0f : 50.0f;
        if (layout == Layout::right)
            return { 0, ((float) getHeight() - h) * 0.5f, w, h };
        const float top = down.isNotEmpty() ? 14.0f : 0.0f;
        return { ((float) getWidth() - w) * 0.5f, top, w, h };
    }
    // largeur conseillée
    int preferredWidth() const
    {
        const float lw = size == Size::normal ? 46.0f : 30.0f;
        const auto f = font (Face::barlow600, size == Size::normal ? 12.0f : 11.0f, 0.14f);
        const float tw = juce::jmax (textWidth (f, up), textWidth (f, down)) + (down.isEmpty() ? 14.0f : 0.0f);
        return (int) std::ceil (layout == Layout::right ? lw + 2.0f + tw : juce::jmax (lw, tw + 4.0f));
    }
    static int heightFor (Size s, bool twoLabels, Layout l)
    {
        const int h = s == Size::normal ? 76 : 50;
        return l == Layout::right ? h : h + (twoLabels ? 28 : 16);
    }

    bool isUp() const { return (norm() > 0.5f) == upIsOne; }

    void paint (juce::Graphics& g) override
    {
        const auto lr = leverRect();
        const bool on = isUp();
        {
            juce::Graphics::ScopedSaveState s (g);
            if (! isEnabled()) g.setOpacity (0.35f);
            drawFrame (g, strip, 2, on ? 1 : 0, lr);
        }
        const auto f = font (Face::barlow600, size == Size::normal ? 12.0f : 11.0f, 0.14f);
        g.setFont (f);
        auto colFor = [&] (bool active) { return ! isEnabled() ? col::text3 : active ? theme.accent : col::text3; };
        if (down.isNotEmpty())
        {
            if (layout == Layout::right)
            {
                auto tr = juce::Rectangle<float> (lr.getRight() + 2.0f, lr.getY() + 4.0f, (float) getWidth() - lr.getRight() - 2.0f, lr.getHeight() - 8.0f);
                g.setColour (colFor (on));
                g.drawText (up, tr.removeFromTop (14.0f), juce::Justification::centredLeft, false);
                g.setColour (colFor (! on));
                g.drawText (down, tr.removeFromBottom (14.0f), juce::Justification::centredLeft, false);
            }
            else
            {
                g.setColour (colFor (on));
                g.drawText (up, juce::Rectangle<float> (0, 0, (float) getWidth(), 13.0f), juce::Justification::centred, false);
                g.setColour (colFor (! on));
                g.drawText (down, juce::Rectangle<float> (0, lr.getBottom() + 1.0f, (float) getWidth(), 13.0f), juce::Justification::centred, false);
            }
        }
        else
        {
            // une étiquette : LED allumée si actif
            const float tw = textWidth (f, up);
            juce::Rectangle<float> tr;
            if (layout == Layout::right)
                tr = { lr.getRight() + 14.0f, lr.getCentreY() - 7.0f, tw + 2.0f, 14.0f };
            else
                tr = { ((float) getWidth() - tw - 12.0f) * 0.5f + 12.0f, lr.getBottom() + 1.0f, tw + 2.0f, 14.0f };
            drawLed (g, theme, { tr.getX() - 7.0f, tr.getCentreY() }, isEnabled() && on);
            g.setColour (isEnabled() ? (on ? col::text : col::text2) : col::text3);
            g.drawText (up, tr, juce::Justification::centredLeft, false);
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (param == nullptr || ! getLocalBounds().contains (e.getPosition())) return;
        setNormComplete (norm() > 0.5f ? 0.0f : 1.0f);
    }

private:
    void reloadImages() override
    {
        strip = image (size == Size::normal ? "interrupteur_normal@2x.png" : "interrupteur_compact@2x.png");
    }
    Size size;
    Layout layout;
    juce::String up, down;
    bool upIsOne = true;
    juce::Image strip;
};

// ---------------------------------------------------------------- sélecteur segmenté (choix à plus de deux valeurs)
class Segmented final : public ParamControl
{
public:
    // labels : un par valeur du choix ; disabled : segments sans valeur dans le moteur (grisés)
    explicit Segmented (juce::StringArray labelsIn, juce::Array<int> disabledIn = {}) : labels (labelsIn), disabled (disabledIn) {}
    int count() const { return labels.size(); }
    int index() const
    {
        if (param == nullptr) return -1;
        const int n = juce::jmax (1, param->getNumSteps() - 1);
        return juce::roundToInt (norm() * (float) n);
    }
    juce::Rectangle<float> segment (int i) const
    {
        const float w = (float) getWidth() / (float) count();
        return { w * (float) i, 0, w, (float) getHeight() };
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const int cur = index();
        g.setColour (col::screen.withAlpha (0.6f));
        g.fillRoundedRectangle (r, 6.0f);
        if (cur >= 0 && cur < count())
        {
            g.setColour (col::segOn);
            g.fillRoundedRectangle (segment (cur).reduced (2.0f), 4.5f);
        }
        g.setColour (col::segEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        for (int i = 1; i < count(); ++i)
            if (i != cur && i != cur + 1)
                g.fillRect (segment (i).getX() - 0.5f, r.getY() + 5.0f, 1.0f, r.getHeight() - 10.0f);
        g.setFont (font (Face::barlow600, 11.5f, 0.12f));
        for (int i = 0; i < count(); ++i)
        {
            const bool off = ! isEnabled() || disabled.contains (i);
            g.setColour (off ? col::text3.withAlpha (0.45f) : i == cur ? theme.accent : col::text3);
            g.drawText (labels[i], segment (i).reduced (2.0f, 0), juce::Justification::centred, false);
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (param == nullptr || ! getLocalBounds().contains (e.getPosition())) return;
        const int i = juce::jlimit (0, count() - 1, (int) (e.position.x / ((float) getWidth() / (float) count())));
        if (disabled.contains (i)) return;
        const int n = juce::jmax (1, param->getNumSteps() - 1);
        setNormComplete ((float) i / (float) n);
    }

private:
    juce::StringArray labels;
    juce::Array<int> disabled;
};

// ---------------------------------------------------------------- liste déroulante liée à un choix
class Choice final : public juce::ComboBox, public Themed
{
public:
    explicit Choice (juce::RangedAudioParameter* p) : param (p)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
        {
            addItemList (c->choices, 1);
            att = std::make_unique<juce::ComboBoxParameterAttachment> (*c, *this);
            setTooltip (c->getName (64));
        }
        else
            setEnabled (false);
    }
    void themeChanged (const Theme&) override { repaint(); }
    juce::RangedAudioParameter* getParam() const noexcept { return param; }

private:
    juce::RangedAudioParameter* param;
    std::unique_ptr<juce::ComboBoxParameterAttachment> att;
};

// ---------------------------------------------------------------- bouton d'action (RESET, MAP...)
class ActionButton final : public juce::Button, public Themed
{
public:
    explicit ActionButton (const juce::String& label, bool filled = true) : juce::Button (label), fill (filled) {}
    void themeChanged (const Theme& t) override { theme = t; repaint(); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        if (fill)
        {
            auto c = theme.reset;
            if (down) c = c.brighter (0.2f); else if (over) c = c.brighter (0.08f);
            // halo de la couleur du bouton (box-shadow 0 0 14px de la maquette)
            for (int i = 3; i >= 1; --i)
            {
                g.setColour (c.withAlpha (0.08f));
                g.fillRoundedRectangle (r.expanded ((float) i * 2.0f), 6.0f + (float) i * 2.0f);
            }
            g.setColour (c);
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.drawHorizontalLine (1, r.getX() + 4.0f, r.getRight() - 4.0f);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.drawRoundedRectangle (r, 6.0f, 1.0f);
            g.setColour (juce::Colours::white);
        }
        else
        {
            g.setColour (down ? col::segOn.brighter (0.1f) : over ? col::segOn.brighter (0.05f) : col::segOn);
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (col::segEdge);
            g.drawRoundedRectangle (r, 6.0f, 1.0f);
            g.setColour (isEnabled() ? col::text : col::text3);
        }
        g.setFont (font (Face::barlow600, 13.0f, 0.18f));
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
    }

private:
    bool fill;
    Theme theme;
};
} // namespace randui
