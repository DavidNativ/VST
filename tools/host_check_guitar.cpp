// Hôte de vérification de RandGuitar : le .vst3 joué comme dans un DAW (blocs irréguliers, guitare en entrée)
// doit donner exactement la sortie de la classe du plugin, puis du moteur seul ; latence déclarée ; captures.
// Usage : host_check_guitar <RandGuitar.vst3> <capture_distorsion.png> <capture_granulaire.png>
#include "../engine/RandGuitar.h"
#include "../plugin_guitar/GuitarEditor.h"
#include "../plugin_guitar/GuitarProcessor.h"
#include "../tests/guitar_synth.h"

#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>

static std::vector<float> guitarInput (int n, double sr)
{
    gtr::String s (sr);
    std::mt19937 rng (21);
    std::vector<float> x;
    int k = 0;
    while ((int) x.size() < n)
    {
        s.pluck (40 + (k * 5) % 30, 0.3 + 0.1 * (k % 4), rng);
        for (int i = 0; i < (int) (0.35 * sr) && (int) x.size() < n; ++i) x.push_back ((float) (0.4 * s.tick()));
        ++k;
    }
    return x;
}

static std::vector<float> play (juce::AudioProcessor& p, const std::vector<float>& in)
{
    const int blocks[] = { 512, 37, 480, 1, 256, 129 };
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    std::vector<float> out;
    int pos = 0, bi = 0;
    const int n = (int) in.size();
    while (pos < n)
    {
        const int bs = juce::jmin (blocks[bi++ % 6], n - pos);
        buf.setSize (2, bs, false, false, true);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < bs; ++i) buf.setSample (c, i, in[(size_t) (pos + i)] * (c == 0 ? 1.0f : 0.8f));
        p.processBlock (buf, midi);
        for (int i = 0; i < bs; ++i) { out.push_back (buf.getSample (0, i)); out.push_back (buf.getSample (1, i)); }
        pos += bs;
    }
    return out;
}

static void setByName (juce::AudioProcessor& p, const juce::String& name, float norm)
{
    for (auto* prm : p.getParameters())
        if (prm->getName (128) == name) { prm->setValueNotifyingHost (norm); return; }
    std::printf ("paramètre introuvable : %s\n", name.toRawUTF8());
}

int main (int argc, char** argv)
{
    if (argc < 4) { std::printf ("usage : host_check_guitar <RandGuitar.vst3> <dist.png> <gran.png>\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());
    juce::OwnedArray<juce::PluginDescription> found;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (found, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    if (found.isEmpty()) { std::printf ("aucun plugin trouvé\n"); return 1; }
    const double sr = 44100.0;
    const auto in = guitarInput ((int) (sr * 4), sr);
    bool ok = true;

    struct Case { const char* name; std::vector<std::pair<const char*, float>> params; std::function<void (rnd::GuitarParams&)> engine; int os; };
    const std::vector<Case> cases = {
        { "défauts (distorsion x4 -> granulaire)", {}, [] (rnd::GuitarParams&) {}, 4 },
        { "granulaire -> distorsion, 3 couches, x2",
          { { "Ordre", 1.0f }, { "Gran. Couches", 2.0f / 3.0f }, { "Dist. Qualité", 0.5f } },
          [] (rnd::GuitarParams& g) { g.order = 1; g.gran.layers = 3; }, 2 },
        { "mode Attaque (les deux modules), Dirty x1",
          { { "Dist. Déclenchement", 1.0f }, { "Gran. Déclenchement", 1.0f }, { "Dist. Qualité", 0.0f } },
          [] (rnd::GuitarParams& g) { g.dist.clock.mode = 2; g.gran.clock.mode = 2; }, 1 },
    };

    for (const auto& c : cases)
    {
        juce::String err;
        auto plug = fm.createPluginInstance (*found[0], sr, 512, err);
        if (plug == nullptr) { std::printf ("échec de chargement : %s\n", err.toRawUTF8()); return 1; }
        for (const auto& [n, v] : c.params) setByName (*plug, juce::String::fromUTF8 (n), v);
        plug->setPlayConfigDetails (2, 2, sr, 512);
        plug->prepareToPlay (sr, 512);
        const int lat = plug->getLatencySamples();

        RandGuitarProcessor direct;
        for (int i = 0; i < direct.getParameters().size(); ++i)
            direct.getParameters()[i]->setValueNotifyingHost (plug->getParameters()[i]->getValue());
        direct.setPlayConfigDetails (2, 2, sr, 512);
        direct.prepareToPlay (sr, 512);

        // moteur seul, réglages équivalents
        rnd::GuitarParams gp;
        gp.dist.clock.grid = 1; gp.gran.clock.grid = 1;  // défauts du plugin (1/16)
        gp.gran.mix = 60.0;                                // défaut du plugin
        c.engine (gp);
        rnd::RandGuitar eng;
        eng.prepare (sr, c.os);
        eng.setParams (gp);
        eng.resetEvents();
        std::vector<float> engOut;
        for (size_t i = 0; i < in.size(); ++i)
        {
            double l = in[i], r = (double) (in[i] * 0.8f);
            rnd::EventContext ctx;
            eng.process (l, r, ctx);
            engOut.push_back ((float) l); engOut.push_back ((float) r);
        }

        const auto a = play (*plug, in), b = play (direct, in);
        double dv = 0, de = 0, peak = 0;
        for (size_t i = 0; i < a.size(); ++i)
        {
            dv = std::max (dv, (double) std::fabs (a[i] - b[i]));
            de = std::max (de, (double) std::fabs (b[i] - engOut[i]));
            peak = std::max (peak, (double) std::fabs (a[i]));
        }
        const bool good = dv == 0.0 && de < 1e-6 && lat == 28 && peak > 0.01;
        std::printf ("%-44s %s  .vst3 vs classe %.1e, classe vs moteur %.1e, latence déclarée %d, crête %.3f\n", c.name,
                     good ? "OK  " : "ECHEC", dv, de, lat, peak);
        ok = ok && good;
        plug->releaseResources();
    }

    // captures (classe du plugin)
    for (int page = 0; page < 2; ++page)
    {
        RandGuitarProcessor proc;
        if (page == 1)
            for (auto* prm : proc.getParameters())
                if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm))
                    if (w->paramID == "g_layers") prm->setValueNotifyingHost (1.0f);  // 4 couches
        proc.setPlayConfigDetails (2, 2, sr, 512);
        proc.prepareToPlay (sr, 512);
        play (proc, in);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        if (auto* ge = dynamic_cast<RandGuitarEditor*> (ed.get())) ge->showPage (page);
        ed->setVisible (true);
        for (int i = 0; i < 10; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2 + page]);
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("capture : %s\n", out.getFullPathName().toRawUTF8());
    }
    return ok ? 0 : 1;
}
