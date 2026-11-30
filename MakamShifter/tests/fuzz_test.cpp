// Fuzz des réglages (comme le test « Fuzz parameters » de pluginval) : valeurs aléatoires dans les plages
// des paramètres, changées à chaque bloc, sur un signal de guitare de synthèse. À compiler avec
// -fsanitize=address,undefined :
//   g++ -O1 -g -std=c++17 -fsanitize=address,undefined -ISource -Itests tests/fuzz_test.cpp -o fuzz_test
#include "dsp/MakamEngine.h"
#include "scenarios.h"
#include <cstdio>
#include <random>

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 22050.0, 192000.0 })
    {
        auto sc = scen::make ("A", sr);
        makam::MakamEngine e;
        makam::Settings st;
        e.setSettings (st);
        e.prepare (sr);
        std::mt19937 rng (5);
        std::uniform_real_distribution<float> u (0.f, 1.f);
        std::vector<float> out (sc.r.x.size());
        size_t pos = 0;
        long nonFinite = 0;
        float peak = 0.f;
        while (pos < sc.r.x.size())
        {
            const int n = (int) std::min<size_t> (1 + (size_t) (u (rng) * 700), sc.r.x.size() - pos);
            if (u (rng) < 0.3f)
            {
                for (auto& c : st.offsetsCents) c = -100.f + 200.f * u (rng);
                st.manualOn = u (rng) < 0.5f; st.manualCents = -100.f + 200.f * u (rng);
                st.aRefHz = 415.f + 51.f * u (rng); st.gateDb = -80.f + 60.f * u (rng);
                st.lookaheadMs = 12.f * u (rng); st.attackMs = 60.f * u (rng); st.attackDepthDb = -40.f * u (rng);
                st.attackToneStartHz = 500.f + 7500.f * u (rng); st.attackHoldUntilDecision = u (rng) < 0.5f;
                st.glideMs = 40.f * u (rng); st.onsetSensitivityDb = 3.f + 9.f * u (rng);
                st.rangeLow = 33 + (int) (31 * u (rng)); st.rangeHigh = 60 + (int) (40 * u (rng));
                st.tuningPreset = (int) (5 * u (rng)); st.repeatMemory = u (rng) < 0.5f;
                st.oudColour = u (rng) < 0.5f; st.oudMix = u (rng); st.courseDetune = 15.f * u (rng); st.sustain = u (rng);
                e.setSettings (st);
            }
            e.process (sc.r.x.data() + pos, out.data() + pos, n);
            for (int k = 0; k < n; ++k)
            {
                if (! std::isfinite (out[pos + (size_t) k])) ++nonFinite;
                else peak = std::max (peak, std::abs (out[pos + (size_t) k]));
            }
            makam::DebugEvent ev; while (e.debugLog.pop (ev)) {}
            pos += (size_t) n;
        }
        float inPeak = 0.f;
        for (float v : sc.r.x) inPeak = std::max (inPeak, std::abs (v));
        std::printf ("%6.0f Hz : %ld valeurs non finies, crête de sortie %.3f (entrée %.3f)\n", sr, nonFinite, peak, inPeak);
        if (nonFinite) return 1;
    }
    return 0;
}
