#include "Parameters.h"
#include "ParamHelpers.h"

namespace rsparams
{
using namespace paramhelp;


juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    // Événements (durées en périodes de la note)
    l.add (periods (id::durlo, "Pér. min", 1.0f));
    l.add (periods (id::durhi, "Pér. max", 8.0f));
    l.add (choice (id::durdist, "Distribution", { "Log", "Expo" }, 0));
    l.add (toggle (id::intper, "Entières", false));
    l.add (pct (id::smoo, "Lissage", 0, 50, 10));

    // Hauteur / amplitude / départ
    l.add (std::make_unique<APF> (juce::ParameterID { id::spread, kVersion }, utf8 ("Dispersion"), range (0, 24, 0.01f), 0.0f,
                                  juce::AudioParameterFloatAttributes()
                                      .withLabel ("dt")
                                      .withStringFromValueFunction ([] (float v, int) { return fmt (v, 2, " dt"); })));
    l.add (toggle (id::harm, "Harmoniques", false));
    l.add (pct (id::amplo, "Amp min", 0, 100, 30));
    l.add (pct (id::amphi, "Amp max", 0, 100, 100));
    l.add (choice (id::startmode, "Départ", { utf8 ("Décal."), "Phase" }, 1));
    l.add (pct (id::pull, "Rappel", 0, 100, 30));

    // Formes (poids relatifs)
    l.add (pct (id::wsin, "Sinus", 0, 100, 100));
    l.add (pct (id::wtri, "Triangle", 0, 100, 100));
    l.add (pct (id::wsaw, "Rampe montante", 0, 100, 100));
    l.add (pct (id::wramp, "Rampe descendante", 0, 100, 100));
    l.add (pct (id::wsqr, "Carré", 0, 100, 0));
    l.add (pct (id::wsil, "Silence", 0, 100, 0));

    // Enveloppe
    l.add (ms (id::atk, "Attaque", 0.5f, 2000.0f, 5.0f));
    l.add (ms (id::rel, "Release", 1.0f, 5000.0f, 200.0f));

    // Graine
    l.add (std::make_unique<API> (juce::ParameterID { id::seed, kVersion }, utf8 ("Graine"), 0, 9999, 1));
    l.add (toggle (id::seedlock, "Graine fixe", true));

