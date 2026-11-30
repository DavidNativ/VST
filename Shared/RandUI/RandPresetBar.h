// Barre de presets : < [liste] > [menu]. Le menu enregistre, supprime, choisit le preset de démarrage, etc.
// Les questions (nom, confirmation) s'affichent dans un panneau intégré à l'interface : pas de fenêtre séparée,
// qui passerait derrière la fenêtre de l'hôte.
#pragma once

#include "RandPresets.h"
#include "RandControls.h"

namespace randui
{
class PromptPanel final : public juce::Component
{
public:
    juce::Colour accent { 0xff5fe0c0 };
    void setAccent (juce::Colour c)
    {
        accent = c;
        editor.setColour (juce::TextEditor::focusedOutlineColourId, c);
        ok.setColour (juce::TextButton::buttonColourId, c);
        repaint();
    }
    PromptPanel()
    {
        title.setColour (juce::Label::textColourId, col::text);
        title.setFont (font (Face::barlow600, 15.0f, 0.06f));
        title.setJustificationType (juce::Justification::centredLeft);
        editor.setColour (juce::TextEditor::backgroundColourId, col::screen);
        editor.setColour (juce::TextEditor::textColourId, col::text);
        editor.setColour (juce::TextEditor::outlineColourId, col::segEdge);
        editor.setColour (juce::TextEditor::focusedOutlineColourId, accent);
        editor.setFont (font (Face::barlow600, 15.0f, 0.04f));
        editor.onReturnKey = [this] { finish (true); };
        editor.onEscapeKey = [this] { finish (false); };
        ok.onClick = [this] { finish (true); };
        cancel.onClick = [this] { finish (false); };
        ok.setColour (juce::TextButton::buttonColourId, accent);
        ok.setColour (juce::TextButton::textColourOffId, col::screen);
        for (auto* c : std::initializer_list<juce::Component*> { &title, &editor, &ok, &cancel })
            addAndMakeVisible (c);
        setAlwaysOnTop (true);
    }

    // withText : demande un nom (texte initial) ; sinon simple confirmation
    void ask (juce::Component& host, const juce::String& question, bool withText, const juce::String& initial,
              const juce::String& okText, std::function<void (bool, juce::String)> cb)
    {
        callback = std::move (cb);
        title.setText (question, juce::dontSendNotification);
        editor.setVisible (withText);
        editor.setText (initial, false);
        ok.setButtonText (okText);
        cancel.setButtonText ("Annuler");
        if (getParentComponent() != &host)
            host.addChildComponent (this);
        const int w = 420, h = withText ? 130 : 96;
        setBounds (host.getLocalBounds().withSizeKeepingCentre (w, h));
        setVisible (true);
        toFront (true);
        if (withText)
        {
            editor.grabKeyboardFocus();
            editor.selectAll();
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colour (0xf0101012));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (accent);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (14);
        title.setBounds (b.removeFromTop (24));
        b.removeFromTop (6);
        if (editor.isVisible())
        {
            editor.setBounds (b.removeFromTop (28));
            b.removeFromTop (10);
        }
        auto row = b.removeFromBottom (28);
        cancel.setBounds (row.removeFromRight (100));
        row.removeFromRight (8);
        ok.setBounds (row.removeFromRight (120));
    }

private:
    void finish (bool accepted)
    {
        setVisible (false);
        auto cb = std::move (callback);
        callback = nullptr;
        if (cb)
            cb (accepted, editor.getText());
    }

    juce::Label title;
    juce::TextEditor editor;
    juce::TextButton ok, cancel;
    std::function<void (bool, juce::String)> callback;
};

class PresetBar final : public juce::Component, public Themed
{
public:
    // dialogHost : composant sur lequel le panneau de saisie est centré (le contenu entier de l'interface)
    PresetBar (rpreset::PresetManager& m, juce::Component& dialogHost) : pm (m), host (dialogHost)
    {
        prev.setButtonText ("<");
        next.setButtonText (">");
        menu.setButtonText ("...");
        menu.setTooltip ("Enregistrer, supprimer, preset de démarrage...");
        prev.onClick = [this] { step (-1); };
        next.onClick = [this] { step (+1); };
        menu.onClick = [this] { showMenu(); };
        box.setTextWhenNothingSelected ("(aucun preset)");
        box.onChange = [this] { onBoxChange(); };
        for (auto* c : std::initializer_list<juce::Component*> { &prev, &box, &next, &menu })
            addAndMakeVisible (c);
        refresh();
    }

    // appelé par le Timer unique de l'éditeur (pas de Timer propre)
    void tick()
    {
        if (++tickCount % 8 == 0) updateText();   // ~4 Hz
    }
    void themeChanged (const Theme& t) override
    {
        prompt.setAccent (t.accent);
        box.repaint();
    }

    void resized() override
    {
        auto b = getLocalBounds();
        prev.setBounds (b.removeFromLeft (22));
        b.removeFromLeft (3);
        menu.setBounds (b.removeFromRight (30));
        b.removeFromRight (3);
        next.setBounds (b.removeFromRight (22));
        b.removeFromRight (3);
        box.setBounds (b);
    }

    void refresh()
    {
        entries = pm.list();
        box.clear (juce::dontSendNotification);
        juce::String lastCat;
        for (int i = 0; i < (int) entries.size(); ++i)
        {
            const auto& e = entries[(size_t) i];
            if (e.category != lastCat)
            {
                box.addSectionHeading (e.category);
                lastCat = e.category;
            }
            box.addItem (e.name, i + 1);
        }
        updateText();
    }

private:

