// RandFlamenco : compás vivant pour guitare flamenca (et samba). C++ pur, sans JUCE, sans allocation dans process().
//
//   COMPÁS   : horloge du cycle (palo : soleá, bulería, alegrías, seguiriya, tangos, rumba, samba, partido alto).
//              SEGUIR : tempo et place dans le cycle déduits des attaques de la guitare (golpes, rasgueados) ;
//              LIVE   : tempo et position de l'hôte ;
//              FIJO   : métronome flamenco classique (tempo fixe, accents du palo).
//              UNO : le temps en cours devient le premier temps compté du palo (le 12 en bulería, le 1 ailleurs).
//   PERCUSIÓN: palmas claras / sordas (plusieurs palmeros), cajón (grave, claque), samba (surdo, tamborim, ganzá,
//              agogô), clic de métronome ; motifs par palo, variations et remates tirés au hasard (graine).
//   JALEO    : petits cris synthétiques (« olé », « eso », « agua ») en fin de compás, au hasard.
//   ABANICO  : chaque attaque d'un rasgueado est déployée en éventail : copies retardées, désaccordées, réparties
//              dans l'espace stéréo.
//   SEGUNDA  : une deuxième guitare répond aux falsetas un compás plus tard : la phrase jouée est rejouée note par
//              note à la tierce, à la sixte, à l'octave, en miroir ou en écho, dans la gamme choisie.
// Tout le hasard vient de générateurs Park-Miller semés par la graine.
#pragma once

