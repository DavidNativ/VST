// Châssis commun : repère 1000 × 700, en-tête « affiche », panneaux, écrans, fond génératif calculé hors des fils
// audio et de messages, image composite mise en cache (fond + panneaux + titres) : au repos, rien n'est redessiné
// en dehors des écrans.
#pragma once

#include "RandControls.h"
#include "RandHelp.h"
#include <atomic>
#include <map>
#include <memory>

namespace randui
{
constexpr int kW = 1000, kH = 700, kMargin = 16, kGutter = 12, kRightW = 360;
constexpr int kHeaderH = 64;

// découpe une rangée en n cellules de même largeur
inline juce::Rectangle<int> cell (juce::Rectangle<int> row, int n, int i)
{
    const float w = (float) row.getWidth() / (float) n;
    return { row.getX() + juce::roundToInt (w * (float) i), row.getY(), juce::roundToInt (w), row.getHeight() };
}

// texte d'aide dans un panneau (Barlow, couleur secondaire)
class InfoText final : public juce::Component
{
public:
    explicit InfoText (juce::String t) : text (std::move (t)) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::text2);
        g.setFont (font (Face::barlow600, 13.5f, 0.02f));
        g.drawFittedText (text, getLocalBounds(), juce::Justification::topLeft, 12, 1.0f);
    }

private:
    juce::String text;
};

// ---------------------------------------------------------------- dessin des panneaux et titres
inline void drawPanelBody (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::Path p;
    p.addRoundedRectangle (r, 10.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 30, { 0, 10 }).drawForPath (g, p);
    g.setColour (col::panel);
    g.fillPath (p);
    g.setColour (col::panelEdge);
    g.strokePath (p, juce::PathStrokeType (1.0f));
}

// titre de section : capitales, interlettrage 0,24 em, puis un filet jusqu'à ruleEnd
inline void drawSectionTitle (juce::Graphics& g, juce::Rectangle<float> line, const juce::String& title, float ruleEnd)
{
    const auto f = font (Face::barlow600, 13.0f, 0.24f);
    g.setFont (f);
    g.setColour (col::text);
    const float tw = textWidth (f, title);
    g.drawText (title, line.withWidth (tw + 4.0f), juce::Justification::centredLeft, false);
    const float x0 = line.getX() + tw + 10.0f;
    if (ruleEnd > x0)
    {
        g.setColour (col::rule);
        g.fillRect (x0, line.getCentreY(), ruleEnd - x0, 1.0f);
    }
}

// sous-titre interne (ex. « POIDS DES FORMES »)
inline void drawSubTitle (juce::Graphics& g, juce::Rectangle<float> line, const juce::String& title)
{
    const auto f = font (Face::barlow600, 11.0f, 0.2f);
    g.setFont (f);
    g.setColour (col::text3);
    const float tw = textWidth (f, title);
    g.drawText (title, line.withWidth (tw + 4.0f), juce::Justification::centredLeft, false);
    g.setColour (col::rule.withAlpha (0.08f));
    g.fillRect (line.getX() + tw + 8.0f, line.getCentreY(), line.getRight() - (line.getX() + tw + 8.0f), 1.0f);
}

inline void drawScreenFrame (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (col::screen);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::screenEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
}

// ---------------------------------------------------------------- écran (fond #050506), contenu dessiné par drawContent
class Screen : public juce::Component, public Themed
{
public:
    void themeChanged (const Theme& t) override { theme = t; repaint(); }
    void paint (juce::Graphics& g) override
    {
        drawScreenFrame (g, getLocalBounds().toFloat());
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (getLocalBounds().reduced (2));
        drawContent (g, getLocalBounds().toFloat().reduced (2.0f));
    }
    virtual void drawContent (juce::Graphics&, juce::Rectangle<float>) {}
    virtual void tick() {}  // appelé par le Timer unique de l'éditeur (30 Hz)

protected:
    Theme theme;
};

