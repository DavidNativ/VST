// Hôte de vérification : charge le .vst3 compilé, le joue comme un DAW (blocs irréguliers, MIDI en milieu de bloc),
// compare sa sortie au moteur C++ seul, puis enregistre une capture de l'interface.
// Usage : host_check <chemin du .vst3> <capture.png>
#include "../engine/RandSynth.h"
#include "../plugin/PluginProcessor.h"
#include "../plugin/PluginEditor.h"
#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

struct Note { int at, pitch, vel; };

// En VST3, l'hôte ne voit que des identifiants numériques : on cherche le paramètre par son nom.
static void setParam (juce::AudioPluginInstance& p, const juce::String& name, float normalised)
{
    for (auto* prm : p.getParameters())
        if (prm->getName (128) == name) { prm->setValueNotifyingHost (normalised); return; }
    std::printf ("paramètre introuvable : %s\n", name.toRawUTF8());
}

// Guitare de synthèse (Karplus-Strong) : une note pincée toutes les 0,5 s, du mi grave au mi aigu.
static std::vector<float> guitar (int n, double sr)
{
    std::vector<float> out ((size_t) n, 0.0f);
    const double notes[] = { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 };
    uint32_t seed = 12345;
    auto rnd01 = [&seed] { seed = seed * 1664525u + 1013904223u; return (double) (seed >> 8) / 16777216.0; };
    std::vector<double> line;
    size_t pos = 0;
    for (int i = 0; i < n; ++i)
    {
        if (i % (int) (0.5 * sr) == 0)
        {
            const double f = notes[(i / (int) (0.5 * sr)) % 6];
            line.assign ((size_t) (sr / f), 0.0);
            for (auto& v : line) v = rnd01() * 2.0 - 1.0;
            pos = 0;
        }
        if (line.empty()) continue;
        const size_t nx = (pos + 1) % line.size();
        const double y = line[pos];
        line[pos] = 0.996 * 0.5 * (line[pos] + line[nx]);
        pos = nx;
        out[(size_t) i] = (float) (0.3 * y);
    }
    return out;
}

static std::vector<float> gInput;  // entrée audio jouée par play() (variante effet)

// Joue `n` échantillons dans un processeur, blocs irréguliers, MIDI en milieu de bloc ; renvoie le canal gauche et droit.
static std::vector<float> play (juce::AudioProcessor& p, const std::vector<Note>& notes, int n)
{
    const int blocks[] = { 512, 37, 480, 1, 256, 129 };
    juce::AudioBuffer<float> buf (2, 512);
    std::vector<float> out;
    int pos = 0, bi = 0;
    while (pos < n)
    {
        const int bs = juce::jmin (blocks[bi++ % 6], n - pos);
        juce::MidiBuffer midi;
        for (const auto& nt : notes)
            if (nt.at >= pos && nt.at < pos + bs)
                midi.addEvent (nt.vel > 0 ? juce::MidiMessage::noteOn (1, nt.pitch, (juce::uint8) nt.vel)
                                          : juce::MidiMessage::noteOff (1, nt.pitch), nt.at - pos);
        buf.setSize (2, bs, false, false, true);
        buf.clear();
        if (! gInput.empty())
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < bs; ++i)
                    buf.setSample (c, i, gInput[(size_t) (pos + i)]);
        p.processBlock (buf, midi);
        for (int i = 0; i < bs; ++i) { out.push_back (buf.getSample (0, i)); out.push_back (buf.getSample (1, i)); }
        pos += bs;
    }
    return out;
}

static double maxDiff (const std::vector<float>& a, const std::vector<float>& b)
{
    double m = 0.0;
    for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) m = std::max (m, (double) std::fabs (a[i] - b[i]));
    return a.size() == b.size() ? m : 1e9;
}

struct Extra
{
    std::vector<std::pair<juce::String, float>> hosted;        // (nom du paramètre, valeur normalisée)
    std::function<void (rnd::RandSynth&)> engine;               // réglage équivalent du moteur seul
    bool vocoder = false;                                       // vocodeur en marche (réglages par défaut)
    bool tracking = false;                                      // suivi de hauteur en marche (réglages par défaut)
    std::function<void (rnd::VocoderParams&)> voc;              // réglages du vocodeur du moteur seul
};

