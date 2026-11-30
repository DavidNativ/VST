// LookAndFeel de la gamme Rand : polices, listes déroulantes et menus façon « écran », boutons.
// Les potards, faders et interrupteurs sont dessinés par leurs composants (RandControls.h) à partir des filmstrips.
#pragma once

#include "RandTheme.h"

namespace randui
{
class RandLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    explicit RandLookAndFeel (const Theme& t) { setTheme (t); }

    void setTheme (const Theme& t)
    {
        theme = t;
        setColour (juce::ResizableWindow::backgroundColourId, t.background);
        setColour (juce::ComboBox::backgroundColourId, col::screen);
        setColour (juce::ComboBox::outlineColourId, col::screenEdge);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::arrowColourId, t.accent);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff111113));
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::segOn);
        setColour (juce::PopupMenu::highlightedTextColourId, t.accent);
        setColour (juce::PopupMenu::headerTextColourId, col::text3);
        setColour (juce::TextButton::buttonColourId, col::segOn);
        setColour (juce::TextButton::buttonOnColourId, col::segOn);
        setColour (juce::TextButton::textColourOffId, col::text);
        setColour (juce::TextButton::textColourOnId, t.accent);
        setColour (juce::TextEditor::backgroundColourId, col::screen);
        setColour (juce::TextEditor::textColourId, col::text);
        setColour (juce::TextEditor::outlineColourId, col::screenEdge);
        setColour (juce::TextEditor::focusedOutlineColourId, t.accent);
        setColour (juce::TextEditor::highlightColourId, t.accent.withAlpha (0.35f));
        setColour (juce::CaretComponent::caretColourId, t.accent);
        setColour (juce::Label::textColourId, col::text);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff111113));
        setColour (juce::TooltipWindow::textColourId, col::text);
        setColour (juce::TooltipWindow::outlineColourId, col::segEdge);
    }
    const Theme& getTheme() const noexcept { return theme; }

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
    {
        // texte par défaut des composants JUCE (menus, champs, infobulles) : Barlow Condensed 600
        if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
            if (auto tf = font (Face::barlow600, 12.0f).getTypefacePtr())
                return tf;
        return LookAndFeel_V4::getTypefaceForFont (f);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (Face::barlow600, 13.0f, 0.06f); }
    juce::Font getPopupMenuFont() override { return font (Face::barlow600, 14.0f, 0.04f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (Face::barlow600, 13.0f, 0.18f); }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (col::screen);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (box.hasKeyboardFocus (true) ? theme.accent.withAlpha (0.6f) : col::screenEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        juce::Path arrow;
        const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (box.isEnabled() ? theme.accent : col::text3);
        g.fillPath (arrow);
    }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
        g.setColour (col::segEdge);
        g.drawRect (0, 0, w, h);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto c = bg;
        if (down) c = c.brighter (0.15f);
        else if (over) c = c.brighter (0.07f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (col::segEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        g.fillAll (findColour (juce::TooltipWindow::backgroundColourId));
        g.setColour (col::segEdge);
        g.drawRect (0, 0, w, h);
        g.setColour (col::text);
        g.setFont (font (Face::barlow600, 13.0f, 0.04f));
        g.drawFittedText (text, 6, 2, w - 12, h - 4, juce::Justification::centredLeft, 3);
    }
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        const int w = juce::jmin (360, (int) textWidth (font (Face::barlow600, 13.0f, 0.04f), text) + 16), h = 22;
        return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                                     pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h)
            .constrainedWithin (parent);
    }

private:
    Theme theme;
};
} // namespace randui
