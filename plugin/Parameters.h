// Paramètres de RandSynth : identifiants (= noms des Param gen~), plages et valeurs par défaut de build.py.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace rsparams
{

// Identifiants stables : ne jamais les renommer (sessions et automations sauvegardées).
namespace id
{
    inline constexpr const char* durlo = "durlo";
    inline constexpr const char* durhi = "durhi";
    inline constexpr const char* durdist = "durdist";
    inline constexpr const char* intper = "intper";
    inline constexpr const char* spread = "spread";
    inline constexpr const char* harm = "harm";
    inline constexpr const char* amplo = "amplo";
    inline constexpr const char* amphi = "amphi";
    inline constexpr const char* pull = "pull";
    inline constexpr const char* startmode = "startmode";
    inline constexpr const char* smoo = "smoo";
    inline constexpr const char* atk = "atk";
    inline constexpr const char* rel = "rel";
    inline constexpr const char* wsin = "wsin";
    inline constexpr const char* wtri = "wtri";
    inline constexpr const char* wsaw = "wsaw";
    inline constexpr const char* wramp = "wramp";
    inline constexpr const char* wsqr = "wsqr";
    inline constexpr const char* wsil = "wsil";
    inline constexpr const char* vol = "vol";
    inline constexpr const char* seed = "seed";
    inline constexpr const char* seedlock = "seedlock";
    inline constexpr const char* clean = "clean";
    inline constexpr const char* oversample = "oversample";
    inline constexpr const char* drone = "drone";
    inline constexpr const char* width = "width";
    inline constexpr const char* dpitch = "dpitch";
    inline constexpr const char* detune = "detune";
    inline constexpr const char* dvoices = "dvoices";
    inline constexpr const char* hpf = "hpf";

    // LFO interne
    inline constexpr const char* lfoDurlo = "lfo_durlo";
    inline constexpr const char* lfoDurhi = "lfo_durhi";
    inline constexpr const char* lfoDurdist = "lfo_durdist";
    inline constexpr const char* lfoSync = "lfo_sync";
    inline constexpr const char* lfoGrid = "lfo_grid";
    inline constexpr const char* lfoFrqmode = "lfo_frqmode";
    inline constexpr const char* lfoFrqlo = "lfo_frqlo";
    inline constexpr const char* lfoFrqhi = "lfo_frqhi";
    inline constexpr const char* lfoCyclo = "lfo_cyclo";
    inline constexpr const char* lfoCychi = "lfo_cychi";
    inline constexpr const char* lfoAmplo = "lfo_amplo";
    inline constexpr const char* lfoAmphi = "lfo_amphi";
    inline constexpr const char* lfoStartmode = "lfo_startmode";
    inline constexpr const char* lfoPull = "lfo_pull";
    inline constexpr const char* lfoSmoo = "lfo_smoo";
    inline constexpr const char* lfoWsin = "lfo_wsin";
    inline constexpr const char* lfoWtri = "lfo_wtri";
    inline constexpr const char* lfoWsaw = "lfo_wsaw";
    inline constexpr const char* lfoWramp = "lfo_wramp";
    inline constexpr const char* lfoWsqr = "lfo_wsqr";
    inline constexpr const char* lfoWsil = "lfo_wsil";
    inline constexpr const char* lfoSeed = "lfo_seed";
    inline constexpr const char* lfoSeedlock = "lfo_seedlock";
    inline constexpr const char* lfoReset = "lfo_reset";
    inline constexpr const char* lfoMode = "lfo_mode";
    inline constexpr const char* lfoOn = "lfo_on";   // ajouté en v0.12 (fin de liste ; absent = ON)
    // vocodeur
    inline constexpr const char* vocOn = "voc_on";
    inline constexpr const char* vocBands = "voc_bands";
    inline constexpr const char* vocFmin = "voc_fmin";
    inline constexpr const char* vocFmax = "voc_fmax";
    inline constexpr const char* vocWidth = "voc_width";
    inline constexpr const char* vocAttack = "voc_attack";
    inline constexpr const char* vocRelease = "voc_release";
    inline constexpr const char* vocFormant = "voc_formant";
    inline constexpr const char* vocFlatten = "voc_flatten";
    inline constexpr const char* vocSib = "voc_sib";
    inline constexpr const char* vocMix = "voc_mix";
    inline constexpr const char* vocGain = "voc_gain";
    inline constexpr const char* vocDry = "voc_dry";
    inline constexpr const char* vocAuto = "voc_auto";
    inline constexpr const char* vocSource = "voc_source";
    inline constexpr const char* vocVowel = "voc_vowel";
    inline constexpr const char* vocVowelRate = "voc_vowel_rate";
    inline constexpr const char* vocVowelDepth = "voc_vowel_depth";
    inline constexpr const char* vocVowelShape = "voc_vowel_shape";
    inline constexpr const char* vocNoiseRate = "voc_noise_rate";
    inline constexpr const char* vocNoiseDensity = "voc_noise_density";
    // suivi de hauteur (guitare)
    inline constexpr const char* trkOn = "trk_on";
    inline constexpr const char* trkSens = "trk_sens";
    inline constexpr const char* trkConf = "trk_conf";
    inline constexpr const char* trkLegato = "trk_legato";
    inline constexpr const char* trkGlide = "trk_glide";
    inline constexpr const char* trkQuant = "trk_quant";
    inline constexpr const char* trkOct = "trk_oct";
    inline constexpr const char* trkTransp = "trk_transp";
    // slots de modulation : mod1_target, mod1_depth, mod1_offset, ... mod3_*
    inline juce::String modTarget (int i) { return "mod" + juce::String (i + 1) + "_target"; }
    inline juce::String modDepth (int i) { return "mod" + juce::String (i + 1) + "_depth"; }
    inline juce::String modOffset (int i) { return "mod" + juce::String (i + 1) + "_offset"; }
}

// Noms des cibles, dans l'ordre de rnd::ModTarget
juce::StringArray modTargetNames();

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

} // namespace rsparams
