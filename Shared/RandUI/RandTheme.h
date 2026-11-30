// Charte de la gamme Rand : thème (couleurs, attracteur, apparence sobre / psy), accès aux assets intégrés
// (juce_add_binary_data, espace de noms RandUIAssets) et polices.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "RandBackground.h"
#include "RandUIAssets.h"

namespace randui
{
enum class Plugin { randLfo, randSynth, randGuitar, randSpark, randFlamenco, randTaraf };

struct Theme
{
    Plugin plugin = Plugin::randSynth;
    juce::String name, subtitle;
    Attractor attractor = Attractor::aizawa;
    bool psy = false;
    PsyStyle psyStyle = PsyStyle::none;
    bool rayures = false;           // RandGuitar psy : rayures et poussières
    juce::Colour accent, reset, background;
    juce::String accentFile;        // suffixe des filmstrips : cyan, vert-eau, rouge, neon-cyan, jaune
    juce::String glyphFile;
};

inline Theme makeTheme (Plugin p, bool psy)
{
    Theme t;
    t.plugin = p;
    t.psy = psy;
    auto c = [] (juce::uint32 rgb) { return juce::Colour (0xff000000u | rgb); };
    switch (p)
    {
        case Plugin::randLfo:
            t.name = "RandLFO"; t.subtitle = juce::String::fromUTF8 ("LFO ALÉATOIRE PAR ÉVÉNEMENTS");
            t.attractor = Attractor::lorenz; t.glyphFile = "glyphe_lorenz_noir.svg";
            t.accent = psy ? c (0x3fe9ff) : c (0x5cc8ff); t.accentFile = psy ? "neon-cyan" : "cyan";
            t.reset = psy ? c (0xd61fb0) : c (0x1f6fd6); t.background = psy ? c (0x10051f) : c (0x141414);
            t.psyStyle = psy ? PsyStyle::neon : PsyStyle::none;
            break;
        case Plugin::randSynth:
            t.name = "RandSynth"; t.subtitle = juce::String::fromUTF8 ("SYNTHÈSE STOCHASTIQUE · 4 VOIX");
            t.attractor = Attractor::aizawa; t.glyphFile = "glyphe_aizawa_noir.svg";
            t.accent = psy ? c (0x3fe9ff) : c (0x5fe0c0); t.accentFile = psy ? "neon-cyan" : "vert-eau";
            t.reset = psy ? c (0xd61fb0) : c (0x1b9a82); t.background = psy ? c (0x2a0c55) : c (0x141414);
            t.psyStyle = psy ? PsyStyle::taches : PsyStyle::none;
            break;
        case Plugin::randGuitar:
            t.name = "RandGuitar"; t.subtitle = juce::String::fromUTF8 ("DISTORSION ALÉATOIRE · DÉCOUPEUR GRANULAIRE");
            t.attractor = Attractor::rossler; t.glyphFile = "glyphe_rossler_noir.svg";
            t.accent = psy ? c (0xffe14a) : c (0xff6b78); t.accentFile = psy ? "jaune" : "rouge";
            t.reset = psy ? c (0xd61fb0) : c (0xc8283c); t.background = psy ? c (0x0b0612) : c (0x141414);
            t.psyStyle = psy ? PsyStyle::arcenciel : PsyStyle::none;
            t.rayures = psy;
            break;
        case Plugin::randSpark:
            // hors maquette : accents ambre / acide, attracteur de Halvorsen, fond psy « éclairs »
            t.name = "RandSpark"; t.subtitle = juce::String::fromUTF8 ("ÉTINCELLES SONORES · GLITCH HUMANOÏDE");
            t.attractor = Attractor::halvorsen; t.glyphFile = "glyphe_halvorsen_noir.svg";
            t.accent = psy ? c (0xb8ff3c) : c (0xffb347); t.accentFile = psy ? "acide" : "ambre";
            t.reset = psy ? c (0xd61fb0) : c (0xd9771f); t.background = psy ? c (0x0d0618) : c (0x141414);
            t.psyStyle = psy ? PsyStyle::eclairs : PsyStyle::none;
            break;
        case Plugin::randFlamenco:
            // hors maquette : or (sobre, RESET rouge flamenco) / œillet (psy), attracteur de Thomas, lunares et abanicos
            t.name = "RandFlamenco"; t.subtitle = juce::String::fromUTF8 ("COMPÁS VIVO · PALMAS · ABANICO · SEGUNDA");
            t.attractor = Attractor::thomas; t.glyphFile = "glyphe_thomas_noir.svg";
            t.accent = psy ? c (0xff3355) : c (0xf2b84b); t.accentFile = psy ? "clavel" : "oro";
            t.reset = psy ? c (0xd61fb0) : c (0xb3261e); t.background = psy ? c (0x7a0f1c) : c (0x141414);
            t.psyStyle = psy ? PsyStyle::lunares : PsyStyle::none;
            break;
        case Plugin::randTaraf:
            // hors maquette : indigo (sobre) / safran (psy), attracteur de Dadras, fond psy « cordes »
            t.name = "RandTaraf"; t.subtitle = juce::String::fromUTF8 ("CORDES SYMPATHIQUES · GUITARE");
            t.attractor = Attractor::dadras; t.glyphFile = "glyphe_dadras_noir.svg";
            t.accent = psy ? c (0xffb000) : c (0x8fa2ff); t.accentFile = psy ? "safran" : "indigo";
            t.reset = psy ? c (0xd61fb0) : c (0x3c46a8); t.background = psy ? c (0x1b0a33) : c (0x141414);
            t.psyStyle = psy ? PsyStyle::cordes : PsyStyle::none;
            break;
    }
    return t;
}

// ---- couleurs fixes de la charte (section 2)
namespace col
{
    inline const juce::Colour text { 0xffece9e4 }, text2 { 0xffb9b5af }, text3 { 0xff8e8b86 };
    inline const juce::Colour screen { 0xff050506 }, screenEdge { 0xff1f1f22 };
    inline const juce::Colour segEdge { 0xff2c2c30 }, segOn { 0xff26262a };
    inline const juce::Colour poster { 0xffe9e8e5 }, posterInk { 0xff141414 }, posterInk2 { 0xff3a3a3a };
    inline const juce::Colour panel = juce::Colour::fromFloatRGBA (13 / 255.0f, 13 / 255.0f, 14 / 255.0f, 0.84f);
    inline const juce::Colour panelEdge = juce::Colours::white.withAlpha (0.07f);
    inline const juce::Colour rule = juce::Colours::white.withAlpha (0.14f);
    inline const juce::Colour pill = juce::Colour::fromFloatRGBA (10 / 255.0f, 10 / 255.0f, 11 / 255.0f, 0.9f);
}

// ---- assets intégrés
inline const char* asset (const juce::String& file, int& size)
{
    for (int i = 0; i < RandUIAssets::namedResourceListSize; ++i)
        if (file == RandUIAssets::originalFilenames[i])
            return RandUIAssets::getNamedResource (RandUIAssets::namedResourceList[i], size);
    size = 0;
    jassertfalse;  // asset manquant
    return nullptr;
}

// image @2x (ImageCache : décodée une fois par processus, partagée entre instances)
inline juce::Image image (const juce::String& file)
{
    int size = 0;
    if (auto* d = asset (file, size))
        return juce::ImageCache::getFromMemory (d, size);
    return {};
}

inline std::unique_ptr<juce::Drawable> drawable (const juce::String& file)
{
    int size = 0;
    if (auto* d = asset (file, size))
        if (auto xml = juce::parseXML (juce::String::fromUTF8 (d, size)))
            return juce::Drawable::createFromSVG (*xml);
    return {};
}

// ---- polices (Barlow Condensed 600 / 800, JetBrains Mono 400, licence OFL)
enum class Face { barlow600, barlow800, mono };

struct Fonts
{
    Fonts()
    {
        auto load = [] (const char* f)
        {
            int size = 0;
            auto* d = asset (f, size);
            return d != nullptr ? juce::Typeface::createSystemTypefaceFor (d, (size_t) size) : juce::Typeface::Ptr();
        };
        b600 = load ("BarlowCondensed-SemiBold.ttf");
        b800 = load ("BarlowCondensed-ExtraBold.ttf");
        mono = load ("JetBrainsMono-Regular.ttf");
    }
    juce::Typeface::Ptr b600, b800, mono;
};

// px : taille CSS (em) ; spacing : interlettrage en em
inline juce::Font font (Face f, float px, float spacing = 0.0f)
{
    static Fonts fonts;  // chargé au premier usage (fil de messages)
    auto tf = f == Face::barlow800 ? fonts.b800 : f == Face::mono ? fonts.mono : fonts.b600;
    juce::FontOptions o = tf != nullptr ? juce::FontOptions (tf) : juce::FontOptions();
    // withPointHeight : la taille correspond au corps CSS (em), pas à la hauteur ascendante + descendante
    return juce::Font (o.withPointHeight (px).withKerningFactor (spacing));
}

// largeur d'un texte (JUCE 8 : GlyphArrangement, pour tenir compte de l'interlettrage)
inline float textWidth (const juce::Font& f, const juce::String& s)
{
    return juce::GlyphArrangement::getStringWidth (f, s);
}

// Valeurs au format français : virgule décimale, signe moins typographique, « x » de facteur en « × »
inline juce::String frenchValue (juce::String s)
{
    juce::String out;
    for (int i = 0; i < s.length(); ++i)
    {
        const auto ch = s[i];
        const bool digitBefore = i > 0 && juce::CharacterFunctions::isDigit (s[i - 1]);
        const bool digitAfter = i + 1 < s.length() && juce::CharacterFunctions::isDigit (s[i + 1]);
        if (ch == '.' && digitBefore && digitAfter)
            out << ',';
        else if (ch == '-' && digitAfter && (i == 0 || s[i - 1] == ' ' || s[i - 1] == '('))
            out << juce::String::charToString ((juce::juce_wchar) 0x2212);
        else
            out << juce::String::charToString (ch);
    }
    if (out.endsWith (" x"))
        out = out.dropLastCharacters (2) + juce::String::charToString ((juce::juce_wchar) 0x00d7);
    return out;
}
} // namespace randui