// ---------------------------------------------------------------- en-tête « affiche »
class Header final : public juce::Component, public Themed
{
public:
    // seedParam : graine affichée (celle du moteur) ; lockParam : FIXE ; syncParam : SYNC (nullptr = grisé)
    Header (juce::RangedAudioParameter* seedParam, juce::RangedAudioParameter* lockParam, juce::RangedAudioParameter* syncParam)
        : seed (seedParam), fixe (Toggle::Size::compact, "FIXE", {}, Toggle::Layout::right),
          sync (Toggle::Size::compact, "SYNC", {}, Toggle::Layout::right), reset ("RESET")
    {
        fixe.bind (lockParam);
        sync.bind (syncParam);
        if (syncParam == nullptr)
            sync.setTooltip (juce::String::fromUTF8 ("Pas de synchronisation de graine dans ce plugin"));
        for (auto* c : std::initializer_list<juce::Component*> { &fixe, &sync, &reset })
            addAndMakeVisible (c);
        reset.setTooltip (juce::String::fromUTF8 ("Nouvelle graine : relance le moteur et redessine le fond"));
    }
    std::function<void()> onReset;

    // Onglets des pages (en haut à gauche, à la place du sous-titre) ; vide = une seule page
    std::function<void (int)> onTab;
    void setTabs (juce::StringArray names) { tabs = std::move (names); repaint(); }
    void setTabIndex (int i) { tabIndex = i; repaint(); }
    int getTabIndex() const noexcept { return tabIndex; }
    juce::Rectangle<float> tabRect (int i) const
    {
        const auto f = font (Face::barlow600, 12.5f, 0.16f);
        float x = 18.0f;
        for (int k = 0; k < i; ++k) x += textWidth (f, tabs[k]) + 22.0f;
        return { x - 4.0f, 37.0f, textWidth (f, tabs[i]) + 8.0f, 18.0f };
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        int over = -1;
        for (int i = 0; i < tabs.size(); ++i)
            if (tabRect (i).contains (e.position)) over = i;
        if (over != hoverTab) { hoverTab = over; repaint (0, 30, 420, 30); }
        setMouseCursor (over >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { if (hoverTab >= 0) { hoverTab = -1; repaint (0, 30, 420, 30); } }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < tabs.size(); ++i)
            if (tabRect (i).contains (e.position) && i != tabIndex)
            {
                tabIndex = i;
                repaint();
                if (onTab) onTab (i);
            }
    }
    // texte d'aide de l'onglet survolé (aide contextuelle)
    juce::String tabUnder (juce::Point<float> p) const
    {
        for (int i = 0; i < tabs.size(); ++i)
            if (tabRect (i).contains (p)) return tabs[i];
        return {};
    }

    void themeChanged (const Theme& t) override
    {
        theme = t;
        glyph = drawable (t.glyphFile);
        fixe.themeChanged (t);
        sync.themeChanged (t);
        reset.themeChanged (t);
        reset.onClick = [this] { if (onReset) onReset(); };
        repaint();
    }
    int seedValue() const { return seed != nullptr ? juce::roundToInt (seed->convertFrom0to1 (seed->getValue())) : 0; }
    void tick()
    {
        const int s = seedValue();
        if (s != shown) { shown = s; repaint (pillRect().toNearestInt()); }
    }
    juce::Rectangle<float> pillRect() const { return { (float) getWidth() - 10.0f - 412.0f, 6.0f, 412.0f, (float) getHeight() - 12.0f }; }

