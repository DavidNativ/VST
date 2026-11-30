#include "FlamencoParameters.h"
#include "../plugin/ParamHelpers.h"

using namespace paramhelp;

namespace fparams
{
namespace
{
std::unique_ptr<APF> db (const char* pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.1f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
                                      [lo] (float v, int) { return v <= lo + 0.05f ? juce::String ("Off") : (v > 0 ? "+" : "") + fmt (v, 1, " dB"); }));
}
std::unique_ptr<APF> pctF (const char* pid, const char* name, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (0, 100, 0.1f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " %"); }));
}
std::unique_ptr<APF> msF (const char* pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.0f, 0.5f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " ms"); }));
}
std::unique_ptr<APB> tog (const char* pid, const char* name, bool def) { return std::make_unique<APB> (juce::ParameterID { pid, kVersion }, utf8 (name), def); }
std::unique_ptr<APC> cho (const char* pid, const char* name, std::initializer_list<const char*> items, int def)
{
    juce::StringArray a;
    for (auto* i : items) a.add (utf8 (i));
    return std::make_unique<APC> (juce::ParameterID { pid, kVersion }, utf8 (name), a, def);
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    // compás
    l.add (cho (id::palo, "Palo", { "Soleá", "Bulería", "Alegrías", "Seguiriya", "Tangos", "Rumba", "Samba", "Partido alto" }, 0));
    l.add (cho (id::follow, "Compás", { "Seguir", "Live", "Fijo" }, 0));
    l.add (std::make_unique<APF> (juce::ParameterID { id::bpm, kVersion }, utf8 ("Tempo"), range (40, 280, 1.0f), 120.0f,
                                  juce::AudioParameterFloatAttributes().withLabel ("bpm").withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " bpm"); })));
    l.add (pctF (id::sens, "Sensibilité", 60));
    l.add (tog (id::wait, "Attendre le compás", true));
    l.add (tog (id::uno, "Uno", false));
    l.add (std::make_unique<API> (juce::ParameterID { id::seed, kVersion }, utf8 ("Graine"), 0, 9999, 1));
    l.add (tog (id::seedlock, "Graine fixe", true));
    l.add (tog (id::reset, "Reset", false));
    // percussion
    l.add (tog (id::percOn, "Percussion", true));
    l.add (cho (id::sound, "Son", { "Conjunto", "Palmas", "Cajón", "Clic" }, 0));
    l.add (std::make_unique<API> (juce::ParameterID { id::palmeros, kVersion }, utf8 ("Palmeros"), 1, 3, 2));
    l.add (pctF (id::variation, "Variation", 30));
    l.add (pctF (id::remate, "Remate", 30));
    l.add (pctF (id::humano, "Humain", 30));
    l.add (db (id::percLevel, "Percussion Niveau", -36, 6, -6));
    l.add (pctF (id::jaleo, "Jaleo", 15));
    l.add (db (id::jaleoLevel, "Jaleo Niveau", -36, 6, -10));
    // abanico
    l.add (tog (id::abOn, "Abanico", true));
    l.add (cho (id::abMode, "Abanico Mode", { "Rasgueado", "Todo" }, 0));
    l.add (pctF (id::abAmount, "Abanico Copies", 50));
    l.add (msF (id::abSpread, "Abanico Ouverture", 5, 80, 25));
    l.add (msF (id::abLen, "Abanico Longueur", 20, 300, 90));
    l.add (std::make_unique<APF> (juce::ParameterID { id::abDetune, kVersion }, utf8 ("Abanico Désaccord"), range (0, 50, 0.1f), 12.0f,
                                  juce::AudioParameterFloatAttributes().withLabel ("c").withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " c"); })));
    l.add (pctF (id::abWidth, "Abanico Largeur", 80));
    l.add (db (id::abLevel, "Abanico Niveau", -36, 6, -6));
    // segunda
    l.add (tog (id::sgOn, "Segunda", true));
    l.add (cho (id::sgScale, "Segunda Gamme", { "Andaluz", "Frigio", "Mayor", "Menor" }, 0));
    l.add (cho (id::sgRoot, "Segunda Tonique", { "Do", "Do#", "Ré", "Ré#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" }, 4));
    const char* wn[] = { "Segunda Tercera", "Segunda Sexta", "Segunda Octava", "Segunda Espejo", "Segunda Eco" };
    const float wd[] = { 60, 30, 20, 20, 30 };
    for (int i = 0; i < 5; ++i) l.add (pctF (id::sgW[i], wn[i], wd[i]));
    l.add (cho (id::sgDelay, "Segunda Réponse", { "1 compás", "½ compás", "2 compases" }, 0));
    l.add (pctF (id::sgProb, "Segunda Probabilité", 70));
    l.add (pctF (id::sgTone, "Segunda Timbre", 60));
    l.add (db (id::sgLevel, "Segunda Niveau", -36, 6, -6));
    // sortie
    l.add (db (id::dry, "Direct", -60, 6, 0));
    l.add (db (id::out, "Sortie", -24, 12, 0));
    return l;
}
} // namespace fparams
