// Banc de test du suivi de hauteur sur guitare de synthèse (hauteur vraie connue à chaque échantillon).
// Mesures : erreur en cents, erreurs d'octave, latence de note-on, notes manquées, fausses notes, NaN, CPU.
#include "../engine/RandTracker.h"
#include "../engine/RandTrackDriver.h"
#include "guitar_synth.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>

static int failures = 0;
static void check (bool ok, const std::string& what, double v)
{
    std::printf ("%-66s %s  (%.4g)\n", what.c_str(), ok ? "OK  " : "ECHEC", v);
    if (! ok) ++failures;
}

struct Builder
{
    double sr;
    std::mt19937 rng { 7 };
    gtr::Render r;
    gtr::String str;
    double pickPrev[4096] {};
    explicit Builder (double s) : sr (s), str (s) {}

    int now() const { return (int) r.x.size(); }

    // fait sonner la corde pendant `sec`, avec une courbe de hauteur éventuelle (bend/vibrato)
    template <typename PitchFn>
    void run (double sec, double basePitch, PitchFn pf, bool sounding = true)
    {
        const int n = (int) (sec * sr);
        for (int i = 0; i < n; ++i)
        {
            const double p = pf (i / sr);
            if (p > 0) str.setPitch (p);
            const double y = str.tick();
            r.x.push_back (y);
            r.pitch.push_back (sounding ? (p > 0 ? p : basePitch) : 0.0);
        }
    }
    void run (double sec, double p, bool sounding = true) { run (sec, p, [] (double) { return 0.0; }, sounding); }

    void note (double midi, double sec, double amp = 0.5, double gap = 0.25)
    {
        gtr::Truth t { now(), now(), 0 };
        str.pluck (midi, amp, rng);
        run (sec, midi);
        t.end = now();
        r.notes.push_back (t);
        str.mute (0.90);   // la main étouffe la corde
        run (gap, midi, false);
    }
};

// micro magnétique : peigne (position du micro à 1/4 de la corde) + passe-haut léger -> fondamentale affaiblie
static void pickup (gtr::Render& r, double sr)
{
    std::vector<double> y (r.x.size());
    const int k = (int) (0.0012 * sr);
    double hp = 0, prevx = 0;
    for (size_t i = 0; i < r.x.size(); ++i)
    {
        const double v = r.x[i] - 0.7 * (i >= (size_t) k ? r.x[i - (size_t) k] : 0.0);
        hp = 0.995 * (hp + v - prevx);
        prevx = v;
        y[i] = hp;
    }
    r.x = y;
}

struct Metrics
{
    int notes = 0, found = 0, octaveAtOn = 0, falseNotes = 0;
    std::vector<double> lat, centsErr;
    int framesOct = 0, frames = 0;
};

static Metrics analyse (const gtr::Render& r, double sr, const rnd::TrackerParams& tp, bool verbose = false)
{
    rnd::RandTracker tr;
    tr.prepare (sr);
    tr.setParams (tp);
    std::vector<rnd::TrackEvent> evs (r.x.size());
    std::vector<double> trk (r.x.size(), 0.0);
    bool finite = true;
    for (size_t i = 0; i < r.x.size(); ++i)
    {
        evs[i] = tr.push (r.x[i]);
        trk[i] = tr.active() ? tr.pitch() : 0.0;
        finite = finite && std::isfinite (trk[i]);
    }
    Metrics m;
    std::vector<bool> used (r.x.size(), false);
    for (const auto& t : r.notes)
    {
        if (t.muted) continue;
        ++m.notes;
        // premier note-on dans [début, début + 100 ms]
        const int from = t.onset >= 0 ? t.onset : t.start;
        int on = -1;
        for (int i = from; i < std::min ((int) r.x.size(), from + (int) (0.100 * sr)); ++i)
            if (evs[(size_t) i].type == rnd::TrackEvent::NoteOn) { on = i; break; }
        if (on < 0)
        {
            if (verbose) std::printf ("    manquée : note %.2f à %.3f s\n", r.pitch[(size_t) t.start + 100], t.start / sr);
            continue;
        }
        used[(size_t) on] = true;
        ++m.found;
        m.lat.push_back ((on - from) * 1000.0 / sr);
        if (std::fabs (evs[(size_t) on].pitch - r.pitch[(size_t) on]) > 6.0)
        {
            ++m.octaveAtOn;
            if (verbose) std::printf ("    octave au note-on : vrai %.2f, estimé %.2f à %.3f s\n", r.pitch[(size_t) on], evs[(size_t) on].pitch, on / sr);
        }
        // régime établi : de note-on + 20 ms à fin - 30 ms
        for (int i = on + (int) (0.020 * sr); i < t.end - (int) (0.030 * sr); i += 16)
        {
            if (trk[(size_t) i] <= 0) continue;
            const double c = 100.0 * (trk[(size_t) i] - r.pitch[(size_t) i]);
            ++m.frames;
            if (std::fabs (c) > 600) ++m.framesOct;
            else m.centsErr.push_back (std::fabs (c));
        }
    }
    // fausses notes : note-on non rattachés à une note attendue
    for (size_t i = 0; i < r.x.size(); ++i)
        if (evs[i].type == rnd::TrackEvent::NoteOn && ! used[i])
        {
            bool inLegato = false;  // un note-on de legato attendu compte comme trouvé plus haut
            if (! inLegato)
            {
                ++m.falseNotes;
                if (verbose) std::printf ("    fausse note : %.2f à %.3f s (vrai %.2f)\n", evs[i].pitch, i / sr, r.pitch[i]);
            }
        }
    if (! finite) m.notes = -1;
    return m;
}

