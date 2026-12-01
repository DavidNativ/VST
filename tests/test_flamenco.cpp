// Tests du moteur RandFlamenco : métronome (instants et accents exacts), suivi du compás sur une guitare flamenca de
// synthèse (bulería, soleá, tangos : tempo et premier temps retrouvés), UNO, abanico, segunda (réponse à la tierce
// dans la gamme), déterminisme, bornes, coût de calcul.
#include "../engine/RandFlamenco.h"
#include <chrono>
#include <memory>
#include <cstdio>
#include <vector>

using namespace rnd;

static int failures = 0;
static void check (bool ok, const char* what, double v = 0)
{
    std::printf ("%-66s %s  (%g)\n", what, ok ? "OK" : "ECHEC", v);
    if (! ok) ++failures;
}

// ---- guitare flamenca de synthèse : rasgueado (4 doigts, 22 ms) + golpe sur les accents, note pincée sinon
struct Pluck { double t0, f, a; };
struct FakeGuitar
{
    std::vector<Pluck> p;
    std::vector<double> golpes;
    double at (double t) const
    {
        double y = 0;
        for (auto& k : p)
        {
            const double d = t - k.t0;
            if (d < 0 || d > 0.6) continue;
            const double ph = std::fmod (d * k.f, 1.0);
            y += k.a * std::exp (-d * 7.0) * (2.0 * ph - 1.0) * (1.0 - std::exp (-d * 3000.0));
        }
        for (double g : golpes)
        {
            const double d = t - g;
            if (d < 0 || d > 0.08) continue;
            y += 0.5 * std::exp (-d * 60.0) * std::sin (6.2832 * 110.0 * d);   // golpe sur la table (micro dans la caisse)
        }
        return y;
    }
};

// cycles complets d'un palo à `bpm`, en commençant au temps `startBeat` du cycle, décalage `t0`
static FakeGuitar makeCompas (int palo, double bpm, int cycles, double t0, int startBeat = 0)
{
    const auto& pd = paloDef (palo);
    FakeGuitar g;
    const double beat = 60.0 / bpm;
    static const double chord[] = { 82.4, 123.5, 164.8, 207.7, 246.9, 329.6 };   // mi majeur (cadence andalouse)
    for (int b = 0; b < cycles * pd.beats; ++b)
    {
        const int bic = (b + startBeat) % pd.beats;
        const double t = t0 + b * beat;
        if (pd.accents & (1u << bic))
        {
            for (int k = 0; k < 4; ++k)
                for (double f : chord) g.p.push_back ({ t + k * 0.022, f, 0.05 });
            g.golpes.push_back (t);
        }
        else
            g.p.push_back ({ t, 329.6, 0.12 });
        if (pd.sub == 2) g.p.push_back ({ t + beat * 0.5, 246.9, 0.05 });   // contretemps léger
    }
    return g;
}

struct Out { std::vector<double> l, r; };

static Out run (RandFlamenco& e, FlamencoParams p, double sr, double sec, const FakeGuitar* g,
                std::vector<int>* beatAt = nullptr)
{
    e.setParams (p);
    Out o;
    const long N = (long) (sec * sr);
    o.l.reserve ((size_t) N);
    FlamencoContext ctx;
    for (long n = 0; n < N; ++n)
    {
        const double x = g ? g->at ((double) n / sr) : 0.0;
        double l, r;
        e.process (x, x, l, r, ctx);
        o.l.push_back (l);
        o.r.push_back (r);
        if (beatAt) beatAt->push_back (e.currentBeat());
    }
    return o;
}

