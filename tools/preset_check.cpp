// Vérification des presets d'usine : chaque PARAM du fichier existe et sa valeur est dans la plage, le rendu
// (6 s, guitare de synthèse en entrée) est fini, non muet et sans crête excessive. Teste aussi
// l'enregistrement d'un preset utilisateur puis son rechargement (valeurs identiques).
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static void setEnv (const char* k, const char* v)
{
#if JUCE_WINDOWS
    _putenv_s (k, v);
#else
    if (v[0] == 0) unsetenv (k); else setenv (k, v, 1);
#endif
}

#if PRESET_FLAMENCO
 #include "../plugin_flamenco/FlamencoProcessor.h"
using Proc = RandFlamencoProcessor;
static constexpr int kIns = 2;
#elif PRESET_TARAF
 #include "../plugin_taraf/TarafProcessor.h"
using Proc = RandTarafProcessor;
static constexpr int kIns = 2;
#elif PRESET_SPARK
 #include "../plugin_spark/SparkProcessor.h"
using Proc = RandSparkProcessor;
static constexpr int kIns = 2;
#elif PRESET_GUITAR
 #include "../plugin_guitar/GuitarProcessor.h"
using Proc = RandGuitarProcessor;
static constexpr int kIns = 2;
#else
 #include "../plugin/PluginProcessor.h"
using Proc = RandSynthProcessor;
static constexpr int kIns = RANDSYNTH_FX ? 2 : 0;
#endif

namespace
{
// guitare de synthèse : notes pincées (dent de scie filtrée, décroissance) toutes les 0,5 s
float guitar (int n, double sr)
{
    static const double f[] = { 110.0, 146.83, 196.0, 246.94, 329.63, 196.0 };
    const int len = (int) (0.5 * sr);
    const int k = (n / len) % 6;
    const double t = (n % len) / sr;
    const double ph = std::fmod (t * f[k], 1.0);
    return (float) (0.3 * std::exp (-t * 4.0) * (2.0 * ph - 1.0));
}

struct Level { double peak = 0, rms = 0; bool finite = true; };

// RANDM4L_DEMO_DIR : écrit aussi le rendu de chaque preset en WAV 24 bits (démos d'écoute)
juce::AudioBuffer<float>* demoCapture = nullptr;

Level render (Proc& p, double sr, double seconds)
{
    p.setPlayConfigDetails (kIns, 2, sr, 512);
    p.prepareToPlay (sr, 512);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    Level L;
    double sum = 0;
    long cnt = 0;
    const int total = (int) (seconds * sr);
    for (int pos = 0; pos < total; pos += 512)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float g = kIns > 0 ? guitar (pos + i, sr) : 0.0f;
            buf.setSample (0, i, g);
            buf.setSample (1, i, g);
        }
        midi.clear();
        p.processBlock (buf, midi);
        if (demoCapture != nullptr && pos + 512 <= demoCapture->getNumSamples())
            for (int c = 0; c < 2; ++c)
                demoCapture->copyFrom (c, pos, buf, c, 0, 512);
        if (pos < total / 3)
            continue;  // laisse passer la mise en route
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
            {
                const double v = buf.getSample (c, i);
                if (! std::isfinite (v))
                    L.finite = false;
                L.peak = std::max (L.peak, std::abs (v));
                sum += v * v;
                ++cnt;
            }
    }
    p.releaseResources();
    L.rms = std::sqrt (sum / (double) std::max (1L, cnt));
    return L;
}