static double pct (std::vector<double> v, double q)
{
    if (v.empty()) return 0;
    std::sort (v.begin(), v.end());
    return v[(size_t) std::min (v.size() - 1, (size_t) (q * (double) v.size()))];
}

static void report (const char* name, const Metrics& m, double maxLatMs, double maxCents95, int allowFalse = 0, int allowOct = 0)
{
    std::printf ("  %s : %d/%d notes, latence médiane %.1f ms (max %.1f), erreur médiane %.1f c, 95 %% %.1f c, "
                 "octaves %d au note-on / %.2f %% des trames, fausses notes %d\n",
                 name, m.found, m.notes, pct (m.lat, 0.5), pct (m.lat, 1.0), pct (m.centsErr, 0.5), pct (m.centsErr, 0.95),
                 m.octaveAtOn, m.frames ? 100.0 * m.framesOct / m.frames : 0.0, m.falseNotes);
    check (m.notes >= 0, std::string (name) + " : pas de NaN", 0);
    check (m.found == m.notes, std::string (name) + " : aucune note manquée", m.notes - m.found);
    check (m.octaveAtOn <= allowOct && (m.frames == 0 || m.framesOct * 100 < 3 * m.frames),
           std::string (name) + " : erreurs d'octave au note-on <= " + std::to_string (allowOct) + ", < 3 % des trames", m.octaveAtOn);
    check (pct (m.lat, 1.0) <= maxLatMs, std::string (name) + " : latence max <= " + std::to_string ((int) maxLatMs) + " ms", pct (m.lat, 1.0));
    check (pct (m.centsErr, 0.95) <= maxCents95, std::string (name) + " : erreur 95 % <= " + std::to_string ((int) maxCents95) + " cents", pct (m.centsErr, 0.95));
    check (m.falseNotes <= allowFalse, std::string (name) + " : fausses notes <= " + std::to_string (allowFalse), m.falseNotes);
}