#include "RandEngine.h"
#include "RandOnset.h"
#include "RandTracker.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace rnd
{
// ------------------------------------------------------------------ palos
enum Palo : int { Solea = 0, Buleria, Alegrias, Seguiriya, Tangos, Rumba, Samba, PartidoAlto, PaloCount };
enum Inst : int { PalmaClara = 0, PalmaSorda, CajonGrave, CajonSlap, Surdo, Tamborim, Ganza, Agogo, Clic, InstCount };

struct PaloDef
{
    const char* name;
    int beats;          // temps comptés par cycle
    int sub;            // pas par temps (2 = croches, 4 = doubles croches)
    int firstCount;     // numéro du premier temps compté (12 en bulería)
    uint32_t accents;   // bit i = temps i (0 = premier temps du cycle) accentué
    double tempo;       // tempo par défaut (temps / min)
    bool samba;
};

// accents à 3, 6, 8, 10, 12 (comptés de 1 à 12) → bits 2, 5, 7, 9, 11
inline constexpr uint32_t kAcc12 = (1u << 2) | (1u << 5) | (1u << 7) | (1u << 9) | (1u << 11);

inline const PaloDef& paloDef (int p) noexcept
{
    static const PaloDef d[PaloCount] = {
        { "Soleá", 12, 2, 1, kAcc12, 120.0, false },
        // bulería : on compte à partir de 12 ; temps 0 = « 12 », accents 12, 3, 6, 8, 10 → bits 0, 3, 6, 8, 10
        { "Bulería", 12, 2, 12, (1u << 0) | (1u << 3) | (1u << 6) | (1u << 8) | (1u << 10), 220.0, false },
        { "Alegrías", 12, 2, 1, kAcc12, 160.0, false },
        // seguiriya : 2 + 2 + 3 + 3 + 2 croches, accents sur 1, 3, 5, 8, 11
        { "Seguiriya", 12, 1, 1, (1u << 0) | (1u << 2) | (1u << 4) | (1u << 7) | (1u << 10), 220.0, false },
        { "Tangos", 4, 2, 1, (1u << 1) | (1u << 2) | (1u << 3), 110.0, false },
        { "Rumba", 4, 2, 1, (1u << 0) | (1u << 2), 105.0, false },
        { "Samba", 4, 4, 1, (1u << 1) | (1u << 3), 100.0, true },          // deux mesures de 2/4
        { "Partido alto", 4, 4, 1, (1u << 1) | (1u << 3), 96.0, true },
    };
    return d[p < 0 ? 0 : (p >= PaloCount ? PaloCount - 1 : p)];
}

// ------------------------------------------------------------------ motifs de percussion
// une ligne par instrument sur la grille du cycle : 'X' fort, 'x' faible, '.' rien, '?' coup possible (VARIATION)
struct PaloPattern { const char* line[InstCount]; };

// motifs : pour chaque palo, une ligne par instrument sur la grille du cycle (chaîne : 'X' fort, 'x' faible,
// '.' rien, '?' coup possible, tiré selon VARIATION)

inline const PaloPattern& paloPattern (int p) noexcept
{
    // 12 temps × 2 croches = 24 pas (seguiriya : 12 pas) ; 4 temps × 2 = 8 ; samba : 4 × 4 = 16
    static const PaloPattern pats[PaloCount] = {
        // soleá : claras sur les accents, sordas en contretemps, cajón sur 3 6 8 10 12
        { { "..?.X.?.?.X.?.X.?.X.?.X.", ".x.x.x.x.x.x.x.x.x.x.x.x", "....X.....X...X...X...X.", "?...?.?.?.?.?.?.?...?..X",
            "", "", "", "", "X.x.x.X.x.x.X.x.X.x.X.x." } },
        // bulería (temps 0 = 12)
        { { "X.?.?.X.?.?.X.?.X.?.X.?.", ".x.x.x.x.x.x.x.x.x.x.x.x", "X.....X.....X...X...X...", "..?.?...?.?.?...?.?..?.?",
            "", "", "", "", "X.x.x.X.x.x.X.x.X.x.X.x." } },
        // alegrías
        { { "..?.X.?.?.X.?.X.?.X.?.X.", ".x.x.x.x.x.x.x.x.x.x.x.x", "....X.....X...X...X...X.", "?...?.?.?.?.?.?.?...?..X",
            "", "", "", "", "X.x.x.X.x.x.X.x.X.x.X.x." } },
        // seguiriya (12 croches : 2 + 2 + 3 + 3 + 2)
        { { "X.X.X..X..X.", ".x.x.xx.xx.x", "X.X.X..X..X.", "..?..?..?..?", "", "", "", "", "XxXxXxxXxxXx" } },
        // tangos : palmas sur 2 3 4, grave sur 1
        { { "..X.X.X.", "?x?x?x?x", "X...?...", "..X...X?", "", "", "", "", "XxxxXxXx" } },
        // rumba
        { { "X..X..X.", "?x?x?x?x", "X..?X...", "..X...X.", "", "", "", "", "XxXxXxXx" } },
        // samba (2 mesures de 2/4) : surdo marque le 2e temps de chaque mesure
        { { "", "", "", "", "x...X...x...X...", "X.X.?X.X.X.?X.X.", "XxxxXxxxXxxxXxxx", "X...x.?.X...x.?.", "X...x...X...x..." } },
        // partido alto : tamborim du partido alto
        { { "", "", "", "", "x...X...x...X...", ".X..X.X..X.X..X.", "XxxxXxxxXxxxXxxx", "X.x...x.X.x...x.", "X...x...X...x..." } },
    };
    return pats[p < 0 ? 0 : (p >= PaloCount ? PaloCount - 1 : p)];
}


// ------------------------------------------------------------------ motifs personnalisés (un par palo)
// Écrits par l'interface (fil de messages), lus par le moteur (fil audio) : uniquement des atomiques, aucun verrou.
// Une case lue pendant une modification est soit l'ancienne, soit la nouvelle valeur : sans conséquence.
// Cases : 0 '.', 1 'x' (faible), 2 'X' (fort), 3 '?' (selon VARIATION).
struct FlamencoCustom
{
    static constexpr int kSteps = 32;   // 12 temps x 2 croches au plus (24) ; samba 16
    struct Palo
    {
        std::atomic<bool> on { false };
        std::atomic<uint32_t> accents { 0 };
        std::atomic<int8_t> cells[InstCount][kSteps];
        Palo() { for (auto& r : cells) for (auto& c : r) c.store (0, std::memory_order_relaxed); }
    };
    Palo palo[PaloCount];

    static int8_t fromChar (char c) noexcept { return c == 'x' ? 1 : c == 'X' ? 2 : c == '?' ? 3 : 0; }
    static char toChar (int v) noexcept { return v == 1 ? 'x' : v == 2 ? 'X' : v == 3 ? '?' : '.'; }
    static int steps (int p) noexcept { const auto& d = paloDef (p); return d.beats * d.sub; }

    // copie du motif d'origine (fil de messages)
    void loadFactory (int p) noexcept
    {
        auto& c = palo[p];
        const auto& pat = paloPattern (p);
        const int n = steps (p);
        for (int i = 0; i < InstCount; ++i)
        {
            const char* line = pat.line[i];
            const int len = line != nullptr ? (int) std::strlen (line) : 0;
            for (int k = 0; k < kSteps; ++k)
                c.cells[i][k].store (k < n && len > 0 ? fromChar (line[k % len]) : (int8_t) 0, std::memory_order_relaxed);
        }
        c.accents.store (paloDef (p).accents, std::memory_order_relaxed);
    }
    void clear (int p) noexcept
    {
        for (auto& r : palo[p].cells) for (auto& x : r) x.store (0, std::memory_order_relaxed);
        palo[p].accents.store (0, std::memory_order_relaxed);
    }
    bool isEmpty (int p) const noexcept
    {
        if (palo[p].accents.load (std::memory_order_relaxed) != 0) return false;
        for (auto& r : palo[p].cells) for (auto& x : r) if (x.load (std::memory_order_relaxed) != 0) return false;
        return true;
    }
};

struct FlamencoParams
{
    // compás
    int palo = Solea;
    int follow = 0;            // 0 seguir, 1 live, 2 fijo
    double bpm = 120.0;        // mode FIJO
    double sens = 60.0;        // % : sensibilité des attaques (seuil)
    bool waitLock = true;      // SEGUIR : silence tant que le compás n'est pas trouvé
    bool unoPressed = false;   // front montant : le temps en cours devient le premier
    double seed = 1.0;
    bool seedlock = true;
    // percussion
    bool percOn = true;
    int sound = 0;             // 0 conjunto (palmas + cajón ou batucada), 1 palmas, 2 cajón, 3 clic (métronome)
    double palmeros = 2.0;     // 1..3
    double variation = 30.0;   // % : coups ajoutés / retirés
    double remate = 30.0;      // % : chance d'un remate en fin de compás
    double humano = 30.0;      // % : jeu humain (décalages, nuances)
    double percLevelDb = -6.0;
    // jaleo
    double jaleo = 15.0;       // % de compases terminés par un jaleo
    double jaleoLevelDb = -10.0;
    // abanico
    bool abOn = true;
    int abMode = 0;            // 0 rasgueados seulement, 1 toutes les attaques
    double abAmount = 50.0;    // % → 0 à 12 copies
    double abSpread = 25.0;    // ms entre copies
    double abLenMs = 90.0;
    double abDetune = 12.0;    // cents
    double abWidth = 80.0;     // %
    double abLevelDb = -6.0;
    // segunda
    bool sgOn = true;
    int sgScale = 0;           // 0 andaluz (frigio mayor), 1 frigio, 2 mayor, 3 menor
    int sgRoot = 4;            // 0 = do ... 4 = mi
    double sgWeights[5] = { 60, 30, 20, 20, 30 };   // tercera, sexta, octava, espejo, eco
    int sgDelay = 0;           // 0 un compás, 1 medio compás, 2 dos compases
    double sgProb = 70.0;      // % de falsetas qui reçoivent une réponse
    double sgTone = 60.0;      // % : brillance de la réponse
    double sgLevelDb = -6.0;
    // sortie
    double dryDb = 0.0;
    double outDb = 0.0;
};

struct FlamencoContext
{
    bool playing = false;
    double ppq = 0.0, bpm = 120.0;
};

// événements pour l'interface
struct FlamencoUiEvent
{
    double time = 0;   // s
    int kind = 0;      // 0 coup de percussion (inst), 1 attaque de guitare, 2 abanico (copies), 3 réponse de segunda, 4 jaleo
    int a = 0;         // inst / nombre de copies / transformation
    float b = 0;       // vélocité / hauteur
    int beat = 0;      // temps du cycle
};

class FlamencoUiFifo
{
public:
    static constexpr uint32_t kSize = 512;
    void push (const FlamencoUiEvent& e) noexcept
    {
        const uint32_t w = write.load (std::memory_order_relaxed);
        buf[w % kSize] = e;
        write.store (w + 1, std::memory_order_release);
    }
    int read (uint32_t& last, FlamencoUiEvent* dest, int maxN) const noexcept
    {
        const uint32_t w = write.load (std::memory_order_acquire);
        if (w - last > kSize) last = w - kSize;
        int n = 0;
        while (last != w && n < maxN) dest[n++] = buf[(last++) % kSize];
        return n;
    }

private:
    std::array<FlamencoUiEvent, kSize> buf {};
    std::atomic<uint32_t> write { 0 };
};

class RandFlamenco
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        bufLen = (int) (10.0 * sr);
        buf.assign ((size_t) bufLen, 0.0f);
        onset.prepare (sr);
        onset.setRatio (1.8);
        tracker.prepare (sr);
        setHP (hpIn, 150.0);   // micro dans la caisse : on retire le « boum » avant la détection
        setHP (hpStrum, 2000.0);
        reset();
    }

    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        wpos = 0;
        clock = 0;
        onset.reset();
        tracker.reset();
        nOnsets = 0;
        period = 60.0 / paloDef (P.palo).tempo * sr;
        phase = 0;
        beatInCycle = 0;
        locked = false;
        confidence = 0;
        lastStep = -1;
        for (auto& e : slotEnergy) e = 0;
        rotPending = 0; rotVotes = 0;
        for (auto& v : voices) v.on = false;
        for (auto& g : grains) g.on = false;
        jal = Jaleo {};
        burstCount = 0; lastOnset = -100000; measLeft = 0; strAcc = 0; strE[0] = strE[1] = strE[2] = 0; strN = 0; strRefr = 0;
        blockLen = (int) (0.002 * sr);
        onE = offE = 0; halfVotes = 0;
        notesRec = 0; notesPrev = 0;
        sg = Segunda {};
        hp1 = 0; hpx = 0;
        reseed();
    }

    void reseed()
    {
        const auto s = seedfrom (P.seed);
        rP = s; rA = (s * 31 + 7) % kM31 + 1; rS = (s * 53 + 11) % kM31 + 1; rJ = (s * 97 + 13) % kM31 + 1;
    }

    void setParams (const FlamencoParams& p) noexcept
    {
        const bool paloChanged = p.palo != P.palo;
        const bool seedChanged = std::fabs (p.seed - P.seed) > 0.5;
        const bool uno = p.unoPressed && ! P.unoPressed;
        P = p;
        if (paloChanged)
        {
            beatInCycle = beatInCycle % paloDef (P.palo).beats;
            for (auto& e : slotEnergy) e = 0;
        }
        if (seedChanged && P.seedlock) reseed();
        if (uno) unoRequest = true;
        TrackerParams tp;
        tp.gateDb = -50.0;
        tp.confidence = 55.0;
        tracker.setParams (tp);
    }

    void transportStarted() noexcept { if (P.seedlock) reseed(); }

    // motifs personnalisés (possédés par le processeur ; nullptr = motifs d'origine seulement)
    void setCustom (const FlamencoCustom* c) noexcept { custom = c; }
    bool customOn() const noexcept { return custom != nullptr && custom->palo[P.palo].on.load (std::memory_order_relaxed); }
    // accents en vigueur pour le palo courant : ceux du motif perso s'il est actif, sinon ceux du palo
    uint32_t accentsNow() const noexcept
    {
        return customOn() ? custom->palo[P.palo].accents.load (std::memory_order_relaxed) : paloDef (P.palo).accents;
    }

    // un échantillon (entrée mono de la guitare), sortie stéréo
    void process (double inL, double inR, double& outL, double& outR, const FlamencoContext& ctx) noexcept
    {
        const double x = 0.5 * (inL + inR);
        buf[(size_t) wpos] = (float) x;
        const int64_t now = clock;

        // ---- attaques (sur l'entrée filtrée)
        const double xh = runHP (hpIn, x);
        const double gate = std::pow (10.0, (-72.0 + 0.5 * (100.0 - P.sens) * 0.6) / 20.0);   // 60 % → -60 dB
        const bool atk = onset.push (xh, gate);
        // force de l'attaque : crête large bande sur les 15 ms qui suivent (golpe et rasgueado compris)
        if (atk) { measLeft = (int) (0.015 * sr); measPeak = 0; measT0 = now; }
        if (measLeft > 0)
        {
            measPeak = mx (measPeak, std::fabs (x));
            if (--measLeft == 0) onGuitarOnset (measT0, measPeak + 1e-6, now);
        }
        // doigts du rasgueado : énergie aiguë par blocs de 2 ms ; un doigt = bloc nettement plus fort que les trois
        // précédents (une note tenue ne redéclenche pas : son énergie ne remonte pas)
        {
            const double h = run (hpStrum, x);
            strAcc += h * h;
            if (strRefr > 0) --strRefr;
            bool trig = false;
            if (++strN >= blockLen)
            {
                const double E = strAcc / blockLen;
                const double ref = (strE[0] + strE[1] + strE[2]) / 3.0;
                trig = strRefr == 0 && E > 2.5 * ref + 1e-12 && E > gate * gate * 4.0;
                strE[2] = strE[1]; strE[1] = strE[0]; strE[0] = E;
                strAcc = 0; strN = 0;
            }
            if (trig)
            {
                strRefr = (int) (0.010 * sr);
                burstCount = (now - lastOnset) < (int64_t) (0.070 * sr) ? burstCount + 1 : 1;
                lastOnset = now;
                if (P.abOn && (P.abMode == 1 || burstCount >= 3)) spawnAbanico (now);
            }
        }

        // ---- horloge du compás
        stepClock (now, ctx);

        // ---- segunda : suivi de hauteur et enregistrement des notes
        if (P.sgOn) trackNotes (now, x);

        // ---- voix
        double pL = 0, pR = 0;
        for (auto& v : voices)
            if (v.on) renderVoice (v, pL, pR);
        const double pg = std::pow (10.0, P.percLevelDb / 20.0);
        double jL = 0, jR = 0;
        if (jal.on) renderJaleo (jL, jR);
        const double jg = std::pow (10.0, P.jaleoLevelDb / 20.0);
        double aL = 0, aR = 0;
        for (auto& g : grains)
            if (g.on) renderGrain (g, aL, aR);
        const double ag = std::pow (10.0, P.abLevelDb / 20.0);
        double sL = 0, sR = 0;
        if (P.sgOn) renderSegunda (now, sL, sR);
        const double sgg = std::pow (10.0, P.sgLevelDb / 20.0);
        const double dry = std::pow (10.0, P.dryDb / 20.0);
        const double out = std::pow (10.0, P.outDb / 20.0);
        outL = softClip ((inL * dry + pL * pg + jL * jg + aL * ag + sL * sgg) * out);
        outR = softClip ((inR * dry + pR * pg + jR * jg + aR * ag + sR * sgg) * out);
        lastPerc = pL + pR;
        wpos = (wpos + 1) % bufLen;
        ++clock;
    }

    // ---- état pour l'interface et les tests
    FlamencoUiFifo& uiEvents() noexcept { return fifo; }
    const FlamencoUiFifo& uiEvents() const noexcept { return fifo; }
    double timeSeconds() const noexcept { return (double) clock / sr; }
    double tempoBpm() const noexcept { return 60.0 * sr / period; }
    double beatPhase() const noexcept { return phase; }        // 0..1 dans le temps en cours
    int currentBeat() const noexcept { return beatInCycle; }    // 0 = premier temps du cycle
    bool isLocked() const noexcept { return P.follow != 0 || locked; }
    double lockConfidence() const noexcept { return P.follow != 0 ? 1.0 : confidence; }
    int answering() const noexcept { return sg.active ? sg.transform : -1; }
    double percSum() const noexcept { return lastPerc; }        // somme percussion (tests)