    void resized() override
    {
        const auto p = pillRect();
        float x = p.getX() + 12.0f + 54.0f + 64.0f + 14.0f;
        fixe.setBounds (juce::Rectangle<float> (x, p.getY(), 78.0f, p.getHeight()).toNearestInt());
        x += 82.0f;
        sync.setBounds (juce::Rectangle<float> (x, p.getY(), 80.0f, p.getHeight()).toNearestInt());
        reset.setBounds (juce::Rectangle<float> (p.getRight() - 12.0f - 78.0f, p.getCentreY() - 17.0f, 78.0f, 34.0f).toNearestInt());
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        {
            juce::Path pp;
            pp.addRoundedRectangle (r, 8.0f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 30, { 0, 10 }).drawForPath (g, pp);
            g.setColour (col::poster);
            g.fillPath (pp);
        }
        // bloc titre : nom, sous-titre, filet de 1,5 px
        const float x0 = 18.0f;
        const auto ft = font (Face::barlow800, 28.0f, 0.06f), fs = font (Face::barlow600, 12.0f, 0.18f);
        const float blockW = juce::jmax (300.0f, textWidth (fs, theme.subtitle) + 4.0f);
        g.setColour (col::posterInk);
        g.setFont (ft);
        g.drawText (theme.name, juce::Rectangle<float> (x0, 9.0f, blockW, 28.0f), juce::Justification::bottomLeft, false);
        if (tabs.isEmpty())
        {
            g.setColour (col::posterInk2);
            g.setFont (fs);
            g.drawText (theme.subtitle, juce::Rectangle<float> (x0, 39.0f, blockW, 13.0f), juce::Justification::centredLeft, false);
        }
        else
        {
            // onglets : page active à l'encre, soulignée d'un trait épais posé sur le filet ; les autres en gris
            g.setFont (font (Face::barlow600, 12.5f, 0.16f));
            for (int i = 0; i < tabs.size(); ++i)
            {
                const auto tr = tabRect (i);
                const bool on = i == tabIndex;
                g.setColour (on ? col::posterInk : (i == hoverTab ? col::posterInk2 : col::posterInk2.withAlpha (0.55f)));
                g.drawText (tabs[i], tr.withTrimmedLeft (4.0f).withHeight (14.0f).translated (0, 1.0f), juce::Justification::centredLeft, false);
                if (on)
                    g.fillRect (tr.getX() + 4.0f, 53.0f, tr.getWidth() - 8.0f, 3.5f);
            }
        }
        g.setColour (col::posterInk);
        g.fillRect (x0, 55.0f, blockW, 1.5f);
        if (glyph != nullptr)
            glyph->drawWithin (g, juce::Rectangle<float> (x0 + blockW + 22.0f, 10.0f, 110.0f, 44.0f), juce::RectanglePlacement::centred, 1.0f);

        // pastille : GRAINE [0427] FIXE SYNC RESET
        const auto p = pillRect();
        g.setColour (col::pill);
        g.fillRoundedRectangle (p, 10.0f);
        g.setColour (col::text3);
        g.setFont (font (Face::barlow600, 12.0f, 0.18f));
        g.drawText ("GRAINE", juce::Rectangle<float> (p.getX() + 12.0f, p.getY(), 54.0f, p.getHeight()), juce::Justification::centredLeft, false);
        const auto scr = juce::Rectangle<float> (p.getX() + 12.0f + 54.0f, p.getCentreY() - 14.0f, 64.0f, 28.0f);
        drawScreenFrame (g, scr);
        g.setColour (theme.accent);
        g.setFont (font (Face::mono, 15.0f));
        g.drawText (juce::String (seedValue()).paddedLeft ('0', 4), scr, juce::Justification::centred, false);
    }

private:
    juce::RangedAudioParameter* seed;
    Toggle fixe, sync;
    ActionButton reset;
    Theme theme;
    std::unique_ptr<juce::Drawable> glyph;
    int shown = -1;
    juce::StringArray tabs;
    int tabIndex = 0, hoverTab = -1;
};