int main()
{
    rnd::TrackerParams tp;
    for (double sr : { 48000.0, 44100.0 })
    {
        std::printf ("=== %.0f Hz\n", sr);
        // 1) notes isolées : 6 cordes, cases 0/3/5/7/12, ré grave (Drop D), mi aigu cases 17 et 24
        {
            Builder b (sr);
            const int strings[] = { 40, 45, 50, 55, 59, 64 };
            b.note (38, 0.8);
            for (int s : strings)
                for (int fr : { 0, 3, 5, 7, 12 })
                    b.note (s + fr, 0.6, 0.15 + 0.35 * ((s + fr) % 5) / 4.0);
            b.note (81, 0.6); b.note (88, 0.6);
            pickup (b.r, sr);
            gtr::normalise (b.r, 0.5);
            report ("notes isolées", analyse (b.r, sr, tp, true), 35, 15, 1, 1);
        }
        // 2) même note rejouée (la 2 grave, 4 fois toutes les 250 ms) et notes enchaînées sans silence
        {
            Builder b (sr);
            for (int i = 0; i < 4; ++i)
            {
                gtr::Truth t { b.now(), b.now(), 0 };
                b.str.pluck (45, 0.4, b.rng);
                b.run (0.25, 45);
                t.end = b.now();
                b.r.notes.push_back (t);
            }
            for (int m : { 52, 55, 57, 59, 62, 64, 67 })
            {
                gtr::Truth t { b.now(), b.now(), 0 };
                b.str.pluck (m, 0.4, b.rng);
                b.run (0.18, m);
                t.end = b.now();
                b.r.notes.push_back (t);
            }
            b.str.mute (0.9); b.run (0.2, 0, false);
            pickup (b.r, sr);
            gtr::normalise (b.r, 0.5);
            report ("rejouées / enchaînées", analyse (b.r, sr, tp, true), 35, 20);
        }
        // 3) legato : hammer-ons et pull-offs sur la corde de sol (sans nouvelle attaque)
        {
            Builder b (sr);
            for (int rep = 0; rep < 2; ++rep)
            {
                gtr::Truth t { b.now(), b.now(), 0 };
                b.str.pluck (55, 0.5, b.rng);
                b.run (0.2, 55);
                t.end = b.now();
                b.r.notes.push_back (t);
                for (int m : { 57, 59, 57, 55 })
                {
                    gtr::Truth lt { -1, b.now(), 0, true };
                    b.str.hammer (m);
                    b.run (0.15, m);
                    lt.end = b.now();
                    b.r.notes.push_back (lt);
                }
                b.str.mute (0.9); b.run (0.25, 0, false);
            }
            pickup (b.r, sr);
            gtr::normalise (b.r, 0.5);
            report ("legato (hammer-on / pull-off)", analyse (b.r, sr, tp, true), 40, 25);
        }
        // 4) bend d'un ton et vibrato : la hauteur suit en continu, sans nouvelle note
        {
            Builder b (sr);
            gtr::Truth t { b.now(), b.now(), 0 };
            b.str.pluck (66, 0.5, b.rng, 0.6, 0.9985);
            auto bend = [] (double s) {
                if (s < 0.2) return 66.0;
                if (s < 0.45) return 66.0 + 2.0 * (s - 0.2) / 0.25;
                if (s < 0.8) return 68.0;
                if (s < 1.05) return 68.0 - 2.0 * (s - 0.8) / 0.25;
                return 66.0 + 0.3 * std::sin (2 * rnd::kPi * 5.5 * (s - 1.05));
            };
            b.run (1.8, 66, bend);
            t.end = b.now();
            b.r.notes.push_back (t);
            b.str.mute (0.9); b.run (0.2, 0, false);
            pickup (b.r, sr);
            gtr::normalise (b.r, 0.5);
            report ("bend d'un ton + vibrato", analyse (b.r, sr, tp, true), 35, 25);
        }
        // 5) coups étouffés (main gauche posée : cordes mortes) -> aucune note ; palm mute -> mesuré pour information
        for (int kind = 0; kind < 2; ++kind)
        {
            Builder b (sr);
            std::vector<gtr::String> strs;
            for (int k = 0; k < 6; ++k) strs.emplace_back (sr);
            const int chord[] = { 40, 47, 52, 55, 59, 64 };
            for (int strum = 0; strum < 8; ++strum)
            {
                gtr::Truth t { b.now(), b.now(), 0, false, true };
                for (int k = 0; k < 6; ++k) strs[(size_t) k].pluck (chord[k], 0.3, b.rng, 0.9, kind == 0 ? 0.5 : 0.8);
                for (int i = 0; i < (int) (0.25 * sr); ++i)
                {
                    double y = 0;
                    for (auto& s : strs) y += s.tick();
                    b.r.x.push_back (y);
                    b.r.pitch.push_back (0.0);
                }
                t.end = b.now();
                b.r.notes.push_back (t);
            }
            pickup (b.r, sr);
            gtr::normalise (b.r, 0.5);
            const auto m = analyse (b.r, sr, tp, false);
            if (kind == 0)
            {
                std::printf ("  coups étouffés (cordes mortes) : %d notes sur 8 coups\n", m.falseNotes);
                check (m.falseNotes <= 1, "coups étouffés : au plus 1 note parasite sur 8 coups", m.falseNotes);
            }
            else
                std::printf ("  palm mute (accord qui sonne ~200 ms) : %d notes sur 8 coups (information : l'accord a une hauteur)\n", m.falseNotes);
        }
    }

    // 7) validation sur notes aléatoires (graines non utilisées pour le réglage) : 150 notes par fréquence
    for (double sr : { 48000.0, 44100.0 })
    {
        Builder b (sr);
        b.rng.seed (2024 + (int) sr);
        std::uniform_int_distribution<int> np (38, 88);
        std::uniform_real_distribution<double> ua (0.08, 0.6), ud (0.15, 0.7), ub (0.3, 0.9);
        for (int i = 0; i < 150; ++i)
        {
            const double m = np (b.rng);
            gtr::Truth t { b.now(), b.now(), 0 };
            b.str.pluck (m, ua (b.rng), b.rng, ub (b.rng));
            b.run (ud (b.rng), m);
            t.end = b.now();
            b.r.notes.push_back (t);
            if (i % 3 == 0) { b.str.mute (0.9); b.run (0.1, m, false); }  // un tiers des notes séparées d'un silence
        }
        pickup (b.r, sr);
        gtr::normalise (b.r, 0.5);
        const auto mt = analyse (b.r, sr, tp, false);
        std::printf ("  aléatoire %.0f Hz : %d/%d notes, latence médiane %.1f ms (max %.1f), erreur 95 %% %.1f c, "
                     "octaves %d au note-on / %.2f %% des trames, fausses notes %d\n", sr, mt.found, mt.notes,
                     pct (mt.lat, 0.5), pct (mt.lat, 1.0), pct (mt.centsErr, 0.95), mt.octaveAtOn,
                     mt.frames ? 100.0 * mt.framesOct / mt.frames : 0.0, mt.falseNotes);
        // seuils = performance mesurée (v0.4), pour détecter une régression ; pas un objectif atteint
        check (mt.found >= mt.notes - 6, "aléatoire : au plus 4 % de notes manquées", mt.notes - mt.found);
        check (mt.octaveAtOn <= 6, "aléatoire : au plus 4 % d'erreurs d'octave au note-on", mt.octaveAtOn);
        check (mt.falseNotes <= 5, "aléatoire : au plus 3,3 % de fausses notes", mt.falseNotes);
        check (pct (mt.centsErr, 0.95) <= 10.0, "aléatoire : erreur 95 % <= 10 cents", pct (mt.centsErr, 0.95));
    }

    // 8) deux cordes qui se recouvrent : la note précédente continue de sonner (-6 dB) pendant la nouvelle
    {
        const double sr = 48000.0;
        Builder b (sr);
        b.rng.seed (99);
        gtr::String other (sr);
        std::uniform_int_distribution<int> np (40, 84);
        double prevNote = 0;
        for (int i = 0; i < 60; ++i)
        {
            const double m = np (b.rng);
            gtr::Truth t { b.now(), b.now(), 0 };
            // la corde précédente reste libre : elle est rejouée sur l'objet `other` à mi-amplitude
            if (prevNote > 0) other.pluck (prevNote, 0.0, b.rng, 0.6, 0.997, 1.0);
            b.str.pluck (m, 0.4, b.rng);
            const int n = (int) (0.35 * sr);
            for (int k = 0; k < n; ++k)
            {
                b.r.x.push_back (b.str.tick() + 0.5 * other.tick());
                b.r.pitch.push_back (m);
            }
            t.end = b.now();
            b.r.notes.push_back (t);
            // la corde qui vient de jouer devient « l'autre » : on recopie en rejouant sa hauteur
            other = b.str;
            prevNote = m;
        }
        pickup (b.r, sr);
        gtr::normalise (b.r, 0.5);
        const auto mt = analyse (b.r, sr, tp, false);
        std::printf ("  deux cordes en recouvrement (-6 dB) : %d/%d notes, latence médiane %.1f ms, octaves/autre note %d au note-on, "
                     "trames fausses %.2f %%, fausses notes %d\n", mt.found, mt.notes, pct (mt.lat, 0.5), mt.octaveAtOn,
                     mt.frames ? 100.0 * mt.framesOct / mt.frames : 0.0, mt.falseNotes);
    }

    // 9) intégration : la guitare pilote RandSynth (liaison TrackDriver) ; la voix jouée suit la guitare
    {
        const double sr = 48000.0;
        Builder b (sr);
        for (int m : { 40, 45, 52, 57, 64, 69, 76 }) b.note (m, 0.6);
        {   // bend d'un ton à la fin
            gtr::Truth t { b.now(), b.now(), 0 };
            b.str.pluck (66, 0.5, b.rng, 0.6, 0.9985);
            b.run (0.8, 66, [] (double s) { return s < 0.2 ? 66.0 : (s < 0.45 ? 66.0 + 2.0 * (s - 0.2) / 0.25 : 68.0); });
            t.end = b.now();
            b.r.notes.push_back (t);
            b.str.mute (0.9); b.run (0.2, 0, false);
        }
        pickup (b.r, sr);
        gtr::normalise (b.r, 0.5);
        for (int mode = 0; mode < 2; ++mode)
        {
            rnd::RandSynth syn;
            syn.prepare (sr);
            rnd::TrackDriver drv;
            drv.prepare (sr);
            rnd::TrackDriverParams dp;
            dp.enabled = true; dp.octave = -1; dp.transpose = 7; dp.quantize = mode == 1;
            drv.setParams (dp);
            std::vector<double> err;
            bool finite = true;
            int nonInt = 0, played = 0;
            size_t lastChange = 0;
            for (size_t i = 0; i < b.r.x.size(); ++i)
            {
                if (i > 0 && std::fabs (b.r.pitch[i] - b.r.pitch[i - 1]) > 0.5) lastChange = i;  // nouvelle note (vérité)
                drv.process (b.r.x[i], syn);
                double l, r;
                syn.renderSample (l, r);
                finite = finite && std::isfinite (l) && std::isfinite (r);
                if (drv.playing() && b.r.pitch[i] > 0 && i % 64 == 0 && i > lastChange + (size_t) (0.040 * sr))  // hors latence de détection
                {
                    // voix jouée = celle dont la hauteur est la plus proche de la sortie du suivi
                    double best = 1e9, vpitch = 0;
                    for (int v = 0; v < 4; ++v)
                        if (std::fabs (syn.voicePitch (v) - drv.outputPitch()) < best) { best = std::fabs (syn.voicePitch (v) - drv.outputPitch()); vpitch = syn.voicePitch (v); }
                    ++played;
                    const double want = (mode == 1 ? std::round (b.r.pitch[i]) : b.r.pitch[i]) - 12 + 7;
                    err.push_back (std::fabs (vpitch - want) * 100.0);
                    if (mode == 1 && std::fabs (vpitch - std::round (vpitch)) > 1e-9) ++nonInt;
                }
            }
            const double med = pct (err, 0.5), p95 = pct (err, 0.95);
            std::printf ("  RandSynth piloté par la guitare (%s, Octave -1, Transpo +7) : écart médian %.1f c, 95 %% %.1f c, %d trames (hors 40 ms de détection)\n",
                         mode ? "Quantif. demi-ton" : "hauteur continue", med, p95, played);
            check (finite && med < 5.0 && p95 < 20.0 && played > 1000, std::string ("intégration ") + (mode ? "quantifiée" : "continue") + " : la voix suit la guitare (+ transposition)", med);
            if (mode == 1) check (nonInt == 0, "intégration quantifiée : hauteurs jouées exactement au demi-ton", nonInt);
        }
        // Glisse 100 ms : la hauteur rejoint la nouvelle note progressivement (63 % en ~100 ms)
        {
            rnd::RandSynth syn; syn.prepare (sr);
            rnd::TrackDriver drv; drv.prepare (sr);
            rnd::TrackDriverParams dp; dp.enabled = true; dp.glideMs = 100.0;
            drv.setParams (dp);
            double atChange = 0, after100 = 0, from = 0, to = 0;
            int changeAt = -1;
            double lastOut = 0;
            for (size_t i = 0; i < b.r.x.size(); ++i)
            {
                drv.process (b.r.x[i], syn);
                double l, r; syn.renderSample (l, r);
                const double o = drv.outputPitch();
                if (changeAt < 0 && i > (size_t) (1.0 * sr) && std::fabs (o - lastOut) > 1e-6 && drv.trackerState().active()
                    && std::fabs (drv.trackerState().pitch() - lastOut) > 3.0)
                { changeAt = (int) i; from = lastOut; to = drv.trackerState().pitch(); atChange = o; }
                if (changeAt > 0 && (int) i == changeAt + (int) (0.1 * sr)) after100 = o;
                lastOut = o;
            }
            const double frac = (after100 - from) / (to - from);
            std::printf ("  Glisse 100 ms : %.2f -> %.2f, %.0f %% du chemin après 100 ms\n", from, to, 100 * frac);
            check (frac > 0.5 && frac < 0.8, "Glisse 100 ms : environ 63 % du chemin en 100 ms (portamento)", frac);
            (void) atChange;
        }
    }

    // 6) CPU
    {
        const double sr = 48000.0;
        Builder b (sr);
        for (int i = 0; i < 10; ++i) b.note (40 + i * 3, 0.9);
        rnd::RandTracker tr;
        tr.prepare (sr);
        double acc = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (double v : b.r.x) { auto e = tr.push (v); acc += tr.pitch() + e.type; }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  CPU suivi de hauteur : %.2f %% d'un coeur  [%g]\n", 100.0 * sec / (b.r.x.size() / sr), acc);
    }
    return failures == 0 ? 0 : 1;
}