    void updateText()
    {
        const int idx = pm.indexOfCurrent (entries);
        const bool dirty = pm.isDirty();
        if (idx != shownIdx || dirty != shownDirty)
        {
            shownIdx = idx;
            shownDirty = dirty;
            if (idx >= 0)
                box.setSelectedId (idx + 1, juce::dontSendNotification);
            else
                box.setSelectedId (0, juce::dontSendNotification);
            const juce::String base = idx >= 0 ? entries[(size_t) idx].name : juce::String ("(sans nom)");
            box.setText (dirty ? base + " *" : base, juce::dontSendNotification);
        }
    }

    void forceText()
    {
        shownIdx = -2;
        updateText();
    }

    void onBoxChange()
    {
        const int i = box.getSelectedId() - 1;
        if (i >= 0 && i < (int) entries.size())
            pm.load (entries[(size_t) i]);
        forceText();
    }

    void step (int d)
    {
        if (entries.empty())
            return;
        int i = pm.indexOfCurrent (entries);
        i = i < 0 ? (d > 0 ? 0 : (int) entries.size() - 1) : (i + d + (int) entries.size()) % (int) entries.size();
        pm.load (entries[(size_t) i]);
        forceText();
    }

    const rpreset::PresetManager::Entry* currentEntry() const
    {
        const int i = pm.indexOfCurrent (entries);
        return i >= 0 ? &entries[(size_t) i] : nullptr;
    }

    void saveAs (const juce::String& initial)
    {
        prompt.ask (host, "Enregistrer le preset sous :", true, initial, "Enregistrer",
                    [this] (bool okPressed, juce::String name)
                    {
                        name = rpreset::PresetManager::sanitize (name);
                        if (! okPressed || name.isEmpty())
                            return;
                        if (pm.fileFor (name).existsAsFile())
                            prompt.ask (host, juce::String::fromUTF8 ("Remplacer « ") + name + juce::String::fromUTF8 (" » ?"), false, {},
                                        "Remplacer", [this, name] (bool yes, juce::String) { if (yes) doSave (name); });
                        else
                            doSave (name);
                    });
    }

    void doSave (const juce::String& name)
    {
        const auto r = pm.save (name);
        refresh();
        forceText();
        if (r.failed())
            prompt.ask (host, r.getErrorMessage(), false, {}, "OK", [] (bool, juce::String) {});
    }

    void showMenu()
    {
        const auto* cur = currentEntry();
        const bool isUser = cur != nullptr && cur->user;
        const auto startup = pm.startupSpec();
        juce::PopupMenu m;
        m.addItem (1, isUser ? juce::String::fromUTF8 ("Enregistrer « ") + cur->name + juce::String::fromUTF8 (" »") : "Enregistrer...",
                   true);
        m.addItem (2, "Enregistrer sous...");
        m.addItem (3, isUser ? juce::String::fromUTF8 ("Supprimer « ") + cur->name + juce::String::fromUTF8 (" »") : "Supprimer",
                   isUser);
        m.addSeparator();
        m.addItem (4, juce::String::fromUTF8 ("Charger ce preset à l'ouverture du plugin"), cur != nullptr,
                   cur != nullptr && startup == rpreset::PresetManager::spec (*cur));
        m.addItem (5, juce::String::fromUTF8 ("Ouverture avec les réglages par défaut"), true, startup.isEmpty());
        m.addItem (6, juce::String::fromUTF8 ("Réinitialiser (réglages par défaut)"));
        m.addSeparator();
        m.addItem (7, "Ouvrir le dossier des presets");
        m.addItem (8, "Actualiser la liste");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menu),
                         [this] (int r) { menuResult (r); });
    }

    void menuResult (int r)
    {
        const auto* cur = currentEntry();
        switch (r)
        {
            case 1:
                if (cur != nullptr && cur->user)
                    doSave (cur->name);
                else
                    saveAs (cur != nullptr ? cur->name : juce::String());
                break;
            case 2: saveAs (cur != nullptr ? cur->name : juce::String()); break;
            case 3:
                if (cur != nullptr && cur->user)
                {
                    const auto e = *cur;
                    prompt.ask (host, juce::String::fromUTF8 ("Supprimer « ") + e.name + juce::String::fromUTF8 (" » ?"), false, {},
                                "Supprimer", [this, e] (bool yes, juce::String)
                                {
                                    if (yes)
                                        pm.remove (e);
                                    refresh();
                                    forceText();
                                });
                }
                break;
            case 4: pm.setStartup (cur); break;
            case 5: pm.setStartup (nullptr); break;
            case 6: pm.resetToDefaults(); forceText(); break;
            case 7:
                pm.userDir().createDirectory();
                pm.userDir().startAsProcess();
                break;
            case 8: refresh(); forceText(); break;
            default: break;
        }
    }

    rpreset::PresetManager& pm;
    juce::Component& host;
    std::vector<rpreset::PresetManager::Entry> entries;
    juce::TextButton prev, next, menu;
    juce::ComboBox box;
    PromptPanel prompt;
    int shownIdx = -2;
    bool shownDirty = false;
    int tickCount = 0;
};
} // namespace randui