    // Drone
    l.add (toggle (id::drone, "Drone", false));
    l.add (std::make_unique<APF> (juce::ParameterID { id::dpitch, kVersion }, utf8 ("Hauteur drone"), range (24, 108, 0.01f), 48.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                  {
                                      const int n = juce::roundToInt (v);
                                      const int c = juce::roundToInt ((v - (float) n) * 100.0f);
                                      auto s = juce::MidiMessage::getMidiNoteName (n, true, true, 3);  // C3 = 60, convention Live
                                      return c == 0 ? s : s + (c > 0 ? " +" : " ") + juce::String (c) + " c";
                                  })));
    l.add (std::make_unique<APF> (juce::ParameterID { id::detune, kVersion }, utf8 ("Désaccord"), range (0, 100, 0.1f), 12.0f,
                                  juce::AudioParameterFloatAttributes()
                                      .withLabel ("cents")
                                      .withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " c"); })));
    l.add (std::make_unique<API> (juce::ParameterID { id::dvoices, kVersion }, utf8 ("Voix drone"), 1, 4, 2));

    // Sortie
    l.add (pct (id::clean, "Dirty/Clean", 0, 100, 50));
    l.add (choice (id::oversample, "Suréchantillonnage", { "Off", "x2" }, 0, false));
    l.add (pct (id::width, "Largeur", 0, 100, 50));
    l.add (pct (id::vol, "Volume", 0, 100, 50));
    // Coupe-bas de sortie (12 dB/oct, Butterworth). 20 Hz = Off.
    l.add (std::make_unique<APF> (juce::ParameterID { id::hpf, kVersion }, utf8 ("Coupe-bas"), range (20.0f, 2000.0f, 0.0f, 1.0f / 3.0f), 20.0f,
                                  juce::AudioParameterFloatAttributes()
                                      .withLabel ("Hz")
                                      .withStringFromValueFunction ([] (float v, int)
                                                                    { return v <= 20.5f ? juce::String ("Off") : fmt (v, v < 100.0f ? 1 : 0, " Hz"); })));

    // ---- LFO interne (réglages et plages de RandLFO)
    l.add (msLong (id::lfoDurlo, "LFO Durée min", 10.0f, 60000.0f, 250.0f));
    l.add (msLong (id::lfoDurhi, "LFO Durée max", 10.0f, 60000.0f, 2000.0f));
    l.add (choice (id::lfoDurdist, "LFO Distribution", { "Log", "Expo" }, 0));
    l.add (toggle (id::lfoSync, "LFO Sync", false));
    l.add (choice (id::lfoGrid, "LFO Grille", { "1/32", "1/16", "1/8", "1/4", "1/2", utf8 ("1 mes.") }, 3));
    l.add (choice (id::lfoFrqmode, "LFO Mode fréq.", { "Hz", "Cycles" }, 0));
    l.add (skewed (id::lfoFrqlo, "LFO Fréq min", 0.01f, 40.0f, 0.2f, " Hz"));
    l.add (skewed (id::lfoFrqhi, "LFO Fréq max", 0.01f, 40.0f, 4.0f, " Hz"));
    l.add (skewed (id::lfoCyclo, "LFO Cycles min", 0.05f, 32.0f, 0.5f, ""));
    l.add (skewed (id::lfoCychi, "LFO Cycles max", 0.05f, 32.0f, 2.0f, ""));
    l.add (pct (id::lfoAmplo, "LFO Amp min", 0, 100, 30));
    l.add (pct (id::lfoAmphi, "LFO Amp max", 0, 100, 100));
    l.add (choice (id::lfoStartmode, "LFO Départ", { utf8 ("Décal."), "Phase" }, 0));
    l.add (pct (id::lfoPull, "LFO Rappel", 0, 100, 30));
    l.add (pct (id::lfoSmoo, "LFO Lissage", 0, 50, 20));
    l.add (pct (id::lfoWsin, "LFO Sinus", 0, 100, 100));
    l.add (pct (id::lfoWtri, "LFO Triangle", 0, 100, 100));
    l.add (pct (id::lfoWsaw, "LFO Rampe montante", 0, 100, 100));
    l.add (pct (id::lfoWramp, "LFO Rampe descendante", 0, 100, 100));
    l.add (pct (id::lfoWsqr, "LFO Carré", 0, 100, 0));
    l.add (pct (id::lfoWsil, "LFO Silence", 0, 100, 0));
    l.add (std::make_unique<API> (juce::ParameterID { id::lfoSeed, kVersion }, utf8 ("LFO Graine"), 0, 9999, 1));
    l.add (toggle (id::lfoSeedlock, "LFO Graine fixe", true));
    l.add (toggle (id::lfoReset, "LFO Reset", false));
    l.add (choice (id::lfoMode, "LFO Mode", { "Global", "Par voix" }, 0));

    // ---- vocodeur (modulateur : entrée de la piste en variante effet, sidechain en variante instrument)
    l.add (toggle (id::vocOn, "Vocodeur", false));
    l.add (choice (id::vocBands, "Voc. Bandes", { "8", "16", "24", "32" }, 1));
    l.add (skewed (id::vocFmin, "Voc. Fréq min", 20.0f, 2000.0f, 100.0f, " Hz"));
    l.add (skewed (id::vocFmax, "Voc. Fréq max", 1000.0f, 20000.0f, 8000.0f, " Hz"));
    l.add (std::make_unique<APF> (juce::ParameterID { id::vocWidth, kVersion }, utf8 ("Voc. Largeur"), range (0.25f, 4.0f, 0.0f, 0.5f), 1.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return fmt (v, 2, " x"); })));
    l.add (ms (id::vocAttack, "Voc. Attaque", 0.1f, 200.0f, 5.0f));
    l.add (ms (id::vocRelease, "Voc. Release", 1.0f, 2000.0f, 60.0f));
    l.add (std::make_unique<APF> (juce::ParameterID { id::vocFormant, kVersion }, utf8 ("Voc. Formants"), range (-24, 24, 0.01f), 0.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + fmt (v, 1, " dt"); })));
    l.add (pct (id::vocFlatten, "Voc. Aplatissement", 0, 100, 50));
    l.add (toggle (id::vocAuto, "Voc. Niveau auto", true));
    // source de pilotage (v0.6) : la guitare, ou une modulation interne (voyelles + LFO, bruit aléatoire)
    l.add (choice (id::vocSource, "Voc. Source", { "Guitare", "Voyelles (LFO)", utf8 ("Bruit (aléatoire)") }, 0));
    l.add (std::make_unique<APF> (juce::ParameterID { id::vocVowel, kVersion }, utf8 ("Voc. Voyelle"), range (0, 100, 0.1f), 0.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                  {
                                      static const char* n[] = { "A", "E", "I", "O", "U" };
                                      const float p = v * 0.04f;
                                      const int i = juce::jlimit (0, 4, (int) std::lround (p));
                                      return std::abs (p - (float) i) < 0.05f ? juce::String (n[i])
                                                                             : juce::String (n[juce::jlimit (0, 3, (int) p)]) + "-" + n[juce::jlimit (1, 4, (int) p + 1)];
                                  })));
    l.add (skewed (id::vocVowelRate, "Voc. Vitesse voyelles", 0.02f, 20.0f, 0.5f, " Hz"));
    l.add (pct (id::vocVowelDepth, "Voc. Prof. voyelles", 0, 100, 50));
    l.add (choice (id::vocVowelShape, "Voc. Forme voyelles", { "Sinus", "Triangle", utf8 ("Aléatoire") }, 0));
    l.add (skewed (id::vocNoiseRate, "Voc. Vitesse bruit", 0.1f, 50.0f, 4.0f, " Hz"));
    l.add (pct (id::vocNoiseDensity, "Voc. Densité bruit", 0, 100, 50));
    l.add (pct (id::vocSib, "Voc. Sibilances", 0, 100, 0));
    l.add (pct (id::vocMix, "Voc. Mix", 0, 100, 100));
    l.add (std::make_unique<APF> (juce::ParameterID { id::vocGain, kVersion }, utf8 ("Voc. Gain"), range (-24, 24, 0.1f), 0.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + fmt (v, 1, " dB"); })));