int main()
{
    const double sr = 48000.0;

    // 1. métronome classique (FIJO, soleá, 120) : un clic par temps, accents sur 3 6 8 10 12
    {
        RandFlamenco e; e.prepare (sr);
        FlamencoParams p; p.follow = 2; p.bpm = 120; p.palo = Solea; p.sound = 3; p.dryDb = -120; p.jaleo = 0; p.abOn = false; p.sgOn = false; p.humano = 0;
        e.setParams (p);
        std::vector<double> perc;
        for (long n = 0; n < (long) (12.5 * sr); ++n) { double l, r; e.process (0, 0, l, r, {}); perc.push_back (e.percSum()); }
        int clicks = 0, wrongTime = 0, accOk = 0;
        for (int b = 0; b < 25; ++b)
        {
            const long s = (long) std::llround (b * 0.5 * sr);
            double pk = 0;
            for (long k = s; k < s + (long) (0.02 * sr) && k < (long) perc.size(); ++k) pk = std::max (pk, std::fabs (perc[(size_t) k]));
            double before = 0;
            for (long k = std::max (0L, s - (long) (0.01 * sr)); k < s - 2; ++k) before = std::max (before, std::fabs (perc[(size_t) k]));
            if (pk > 0.05) ++clicks;
            if (before > 0.01 && b > 0) ++wrongTime;
            const bool acc = (kAcc12 >> (b % 12)) & 1u;
            if ((acc && pk > 0.6) || (! acc && pk < 0.6 && pk > 0.05)) ++accOk;
        }
        check (clicks == 25 && wrongTime == 0, "métronome : un clic par temps, à l'échantillon près", clicks);
        check (accOk == 25, "métronome : accents de la soleá sur 3, 6, 8, 10, 12", accOk);
    }
    // 1 bis. motif perso : accents personnalisés pour le métronome, et une seule ligne de cajón sur le premier temps
    {
        auto custom = std::make_unique<FlamencoCustom>();
        custom->loadFactory (Solea);
        check (! custom->isEmpty (Solea) && custom->palo[Solea].accents.load() == kAcc12, "motif perso : copie du motif d'origine (accents compris)");
        // métronome : accents perso sur 1 et 7 seulement
        custom->palo[Solea].accents.store ((1u << 0) | (1u << 6));
        custom->palo[Solea].on.store (true);
        RandFlamenco e; e.prepare (sr); e.setCustom (custom.get());
        FlamencoParams p; p.follow = 2; p.bpm = 120; p.palo = Solea; p.sound = 3; p.dryDb = -120; p.jaleo = 0; p.abOn = false; p.sgOn = false; p.humano = 0;
        e.setParams (p);
        std::vector<double> perc;
        for (long n = 0; n < (long) (6.2 * sr); ++n) { double l, r; e.process (0, 0, l, r, {}); perc.push_back (e.percSum()); }
        int accOk = 0;
        for (int b = 0; b < 12; ++b)
        {
            const long s0 = (long) std::llround (b * 0.5 * sr);
            double pk = 0;
            for (long k = s0; k < s0 + (long) (0.02 * sr); ++k) pk = std::max (pk, std::fabs (perc[(size_t) k]));
            const bool acc = b == 0 || b == 6;
            if ((acc && pk > 0.6) || (! acc && pk < 0.6 && pk > 0.05)) ++accOk;
        }
        check (accOk == 12, "motif perso : le métronome suit les accents perso (1 et 7)", accOk);

        // conjunto : on efface tout, puis un seul coup de cajón grave au premier pas -> un coup par cycle
        custom->clear (Solea);
        custom->palo[Solea].cells[CajonGrave][0].store (2);
        RandFlamenco e2; e2.prepare (sr); e2.setCustom (custom.get());
        p.sound = 0; p.variation = 0; p.remate = 0;
        e2.setParams (p);
        std::vector<double> pc;
        for (long n = 0; n < (long) (12.2 * sr); ++n) { double l, r; e2.process (0, 0, l, r, {}); pc.push_back (e2.percSum()); }
        int hits = 0, stray = 0;
        for (int b = 0; b < 24; ++b)
        {
            const long s0 = (long) std::llround (b * 0.5 * sr);
            double pk = 0;
            for (long k = s0; k < s0 + (long) (0.03 * sr); ++k) pk = std::max (pk, std::fabs (pc[(size_t) k]));
            if (b % 12 == 0) hits += pk > 0.05 ? 1 : 0; else stray += pk > 0.02 ? 1 : 0;
        }
        check (hits == 2 && stray == 0, "motif perso : une seule case de cajón = un coup par compás", hits * 100 + stray);
        // motif perso éteint : retour au motif d'origine (des coups partout)
        custom->palo[Solea].on.store (false);
        RandFlamenco e3; e3.prepare (sr); e3.setCustom (custom.get());
        e3.setParams (p);
        int busy = 0;
        for (long n = 0; n < (long) (6.0 * sr); ++n) { double l, r; e3.process (0, 0, l, r, {}); if (std::fabs (e3.percSum()) > 0.02) ++busy; }
        check (busy > (long) (0.5 * sr), "motif perso éteint : retour au motif d'origine", busy);
    }
    // 2. UNO : le temps en cours devient le premier
    {
        RandFlamenco e; e.prepare (sr);
        FlamencoParams p; p.follow = 2; p.bpm = 120; p.dryDb = -120;
        run (e, p, sr, 2.3, nullptr);   // 4,6 temps
        const int before = e.currentBeat();
        p.unoPressed = true;
        run (e, p, sr, 0.01, nullptr);
        check (before == 4 && e.currentBeat() == 0, "UNO : le compteur repart du premier temps", e.currentBeat());
    }
    // 3. suivi du compás (SEGUIR) : bulería 215, soleá 130, tangos 112 ; départ en milieu de cycle
    struct Case { int palo; double bpm; int start; const char* name; };
    const Case cases[] = { { Buleria, 215, 5, "bulería 215" }, { Solea, 130, 7, "soleá 130" }, { Tangos, 112, 2, "tangos 112" } };
    for (auto& c : cases)
    {
        RandFlamenco e; e.prepare (sr);
        FlamencoParams p; p.follow = 0; p.palo = c.palo; p.dryDb = -120; p.sgOn = false; p.jaleo = 0;
        const auto& pd = paloDef (c.palo);
        const int cycles = c.palo == Tangos ? 16 : 6;
        const auto g = makeCompas (c.palo, c.bpm, cycles, 0.3, c.start);
        std::vector<int> beats;
        const double sec = 0.3 + cycles * pd.beats * 60.0 / c.bpm;
        run (e, p, sr, sec, &g, &beats);
        const double tempo = e.tempoBpm();
        char t[120];
        std::snprintf (t, sizeof t, "SEGUIR %s : tempo retrouvé à 3 %% près", c.name);
        check (std::fabs (tempo / c.bpm - 1.0) < 0.03, t, tempo);
        // sur la dernière moitié, les accents joués tombent sur les accents du compteur
        int ok = 0, tot = 0;
        const double beat = 60.0 / c.bpm;
        for (int b = cycles * pd.beats / 2; b < cycles * pd.beats; ++b)
        {
            const int bic = (b + c.start) % pd.beats;
            const long n = (long) ((0.3 + b * beat + 0.15 * beat) * sr);   // un peu après le temps
            if (n >= (long) beats.size()) break;
            ++tot;
            if (beats[(size_t) n] == bic) ++ok;
        }
        std::snprintf (t, sizeof t, "SEGUIR %s : premier temps retrouvé (temps du compteur exacts)", c.name);
        check (tot > 0 && ok >= tot * 9 / 10, t, tot > 0 ? (double) ok / tot : 0);
        std::snprintf (t, sizeof t, "SEGUIR %s : compás verrouillé", c.name);
        check (e.isLocked(), t, e.lockConfidence());
    }
    // 4. abanico : un rasgueado donne des éventails de 6 copies (50 %) ; une note seule n'en donne pas
    {
        RandFlamenco e; e.prepare (sr);
        FlamencoParams p; p.follow = 2; p.percOn = false; p.sgOn = false; p.jaleo = 0; p.abAmount = 50;
        FakeGuitar single;
        for (int k = 0; k < 6; ++k) single.p.push_back ({ 0.2 + k * 0.5, 329.6, 0.2 });
        run (e, p, sr, 3.2, &single);
        FlamencoUiEvent ev[512];
        uint32_t last = 0;
        int n = e.uiEvents().read (last, ev, 512), fans = 0;
        for (int i = 0; i < n; ++i) if (ev[i].kind == 2) ++fans;
        FakeGuitar ras;
        for (int k = 0; k < 4; ++k) for (double f : { 164.8, 246.9, 329.6 }) ras.p.push_back ({ 0.2 + k * 0.022, f, 0.1 });
        RandFlamenco e2; e2.prepare (sr);
        run (e2, p, sr, 1.0, &ras);
        last = 0;
        n = e2.uiEvents().read (last, ev, 512);
        int fans2 = 0, copies = 0;
        for (int i = 0; i < n; ++i) if (ev[i].kind == 2) { ++fans2; copies = ev[i].a; }
        check (fans == 0 && fans2 >= 1 && copies == 6, "abanico : éventail sur rasgueado (6 copies), rien sur une note seule", copies);
    }
    // 5. segunda : falseta en mi andalou (mi fa sol la si) pendant un cycle ; réponse à la tierce inférieure au suivant
    {
        RandFlamenco e; e.prepare (sr);
        FlamencoParams p; p.follow = 2; p.bpm = 120; p.palo = Tangos; p.percOn = false; p.abOn = false; p.jaleo = 0;
        p.dryDb = -120; p.sgProb = 100; p.sgWeights[0] = 100; for (int k = 1; k < 5; ++k) p.sgWeights[k] = 0; p.sgTone = 100;
        // tangos à 120 : cycle de 2 s ; falseta dans le 2e cycle (2 s à 4 s), réponse attendue de 4 s à 6 s
        FakeGuitar g;
        const double notes[] = { 64, 65, 67, 69, 71 };   // mi4 fa4 sol4 la4 si4 (MIDI)
        for (int k = 0; k < 5; ++k)
        {
            const double f = 440.0 * std::pow (2.0, (notes[k] - 69) / 12.0);
            for (int h = 0; h < 6; ++h) g.p.push_back ({ 2.05 + k * 0.36, f, h == 0 ? 0.25 : 0.0 });
        }
        auto o = run (e, p, sr, 6.2, &g);
        // hauteur de la réponse pendant la 3e note (sol4 → mi4 attendu : 3 degrés de l'andalou = tierce en dessous)
        auto pitchAt = [&] (double t0)
        {
            const long s = (long) (t0 * sr), W = (long) (0.08 * sr);
            double bestC = -1; int bestL = 0;
            for (int lag = (int) (sr / 900); lag < (int) (sr / 150); ++lag)
            {
                double c = 0, e1 = 0, e2 = 0;
                for (long k = s; k < s + W; ++k) { c += o.l[(size_t) k] * o.l[(size_t) (k + lag)]; e1 += o.l[(size_t) k] * o.l[(size_t) k]; e2 += o.l[(size_t) (k + lag)] * o.l[(size_t) (k + lag)]; }
                const double nc = c / std::sqrt (e1 * e2 + 1e-12);
                if (nc > bestC) { bestC = nc; bestL = lag; }
            }
            return 69.0 + 12.0 * std::log2 (sr / bestL / 440.0);
        };
        double rms = 0;
        for (long k = (long) (4.0 * sr); k < (long) (6.0 * sr); ++k) rms += o.l[(size_t) k] * o.l[(size_t) k];
        rms = std::sqrt (rms / (2.0 * sr));
        const double got = pitchAt (4.05 + 2 * 0.36 + 0.12);
        check (rms > 1e-3 && std::fabs (got - 64.0) < 0.6, "segunda : sol joué → mi répondu (tierce de l'andalou), un compás après", got);
    }
    // 6. déterminisme, bornes
    {
        FlamencoParams p; p.follow = 2; p.palo = Buleria; p.bpm = 220;
        const auto g = makeCompas (Buleria, 220, 6, 0.1);
        RandFlamenco a, b; a.prepare (sr); b.prepare (sr);
        auto oa = run (a, p, sr, 8.0, &g), ob = run (b, p, sr, 8.0, &g);
        double d = 0, pk = 0;
        bool fin = true;
        for (size_t i = 0; i < oa.l.size(); ++i)
        {
            d = std::max (d, std::fabs (oa.l[i] - ob.l[i]));
            pk = std::max (pk, std::fabs (oa.l[i]));
            fin = fin && std::isfinite (oa.l[i]);
        }
        check (d == 0.0, "même graine : sortie identique au bit près", d);
        check (fin && pk <= 1.0, "sortie finie, crête <= 0 dBFS", pk);
    }
    // 7. coût
    {
        FlamencoParams p; p.follow = 0; p.palo = Buleria;
        const auto g = makeCompas (Buleria, 220, 12, 0.1);
        RandFlamenco e; e.prepare (sr);
        const auto t0 = std::chrono::steady_clock::now();
        run (e, p, sr, 20.0, &g);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        check (s < 20.0 * 0.25, "CPU (suivi, percussion, abanico, segunda) < 25 % d'un cœur", 100.0 * s / 20.0);
    }
    std::printf (failures == 0 ? "TOUT OK\n" : "%d ECHEC(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