static bool runCase (juce::AudioPluginFormatManager& fm, const juce::PluginDescription& desc, const char* name,
                     const std::vector<Note>& notes, bool drone, bool os, int n, const Extra& extra = {})
{
    juce::String err;
    const double sr = 44100.0;

    // 1) le .vst3 chargé comme dans un DAW
    auto plug = fm.createPluginInstance (desc, sr, 512, err);
    if (plug == nullptr) { std::printf ("échec de chargement : %s\n", err.toRawUTF8()); return false; }
    setParam (*plug, "Drone", drone ? 1.0f : 0.0f);
    setParam (*plug, juce::String::fromUTF8 ("Suréchantillonnage"), os ? 1.0f : 0.0f);
    for (const auto& [pn, v] : extra.hosted)
        setParam (*plug, pn, v);
    plug->setPlayConfigDetails (RANDSYNTH_FX ? 2 : 0, 2, sr, 512);
    plug->prepareToPlay (sr, 512);

    // 2) la classe du plugin appelée directement, avec les MÊMES valeurs normalisées que le .vst3
    RandSynthProcessor direct;
    auto& hp = plug->getParameters();
    auto& dp = direct.getParameters();
    for (int i = 0; i < dp.size(); ++i)
        dp[i]->setValueNotifyingHost (hp[i]->getValue());
    direct.setPlayConfigDetails (RANDSYNTH_FX ? 2 : 0, 2, sr, 512);
    direct.prepareToPlay (sr, 512);

    // 3) le moteur seul avec les valeurs exactes (sans aller-retour normalisé)
    rnd::RandSynth ref;
    ref.params().drone = drone ? 1 : 0;
    ref.options().oversample = os;
    if (extra.engine) extra.engine (ref);
    ref.prepare (sr);
    std::vector<float> engineOut;
    size_t nr = 0;
    rnd::RandVocoder voc;
    voc.prepare (sr);
    rnd::VocoderParams vp;
    vp.enabled = extra.vocoder;
    vp.flatten = 50.0;
    vp.seed = std::round (ref.lfoParams().seed);          // le processeur donne la graine du LFO aux sources internes
    vp.seedlock = ref.lfoParams().seedlock > 0.5;
    if (extra.voc) extra.voc (vp);
    if (extra.vocoder) { voc.update (vp); voc.reset(); }
    const double dry = RANDSYNTH_FX ? 1.0 : 0.0;  // valeur par défaut de Guitare (dry) / Sidechain (dry)
    rnd::TrackDriver drv;
    drv.prepare (sr);
    rnd::TrackDriverParams tdp;
    tdp.enabled = extra.tracking;
    drv.setParams (tdp);
    for (int i = 0; i < n; ++i)
    {
        if (! extra.tracking)
            while (nr < notes.size() && notes[nr].at <= i) { ref.noteOn (notes[nr].pitch, notes[nr].vel); ++nr; }
        if (extra.tracking)
        {
            const float m = gInput.empty() ? 0.0f : gInput[(size_t) i] * 0.5f + gInput[(size_t) i] * 0.5f;
            drv.process ((double) m, ref);
        }
        double l, r;
        ref.renderSample (l, r);
        const double in = gInput.empty() ? 0.0 : (double) gInput[(size_t) i];
        if (extra.vocoder)
        {
            // le processeur reçoit l'entrée en float, en fait la moyenne des deux canaux (en float)
            const float m = (float) (gInput.empty() ? 0.0f : gInput[(size_t) i] * 0.5f + gInput[(size_t) i] * 0.5f);
            voc.setFormantMod (ref.vocFormantMod());
            voc.process ((double) m, l, r, l, r);
        }
        if (dry > 0.0) { l += dry * in; r += dry * in; }
        engineOut.push_back ((float) l); engineOut.push_back ((float) r);
    }
    // le processeur direct aux valeurs exactes (pas d'aller-retour) doit coller au moteur
    RandSynthProcessor exact;
    for (auto* prm : exact.getParameters())
        if (auto* wid = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm))
        {
            if (wid->paramID == "drone") prm->setValueNotifyingHost (drone ? 1.0f : 0.0f);
            if (wid->paramID == "oversample") prm->setValueNotifyingHost (os ? 1.0f : 0.0f);
        }
    for (const auto& [pn, v] : extra.hosted)
        for (auto* prm : exact.getParameters())
            if (prm->getName (128) == pn) prm->setValueNotifyingHost (v);
    exact.setPlayConfigDetails (RANDSYNTH_FX ? 2 : 0, 2, sr, 512);
    exact.prepareToPlay (sr, 512);

    const auto vOut = play (*plug, notes, n);
    const auto dOut = play (direct, notes, n);
    const auto eOut = play (exact, notes, n);
    plug->releaseResources();

    double peak = 0.0;
    for (float v : vOut) peak = std::max (peak, (double) std::fabs (v));
    const double dVst = maxDiff (vOut, dOut), dEng = maxDiff (eOut, engineOut);
    const bool ok = dVst == 0.0 && dEng < 1e-7 && peak > 0.05;
    std::printf ("%-30s %s  .vst3 vs classe : %.1e   classe vs moteur : %.1e   crête %.3f\n", name, ok ? "OK  " : "ECHEC", dVst, dEng, peak);
    return ok;
}

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("usage : host_check <plugin.vst3> <capture.png>\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());

    juce::OwnedArray<juce::PluginDescription> found;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (found, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    if (found.isEmpty()) { std::printf ("aucun plugin trouvé\n"); return 1; }
    const auto& d = *found[0];
    std::printf ("plugin : %s (%s) instrument=%d entrées=%d sorties=%d\n", d.name.toRawUTF8(), d.pluginFormatName.toRawUTF8(),
                 (int) d.isInstrument, d.numInputChannels, d.numOutputChannels);

    {
        juce::String e2;
        auto p = fm.createPluginInstance (d, 44100.0, 512, e2);
        juce::StringArray names;
        for (auto* prm : p->getParameters())
            if (! prm->getName (64).startsWith ("MIDI CC")) names.add (prm->getName (64) + "=" + prm->getCurrentValueAsText());
        std::printf ("paramètres vus par l'hôte : %s\n", names.joinIntoString (" | ").toRawUTF8());
    }

    bool ok = true;
#if RANDSYNTH_FX
    gInput = guitar (88200, 44100.0);
    {
        Extra e;
        ok &= runCase (fm, d, "FX : guitare en dry, synthé MIDI", { { 0, 48, 100 }, { 44100, 48, 0 } }, false, false, 88200, e);
        e.hosted = { { "Vocodeur", 1.0f } };
        e.vocoder = true;
        ok &= runCase (fm, d, "FX : guitare -> vocodeur (drone)", {}, true, false, 88200, e);
        ok &= runCase (fm, d, "FX : vocodeur + drone x2", {}, true, true, 88200, e);
        Extra t;
        t.hosted = { { "Suivi", 1.0f } };
        t.tracking = true;
        ok &= runCase (fm, d, "FX : la guitare joue le synthé (suivi)", { { 0, 60, 100 }, { 30000, 60, 0 } }, false, false, 88200, t);
    }
    if (! ok) return 1;
#endif
    const std::vector<Note> notes = { { 100, 48, 100 }, { 9000, 52, 80 }, { 9001, 55, 90 }, { 20000, 48, 0 },
                                      { 20513, 60, 127 }, { 30000, 64, 70 }, { 30001, 67, 70 }, { 30002, 71, 70 },
                                      { 40000, 52, 0 }, { 41000, 55, 0 }, { 50000, 60, 0 }, { 60000, 64, 0 } };
    ok &= runCase (fm, d, "notes (5 notes, vol de voix)", notes, false, false, 88200);
    ok &= runCase (fm, d, "notes + suréchantillonnage x2", notes, false, true, 88200);
    ok &= runCase (fm, d, "drone x2", {}, true, true, 44100);
    {
        // LFO par voix sur Hauteur (Prof. 20 %) et LFO sur Dispersion, en drone et avec des notes
        Extra e;
        e.hosted = { { "LFO Mode", 1.0f }, { "Mod 1 Cible", 1.0f / (rnd::ModTargetCount - 1) }, { "Mod 1 Prof.", 0.6f },
                     { "Mod 2 Cible", 2.0f / (rnd::ModTargetCount - 1) }, { "Mod 2 Prof.", 0.8f } };
        e.engine = [] (rnd::RandSynth& s)
        {
            s.modParams().perVoice = true;
            s.modParams().slots[0] = { rnd::ModPitch, 20, 50 };
            s.modParams().slots[1] = { rnd::ModSpread, 60, 50 };
        };
        ok &= runCase (fm, d, "LFO par voix (Hauteur, Disp.)", notes, true, false, 88200, e);
        e.hosted[0].second = 0.0f;
        e.engine = [] (rnd::RandSynth& s)
        {
            s.modParams().slots[0] = { rnd::ModPitch, 20, 50 };
            s.modParams().slots[1] = { rnd::ModSpread, 60, 50 };
        };
        ok &= runCase (fm, d, "LFO global (Hauteur, Disp.)", notes, false, true, 88200, e);
    }
    {
        // vocodeur piloté sans guitare : source Voyelles (LFO interne), formants modulés par le RandLFO (mode par
        // voix : la cible Formants suit quand même le LFO global), puis source Bruit
        Extra e;
        e.vocoder = true;
        e.hosted = { { "Vocodeur", 1.0f }, { "Voc. Source", 0.5f }, { "LFO Mode", 1.0f },
                     { "Mod 1 Cible", (float) rnd::ModVocFormant / (rnd::ModTargetCount - 1) }, { "Mod 1 Prof.", 0.6f } };
        e.engine = [] (rnd::RandSynth& s)
        {
            s.modParams().perVoice = true;
            s.modParams().slots[0] = { rnd::ModVocFormant, 20, 50 };
        };
        e.voc = [] (rnd::VocoderParams& v) { v.source = rnd::VocVowels; };
        ok &= runCase (fm, d, "vocodeur Voyelles + LFO -> Formants (drone)", {}, true, false, 88200, e);
        e.hosted = { { "Vocodeur", 1.0f }, { "Voc. Source", 1.0f } };
        e.engine = nullptr;
        e.voc = [] (rnd::VocoderParams& v) { v.source = rnd::VocNoise; };
        ok &= runCase (fm, d, "vocodeur Bruit (drone)", {}, true, false, 88200, e);
    }
    gInput.clear();

    // capture de l'interface (classe du plugin : l'éditeur d'un .vst3 hébergé est une vue native non capturable)
    {
        RandSynthProcessor proc;
        for (auto* prm : proc.getParameters())
            if (auto* wid = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm))
                if ((wid->paramID == "drone" && (argc <= 4 || juce::String (argv[4]).getIntValue() != 3))
                    || (RANDSYNTH_FX && (wid->paramID == "voc_on" || wid->paramID == "trk_on")))
                    prm->setValueNotifyingHost (1.0f);
        proc.setPlayConfigDetails (RANDSYNTH_FX ? 2 : 0, 2, 44100.0, 512);
        proc.prepareToPlay (44100.0, 512);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        const auto gtr = guitar (512 * 300, 44100.0);
        for (int i = 0; i < 300; ++i)
        {
            buf.clear();
            if (RANDSYNTH_FX)
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < 512; ++k) buf.setSample (c, k, gtr[(size_t) (i * 512 + k)]);
            proc.processBlock (buf, midi);
        }
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        for (int i = 0; i < 10; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        const float scale = argc > 3 ? juce::String (argv[3]).getFloatValue() : 1.0f;
        if (scale != 1.0f) ed->setSize (juce::roundToInt (ed->getWidth() * scale), juce::roundToInt (ed->getHeight() * scale));
        if (argc > 4)
        {
            if (auto* re = dynamic_cast<RandSynthEditor*> (ed.get())) re->showPage (juce::String (argv[4]).getIntValue());
            for (int i = 0; i < 10; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        }
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("capture : %dx%d -> %s\n", img.getWidth(), img.getHeight(), out.getFullPathName().toRawUTF8());
    }
    return ok ? 0 : 1;
}