// ---------------------------------------------------------------- aide contextuelle
// Barre du bas : décrit le réglage survolé (nom, rôle, plage, défaut). Bouton « ? » : aide générale du plugin.
class HelpBar final : public juce::Component, public Themed
{
public:
    HelpBar() { setInterceptsMouseClicks (true, false); }
    std::function<void()> onQuestion;
    void themeChanged (const Theme& t) override { theme = t; repaint(); }
    void show (const juce::String& titleIn, const juce::String& textIn)
    {
        if (titleIn == title && textIn == text) return;
        title = titleIn;
        text = textIn;
        repaint();
    }
    void setIdleText (const juce::String& t) { idle = t; repaint(); }
    void setHelpOpen (bool b) { helpOpen = b; repaint(); }
    juce::Rectangle<float> qRect() const { return { 0.0f, 0.0f, 28.0f, (float) getHeight() }; }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (col::screen.withAlpha (0.82f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (col::segEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        // bouton « ? »
        const auto q = qRect().reduced (3.0f);
        g.setColour (helpOpen ? col::segOn.brighter (0.1f) : col::segOn);
        g.fillRoundedRectangle (q, 4.5f);
        g.setColour (helpOpen ? theme.accent : col::text2);
        g.setFont (font (Face::barlow800, 15.0f, 0.0f));
        g.drawText ("?", q, juce::Justification::centred, false);
        auto tr = r.withTrimmedLeft (36.0f).withTrimmedRight (8.0f);
        if (title.isEmpty())
        {
            g.setColour (col::text3);
            g.setFont (font (Face::barlow600, 11.5f, 0.06f));
            g.drawFittedText (idle, tr.toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
            return;
        }
        const auto ft = font (Face::barlow600, 11.5f, 0.14f);
        g.setFont (ft);
        g.setColour (theme.accent);
        const float tw = juce::jmin (150.0f, textWidth (ft, title) + 2.0f);
        g.drawFittedText (title, tr.removeFromLeft (tw).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        tr.removeFromLeft (8.0f);
        g.setColour (col::text2);
        g.setFont (font (Face::barlow600, 11.5f, 0.03f));
        g.drawFittedText (text, tr.toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (qRect().contains (e.position) && onQuestion) onQuestion();
    }

private:
    Theme theme;
    juce::String title, text, idle;
    bool helpOpen = false;
};

// Panneau d'aide générale (bouton « ? ») : texte du plugin sur un écran, fermé par un clic
class HelpOverlay final : public juce::Component, public Themed
{
public:
    std::function<void()> onClose;
    void setText (juce::String t) { text = std::move (t); repaint(); }
    void themeChanged (const Theme& t) override { theme = t; repaint(); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.55f));
        const auto box = getLocalBounds().toFloat().reduced (90.0f, 70.0f);
        drawPanelBody (g, box);
        g.setColour (col::screen.withAlpha (0.6f));
        g.fillRoundedRectangle (box.reduced (1.0f), 10.0f);
        drawSectionTitle (g, { box.getX() + 22.0f, box.getY() + 16.0f, box.getWidth() - 44.0f, 18.0f },
                          juce::String::fromUTF8 ("AIDE — ") + theme.name.toUpperCase(), box.getRight() - 22.0f);
        juce::AttributedString as;
        as.setJustification (juce::Justification::topLeft);
        as.setLineSpacing (3.0f);
        // syntaxe minimale : une ligne qui commence par « # » est un intertitre (accent)
        for (auto line : juce::StringArray::fromLines (text))
        {
            if (line.startsWith ("#"))
                as.append (line.substring (1).trim() + "\n", font (Face::barlow600, 13.0f, 0.18f), theme.accent);
            else
                as.append (line + "\n", font (Face::barlow600, 14.0f, 0.02f), col::text);
        }
        as.draw (g, box.reduced (24.0f).withTrimmedTop (34.0f));
        g.setColour (col::text3);
        g.setFont (font (Face::barlow600, 11.0f, 0.18f));
        g.drawText (juce::String::fromUTF8 ("CLIQUER POUR FERMER"), box.reduced (22.0f, 14.0f), juce::Justification::bottomRight, false);
    }
    void mouseUp (const juce::MouseEvent&) override { if (onClose) onClose(); }

private:
    Theme theme;
    juce::String text;
};

// ---------------------------------------------------------------- sélecteur d'interface (pages, apparence)
class ModeSwitch final : public juce::Component, public Themed
{
public:
    explicit ModeSwitch (juce::StringArray l) : labels (l) {}
    std::function<void (int)> onChange;
    void setIndex (int i) { index = i; repaint(); }
    int getIndex() const { return index; }
    void themeChanged (const Theme& t) override { theme = t; repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float w = r.getWidth() / (float) labels.size();
        g.setColour (col::screen.withAlpha (0.75f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (col::segOn);
        g.fillRoundedRectangle (juce::Rectangle<float> (r.getX() + w * (float) index, r.getY(), w, r.getHeight()).reduced (2.0f), 4.5f);
        g.setColour (col::segEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        g.setFont (font (Face::barlow600, 12.0f, 0.18f));
        for (int i = 0; i < labels.size(); ++i)
        {
            g.setColour (i == index ? theme.accent : col::text3);
            g.drawText (labels[i], juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()), juce::Justification::centred, false);
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition())) return;
        const int i = juce::jlimit (0, labels.size() - 1, (int) (e.position.x / ((float) getWidth() / (float) labels.size())));
        if (i != index) { index = i; repaint(); if (onChange) onChange (i); }
    }

private:
    juce::StringArray labels;
    int index = 0;
    Theme theme;
};

// ---------------------------------------------------------------- fond génératif : calcul dans un ThreadPool
class BackgroundRenderer
{
public:
    struct Request
    {
        Attractor attractor; PsyStyle psy; bool rayures; int seed; float scale;
        bool operator== (const Request& o) const
        {
            return attractor == o.attractor && psy == o.psy && rayures == o.rayures && seed == o.seed && std::abs (scale - o.scale) < 0.01f;
        }
    };
    ~BackgroundRenderer() { pool.removeAllJobs (true, 4000); }

    // demande (fil de messages) : sans effet si identique à la dernière demande
    void request (const Request& r, std::function<void()> onReady)
    {
        if (hasLast && r == last) return;
        last = r;
        hasLast = true;
        ready = std::move (onReady);
        const int gen = ++generation;
        pool.addJob ([this, r, gen]
        {
            auto img = std::make_shared<juce::Image> (bg::render (bg::makeScene (r.attractor, r.psy, r.seed, r.rayures), r.scale));
            if (gen != generation.load()) return;   // une demande plus récente est en cours : on jette ce rendu
            std::atomic_store (&result, std::shared_ptr<const juce::Image> (img));
            juce::MessageManager::callAsync ([alive = std::weak_ptr<bool> (token), this]
            {
                if (alive.lock() != nullptr && ready) ready();
            });
        });
    }
    // rendu immédiat (captures automatiques)
    void renderNow (const Request& r)
    {
        last = r;
        hasLast = true;
        ++generation;
        std::atomic_store (&result, std::shared_ptr<const juce::Image> (std::make_shared<juce::Image> (
                                        bg::render (bg::makeScene (r.attractor, r.psy, r.seed, r.rayures), r.scale))));
    }
    std::shared_ptr<const juce::Image> image() const { return std::atomic_load (&result); }

private:
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1).withThreadName ("RandFond") };
    std::shared_ptr<const juce::Image> result;
    std::atomic<int> generation { 0 };
    Request last {};
    bool hasLast = false;
    std::function<void()> ready;
    std::shared_ptr<bool> token = std::make_shared<bool> (true);
};

// ---------------------------------------------------------------- base de l'interface d'un plugin
class Chassis : public juce::Component
{
public:
    explicit Chassis (Plugin p) : plugin (p), theme (makeTheme (p, false))
    {
        setOpaque (true);
        addMouseListener (this, true);   // aide contextuelle : suit la souris sur tous les contrôles
    }

    // ---- aide contextuelle
    // helpTexts : identifiant de paramètre -> rôle ; generalHelp : texte du bouton « ? » (« # » = intertitre)
    void addHelpBar (int barY, std::map<juce::String, juce::String> helpTexts, juce::String generalHelp)
    {
        help = std::move (helpTexts);
        helpBar = &add (-1, std::make_unique<HelpBar>(), { kMargin + 380 + 12, barY, kW - 2 * kMargin - 380 - 150 - 24, 28 });
        helpBar->setIdleText (juce::String::fromUTF8 ("Survole un réglage pour voir son rôle, sa plage et sa valeur par défaut. "
                                                      "? : aide générale du plugin."));
        // hors de la liste des pages : setPage ne doit pas le rendre visible
        overlayOwned = std::make_unique<HelpOverlay>();
        overlay = overlayOwned.get();
        overlay->setBounds (0, 0, kW, kH);
        overlay->setText (generalHelp);
        addChildComponent (*overlay);
        overlay->onClose = [this] { showGeneralHelp (false); };
        helpBar->onQuestion = [this] { showGeneralHelp (! overlay->isVisible()); };
    }
    void showGeneralHelp (bool b)
    {
        if (overlay == nullptr) return;
        overlay->setVisible (b);
        if (b) overlay->toFront (false);
        helpBar->setHelpOpen (b);
    }
    // aide d'un réglage : rôle (texte d'aide, sinon info-bulle), plage, défaut
    juce::String describe (juce::RangedAudioParameter* p, const juce::String& tooltip) const
    {
        juce::String role;
        if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
        {
            auto it = help.find (w->paramID);
            if (it != help.end()) role = it->second;
        }
        if (role.isEmpty())
        {
            auto it = help.find (p->getName (64));
            if (it != help.end()) role = it->second;
        }
        if (role.isEmpty() && tooltip.isNotEmpty() && tooltip != p->getName (64)) role = tooltip;
        juce::String range;
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
            range = c->choices.joinIntoString (" / ");
        else if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr)
            range = "Off / On";
        else
            range = frenchValue (p->getText (0.0f, 64)) + juce::String::fromUTF8 (" → ") + frenchValue (p->getText (1.0f, 64));
        juce::String t = role;
        if (t.isNotEmpty() && ! t.endsWithChar ('.')) t << ".";
        t << (t.isEmpty() ? "" : "  ") << "Plage " << range << juce::String::fromUTF8 (" · défaut ")
          << frenchValue (p->getText (p->getDefaultValue(), 64)) << juce::String::fromUTF8 (" · actuel ")
          << frenchValue (p->getCurrentValueAsText()) << ".";
        return t;
    }
    void mouseMove (const juce::MouseEvent& e) override { updateHelp (e); }
    void mouseEnter (const juce::MouseEvent& e) override { updateHelp (e); }
    void mouseDrag (const juce::MouseEvent& e) override { updateHelp (e); }
    void mouseExit (const juce::MouseEvent& e) override
    {
        if (helpBar != nullptr && ! getLocalBounds().contains (e.getEventRelativeTo (this).getPosition())) helpBar->show ({}, {});
    }

    // ---- onglets des pages (dans l'en-tête)
    void setupTabs (Header& h, juce::StringArray names)
    {
        tabHeader = &h;
        h.setTabs (names);
        h.onTab = [this] (int i) { setPage (i); if (onPageChosen) onPageChosen (i); };
    }
    std::function<void (int)> onPageChosen;

    // ---- modulation et LED : contrôles redessinés au tick (30 Hz)
    void tickLive()
    {
        for (auto& o : owned)
            if (o.comp->isVisible())
            {
                if (auto* pc = dynamic_cast<ParamControl*> (o.comp.get()))
                    if (pc->hasModulationSource()) pc->tickModulation();
                if (auto* f = dynamic_cast<Fader*> (o.comp.get())) f->tickLed();
            }
    }

    struct PanelDef { int page; juce::Rectangle<int> r; juce::String title; int reserveRight; };
    // page -1 = toutes les pages ; reserveRight : place laissée à droite du filet (contrôles d'en-tête)
    void addPanel (int pg, juce::Rectangle<int> r, const juce::String& title, int reserveRight = 0)
    {
        panels.push_back ({ pg, r, title, reserveRight });
    }
    struct SubTitle { int page; juce::Rectangle<int> r; juce::String text; };
    void addSubTitle (int pg, juce::Rectangle<int> r, const juce::String& t) { subs.push_back ({ pg, r, t }); }

    struct VRule { int page; juce::Rectangle<int> r; };
    void addVRule (int pg, juce::Rectangle<int> r) { vrules.push_back ({ pg, r }); }

    // composant affiché sur une page (-1 = toutes), position dans le repère 1000 × 700
    template <typename F>
    void forEachOwned (F f) { for (auto& o : owned) f (*o.comp); }

    template <typename T>
    T& add (int pg, std::unique_ptr<T> c, juce::Rectangle<int> r)
    {
        auto& ref = *c;
        c->setBounds (r);
        addChildComponent (*c);
        c->setVisible (pg < 0 || pg == page);
        owned.push_back ({ pg, std::move (c) });
        return ref;
    }
    void updateVisibility()
    {
        for (auto& o : owned)
            o.comp->setVisible (o.page < 0 || o.page == page);
    }

    const Theme& getTheme() const noexcept { return theme; }
    bool isPsy() const noexcept { return theme.psy; }
    int getPage() const noexcept { return page; }

    void setPsy (bool psy)
    {
        theme = makeTheme (plugin, psy);
        applyTheme (*this);
        compositeDirty = true;
        requestBackground();
        repaint();
    }
    virtual void pageChanged() {}
    void setPage (int p)
    {
        page = p;
        if (tabHeader != nullptr) tabHeader->setTabIndex (p);
        compositeDirty = true;
        updateVisibility();
        pageChanged();
        repaint();
    }
    // pixels réels par unité du repère (échelle de l'éditeur × facteur d'affichage)
    void setPixelScale (float s)
    {
        pixelScale = juce::jlimit (0.5f, 4.0f, s);
        requestBackground();
    }
    virtual int engineSeed() const = 0;

    void tick()
    {
        if (engineSeed() != lastSeed) requestBackground();
        tickScreens();
        tickLive();
    }
    virtual void tickScreens() {}

    void paint (juce::Graphics& g) override
    {
        if (compositeDirty) rebuildComposite();
        if (composite.isValid())
            g.drawImage (composite, getLocalBounds().toFloat());
        else
            g.fillAll (theme.background);
    }

    // rendu synchrone (option --snapshot de la Standalone)
    void renderNow (float scale)
    {
        pixelScale = scale;
        lastSeed = engineSeed();
        renderer.renderNow (makeRequest());
        compositeDirty = true;
        tickLive();   // modulation et LED à jour dans les captures
    }

    // applique le thème à tous les composants « Themed » (récursif)
    void applyTheme (juce::Component& c)
    {
        for (auto* ch : c.getChildren())
        {
            if (auto* t = dynamic_cast<Themed*> (ch)) t->themeChanged (theme);
            applyTheme (*ch);
        }
    }

protected:
    void updateHelp (const juce::MouseEvent& e)
    {
        if (helpBar == nullptr) return;
        if (overlay != nullptr && overlay->isVisible()) return;
        for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
        {
            if (auto* h = dynamic_cast<Header*> (c))
            {
                const auto tab = h->tabUnder (e.getEventRelativeTo (h).position);
                if (tab.isNotEmpty()) { helpBar->show (tab, juce::String::fromUTF8 ("Onglet : affiche la page ") + tab + "."); return; }
                continue;
            }
            juce::RangedAudioParameter* p = nullptr;
            if (auto* pc = dynamic_cast<ParamControl*> (c)) p = pc->getParam();
            else if (auto* ch = dynamic_cast<Choice*> (c)) p = ch->getParam();
            juce::String tip;
            if (auto* st = dynamic_cast<juce::SettableTooltipClient*> (c)) tip = st->getTooltip();
            if (p != nullptr)
            {
                helpBar->show (p->getName (64).toUpperCase(), describe (p, tip));
                return;
            }
            if (c->getProperties().contains ("help"))
            {
                helpBar->show (c->getProperties()["helpTitle"].toString(), c->getProperties()["help"].toString());
                return;
            }
            if (tip.isNotEmpty())
            {
                helpBar->show (juce::String(), tip);
                return;
            }
        }
        helpBar->show ({}, {});
    }

    void requestBackground()
    {
        lastSeed = engineSeed();
        renderer.request (makeRequest(), [this] { compositeDirty = true; repaint(); });
    }

    Plugin plugin;
    Theme theme;
    int page = 0;

private:
    BackgroundRenderer::Request makeRequest() const
    {
        return { theme.attractor, theme.psyStyle, theme.rayures, lastSeed, pixelScale };
    }
    // fond + panneaux + titres dans une image à la résolution réelle (refait seulement si fond, page ou thème changent)
    void rebuildComposite()
    {
        compositeDirty = false;
        const auto bgImg = renderer.image();
        const float s = bgImg != nullptr ? (float) bgImg->getWidth() / (float) kW : pixelScale;
        composite = juce::Image (juce::Image::RGB, juce::jmax (1, juce::roundToInt ((float) kW * s)),
                                 juce::jmax (1, juce::roundToInt ((float) kH * s)), false);
        juce::Graphics g (composite);
        g.addTransform (juce::AffineTransform::scale (s));
        if (bgImg != nullptr)
            g.drawImage (*bgImg, juce::Rectangle<float> (0, 0, (float) kW, (float) kH));
        else
            g.fillAll (theme.background);
        for (auto& p : panels)
            if (p.page < 0 || p.page == page)
            {
                const auto r = p.r.toFloat();
                drawPanelBody (g, r);
                if (p.title.isNotEmpty())
                    drawSectionTitle (g, juce::Rectangle<float> (r.getX() + 14.0f, r.getY() + 12.0f, r.getWidth() - 28.0f, 18.0f),
                                      p.title, r.getRight() - 14.0f - (float) p.reserveRight);
            }
        for (auto& st : subs)
            if (st.page < 0 || st.page == page)
                drawSubTitle (g, st.r.toFloat(), st.text);
        g.setColour (col::rule);
        for (auto& v : vrules)
            if (v.page < 0 || v.page == page)
                g.fillRect (v.r.toFloat().withWidth (1.0f));
    }

    struct Owned { int page; std::unique_ptr<juce::Component> comp; };
    std::map<juce::String, juce::String> help;
    HelpBar* helpBar = nullptr;
    HelpOverlay* overlay = nullptr;
    std::unique_ptr<HelpOverlay> overlayOwned;
    Header* tabHeader = nullptr;
    std::vector<Owned> owned;
    std::vector<PanelDef> panels;
    std::vector<SubTitle> subs;
    std::vector<VRule> vrules;
    BackgroundRenderer renderer;
    juce::Image composite;
    bool compositeDirty = true;
    float pixelScale = 1.0f;
    int lastSeed = -1;
};
} // namespace randui