double db (double v) { return 20.0 * std::log10 (std::max (v, 1.0e-9)); }
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    // dossier utilisateur isolé pour le test d'enregistrement
    auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("randm4l_preset_check");
    tmp.deleteRecursively();
    tmp.getChildFile ("Documents").createDirectory();
    setEnv ("HOME", tmp.getFullPathName().toRawUTF8());
    setEnv ("XDG_DOCUMENTS_DIR", tmp.getChildFile ("Documents").getFullPathName().toRawUTF8());
    setEnv ("RANDM4L_NO_STARTUP_PRESET", "1");  // pas de preset de démarrage

    int failures = 0;
    Proc p;
    const auto entries = p.presets.list();
    std::printf ("%s : %d presets d'usine\n", p.getName().toRawUTF8(), (int) entries.size());

    std::map<juce::String, juce::RangedAudioParameter*> byId;
    for (auto* prm : p.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            byId[rp->paramID] = rp;

    for (auto& e : entries)
    {
        if (e.user)
            continue;
        // contenu : identifiants et plages
        p.presets.resetToDefaults();
        if (! p.presets.load (e))
        {
            std::printf ("  ECHEC chargement : %s\n", e.name.toRawUTF8());
            ++failures;
            continue;
        }
        int bad = 0;
        if (auto x = p.presets.xmlFor (e))
            for (auto* c : x->getChildWithTagNameIterator ("PARAM"))
            {
                const auto pid = c->getStringAttribute ("id");
                const double v = c->getDoubleAttribute ("value");
                auto it = byId.find (pid);
                if (it == byId.end())
                {
                    std::printf ("  %s : paramètre inconnu %s\n", e.name.toRawUTF8(), pid.toRawUTF8());
                    ++bad;
                    continue;
                }
                const auto& r = it->second->getNormalisableRange();
                const double got = it->second->convertFrom0to1 (it->second->getValue());
                if (v < r.start - 1e-6 || v > r.end + 1e-6 || std::abs (got - v) > 1e-3 * std::max (1.0, std::abs (v)))
                {
                    std::printf ("  %s : %s = %g hors plage ou mal appliqué (%g)\n", e.name.toRawUTF8(), pid.toRawUTF8(), v, got);
                    ++bad;
                }
            }
        const auto demoDir = juce::SystemStats::getEnvironmentVariable ("RANDM4L_DEMO_DIR", {});
        juce::AudioBuffer<float> cap (2, (int) (6.0 * 48000.0));
        cap.clear();
        demoCapture = demoDir.isNotEmpty() ? &cap : nullptr;
        const Level L = render (p, 48000.0, 6.0);
        demoCapture = nullptr;
        if (demoDir.isNotEmpty())
        {
            const auto f = juce::File (demoDir).getChildFile (juce::File::createLegalFileName (p.getName() + " - " + e.name) + ".wav");
            f.deleteFile();
            std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
            juce::WavAudioFormat wav;
            const auto opts = juce::AudioFormatWriterOptions{}.withSampleRate (48000.0).withNumChannels (2).withBitsPerSample (24);
            if (os != nullptr)
                if (auto w = wav.createWriterFor (os, opts))
                    w->writeFromAudioSampleBuffer (cap, 0, cap.getNumSamples());
        }
        // sans entrée (variante instrument, pas de sidechain) un preset piloté par la guitare reste muet : normal
        bool needsGuitar = false;
        if (auto x = p.presets.xmlFor (e))
        {
            auto val = [&] (const char* pid) { auto* c = x->getChildByAttribute ("id", pid); return c ? c->getDoubleAttribute ("value") : 0.0; };
            needsGuitar = val ("trk_on") > 0.5 || (val ("voc_on") > 0.5 && val ("voc_source") < 0.5);
        }
        const bool silent = L.rms < 1.0e-4 && ! (kIns == 0 && needsGuitar);   // < -80 dB
        const bool hot = L.peak > 1.5;
        const bool ok = L.finite && ! silent && ! hot && bad == 0;
        if (! ok)
            ++failures;
        std::printf ("  %-26s %-22s crête %6.1f dBFS  RMS %6.1f dBFS  %s\n", e.name.toRawUTF8(), e.category.toRawUTF8(),
                     db (L.peak), db (L.rms), ok ? "OK" : (! L.finite ? "NON FINI" : silent ? "MUET" : "TROP FORT"));
    }

    // enregistrement / rechargement d'un preset utilisateur
    {
        p.presets.load (entries.front());
        auto* first = byId.begin()->second;
        std::vector<float> before;
        for (auto* prm : p.getParameters()) before.push_back (prm->getValue());
        const auto r = p.presets.save ("Essai / test");
        const auto file = p.presets.fileFor ("Essai / test");
        bool ok = r.wasOk() && file.existsAsFile() && p.presets.currentIsUser() && ! p.presets.isDirty();
        first->setValueNotifyingHost (first->getValue() > 0.5f ? 0.1f : 0.9f);
        ok = ok && p.presets.isDirty();
        bool found = false;
        for (auto& e : p.presets.list())
            if (e.user && e.name == p.presets.currentName())
            {
                found = p.presets.load (e);
                break;
            }
        int diff = 0, i = 0;
        for (auto* prm : p.getParameters())
            if (std::abs (prm->getValue() - before[(size_t) i++]) > 1e-4f)
                ++diff;
        ok = ok && found && diff <= 1 && ! p.presets.isDirty();  // seul lfo_reset/reset (exclus) peut différer
        std::printf ("enregistrer -> modifier -> recharger : %s (%s, %d écart)\n", ok ? "OK" : "ECHEC",
                     file.getFileName().toRawUTF8(), diff);
        if (! ok) ++failures;
        // état de l'hôte : le nom du preset est conservé
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        Proc q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool st = q.presets.currentName() == p.presets.currentName() && ! q.presets.isDirty();
        std::printf ("nom du preset dans la session : %s (%s)\n", st ? "OK" : "ECHEC", q.presets.currentName().toRawUTF8());
        if (! st) ++failures;
        // preset de démarrage : une nouvelle instance le charge
        setEnv ("RANDM4L_NO_STARTUP_PRESET", "");
        for (auto& e : p.presets.list())
            if (e.user) p.presets.setStartup (&e);
        Proc s2;
        const bool su = s2.presets.currentName() == p.presets.currentName() && s2.presets.currentIsUser();
        std::printf ("preset de démarrage : %s\n", su ? "OK" : "ECHEC");
        if (! su) ++failures;
        p.presets.setStartup (nullptr);
        for (auto& e : p.presets.list())
            if (e.user) p.presets.remove (e);
    }
    std::printf (failures == 0 ? "TOUT OK\n" : "%d ECHEC(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