private:
    static double softClip (double x) noexcept
    {
        const double t = 0.7079, a = std::fabs (x);
        if (a <= t) return std::isfinite (x) ? x : 0.0;
        const double y = t + (1.0 - t) * std::tanh ((a - t) / (1.0 - t));
        return x < 0 ? -y : y;
    }
    static double mx (double a, double b) noexcept { return a > b ? a : b; }
    static double mn (double a, double b) noexcept { return a < b ? a : b; }
    double rnd01 (int64_t& r) noexcept { return lcg (r); }

    // ------------------------------------------------------------ filtres
    struct Biq { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0; };
    void setHP (Biq& f, double fc)
    {
        const double w = kTwoPi * fc / sr, al = std::sin (w) / (2 * 0.7071), c = std::cos (w), a0 = 1 + al;
        f.b0 = (1 + c) * 0.5 / a0; f.b1 = -(1 + c) / a0; f.b2 = f.b0; f.a1 = -2 * c / a0; f.a2 = (1 - al) / a0;
    }
    static void setBP (Biq& f, double fc, double q, double fs)
    {
        fc = fc < 30 ? 30 : (fc > 0.45 * fs ? 0.45 * fs : fc);
        const double w = kTwoPi * fc / fs, al = std::sin (w) / (2 * q), a0 = 1 + al;
        f.b0 = al / a0; f.b1 = 0; f.b2 = -al / a0; f.a1 = -2 * std::cos (w) / a0; f.a2 = (1 - al) / a0;
    }
    static void setLP (Biq& f, double fc, double q, double fs)
    {
        fc = fc < 30 ? 30 : (fc > 0.45 * fs ? 0.45 * fs : fc);
        const double w = kTwoPi * fc / fs, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al;
        f.b0 = (1 - c) * 0.5 / a0; f.b1 = (1 - c) / a0; f.b2 = f.b0; f.a1 = -2 * c / a0; f.a2 = (1 - al) / a0;
    }
    static double run (Biq& f, double x) noexcept
    {
        const double y = f.b0 * x + f.z1;
        f.z1 = f.b1 * x - f.a1 * y + f.z2;
        f.z2 = f.b2 * x - f.a2 * y;
        return y;
    }
    double runHP (Biq& f, double x) noexcept { return run (f, x); }

    // ------------------------------------------------------------ suivi du tempo et du compás
    static constexpr int kMaxOn = 48;

    void onGuitarOnset (int64_t t, double strength, int64_t now) noexcept
    {
        // mémoire des attaques (6 dernières secondes)
        const int k = nOnsets % kMaxOn;
        onT[(size_t) k] = t;
        onS[(size_t) k] = strength;
        ++nOnsets;
        FlamencoUiEvent ev; ev.time = (double) t / sr; ev.kind = 1; ev.b = (float) strength; ev.beat = beatInCycle;
        fifo.push (ev);

        if (P.follow != 0) return;
        if (nOnsets >= 6 && (nOnsets % 3) == 0) estimateTempo (t);   // une estimation toutes les 3 attaques
        // verrouillage de phase : l'attaque (mesurée 15 ms plus tard) tire la phase vers la croche la plus proche
        const double ph0 = phase - (double) (now - t) / period;
        const double e = ph0 * 2.0 - std::floor (ph0 * 2.0 + 0.5);   // écart à la croche la plus proche, en croches
        const double w = mn (1.0, strength * 8.0);
        phase -= 0.25 * e * 0.5 * w;
        period *= 1.0 + 0.02 * e * 0.5 * w;
        confidence = 0.9 * confidence + 0.1 * (1.0 - mn (1.0, std::fabs (e) * 3.0));
        // énergie par temps du cycle (pour retrouver le premier temps à partir des accents)
        {
            const int nb = paloDef (P.palo).beats;
            double pp = ph0;
            int bi = beatInCycle;
            while (pp < 0) { pp += 1.0; bi = (bi + nb - 1) % nb; }
            const int nearest = (bi + (pp > 0.5 ? 1 : 0)) % nb;
            if (std::fabs (pp - std::round (pp)) < 0.2)
                slotEnergy[(size_t) nearest] += strength * strength;   // carré : les accents (golpe + rasgueado) dominent
            const double dOn = std::fabs (pp - std::round (pp)), dOff = std::fabs (pp - 0.5);
            if (dOn < 0.15) onE += strength * strength;
            else if (dOff < 0.15) offE += strength * strength;
        }
    }

    // tempo : score de chaque période candidate selon les écarts entre paires d'attaques, avec un a priori autour du
    // tempo du palo (lève l'ambiguïté double / moitié)
    void estimateTempo (int64_t t) noexcept
    {
        const double prior = paloDef (P.palo).tempo;
        double best = -1, bestBpm = 60.0 * sr / period;
        // 24 attaques les plus récentes, périodes candidates de 2 en 2 bpm puis affinage au bpm près (coût borné :
        // environ 30 000 évaluations par estimation, hors du chemin de chaque échantillon)
        int idx[24];
        int n = 0;
        for (int k = 0; k < 24 && k < nOnsets; ++k)
            idx[n++] = (int) ((nOnsets - 1 - k) % kMaxOn);
        auto score = [&] (double bpm)
        {
            const double per = 60.0 / bpm * sr;
            double sc = 0;
            for (int a = 0; a < n; ++a)
            {
                const int64_t ti = onT[(size_t) idx[a]];
                if (t - ti > (int64_t) (6.0 * sr)) continue;
                for (int c = a + 1; c < n; ++c)
                {
                    const int64_t tj = onT[(size_t) idx[c]];
                    if (t - tj > (int64_t) (6.0 * sr)) continue;
                    const double d = std::fabs ((double) (tj - ti)) / per;
                    if (d < 0.35 || d > 4.5) continue;
                    const double f = d * 2.0 - std::floor (d * 2.0 + 0.5);
                    const double q = f * f / (2 * 0.06 * 0.06);
                    const double g = 1.0 / (1.0 + q + 0.5 * q * q);   // cloche (approximation de exp(-q))
                    const bool whole = std::fabs (d - std::floor (d + 0.5)) < 0.1;
                    sc += g * (whole ? 1.0 : 0.55) * std::sqrt (onS[(size_t) idx[a]] * onS[(size_t) idx[c]]);
                }
            }
            const double lr = std::log2 (bpm / prior);
            return sc * std::exp (-lr * lr / (2 * 0.45 * 0.45));
        };
        for (int bpm = 50; bpm <= 280; bpm += 2)
        {
            const double sc = score (bpm);
            if (sc > best) { best = sc; bestBpm = bpm; }
        }
        for (double bpm = bestBpm - 1.5; bpm <= bestBpm + 1.5; bpm += 0.5)
        {
            const double sc = score (bpm);
            if (sc > best) { best = sc; bestBpm = bpm; }
        }
        if (best > 0)
        {
            const double target = 60.0 / bestBpm * sr;
            const double ratio = target / period;
            // un changement franc (> 8 %) est adopté d'un coup, sinon on glisse
            period = (ratio > 1.08 || ratio < 0.92) ? target : period + 0.3 * (target - period);
            locked = nOnsets >= 10 && confidence > 0.45;
        }
    }

    void stepClock (int64_t now, const FlamencoContext& ctx) noexcept
    {
        const auto& pd = paloDef (P.palo);
        bool newBeat = false;
        if (P.follow == 1 && ctx.playing)
        {
            // LIVE : la noire de l'hôte est le temps compté
            period = 60.0 / mx (20.0, ctx.bpm) * sr;
            const double beatsPos = ctx.ppq + liveOffset;
            const auto b = (int64_t) std::floor (beatsPos);
            phase = beatsPos - (double) b;
            const int bic = (int) (((b % pd.beats) + pd.beats) % pd.beats);
            if (bic != beatInCycle || b != lastLiveBeat) { newBeat = b != lastLiveBeat; beatInCycle = bic; }
            lastLiveBeat = b;
            if (unoRequest) { liveOffset -= (double) (bic); unoRequest = false; }
        }
        else
        {
            if (P.follow == 2 || (P.follow == 1 && ! ctx.playing)) period = 60.0 / juce_clamp (P.bpm, 30.0, 300.0) * sr;
            phase += 1.0 / period;
            if (unoRequest)
            {
                // le temps en cours (le plus proche) devient le premier du cycle
                beatInCycle = 0;
                if (phase > 0.5) { phase -= 1.0; }
                unoRequest = false;
                for (auto& e : slotEnergy) e = 0;
                cycleStart = true;
            }
            if (phase >= 1.0)
            {
                phase -= 1.0;
                beatInCycle = (beatInCycle + 1) % pd.beats;
                newBeat = true;
                if (beatInCycle == 0) cycleEnd();
            }
        }
        if (newBeat && P.follow == 1 && beatInCycle == 0) cycleEnd();

        // pas de la grille (croches / doubles croches) : déclenche la percussion
        const int step = beatInCycle * pd.sub + (int) std::floor (phase * pd.sub);
        if (step != lastStep)
        {
            lastStep = step;
            const bool silent = P.follow == 0 && P.waitLock && ! locked;
            if (P.percOn && ! silent) playStep (step, now);
        }
    }

    // fin de cycle : recalage du premier temps (SEGUIR), jaleo, réponse de la segunda
    void cycleEnd() noexcept
    {
        const auto& pd = paloDef (P.palo);
        if (P.follow == 0)
        {
            // verrouillé d'une demi-pulsation à côté ? (les attaques fortes tombent sur les contretemps)
            if (offE > 1.5 * onE + 1e-9) halfVotes += offE > 3.0 * onE ? 2 : 1; else halfVotes = 0;
            if (halfVotes >= 2)
            {
                phase += 0.5;
                if (phase >= 1.0) { phase -= 1.0; beatInCycle = (beatInCycle + 1) % pd.beats; }
                halfVotes = 0;
                for (auto& e : slotEnergy) e = 0;
            }
            onE = offE = 0;
            // rotation qui aligne le mieux l'énergie des attaques sur les accents du palo
            int bestR = 0;
            double best = -1, cur = 0;
            const uint32_t acc = accentsNow();
            for (int r = 0; r < pd.beats; ++r)
            {
                double sc = 0;
                for (int b = 0; b < pd.beats; ++b)
                    if (acc & (1u << ((b + r) % pd.beats))) sc += slotEnergy[(size_t) b];
                if (r == 0) cur = sc;
                if (sc > best) { best = sc; bestR = r; }
            }
            if (bestR != 0 && best > cur * 1.25 + 1e-6)
            {
                const int vote = best > 2.0 * cur + 1e-6 ? 2 : 1;   // évidence nette : décision immédiate
                if (bestR == rotPending) rotVotes += vote; else { rotPending = bestR; rotVotes = vote; }
                if (rotVotes >= 2)
                {
                    // la position (b) devient (b + bestR) : on décale le compteur
                    beatInCycle = (beatInCycle + bestR) % pd.beats;
                    rotVotes = 0;
                    rotPending = 0;
                    for (auto& e : slotEnergy) e = 0;
                }
            }
            else rotVotes = 0;
            for (auto& e : slotEnergy) e *= 0.5;   // mémoire d'environ deux cycles
        }
        // jaleo
        if (lcg (rJ) * 100.0 < P.jaleo && ! (P.follow == 0 && P.waitLock && ! locked)) startJaleo();
        // segunda : une falseta (au moins 3 notes) appelle une réponse
        if (P.sgOn)
        {
            if (++sgCycles >= (P.sgDelay == 2 ? 2 : 1))
            {
                sgCycles = 0;
                scheduleAnswer();
            }
        }
        cycleStart = true;
    }

    // ------------------------------------------------------------ percussion
    bool instInSound (int inst, bool samba) const noexcept
    {
        switch (P.sound)
        {
            case 1: return inst == PalmaClara || inst == PalmaSorda || (samba && (inst == Tamborim || inst == Ganza));
            case 2: return inst == CajonGrave || inst == CajonSlap || (samba && (inst == Surdo || inst == Agogo));
            case 3: return inst == Clic;
            default: return inst != Clic;
        }
    }

    void playStep (int step, int64_t now) noexcept
    {
        const auto& pd = paloDef (P.palo);
        const auto& pat = paloPattern (P.palo);
        const bool cust = customOn();
        const int steps = pd.beats * pd.sub;
        const double var = P.variation * 0.01, hum = P.humano * 0.01;
        // remate : sur les deux derniers temps, chance de doubler la grille (cajón, palmas)
        if (step == steps - 2 * pd.sub && ! pd.samba) remateOn = lcg (rP) * 100.0 < P.remate;
        const bool inRemate = remateOn && step >= steps - 2 * pd.sub;
        for (int inst = 0; inst < InstCount; ++inst)
        {
            if (! instInSound (inst, pd.samba)) continue;
            char c;
            if (cust)
            {
                // motif perso : le clic suit les temps (et les accents perso), les autres lignes sont lues telles quelles
                c = inst == Clic ? (step % pd.sub == 0 ? 'X' : '.')
                                 : FlamencoCustom::toChar (custom->palo[P.palo].cells[inst][step % FlamencoCustom::kSteps].load (std::memory_order_relaxed));
                if (c == '.') continue;
            }
            else
            {
                const char* line = pat.line[inst];
                if (line == nullptr || line[0] == 0) continue;
                c = line[step % (int) std::strlen (line)];
            }
            double vel = 0;
            if (c == 'X') vel = 1.0;
            else if (c == 'x') vel = 0.55;
            else if (c == '?') vel = lcg (rP) < var ? 0.5 : 0.0;
            // variation : retire parfois un coup faible
            if (c == 'x' && inst != Clic && lcg (rP) < var * 0.3) vel = 0;
            if (inRemate && (inst == CajonSlap || inst == PalmaClara) && vel <= 0 && lcg (rP) < 0.7) vel = 0.7;
            if (vel <= 0) continue;
            if (inst == Clic)
            {
                // métronome : clic aigu sur les accents du palo, sur les temps seulement
                if (step % pd.sub != 0) continue;
                const int beat = step / pd.sub;
                vel = (accentsNow() & (1u << beat)) ? 1.0 : 0.45;
            }
            vel *= 1.0 - 0.25 * hum * lcg (rP);
            const int copies = (inst == PalmaClara || inst == PalmaSorda) ? juce_clampi ((int) std::lround (P.palmeros), 1, 3) : 1;
            for (int k = 0; k < copies; ++k)
            {
                const int delay = (int) ((k * 0.004 + hum * 0.012 * lcg (rP)) * sr * (k == 0 ? (inst == Clic ? 0.0 : 0.5) : 1.0));
                const double pan = copies == 1 ? (inst == CajonGrave || inst == Surdo || inst == Clic ? 0.0 : 0.2) : (k == 0 ? -0.45 : k == 1 ? 0.45 : 0.0);
                startVoice (inst, vel * (k == 0 ? 1.0 : 0.8), pan, delay);
            }
            FlamencoUiEvent ev; ev.time = (double) now / sr; ev.kind = 0; ev.a = inst; ev.b = (float) vel; ev.beat = step / pd.sub;
            fifo.push (ev);
        }
    }

    struct Voice
    {
        bool on = false;
        int inst = 0, n = 0, len = 1, wait = 0;
        double vel = 1, gL = 0.7, gR = 0.7, ph = 0, ph2 = 0;
        Biq f1, f2;
        double tone = 0;
    };
    std::array<Voice, 32> voices {};

    void startVoice (int inst, double vel, double pan, int delay) noexcept
    {
        Voice* v = nullptr;
        for (auto& c : voices) if (! c.on) { v = &c; break; }
        if (v == nullptr) return;
        *v = Voice {};
        v->on = true; v->inst = inst; v->vel = vel; v->wait = delay;
        v->gL = std::sqrt (0.5 * (1 - pan)); v->gR = std::sqrt (0.5 * (1 + pan));
        const double j = lcg (rP);
        switch (inst)
        {
            case PalmaClara: v->len = (int) (0.06 * sr); setBP (v->f1, 1700 + 900 * j, 1.1, sr); setBP (v->f2, 3800 + 1200 * j, 2.0, sr); break;
            case PalmaSorda: v->len = (int) (0.08 * sr); setBP (v->f1, 650 + 250 * j, 0.9, sr); setLP (v->f2, 1400, 0.7, sr); break;
            case CajonGrave: v->len = (int) (0.25 * sr); setLP (v->f1, 260, 0.8, sr); v->tone = 95 + 15 * j; break;
            case CajonSlap: v->len = (int) (0.12 * sr); setBP (v->f1, 2800 + 800 * j, 1.4, sr); setBP (v->f2, 6500, 1.0, sr); v->tone = 210; break;
            case Surdo: v->len = (int) (0.6 * sr); setLP (v->f1, 200, 0.7, sr); v->tone = 62 + 4 * j; break;
            case Tamborim: v->len = (int) (0.09 * sr); setBP (v->f1, 1050 + 80 * j, 9.0, sr); setBP (v->f2, 4200, 1.5, sr); break;
            case Ganza: v->len = (int) (0.045 * sr); setBP (v->f1, 7000 + 1500 * j, 1.2, sr); break;
            case Agogo: v->len = (int) (0.35 * sr); v->tone = lcg (rP) < 0.5 ? 880.0 : 660.0; break;
            default: v->len = (int) (0.025 * sr); v->tone = vel > 0.9 ? 1760.0 : 1320.0; break;   // clic
        }
    }

    void renderVoice (Voice& v, double& L, double& R) noexcept
    {
        if (v.wait > 0) { --v.wait; return; }
        const double t = (double) v.n / sr;
        const double nz = lcg (rP) * 2.0 - 1.0;
        double y = 0;
        switch (v.inst)
        {
            case PalmaClara:
            {
                // trois micro-impacts (les doigts sur la paume) puis la résonance des mains
                const double e = std::exp (-t / 0.012) + 0.6 * (t > 0.003 ? std::exp (-(t - 0.003) / 0.009) : 0) + 0.4 * (t > 0.007 ? std::exp (-(t - 0.007) / 0.01) : 0);
                y = (run (v.f1, nz) * 1.6 + run (v.f2, nz) * 0.8) * e * 1.4;
                break;
            }
            case PalmaSorda: y = run (v.f2, run (v.f1, nz)) * std::exp (-t / 0.02) * 2.2; break;
            case CajonGrave:
            {
                const double f = v.tone * (1.0 + 0.8 * std::exp (-t / 0.015));
                v.ph += f / sr;
                y = std::sin (kTwoPi * v.ph) * std::exp (-t / 0.09) * 0.9 + run (v.f1, nz) * std::exp (-t / 0.02) * 0.9;
                break;
            }
            case CajonSlap:
            {
                v.ph += v.tone / sr;
                y = run (v.f1, nz) * std::exp (-t / 0.012) * 1.6 + run (v.f2, nz) * std::exp (-t / 0.05) * 0.5   // timbre (cordes)
                    + std::sin (kTwoPi * v.ph) * std::exp (-t / 0.02) * 0.4;
                break;
            }
            case Surdo:
            {
                const double f = v.tone * (1.0 + 0.4 * std::exp (-t / 0.02));
                v.ph += f / sr;
                y = std::sin (kTwoPi * v.ph) * std::exp (-t / 0.25) * 0.95 + run (v.f1, nz) * std::exp (-t / 0.01) * 0.6;
                break;
            }
            case Tamborim: y = run (v.f1, nz) * std::exp (-t / 0.03) * 3.0 + run (v.f2, nz) * std::exp (-t / 0.004) * 0.8; break;
            case Ganza: y = run (v.f1, nz) * (1.0 - std::exp (-t / 0.004)) * std::exp (-t / 0.015) * 1.4; break;
            case Agogo:
            {
                // cloche : partiels inharmoniques
                v.ph += v.tone / sr;
                v.ph2 += v.tone * 2.76 / sr;
                y = (std::sin (kTwoPi * v.ph) + 0.4 * std::sin (kTwoPi * v.ph2)) * std::exp (-t / 0.12) * 0.45;
                break;
            }
            default:
                v.ph += v.tone / sr;
                y = std::sin (kTwoPi * v.ph) * std::exp (-t / 0.006) * 0.8;
                break;
        }
        y *= v.vel;
        L += y * v.gL;
        R += y * v.gR;
        if (++v.n >= v.len) v.on = false;
    }

    // ------------------------------------------------------------ jaleo
    struct Jaleo
    {
        bool on = false;
        int n = 0, len = 1, word = 0;
        double ph = 0, f0 = 280, pan = 0;
        Biq r[3], s;
    };
    Jaleo jal;
    static constexpr double kForm[5][3] = { { 700, 1150, 2700 }, { 450, 1900, 2600 }, { 330, 2000, 2900 }, { 480, 850, 2600 }, { 370, 650, 2600 } };

    void startJaleo() noexcept
    {
        jal = Jaleo {};
        jal.on = true;
        jal.word = (int) std::floor (lcg (rJ) * 3.0) % 3;     // 0 olé, 1 eso, 2 agua
        jal.len = (int) ((0.45 + 0.2 * lcg (rJ)) * sr);
        jal.f0 = 230 + 120 * lcg (rJ);
        jal.pan = lcg (rJ) * 1.2 - 0.6;
        setBP (jal.s, 5500, 1.5, sr);
        FlamencoUiEvent ev; ev.time = (double) clock / sr; ev.kind = 4; ev.a = jal.word; ev.beat = beatInCycle;
        fifo.push (ev);
    }

    void renderJaleo (double& L, double& R) noexcept
    {
        const double t = (double) jal.n / (double) jal.len;
        // voyelles successives : olé = O → (L) → E ; eso = E → S → O ; agua = A → U → A
        int va, vb;
        double g, fric = 0;
        if (jal.word == 0) { va = 3; vb = 1; g = t < 0.35 ? 0 : mn (1.0, (t - 0.35) / 0.15); }
        else if (jal.word == 1) { va = 1; vb = 3; g = t < 0.4 ? 0 : 1; fric = (t > 0.28 && t < 0.42) ? 1.0 : 0.0; }
        else { va = 0; vb = 0; g = 0; }
        const bool gap = (jal.word == 0 && t > 0.3 && t < 0.36) || (jal.word == 1 && t > 0.28 && t < 0.42);
        if ((jal.n & 15) == 0)
            for (int k = 0; k < 3; ++k)
            {
                double f = kForm[va][k] + (kForm[vb][k] - kForm[va][k]) * g;
                if (jal.word == 2 && t > 0.35 && t < 0.6) f = kForm[4][k];   // le « u » de agua
                setBP (jal.r[k], f, k == 0 ? 6.0 : 9.0, sr);
            }
        const double f0 = jal.f0 * (1.0 + 0.25 * std::sin (kPi * mn (1.0, t * 1.3))) * (1.0 - 0.3 * t);   // cri : monte puis retombe
        jal.ph += f0 / sr;
        if (jal.ph >= 1.0) jal.ph -= 1.0;
        const double src = 2.0 * jal.ph - 1.0 - blep (jal.ph, f0 / sr);
        double y = gap ? 0.0 : (run (jal.r[0], src) + 0.6 * run (jal.r[1], src) + 0.3 * run (jal.r[2], src));
        if (fric > 0) y += run (jal.s, lcg (rJ) * 2.0 - 1.0) * 0.9;
        const double env = mn (1.0, t / 0.04) * (t > 0.75 ? (1.0 - t) / 0.25 : 1.0);
        y *= env * 1.4;
        L += y * std::sqrt (0.5 * (1 - jal.pan));
        R += y * std::sqrt (0.5 * (1 + jal.pan));
        if (++jal.n >= jal.len) jal.on = false;
    }

    // ------------------------------------------------------------ abanico
    struct Grain
    {
        bool on = false;
        int64_t start = 0;    // échantillon de l'attaque d'origine
        int wait = 0, n = 0, len = 1;
        double pos = 0, inc = 1, gain = 1, gL = 0.7, gR = 0.7;
    };
    std::array<Grain, 48> grains {};

    void spawnAbanico (int64_t t) noexcept
    {
        const int copies = (int) std::lround (P.abAmount * 0.01 * 12.0);
        if (copies <= 0) return;
        int made = 0;
        for (int k = 1; k <= copies; ++k)
        {
            Grain* g = nullptr;
            for (auto& c : grains) if (! c.on) { g = &c; break; }
            if (g == nullptr) break;
            g->on = true;
            g->wait = (int) (k * P.abSpread * 0.001 * sr * (0.6 + 0.8 * lcg (rA)));
            g->len = (int) (P.abLenMs * 0.001 * sr * (0.7 + 0.6 * lcg (rA)));
            g->n = 0;
            // départ légèrement avant l'attaque (préserve le transitoire)
            g->pos = std::fmod ((double) wpos - 0.002 * sr + bufLen, (double) bufLen);
            g->inc = std::pow (2.0, (lcg (rA) * 2.0 - 1.0) * P.abDetune / 1200.0);
            g->gain = std::pow (0.86, (double) k);
            // éventail : les copies s'ouvrent alternativement à gauche et à droite
            const double side = (k % 2 ? -1.0 : 1.0) * mn (1.0, (double) k / mx (1.0, (double) copies) + 0.15) * P.abWidth * 0.01;
            g->gL = std::sqrt (0.5 * (1 - side));
            g->gR = std::sqrt (0.5 * (1 + side));
            ++made;
        }
        FlamencoUiEvent ev; ev.time = (double) t / sr; ev.kind = 2; ev.a = made; ev.beat = beatInCycle;
        fifo.push (ev);
    }

    double readBuf (double pos) const noexcept
    {
        const int i0 = (int) std::floor (pos);
        const double f = pos - i0;
        const int a = ((i0 % bufLen) + bufLen) % bufLen, c = (a + 1) % bufLen;
        return buf[(size_t) a] + (buf[(size_t) c] - buf[(size_t) a]) * f;
    }

    void renderGrain (Grain& g, double& L, double& R) noexcept
    {
        if (g.wait > 0) { --g.wait; return; }
        const double t = (double) g.n / (double) g.len;
        const double env = mn (1.0, (double) g.n / (0.001 * sr)) * (t > 0.6 ? 0.5 + 0.5 * std::cos (kPi * (t - 0.6) / 0.4) : 1.0);
        const double y = readBuf (g.pos) * env * g.gain;
        L += y * g.gL * 1.41;
        R += y * g.gR * 1.41;
        g.pos += g.inc;
        if (++g.n >= g.len) g.on = false;
    }

    // ------------------------------------------------------------ segunda
    struct Note { int64_t t0 = 0, t1 = 0; double pitch = 0; };
    static constexpr int kMaxNotes = 64;
    std::array<Note, kMaxNotes> rec {}, prev {};
    int notesRec = 0, notesPrev = 0;
    bool noteOpen = false;
    int sgCycles = 0;

    struct Segunda
    {
        bool active = false;
        int transform = 0;
        int64_t delay = 0;          // retard de la réponse (échantillons)
        int64_t end = 0;
        int noteIdx = 0;
        double ratio = 1.0, target = 1.0;
        double d[2] = { 0, 0 };     // taps du décaleur de hauteur
        double env = 0;
        Biq tone;
        double pan = 0.3;
    } sg;

    void trackNotes (int64_t now, double x) noexcept
    {
        const auto ev = tracker.push (x);
        if (ev.type == TrackEvent::NoteOn)
        {
            if (noteOpen && notesRec > 0) rec[(size_t) (notesRec - 1)].t1 = now;
            if (notesRec < kMaxNotes)
            {
                rec[(size_t) notesRec] = { now, now, ev.pitch };
                ++notesRec;
                noteOpen = true;
            }
        }
        else if (ev.type == TrackEvent::NoteOff && noteOpen && notesRec > 0)
        {
            rec[(size_t) (notesRec - 1)].t1 = now;
            noteOpen = false;
        }
        if (noteOpen && notesRec > 0) rec[(size_t) (notesRec - 1)].t1 = now;
    }

    // degrés de la gamme (demi-tons depuis la tonique)
    static const int* scale (int s) noexcept
    {
        static const int sc[4][7] = { { 0, 1, 4, 5, 7, 8, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 } };
        return sc[s < 0 ? 0 : (s > 3 ? 3 : s)];
    }
    // note MIDI → (octave, degré) le plus proche dans la gamme
    void toDegree (double midi, int& deg, int& oct) const noexcept
    {
        const int* sc = scale (P.sgScale);
        const double rel = midi - P.sgRoot;
        oct = (int) std::floor (rel / 12.0);
        const double in = rel - oct * 12.0;
        int best = 0;
        double bd = 99;
        for (int i = 0; i < 7; ++i)
        {
            const double dd = std::fabs (in - sc[i]);
            const double dw = std::fabs (in - (sc[i] + 12));
            if (dd < bd) { bd = dd; best = i; }
            if (dw < bd) { bd = dw; best = i + 7; }
        }
        deg = best % 7;
        oct += best / 7;
    }
    double fromDegree (int deg, int oct) const noexcept
    {
        const int* sc = scale (P.sgScale);
        const int o = oct + (int) std::floor ((double) deg / 7.0);
        const int d = ((deg % 7) + 7) % 7;
        return P.sgRoot + 12.0 * o + sc[d];
    }

    double transformPitch (double midi, int tr, double firstMidi) const noexcept
    {
        int deg, oct;
        toDegree (midi, deg, oct);
        switch (tr)
        {
            case 0: return fromDegree (deg - 2, oct);            // tercera (en dessous, voix de segunda)
            case 1: return fromDegree (deg - 5, oct);            // sexta en dessous
            case 2: return midi + (midi > 64.0 ? -12.0 : 12.0);  // octava
            case 3:                                              // espejo : intervalles inversés autour de la 1re note
            {
                int d0, o0;
                toDegree (firstMidi, d0, o0);
                const int steps = (deg + oct * 7) - (d0 + o0 * 7);
                return fromDegree (d0 - steps, o0);
            }
            default: return midi;                                // eco
        }
    }

    void scheduleAnswer() noexcept
    {
        // la phrase du cycle écoulé devient la phrase à répondre
        prev = rec;
        notesPrev = notesRec;
        notesRec = 0;
        if (noteOpen && notesPrev > 0) { rec[0] = prev[(size_t) (notesPrev - 1)]; rec[0].t0 = clock; notesRec = 1; }
        if (notesPrev < 3 || lcg (rS) * 100.0 >= P.sgProb) return;
        double tot = 0;
        for (double w : P.sgWeights) tot += mx (0.0, w);
        if (tot <= 0) return;
        double u = lcg (rS) * tot;
        int tr = 4;
        for (int i = 0; i < 5; ++i)
        {
            const double w = mx (0.0, P.sgWeights[i]);
            if (u < w) { tr = i; break; }
            u -= w;
        }
        const auto& pd = paloDef (P.palo);
        const double cycle = period * pd.beats;
        sg.active = true;
        sg.transform = tr;
        sg.delay = (int64_t) (P.sgDelay == 1 ? 0.5 * cycle : P.sgDelay == 2 ? 2.0 * cycle : cycle);
        sg.delay = (int64_t) mn ((double) sg.delay, 0.9 * bufLen - 0.1 * sr);
        sg.end = prev[(size_t) (notesPrev - 1)].t1 + sg.delay + (int64_t) (0.05 * sr);
        sg.noteIdx = 0;
        sg.d[0] = 0; sg.d[1] = 0.02 * sr;   // deux taps décalés d'une demi-fenêtre
        sg.ratio = sg.target = 1.0;
        sg.pan = lcg (rS) < 0.5 ? -0.35 : 0.35;
        setLP (sg.tone, 1500.0 + 80.0 * P.sgTone * P.sgTone * 0.01 * 10.0, 0.7, sr);
        FlamencoUiEvent ev; ev.time = (double) clock / sr; ev.kind = 3; ev.a = tr; ev.b = (float) notesPrev; ev.beat = beatInCycle;
        fifo.push (ev);
    }

    // décaleur de hauteur à deux taps (fenêtre 40 ms) sur l'entrée retardée d'un compás
    void renderSegunda (int64_t now, double& L, double& R) noexcept
    {
        if (! sg.active) return;
        if (now > sg.end) { sg.active = false; sg.env = 0; return; }
        const int64_t src = now - sg.delay;   // instant rejoué
        // note en cours dans la phrase rejouée
        while (sg.noteIdx < notesPrev && prev[(size_t) sg.noteIdx].t1 < src) ++sg.noteIdx;
        bool inNote = false;
        if (sg.noteIdx < notesPrev && prev[(size_t) sg.noteIdx].t0 <= src)
        {
            inNote = true;
            const auto& nt = prev[(size_t) sg.noteIdx];
            const double tgt = transformPitch (nt.pitch, sg.transform, prev[0].pitch);
            sg.target = std::pow (2.0, (tgt - nt.pitch) / 12.0);
        }
        sg.ratio += (sg.target - sg.ratio) * 0.01;
        sg.env += ((inNote ? 1.0 : 0.0) - sg.env) * (inNote ? 0.01 : 0.002);
        const double W = 0.04 * sr;
        double y = 0;
        for (int k = 0; k < 2; ++k)
        {
            sg.d[k] += 1.0 - sg.ratio;
            if (sg.d[k] >= W) sg.d[k] -= W;
            if (sg.d[k] < 0) sg.d[k] += W;
        }
        for (int k = 0; k < 2; ++k)
        {
            const double w = std::sin (kPi * sg.d[k] / W);
            const double pos = (double) wpos - (double) sg.delay - sg.d[k];
            y += readBuf (std::fmod (pos + 4.0 * bufLen, (double) bufLen)) * w * w;
        }
        y = run (sg.tone, y) * sg.env * (sg.transform == 4 ? 0.8 : 1.0);
        L += y * std::sqrt (0.5 * (1 - sg.pan));
        R += y * std::sqrt (0.5 * (1 + sg.pan));
    }

    static double juce_clamp (double v, double lo, double hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }
    static int juce_clampi (int v, int lo, int hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }

    // ------------------------------------------------------------ état
    double sr = 48000.0;
    FlamencoParams P;
    const FlamencoCustom* custom = nullptr;
    std::vector<float> buf;
    int bufLen = 1, wpos = 0;
    int64_t clock = 0;
    int64_t rP = 1, rA = 1, rS = 1, rJ = 1;
    OnsetDetector onset;
    RandTracker tracker;
    Biq hpIn, hpStrum;
    int measLeft = 0;
    double measPeak = 0;
    int64_t measT0 = 0;
    double strAcc = 0, strE[3] = { 0, 0, 0 };
    int strN = 0, blockLen = 96, strRefr = 0;
    double hp1 = 0, hpx = 0;
    std::array<int64_t, kMaxOn> onT {};
    std::array<double, kMaxOn> onS {};
    int nOnsets = 0;
    double period = 24000.0, phase = 0.0, confidence = 0.0;
    int beatInCycle = 0, lastStep = -1;
    bool locked = false, unoRequest = false, cycleStart = false, remateOn = false;
    std::array<double, 16> slotEnergy {};
    int rotPending = 0, rotVotes = 0, halfVotes = 0;
    double onE = 0, offE = 0;
    double liveOffset = 0.0;
    int64_t lastLiveBeat = -1;
    int burstCount = 0;
    int64_t lastOnset = -100000;
    double lastPerc = 0;
    FlamencoUiFifo fifo;
};
} // namespace rnd
