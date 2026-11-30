// Démos d'écoute de RandFlamenco : pour chaque preset d'usine, une guitare flamenca de synthèse joue le compás du
// palo (rasgueados et golpes sur les accents, notes pincées, une falseta en mi andalou tous les deux compases)
// pendant 24 s ; le rendu du plugin est écrit en WAV 24 bits. Usage : flamenco_demo <dossier>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../plugin_flamenco/FlamencoProcessor.h"
#include <cstdio>

namespace
{
struct Pluck { double t0, f, a; };

std::vector<Pluck> guitarFor (int palo, double bpm, double seconds)
{
    const auto& pd = rnd::paloDef (palo);
    std::vector<Pluck> p;
    const double beat = 60.0 / bpm;
    static const double chordE[] = { 82.4, 123.5, 164.8, 207.7, 246.9, 329.6 };   // mi majeur
    static const double chordF[] = { 87.3, 130.8, 174.6, 220.0, 261.6, 349.2 };   // fa majeur (cadence andalouse)
    static const double fals[] = { 64, 65, 67, 69, 71, 69, 67, 65 };              // falseta : mi fa sol la si la sol fa
    const int nb = (int) (seconds / beat);
    for (int b = 0; b < nb; ++b)
    {
        const int bic = b % pd.beats, cyc = b / pd.beats;
        const double t = 0.5 + b * beat;
        const bool falseta = (cyc % 2 == 1) && pd.beats == 12;
        if ((pd.accents >> bic) & 1u)
        {
            const double* ch = (bic == 2 || bic == 9) ? chordF : chordE;
            for (int k = 0; k < 4; ++k)
                for (int s = 0; s < 6; ++s) p.push_back ({ t + k * 0.021 + s * 0.002, ch[s], 0.045 });
            p.push_back ({ t, -1, 0.5 });   // golpe
        }
        else if (falseta)
            p.push_back ({ t, 440.0 * std::pow (2.0, (fals[bic % 8] - 69) / 12.0), 0.22 });
        else
            p.push_back ({ t, 329.6, 0.1 });
    }
    return p;
}

double sample (const std::vector<Pluck>& p, double t)
{
    double y = 0;
    for (auto& k : p)
    {
        const double d = t - k.t0;
        if (d < 0 || d > 0.8) continue;
        if (k.f < 0) { if (d < 0.08) y += k.a * std::exp (-d * 60.0) * std::sin (6.2832 * 110.0 * d); continue; }
        const double ph = std::fmod (d * k.f, 1.0);
        y += k.a * std::exp (-d * 6.0) * (2.0 * ph - 1.0) * (1.0 - std::exp (-d * 3000.0));
    }
    return y;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage : flamenco_demo <dossier>\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir (argv[1]);
    dir.createDirectory();
    RandFlamencoProcessor proc;
    const double sr = 48000.0, seconds = 24.0;
    for (auto& e : proc.presets.list())
    {
        if (e.user) continue;
        proc.presets.load (e);
        const auto p = RandFlamencoProcessor::readParams (proc.apvts);
        const double bpm = p.follow == 2 ? p.bpm : rnd::paloDef (p.palo).tempo;
        const auto g = guitarFor (p.palo, bpm, seconds);
        proc.setPlayConfigDetails (2, 2, sr, 512);
        proc.prepareToPlay (sr, 512);
        juce::AudioBuffer<float> buf (2, 512), all (2, (int) (seconds * sr));
        juce::MidiBuffer midi;
        for (int pos = 0; pos + 512 <= all.getNumSamples(); pos += 512)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float x = (float) sample (g, (pos + i) / sr);
                buf.setSample (0, i, x);
                buf.setSample (1, i, x);
            }
            proc.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c) all.copyFrom (c, pos, buf, c, 0, 512);
        }
        proc.releaseResources();
        const auto f = dir.getChildFile (juce::File::createLegalFileName ("RandFlamenco - " + e.name) + ".wav");
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
        juce::WavAudioFormat wav;
        const auto opts = juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (24);
        if (os != nullptr)
            if (auto w = wav.createWriterFor (os, opts))
                w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
        std::printf ("%-26s %s, %.0f bpm, tempo suivi %.1f, compás %s\n", e.name.toRawUTF8(), rnd::paloDef (p.palo).name, bpm,
                     proc.tempo.load(), proc.locked.load() ? "trouvé" : "non trouvé");
    }
    return 0;
}
