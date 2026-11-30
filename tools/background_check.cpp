// Test du fond génératif : rendu C++ (graine 427) comparé aux PNG de référence de RandGamme_assets/fonds.
// Usage : background_check <dossier fonds> [dossier de sortie]
#include <juce_graphics/juce_graphics.h>
#include "../Shared/RandUI/RandBackground.h"
#include <cstdio>

using namespace randui;

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage : background_check <dossier fonds> [sortie]\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI init;
    // --spark <dossier> : fonds de RandSpark (graine 427) et glyphe de Halvorsen (pas de référence : hors maquette)
    // --extra <dossier> : fonds et glyphes des plugins hors maquette (RandFlamenco, RandTaraf)
    if (juce::String (argv[1]) == "--extra" && argc > 2)
    {
        const juce::File out (argv[2]);
        out.createDirectory();
        struct X { const char* name; Attractor a; PsyStyle p; const char* glyph; };
        const X xs[] = { { "randflamenco_thomas", Attractor::thomas, PsyStyle::lunares, "thomas" },
                         { "randtaraf_dadras", Attractor::dadras, PsyStyle::cordes, "dadras" } };
        for (auto& x : xs)
        {
            for (int psy = 0; psy < 2; ++psy)
                for (int sc : { 1, 2 })
                {
                    const auto img = bg::render (bg::makeScene (x.a, psy ? x.p : PsyStyle::none, 427, false), (float) sc);
                    juce::File f = out.getChildFile (juce::String (x.name) + (psy ? "_psy" : "_sobre") + (sc == 2 ? "@2x" : "") + ".png");
                    f.deleteFile();
                    juce::FileOutputStream os (f);
                    juce::PNGImageFormat().writeImageToStream (img, os);
                }
            const auto d = bg::glyphPath (x.a, 427);
            out.getChildFile (juce::String ("glyphe_") + x.glyph + "_noir.svg")
                .replaceWithText ("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"110\" height=\"44\" viewBox=\"0 0 110 44\"><path d=\"" + d
                                  + "\" fill=\"none\" stroke=\"#141414\" stroke-width=\"1.2\" stroke-linejoin=\"round\"/></svg>\n");
        }
        std::printf ("fonds et glyphes écrits dans %s\n", argv[2]);
        return 0;
    }
    if (juce::String (argv[1]) == "--spark" && argc > 2)
    {
        const juce::File out (argv[2]);
        out.createDirectory();
        for (int psy = 0; psy < 2; ++psy)
            for (int sc : { 1, 2 })
            {
                const auto img = bg::render (bg::makeScene (Attractor::halvorsen, psy ? PsyStyle::eclairs : PsyStyle::none, 427, false), (float) sc);
                juce::File f = out.getChildFile (juce::String ("randspark_halvorsen_") + (psy ? "psy-eclairs" : "sobre") + (sc == 2 ? "@2x" : "") + ".png");
                f.deleteFile();
                juce::FileOutputStream os (f);
                juce::PNGImageFormat().writeImageToStream (img, os);
            }
        const auto d = bg::glyphPath (Attractor::halvorsen, 427);
        for (auto [suf, col] : { std::pair<const char*, const char*> { "noir", "#141414" }, { "blanc", "#f2eee8" } })
            out.getChildFile (juce::String ("glyphe_halvorsen_") + suf + ".svg")
                .replaceWithText ("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"110\" height=\"44\" viewBox=\"0 0 110 44\"><path d=\"" + d
                                  + "\" fill=\"none\" stroke=\"" + col + "\" stroke-width=\"1.2\" stroke-linejoin=\"round\"/></svg>\n");
        std::printf ("fonds et glyphe de RandSpark écrits dans %s\n", argv[2]);
        return 0;
    }
    const juce::File dir (argv[1]);
    const juce::File out = argc > 2 ? juce::File (argv[2]) : juce::File();
    struct Case { const char* name; Attractor a; PsyStyle p; bool rayures; };
    const Case cases[] = {
        { "randlfo_lorenz_sobre", Attractor::lorenz, PsyStyle::none, false },
        { "randlfo_lorenz_psy-neon", Attractor::lorenz, PsyStyle::neon, false },
        { "randsynth_aizawa_sobre", Attractor::aizawa, PsyStyle::none, false },
        { "randsynth_aizawa_psy-taches", Attractor::aizawa, PsyStyle::taches, false },
        { "randguitar_rossler_sobre", Attractor::rossler, PsyStyle::none, false },
        { "randguitar_rossler_psy-arcenciel", Attractor::rossler, PsyStyle::arcenciel, true },
    };
    int bad = 0;
    for (auto& c : cases)
        for (int sc : { 1, 2 })
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto img = bg::render (bg::makeScene (c.a, c.p, 427, c.rayures), (float) sc);
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            const auto refFile = dir.getChildFile (juce::String (c.name) + (sc == 2 ? "@2x.png" : ".png"));
            const auto ref = juce::ImageFileFormat::loadFrom (refFile);
            if (! ref.isValid() || ref.getWidth() != img.getWidth() || ref.getHeight() != img.getHeight())
            {
                std::printf ("%-34s x%d : référence absente ou de taille différente\n", c.name, sc);
                ++bad;
                continue;
            }
            const juce::Image::BitmapData a (img, juce::Image::BitmapData::readOnly), b (ref, juce::Image::BitmapData::readOnly);
            double sum = 0;
            long big = 0;
            const long n = (long) img.getWidth() * img.getHeight();
            for (int y = 0; y < img.getHeight(); ++y)
                for (int x = 0; x < img.getWidth(); ++x)
                {
                    const auto p = a.getPixelColour (x, y), q = b.getPixelColour (x, y);
                    const int d = std::abs (p.getRed() - q.getRed()) + std::abs (p.getGreen() - q.getGreen()) + std::abs (p.getBlue() - q.getBlue());
                    sum += d / 3.0;
                    if (d / 3 > 24) ++big;
                }
            const double mean = sum / (double) n;
            std::printf ("%-34s x%d : écart moyen %.2f / 255, pixels > 24 : %.2f %%, rendu %.0f ms\n", c.name, sc, mean,
                         100.0 * (double) big / (double) n, ms);
            if (mean > 3.0) ++bad;
            if (out != juce::File())
            {
                out.createDirectory();
                juce::FileOutputStream os (out.getChildFile (juce::String (c.name) + (sc == 2 ? "@2x" : "") + "_cpp.png"));
                if (os.openedOk()) { os.setPosition (0); os.truncate(); juce::PNGImageFormat().writeImageToStream (img, os); }
            }
        }
    std::printf (bad == 0 ? "TOUT OK (écart moyen <= 3)\n" : "%d ECART(S)\n", bad);
    return bad == 0 ? 0 : 1;
}