#if RANDSYNTH_FX
    l.add (pct (id::vocDry, "Guitare (dry)", 0, 100, 100));  // variante effet : la guitare passe par défaut
#else
    l.add (pct (id::vocDry, "Sidechain (dry)", 0, 100, 0));
#endif

    // ---- suivi de hauteur : la guitare (entrée de piste en variante effet, sidechain en instrument) joue le synthé
    l.add (toggle (id::trkOn, "Suivi", false));
    l.add (std::make_unique<APF> (juce::ParameterID { id::trkSens, kVersion }, utf8 ("Suivi Sensibilité"), range (-70, -10, 0.1f), -45.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " dB"); })));
    l.add (pct (id::trkConf, "Suivi Confiance", 0, 100, 60));
    l.add (choice (id::trkLegato, "Suivi Legato", { "Rejoue", "Glisse" }, 0));
    l.add (ms (id::trkGlide, "Suivi Glisse", 0.0f, 1000.0f, 0.0f));
    l.add (choice (id::trkQuant, "Suivi Quantif.", { "Off", utf8 ("Demi-ton") }, 0));
    l.add (std::make_unique<API> (juce::ParameterID { id::trkOct, kVersion }, "Suivi Octave", -2, 2, 0));
    l.add (std::make_unique<API> (juce::ParameterID { id::trkTransp, kVersion }, "Suivi Transpo", -12, 12, 0));

    for (int i = 0; i < 3; ++i)
    {
        const auto n = juce::String (i + 1);
        l.add (std::make_unique<APC> (juce::ParameterID { id::modTarget (i), kVersion }, "Mod " + n + " Cible", modTargetNames(), 0));
        l.add (std::make_unique<APF> (juce::ParameterID { id::modDepth (i), kVersion }, "Mod " + n + " Prof.", range (-100, 100, 0.1f), 100.0f,
                                      juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " %"); })));
        l.add (std::make_unique<APF> (juce::ParameterID { id::modOffset (i), kVersion }, "Mod " + n + " Offset", range (0, 100, 0.1f), 50.0f,
                                      juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " %"); })));
    }

    // ---- ajoutés après la v0.11 : toujours en fin de liste (sessions et automations existantes)
    l.add (toggle (id::lfoOn, "LFO On", true));

    return l;
}

juce::StringArray modTargetNames()
{
    // ordre de rnd::ModTarget
    return { utf8 ("Aucune"), "Hauteur", "Dispersion", utf8 ("Pér. min"), utf8 ("Pér. max"), "Amp min", "Amp max",
             "Sinus", "Triangle", utf8 ("Rampe \xe2\x86\x97"), utf8 ("Rampe \xe2\x86\x98"), utf8 ("Carré"), "Silence",
             "Rappel", "Lissage", "Volume", "Largeur", "Dirty/Clean", utf8 ("Désaccord"), "Voc. Formants", "Suivi Octave" };
}

} // namespace rsparams
