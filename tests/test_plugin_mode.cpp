// Tests du mode plugin (corrections propres au VST) : bornes, NaN, bascule de suréchantillonnage, anti-continu.
#include "../engine/RandSynth.h"
#include "../engine/RandTrackDriver.h"
#include "guitar_synth.h"

#include <cstdio>
#include <vector>

static int failures = 0;
static void check (bool ok, const char* what, double value)
{
    std::printf ("%-58s %s  (%.4g)\n", what, ok ? "OK  " : "ECHEC", value);
    if (! ok) ++failures;
}

int main()
{
    const double sr = 48000.0;

    // 1) Bascule Off/x2 toutes les 50 ms sur un drone : pas de NaN, pas de clic.
    //    Clic = saut entre deux échantillons nettement plus grand que le plus grand saut hors bascule.
    {
        rnd::RandSynth s;
        auto& p = s.params();
        p.drone = 1; p.dvoices = 4; p.clean = 100; p.vol = 70;
        p.wsin = 100; p.wtri = 0; p.wsaw = 0; p.wramp = 0; p.wsqr = 0; p.smoo = 50;  // sinus lissés : un clic se voit
        s.prepare (sr);
        double prev = 0.0, maxJumpSwitch = 0.0, maxJumpSteady = 0.0, peak = 0.0;
        bool finite = true;
        const int n = (int) sr * 2, period = (int) (0.05 * sr);
        // passes de référence sans bascule (x1 fixe et x2 fixe) : saut normal du signal
        for (int os = 0; os < 2; ++os)
        {
            rnd::RandSynth ref;
            ref.params() = p;
            ref.options().oversample = os == 1;
            ref.prepare (sr);
            double pr = 0.0;
            for (int i = 0; i < n; ++i)
            {
                double l, r;
                ref.renderSample (l, r);
                if (i > 0) maxJumpSteady = std::max (maxJumpSteady, std::fabs (l - pr));
                pr = l;
            }
        }
        // pour comparaison : bascule brute du device M4L (Clean 74 <-> 100 en mode compatible)
        double maxJumpM4L = 0.0;
        {
            rnd::RandSynth m;
            m.params() = p;
            m.options().compatM4L = true;
            m.prepare (sr);
            double pr = 0.0;
            for (int i = 0; i < n; ++i)
            {
                if (i % period == 0) m.params().clean = m.params().clean >= 75 ? 74 : 100;
                double l, r;
                m.renderSample (l, r);
                if (i > 0) maxJumpM4L = std::max (maxJumpM4L, std::fabs (l - pr));
                pr = l;
            }
        }
        for (int i = 0; i < n; ++i)
        {
            if (i % period == 0)
                s.options().oversample = ! s.options().oversample;
            double l, r;
            s.renderSample (l, r);
            finite = finite && std::isfinite (l) && std::isfinite (r);
            peak = std::max (peak, std::max (std::fabs (l), std::fabs (r)));
            if (i > 0) maxJumpSwitch = std::max (maxJumpSwitch, std::fabs (l - prev));
            prev = l;
        }
        check (finite, "bascule x2 : aucune valeur non finie", 0);
        check (peak <= 1.0, "bascule x2 : sortie bornée par tanh", peak);
        std::printf ("    saut max : régime fixe %.4f, bascule VST %.4f, bascule M4L %.4f\n", maxJumpSteady, maxJumpSwitch, maxJumpM4L);
        check (maxJumpSwitch <= maxJumpSteady * 1.05 + 1e-9, "bascule x2 : pas de saut au-delà du signal normal", maxJumpSwitch / maxJumpSteady);
    }

    // 2) Anti-continu : gain à 40 Hz (fondamentale d'un mi grave) en mode plugin vs M4L.
    {
        auto gainAt = [&] (bool compat, double f, double rate)
        {
            const double R = compat ? 0.995 : std::exp (-rnd::kTwoPi * 5.0 / rate);
            const double w = rnd::kTwoPi * f / rate;
            // H(z) = (1 - z^-1) / (1 - R z^-1)
            const double nr = std::hypot (1.0 - std::cos (w), std::sin (w));
            const double dr = std::hypot (1.0 - R * std::cos (w), R * std::sin (w));
            return 20.0 * std::log10 (nr / dr);
        };
        const double m4l48 = gainAt (true, 40, 48000), m4l96 = gainAt (true, 40, 96000);
        const double vst48 = gainAt (false, 40, 48000), vst96 = gainAt (false, 40, 96000);
        std::printf ("    anti-continu à 40 Hz : M4L %.2f dB (48k) / %.2f dB (96k) ; VST %.3f dB / %.3f dB\n", m4l48, m4l96, vst48, vst96);
        check (vst48 > -0.1 && std::fabs (vst48 - vst96) < 0.01, "anti-continu : 40 Hz intact et indépendant de SR", vst48);
    }

    // 3) Notes rapides, tous réglages extrêmes, toutes les combinaisons de modes : jamais de NaN.
    {
        bool finite = true;
        double peak = 0.0;
        for (int mode = 0; mode < 16; ++mode)
        {
            rnd::RandSynth s;
            auto& p = s.params();
            p.startmode = mode & 1; p.durdist = (mode >> 1) & 1; p.harm = (mode >> 2) & 1; p.intper = (mode >> 3) & 1;
            p.durlo = 0.25; p.durhi = 256; p.spread = 24; p.wsqr = 100; p.wsil = 50; p.amplo = 0; p.amphi = 100;
            p.smoo = 50; p.clean = (mode * 7) % 101; p.atk = 0.5; p.rel = 1; p.vol = 100; p.seedlock = mode & 1;
            s.options().oversample = (mode & 2) != 0;
            s.prepare (44100.0);
            for (int i = 0; i < 44100; ++i)
            {
                if (i % 997 == 0) s.noteOn (24 + (i / 997 * 13) % 84, 1 + (i / 997 * 37) % 127);
                if (i % 1301 == 0) s.noteOff (24 + (i / 1301 * 13) % 84);
                double l, r;
                s.renderSample (l, r);
                finite = finite && std::isfinite (l) && std::isfinite (r);
                peak = std::max (peak, std::fabs (l));
            }
        }
        check (finite, "16 combinaisons de modes, notes rapides : pas de NaN", peak);
    }

    // 4) LFO interne : effet réel, indépendance des voix, clics, NaN, reproductibilité
    {
        auto drone = [] (rnd::RandSynth& s, bool sines)
        {
            auto& p = s.params();
            p.drone = 1; p.dvoices = 4; p.vol = 60;
            if (sines) { p.wsin = 100; p.wtri = 0; p.wsaw = 0; p.wramp = 0; p.wsqr = 0; p.smoo = 50; }
        };
        // a) la modulation change vraiment le son, et la Dispersion modulée fait varier la hauteur
        {
            rnd::RandSynth a, b;
            drone (a, true); drone (b, true);
            b.modParams().slots[0] = { rnd::ModPitch, 30, 50 };
            b.lfoParams().frqlo = 3; b.lfoParams().frqhi = 6;
            a.prepare (sr); b.prepare (sr);
            double diff = 0.0;
            // hauteur moyenne par fenêtres de 50 ms (passages par zéro) : doit varier avec la modulation
            int zcA = 0, zcB = 0, minB = 1 << 30, maxB = 0, minA = 1 << 30, maxA = 0;
            double pa = 0, pb = 0;
            for (int i = 0; i < (int) sr * 2; ++i)
            {
                double la, ra, lb, rb;
                a.renderSample (la, ra); b.renderSample (lb, rb);
                diff = std::max (diff, std::fabs (la - lb));
                zcA += (pa < 0 && la >= 0); zcB += (pb < 0 && lb >= 0);
                pa = la; pb = lb;
                if (i % 2400 == 2399) { minA = std::min (minA, zcA); maxA = std::max (maxA, zcA); minB = std::min (minB, zcB); maxB = std::max (maxB, zcB); zcA = zcB = 0; }
            }
            std::printf ("    passages par zéro / 50 ms : sans LFO %d..%d, LFO sur Hauteur %d..%d\n", minA, maxA, minB, maxB);
            check (diff > 0.1 && (maxB - minB) > (maxA - minA) + 3, "LFO sur Hauteur : la hauteur varie réellement", maxB - minB);
        }
        // b) mode par voix : 4 LFO indépendants en drone
        {
            rnd::RandSynth s;
            drone (s, true);
            s.modParams().perVoice = true;
            s.modParams().slots[0] = { rnd::ModPitch, 10, 50 };
            s.prepare (sr);
            double sumAbsDiff = 0.0;
            for (int i = 0; i < (int) sr; ++i)
            {
                double l, r;
                s.renderSample (l, r);
                sumAbsDiff += std::fabs (s.lfoVoiceValue (0) - s.lfoVoiceValue (1)) + std::fabs (s.lfoVoiceValue (2) - s.lfoVoiceValue (3));
            }
            check (sumAbsDiff / sr > 0.05, "LFO par voix : les voix dérivent indépendamment", sumAbsDiff / sr);
        }
        // c) clics : LFO carré (sauts francs) sur Volume, Largeur et Hauteur ; comparé au même drone sans LFO
        {
            double jumpRef = 0.0, jumpMod = 0.0;
            for (int pass = 0; pass < 2; ++pass)
            {
                rnd::RandSynth s;
                drone (s, true);
                if (pass == 1)
                {
                    auto& L = s.lfoParams();
                    L.wsin = 0; L.wtri = 0; L.wsaw = 0; L.wramp = 0; L.wsqr = 100; L.startmode = 1; L.smoo = 0;
                    L.durlo = 20; L.durhi = 80; L.frqlo = 5; L.frqhi = 20;
                    s.modParams().slots[0] = { rnd::ModVol, 100, 50 };
                    s.modParams().slots[1] = { rnd::ModWidth, 100, 50 };
                    s.modParams().slots[2] = { rnd::ModPitch, 4, 50 };
                }
                s.prepare (sr);
                double prev = 0.0;
                for (int i = 0; i < (int) sr * 2; ++i)
                {
                    double l, r;
                    s.renderSample (l, r);
                    if (i > 0) (pass ? jumpMod : jumpRef) = std::max (pass ? jumpMod : jumpRef, std::fabs (l - prev));
                    prev = l;
                }
            }
            std::printf ("    saut max entre échantillons : sans LFO %.4f, LFO carré sur Volume/Largeur/Hauteur %.4f\n", jumpRef, jumpMod);
            check (jumpMod < jumpRef * 2.0, "LFO carré sur cibles continues : pas de clic (lissage 2 ms)", jumpMod / jumpRef);
        }
        // d) toutes les cibles, profondeurs extrêmes, global et par voix, notes rapides : pas de NaN
        {
            bool finite = true;
            for (int mode = 0; mode < 2; ++mode)
                for (int t0 = 1; t0 < rnd::ModTargetCount; ++t0)
                {
                    rnd::RandSynth s;
                    s.modParams().perVoice = mode == 1;
                    s.modParams().slots[0] = { t0, 100, 50 };
                    s.modParams().slots[1] = { (t0 % (rnd::ModTargetCount - 1)) + 1, -100, 100 };
                    s.modParams().slots[2] = { ((t0 + 5) % (rnd::ModTargetCount - 1)) + 1, 100, 0 };
                    s.lfoParams().durlo = 10; s.lfoParams().durhi = 50; s.lfoParams().frqlo = 20; s.lfoParams().frqhi = 40;
                    s.params().durlo = 0.25; s.params().clean = 100;
                    s.options().oversample = (t0 & 1) != 0;
                    s.prepare (44100.0);
                    for (int i = 0; i < 22050; ++i)
                    {
                        if (i % 701 == 0) s.noteOn (30 + (i / 701 * 11) % 70, 100);
                        if (i % 1103 == 0) s.noteOff (30 + (i / 1103 * 11) % 70);
                        double l, r;
                        s.renderSample (l, r);
                        finite = finite && std::isfinite (l) && std::isfinite (r);
                    }
                }
            check (finite, "LFO : 18 cibles x 2 modes, profondeurs extrêmes : pas de NaN", 0);
        }
        // e) reproductibilité : deux rendus identiques, et le reset du LFO global redonne la même courbe
        {
            auto run = [&] (bool resetMid)
            {
                rnd::RandSynth s;
                drone (s, false);
                s.modParams().slots[0] = { rnd::ModSpread, 80, 50 };
                s.prepare (sr);
                std::vector<double> out;
                for (int i = 0; i < 24000; ++i)
                {
                    if (resetMid && i == 12000) s.resetLfo();
                    double l, r;
                    s.renderSample (l, r);
                    out.push_back (s.lfoDisplayValue());
                }
                return out;
            };
            const auto a = run (false), b = run (false), c = run (true);
            bool same = a == b, restart = true;
            for (int i = 0; i < 12000; ++i) restart = restart && c[(size_t) (12000 + i)] == a[(size_t) i];
            check (same && restart, "Graine fixe : rendu identique ; Reset redonne la même courbe LFO", 0);
        }
    }

    // 7) Voyants des formes : seules les formes de poids non nul sont signalées, et toutes finissent par l'être.
    {
        rnd::RandSynth s;
        auto& p = s.params();
        p.drone = 1; p.dvoices = 2;
        p.wsin = 0; p.wtri = 100; p.wsaw = 0; p.wramp = 100; p.wsqr = 0; p.wsil = 0;
        s.prepare (sr);
        uint32_t seen = 0;
        for (int i = 0; i < (int) sr; ++i)
        {
            double l, r;
            s.renderSample (l, r);
            if (i % 512 == 0) seen |= s.takeShapeMask();
        }
        seen |= s.takeShapeMask();
        const uint32_t want = (1u << rnd::Tri) | (1u << rnd::SawDown);
        check (seen == want, "Voyants : formes tirees = formes de poids non nul", (double) seen);
        check (s.takeShapeMask() == 0, "Voyants : masque remis a zero a la lecture", 0.0);
    }

    // 8) Cible Suivi Octave : sans slot, aucune modulation et son identique ; avec un slot, la valeur suit le LFO.
    {
        auto run = [&] (int target, double& minAcc, double& maxAcc, bool& active) -> std::vector<double>
        {
            rnd::RandSynth s;
            s.params().drone = 1;
            s.modParams().slots[0] = { target, 100.0, 50.0 };
            s.lfoParams().frqlo = 2.0; s.lfoParams().frqhi = 4.0; s.lfoParams().durlo = 50; s.lfoParams().durhi = 200;
            s.prepare (sr);
            std::vector<double> out;
            minAcc = 1e9; maxAcc = -1e9; active = false;
            for (int i = 0; i < (int) sr * 2; ++i)
            {
                double l, r;
                s.renderSample (l, r);
                out.push_back (l);
                minAcc = std::min (minAcc, s.trkOctMod());
                maxAcc = std::max (maxAcc, s.trkOctMod());
                active = active || s.trkOctModActive();
            }
            return out;
        };
        double a0, b0, a1, b1, a2, b2; bool on0, on1, on2;
        const auto none = run (rnd::ModNone, a0, b0, on0);
        const auto oct = run (rnd::ModTrkOct, a1, b1, on1);
        run (rnd::ModVocFormant, a2, b2, on2);
        check (! on0 && a0 == 0.0 && b0 == 0.0, "Suivi Octave : rien sans slot", b0);
        check (! on2 && a2 == 0.0 && b2 == 0.0, "Suivi Octave : rien quand un slot vise une autre cible", b2);
        check (on1 && a1 < -0.1 && b1 > 0.1 && a1 >= -0.5 && b1 <= 0.5, "Suivi Octave : modulation dans [-0,5 ; 0,5] (norm.)", b1 - a1);
        check (none == oct, "Suivi Octave : le son du synthe n'est pas touche", 0.0);
    }

    // 9) TrackDriver::setOctave (cible Suivi Octave) : la hauteur envoyée au synthé monte d'une octave en cours de note
    {
        std::mt19937 rng (7);
        gtr::String g (sr);
        g.pluck (52.0, 0.5, rng);   // mi grave + 1 octave (E3)
        rnd::TrackDriver d;
        d.prepare (sr);
        rnd::TrackDriverParams tp; tp.enabled = true; tp.quantize = true;
        d.setParams (tp);
        rnd::RandSynth s; s.prepare (sr);
        double before = 0.0, after = 0.0;
        for (int i = 0; i < (int) (0.6 * sr); ++i)
        {
            if (i == (int) (0.3 * sr)) d.setOctave (1);
            d.process (g.tick(), s);
            double l, r; s.renderSample (l, r);
            if (i == (int) (0.29 * sr)) before = d.outputPitch();
        }
        after = d.outputPitch();
        check (d.playing() && std::fabs (before - 52.0) < 0.01 && std::fabs (after - 64.0) < 0.01,
               "Suivi Octave : +1 octave en cours de note (52 -> 64)", after);
    }

    return failures == 0 ? 0 : 1;
}
