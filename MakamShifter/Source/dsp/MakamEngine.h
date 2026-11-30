#pragma once
// Moteur complet v0.2 : attaque -> détection rapide -> table de décalage -> pitch-shift, sur un flux unique
// retardé de l'anticipation L.
// Mono, temps réel : aucune allocation, aucun verrou, aucune entrée/sortie dans process().
//
// Deux domaines de temps :
//  - l'analyse travaille sur l'échantillon qui arrive (index n) ;
//  - la sortie joue l'échantillon n − L. Tout ce que l'analyse décide est daté dans le flux d'entrée et
//    exécuté quand la sortie y arrive (file d'événements). Si la décision tombe à t0 + Δ avec Δ ≤ L, la sortie
//    n'a pas encore atteint t0 : la note est décalée dès sa première période. Sinon la sortie joue la note
//    non décalée, sous l'attaque douce, jusqu'à la décision, puis glisse vers le décalage.
//
// Les changements de chemin passent par 3 « slots » (shifter + voix de chœur) mélangés par fondus à somme
// constante. Un slot à 0 c en attente de décision est un délai pur de L (le « sec »).
#include "YinDetector.h"
#include "SyncShifter.h"
#include "OnsetDetector.h"
#include "FastNoteDecider.h"
#include "SoftAttack.h"
#include "OudColour.h"
#include "Tunings.h"
#include <array>
#include <atomic>
#include <cstring>
#include <string>

namespace makam {

struct Settings
{
    std::array<float, 12> offsetsCents {};   // décalage par classe de hauteur (0 = Do ... 11 = Si)
    bool  manualOn      = false;             // décalage manuel (pédale) ajouté à toutes les notes
    float manualCents   = -50.f;
    float aRefHz        = 440.f;
    float gateDb        = -50.f;
    bool  naturalAttack = true;              // v0.1, conservé pour la compatibilité (remplacé par l'attaque douce)
    float xfadeMs       = 8.f;               // v0.1, conservé pour la compatibilité (remplacé par le glissement)

    // v0.2
    float lookaheadMs = 5.f;                 // 0–12 ms : latence annoncée à l'hôte
    float attackMs = 20.f;                   // 0 = attaque normale
    float attackDepthDb = -18.f;
    float attackToneStartHz = 1500.f;
    bool  attackHoldUntilDecision = true;
    float glideMs = 12.f;
    float onsetSensitivityDb = 6.f;
    int   rangeLow = 40, rangeHigh = 88;     // notes MIDI
    int   tuningPreset = 0;                  // voir Tunings.h
    bool  repeatMemory = true;
    bool  oudColour = false;
    float oudMix = 1.f;
    float courseDetune = 5.f;                // c
    float sustain = 0.5f;                    // 0 court, 0,5 moyen, 1 long

    // réglages fins, non exposés dans le plugin (harnais)
    float octaveWaitPeriods = 0.f;           // voir FastNoteDecider (mesure dans tests/REPORT.md)
    bool  fastDecider = true;                // false : décision par YIN seul (comparaison)
    float attackGlideCapMs = -1.f;           // < 0 : glissement d'attaque borné par la fin de l'attaque douce
};

// Réglage par nom (harnais hors-ligne). Renvoie false si le nom est inconnu.
inline bool setSettingByName (Settings& s, const std::string& k, float v)
{
    auto b = [v] { return v > 0.5f; };
    if (k == "lookaheadMs") s.lookaheadMs = v;
    else if (k == "attackMs") s.attackMs = v;
    else if (k == "attackDepth") s.attackDepthDb = v;
    else if (k == "attackToneStart") s.attackToneStartHz = v;
    else if (k == "attackHoldUntilDecision") s.attackHoldUntilDecision = b();
    else if (k == "glideMs") s.glideMs = v;
    else if (k == "onsetSensitivity") s.onsetSensitivityDb = v;
    else if (k == "rangeLow") s.rangeLow = (int) v;
    else if (k == "rangeHigh") s.rangeHigh = (int) v;
    else if (k == "tuningPreset") s.tuningPreset = (int) v;
    else if (k == "repeatMemory") s.repeatMemory = b();
    else if (k == "oudColour") s.oudColour = b();
    else if (k == "oudMix") s.oudMix = v;
    else if (k == "courseDetune") s.courseDetune = v;
    else if (k == "sustain") s.sustain = v;
    else if (k == "gate") s.gateDb = v;
    else if (k == "aref") s.aRefHz = v;
    else if (k == "octaveWaitPeriods") s.octaveWaitPeriods = v;
    else if (k == "fastDecider") s.fastDecider = b();
    else if (k == "attackGlideCapMs") s.attackGlideCapMs = v;
    else return false;
    return true;
}

// ---------------------------------------------------------------------------------------------
// Journal de mise au point (lu par le harnais, ignoré par le plugin) : file SPSC à taille fixe.

enum DebugType
{
    DbgOnset, DbgDecideEarly, DbgDecideShortcut, DbgDecideRepeat, DbgDecideFallback,
    DbgApplied, DbgCorrect, DbgOctaveFix, DbgLegato, DbgRepeatRevert, DbgTimeout, DbgNumTypes
};

inline const char* debugTypeName (int t)
{
    static const char* n[] = { "onset", "decide_early", "decide_shortcut", "decide_repeat", "decide_fallback",
                               "applied", "correct", "octave_fix", "legato", "repeat_revert", "timeout" };
    return t >= 0 && t < DbgNumTypes ? n[t] : "?";
}

struct DebugEvent { int64_t sample = 0; int type = 0; int note = -1; float cents = 0.f; float value = 0.f; float aux = 0.f; };

class DebugLog
{
public:
    void push (const DebugEvent& e) noexcept
    {
        const int h = head.load (std::memory_order_relaxed), nh = (h + 1) & (kSize - 1);
        if (nh == tail.load (std::memory_order_acquire)) return;   // plein : on perd l'événement
        buf[(size_t) h] = e;
        head.store (nh, std::memory_order_release);
    }
    bool pop (DebugEvent& e) noexcept
    {
        const int t = tail.load (std::memory_order_relaxed);
        if (t == head.load (std::memory_order_acquire)) return false;
        e = buf[(size_t) t];
        tail.store ((t + 1) & (kSize - 1), std::memory_order_release);
        return true;
    }
private:
    static constexpr int kSize = 1024;
    std::array<DebugEvent, kSize> buf {};
    std::atomic<int> head { 0 }, tail { 0 };
};

struct Stats
{
    int onsets = 0, decisionsEarly = 0, decisionsRepeat = 0, decisionsFallback = 0;
    int earlyDecisionErrors = 0, octaveFixes = 0, legatoChanges = 0;
};

// ---------------------------------------------------------------------------------------------

class MakamEngine
{
public:
    static constexpr float kMaxLookaheadMs = 12.f;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        onset.prepare (fs);
        fast.prepare (fs, kLowestMidi, kHighestMidi);
        att.prepare (fs);
        oud.prepare (fs);

        // chaîne YIN (suivi pendant la note) : ~22-24 kHz comme en v0.1
        dec = std::max (1, (int) std::floor (fs / 22000.0));
        fsDet = fs / dec;
        designLowpass (0.2 * fsDet);
        const float fLow = (float) (415.0 * std::pow (2.0, (kLowestMidi - 69) / 12.0)) * 0.97f;
        const float fHigh = (float) (466.0 * std::pow (2.0, (kHighestMidi - 69) / 12.0)) * 1.03f;
        yin.prepare (fsDet, fLow, std::min (fHigh, (float) (0.45 * fsDet)), 0.15f);
        maxFrame = 3 * yin.maxTau() + 16;   // fenêtre (jusqu'à 1,2 période grave) + retards
        frame.assign ((size_t) maxFrame, 0.f);
        detRing.allocate (maxFrame * 2);

        minHalf = 0.003 * fs;
        const int lMax = (int) std::ceil (kMaxLookaheadMs * 0.001 * fs);
        const double tMax = fs / (415.0 * std::pow (2.0, (kLowestMidi - 69) / 12.0)) * 1.05;
        const double need = SyncShifter::maxDelayFor (tMax, lMax + (int) std::ceil (0.002 * fs), minHalf) + 64;
        ring.allocate ((int) need * 2);

        preLen = std::max (1, (int) std::lround (0.001 * fs));
        fadeAttack = std::max (1, (int) std::lround (0.002 * fs));
        fadeLegato = std::max (1, (int) std::lround (0.005 * fs));
        hopSlow = std::max (32, (int) std::lround (fs * 0.0027));
        hopFast = std::max (16, (int) std::lround (fs * 0.001));
        reset();
    }

    void reset()
    {
        ring.clear(); detRing.clear();
        for (auto& b : lp) b.z1 = b.z2 = 0.f;
        onset.reset(); fast.reset(); att.reset(); oud.reset();
        n = -1; decCount = 0; detCount = 0; hopCounter = 0;
        phase = Phase::Idle; curNote = -1; curCents = 0.f; curPeriod = fs / 220.0;
        noteT0 = -(int64_t) (10 * fs); repeatHyp = false; noteStartDone = true;
        nEvents = 0;
        for (auto& s : slots) { s.gain = 0.f; s.base = 0.f; s.note = -1; s.cents = s.target = 0.0; s.rate = 0.0; s.period = 0.0; s.gliding = false; }
        fading = false;
        L = targetL = lookaheadSamples (st.lookaheadMs);
        slots[0].gain = 1.f; slots[0].sh.startDry (L); slots[0].course.startDry (L);
        masterGain = 1.f; masterState = 0;
        yinReset();
        applyDerived();
    }

    void setSettings (const Settings& s) noexcept { st = s; settingsDirty = true; }
    const Settings& settings() const noexcept { return st; }

    int latencySamples() const noexcept { return targetL; }

    void process (const float* in, float* out, int numSamples) noexcept
    {
        if (settingsDirty) { applyDerived(); settingsDirty = false; }
        retargetSlotsForTable();

        for (int i = 0; i < numSamples; ++i)
        {
            const float x = in[i];
            ++n;
            ring.push (x);

            // ---------- analyse (temps de l'entrée) ----------
            fast.push (x);
            const float xf = lp[1].tick (lp[0].tick (x));
            if (++decCount >= dec) { decCount = 0; detRing.push (xf); ++detCount; }

            if (onset.process (x, n)) handleOnset (onset.onsetTime());

            if (phase == Phase::Pending && fast.isActive())
            {
                if (repeatHyp)
                {
                    const int rc = fast.checkRepeat (prevPeriod);
                    if (rc > 0) handleDecision (prevNote, prevPeriod, DbgDecideRepeat);
                    else if (rc < 0) revertRepeat();
                }
                if (phase == Phase::Pending)
                {
                    FastNoteDecider::Decision d;
                    const auto stt = fast.evaluate (d);
                    if (stt == FastNoteDecider::Status::Decided)
                    {
                        lastScore = d.score;
                        handleDecision (d.note, d.period, d.shortcut ? DbgDecideShortcut : DbgDecideEarly);
                    }
                    else if (stt == FastNoteDecider::Status::Timeout)
                    {
                        log (DbgTimeout, n, -1, 0.f, (float) ((n - noteT0) / fs * 1000.0));
                        if (repeatHyp) revertRepeat();
                        phase = Phase::PendingYin;
                    }
                }
            }

            const bool nearOnset = n - noteT0 < (int64_t) (0.040 * fs);
            if (++hopCounter >= (nearOnset ? hopFast : hopSlow)) { hopCounter = 0; analyseYin(); }

            // ---------- rendu (temps de la sortie : n − L) ----------
            const int64_t p = n - L;
            runEvents (p);
            float main = 0.f, course = 0.f;
            renderSlots (main, course);
            float y = oud.active() ? oud.process (main, course) : main;
            y = att.process (y);
            y *= masterGain;
            updateMaster();
            out[i] = y;
        }
        uiNote.store (curNote, std::memory_order_relaxed);
        uiCents.store (curCents, std::memory_order_relaxed);
    }

    // Lecture pour l'interface (thread audio -> GUI)
    std::atomic<int>   uiNote  { -1 };
    std::atomic<float> uiCents { 0.f };
    std::atomic<float> uiHz    { 0.f };
    std::atomic<float> uiDecisionMs { -1.f };   // temps de décision de la dernière note (depuis l'attaque)
    std::atomic<int>   uiDecisionKind { -1 };   // DebugType de la dernière décision

    DebugLog debugLog;
    Stats stats;

private:
    enum class Phase { Idle, Pending, PendingYin, Active };

    struct Slot
    {
        SyncShifter sh, course;
        float gain = 0.f, base = 0.f;
        int note = -1;
        double cents = 0.0, target = 0.0, rate = 0.0, period = 0.0;
        bool gliding = false;
    };

    enum EvType { EvAttack, EvNoteStart, EvApply, EvRestart, EvRetarget, EvRelease };
    struct Event
    {
        int64_t time = 0; int type = 0; int note = -1;
        float from = 0.f, to = 0.f; double period = 0.0; int glide = 0, fade = 0;
    };

    // ------------------------------------------------------------------ réglages dérivés
    int lookaheadSamples (float ms) const noexcept
    {
        return (int) std::lround (std::clamp (ms, 0.f, kMaxLookaheadMs) * 0.001 * fs);
    }

    void applyDerived() noexcept
    {
        gateLin = std::pow (10.f, st.gateDb / 20.f);
        onset.setParams (std::clamp (st.onsetSensitivityDb, 3.f, 12.f), st.gateDb);
        att.setParams (st.attackMs, st.attackDepthDb, st.attackToneStartHz, st.attackHoldUntilDecision);
        OudParams op; op.enabled = st.oudColour; op.mix = st.oudMix; op.courseDetuneCents = st.courseDetune; op.sustain = st.sustain;
        oud.setParams (op);
        FastNoteDecider::Params fp = fast.params();
        fp.octaveWaitPeriods = st.octaveWaitPeriods;
        fast.setParams (fp);
        fast.setGate (gateLin);
        rangeLowEff = effectiveLowMidi (st.tuningPreset, st.rangeLow);
        rangeHighEff = std::clamp (st.rangeHigh, rangeLowEff + 12, kHighestMidi);
        const int newL = lookaheadSamples (st.lookaheadMs);
        if (newL != targetL) { targetL = newL; masterState = 1; }   // fondu de sortie, puis changement de L
    }

    float centsFor (int note) const noexcept
    {
        if (note < 0) return 0.f;
        float c = st.offsetsCents[(size_t) (note % 12)];
        if (st.manualOn) c += st.manualCents;
        return c;
    }

    std::array<float, 12> centsTable() const noexcept
    {
        std::array<float, 12> t {};
        for (int pc = 0; pc < 12; ++pc) t[(size_t) pc] = st.offsetsCents[(size_t) pc] + (st.manualOn ? st.manualCents : 0.f);
        return t;
    }

    void log (int type, int64_t sample, int note, float cents, float value, float aux = 0.f) noexcept
    {
        DebugEvent e; e.sample = sample; e.type = type; e.note = note; e.cents = cents; e.value = value; e.aux = aux;
        debugLog.push (e);
    }

    // ------------------------------------------------------------------ attaque
    void handleOnset (int64_t t0) noexcept
    {
        ++stats.onsets;
        log (DbgOnset, t0, -1, 0.f, (float) ((n - t0) / fs * 1000.0));
        // la note qui sonnait (décidée) devient la note précédente
        if (phase == Phase::Active && curNote >= 0) { prevNote = curNote; prevPeriod = curPeriod; prevCents = curCents; }
        else if (phase != Phase::Active) { /* rien de décidé depuis la dernière attaque */ }
        noteT0 = t0;
        decidedForOnset = false;
        noteStartDone = false;
        repeatHyp = st.repeatMemory && prevNote >= 0 && st.fastDecider;
        curNote = -1; curCents = 0.f;
        phase = Phase::Pending;
        yinReset();

        fast.stop();
        fast.setRange (rangeLowEff, rangeHighEff, st.aRefHz);
        fast.setCents (centsTable());
        if (st.fastDecider) fast.start (t0);
        else phase = Phase::PendingYin;

        // Le slot qui sonne peut lire jusqu'à readAhead échantillons en avance (fenêtre centrée sur L) : s'il
        // jouait encore à t0 − readAhead, il ferait entendre la nouvelle attaque en pré-écho, à plein niveau
        // (clic mesuré à +47 dB au-dessus de 8 kHz, scénario E). Le fondu vers le nouveau slot et la pré-rampe
        // de l'attaque douce commencent donc avant que ses têtes atteignent t0 (au plus tôt : maintenant).
        double ahead = 0.0;
        for (const auto& sl : slots) if (sl.gain > 0.f) ahead = std::max (ahead, sl.sh.readAhead());
        if (oud.active()) ahead += 0.0;   // la voix de chœur est plus en retard que la principale
        const int64_t startOut = std::max<int64_t> (n - L, t0 - (int64_t) std::ceil (ahead) - fadeAttack);
        const int64_t noteStart = std::min<int64_t> (t0 - fadeAttack / 2, startOut);
        if (att.enabled()) pushEvent ({ std::min<int64_t> (t0 - preLen, noteStart), EvAttack });
        Event e; e.time = noteStart; e.type = EvNoteStart;
        pushEvent (e);
    }

    void revertRepeat() noexcept
    {
        repeatHyp = false;
        log (DbgRepeatRevert, n, prevNote, 0.f, 0.f);
    }

    // Décision pour la note de l'attaque en cours (rapide, mémoire, ou YIN en secours)
    void handleDecision (int note, double period, int kind) noexcept
    {
        const bool hypWasPlaying = false;   // l'hypothèse n'est jamais jouée avant d'être confirmée
        const bool hypRight = repeatHyp && note == prevNote;
        if (repeatHyp && ! hypRight) log (DbgRepeatRevert, n, prevNote, 0.f, 0.f);
        repeatHyp = false;
        fast.stop();
        curNote = note; curPeriod = period; curCents = centsFor (note);
        phase = Phase::Active;
        decidedForOnset = true;
        const float dms = (float) ((n - noteT0) / fs * 1000.0);
        uiDecisionMs.store (dms, std::memory_order_relaxed);
        uiDecisionKind.store (kind, std::memory_order_relaxed);
        if (kind == DbgDecideRepeat) ++stats.decisionsRepeat;
        else if (kind == DbgDecideFallback) ++stats.decisionsFallback;
        else ++stats.decisionsEarly;
        log (kind, n, note, curCents, dms, lastScore);
        lastScore = 0.f;
        yinDecided();

        if (! noteStartDone) return;     // la sortie n'a pas encore atteint t0 : EvNoteStart appliquera tout
        Event e; e.time = n - L; e.note = note; e.period = period; e.to = curCents;
        if (hypWasPlaying && hypRight) { e.type = EvRelease; pushEvent (e); return; }
        e.type = EvApply;
        e.from = hypWasPlaying ? prevCents : 0.f;
        e.glide = attackGlideSamples (n - L);
        e.fade = hypWasPlaying ? std::max (1, (int) std::lround (0.003 * fs)) : std::max (1, fadeAttack / 2);   // têtes alignées sur le sec : 1 ms suffit
        pushEvent (e);
    }

    // décision sans attaque (première note manquée, legato non détecté) : transition directe
    void decideWithoutOnset (int note, double period) noexcept
    {
        curNote = note; curPeriod = period; curCents = centsFor (note);
        phase = Phase::Active;
        ++stats.decisionsFallback;
        log (DbgDecideFallback, n, note, curCents, -1.f);
        yinDecided();
        Event e; e.time = n - L; e.type = EvRestart; e.note = note; e.period = period;
        e.from = currentOutputCents(); e.to = curCents;
        e.glide = (int) std::lround (st.glideMs * 0.001 * fs); e.fade = fadeLegato;
        pushEvent (e);
    }

    int attackGlideSamples (int64_t pOut) const noexcept
    {
        const int g = (int) std::lround (st.glideMs * 0.001 * fs);
        if (! att.enabled() || std::abs (st.attackGlideCapMs) < 1e-6f) return std::max (1, g);
        int capEnd;
        if (st.attackGlideCapMs > 0.f) capEnd = (int) std::lround (st.attackGlideCapMs * 0.001 * fs);
        else
        {
            // fin du glissement quand l'attaque douce atteint −12 dB (seuil d'audibilité de la métrique) :
            // au-delà, glisser 12 ms depuis 0 c laissait entendre la note non décalée
            const double frac = st.attackDepthDb < -12.f ? 1.0 - 12.0 / -st.attackDepthDb : 0.0;
            capEnd = (int) ((noteT0 + (int64_t) std::lround (frac * st.attackMs * 0.001 * fs)) - pOut);
        }
        const int minG = (int) std::lround (0.0015 * fs);   // passage rapide sous l attaque douce
        return std::max (1, std::min (g, std::max (minG, capEnd)));
    }

    // ------------------------------------------------------------------ YIN : suivi pendant la note
    void yinReset() noexcept
    {
        yinConfirmed = false; contraNote = -1; contraCount = 0; octCount = 0;
        legCand = -1; legCount = 0; interCount = 0; farTime = 0; fbCand = -1; fbCount = 0;
    }
    void yinDecided() noexcept { contraNote = -1; contraCount = 0; octCount = 0; legCand = -1; legCount = 0; interCount = 0; farTime = 0; }

    void analyseYin() noexcept
    {
        const double fLowNote = st.aRefHz * std::pow (2.0, (rangeLowEff - 69) / 12.0);
        const int tLow = std::min (yin.maxTau() - 2, (int) std::ceil (fsDet / fLowNote * 1.03) + 1);
        const int tHigh = std::max (yin.minTau(), (int) std::floor (fsDet / (st.aRefHz * std::pow (2.0, (rangeHighEff - 69) / 12.0)) * 0.97));
        int W, tauMin, tauMax;
        if (phase == Phase::Active && curNote >= 0)
        {
            // cadre réduit autour de la période courante : W = max(2 périodes, 8 ms), plafonné à la fenêtre
            // pleine (1 période de la note la plus grave, ×1,2) ; retards de −12,8 à +12,8 demi-tons
            const double T = curPeriod / dec;
            W = (int) std::clamp (2.0 * T, 0.008 * fsDet, std::max (0.0143 * fsDet, 1.2 * fsDet / fLowNote));
            tauMax = std::min (tLow, (int) std::ceil (2.1 * T));
            tauMin = std::max (tHigh, (int) std::floor (T / 2.1));
        }
        else
        {
            W = tLow; tauMax = tLow; tauMin = tHigh;   // cadre plein, comme v0.1
        }
        // YIN lit frame[j + τ] pour j < W et τ ≤ tauMax + 1 : le cadre doit contenir W + tauMax + 2 échantillons
        tauMax = std::min (tauMax, yin.maxTau() - 2);
        W = std::max (8, std::min (W, maxFrame - tauMax - 4));
        const int F = W + tauMax + 2;
        if (detCount < F) return;
        const int64_t frameStartFull = (detCount - F) * dec;
        const int64_t skip = (int64_t) std::lround (0.0015 * fs);
        const bool clean = frameStartFull >= noteT0 + skip;

        detRing.copyLatest (frame.data(), F);
        float e = 0.f;
        const int half = W / 2;
        for (int k = F - half; k < F; ++k) e += frame[(size_t) k] * frame[(size_t) k];
        if (std::sqrt (e / (float) std::max (1, half)) < gateLin) return;

        const auto res = yin.analyze (frame.data(), W, tauMin, tauMax);
        if (! res.voiced) return;
        uiHz.store (res.hz, std::memory_order_relaxed);
        const float midiF = 69.f + 12.f * std::log2 (res.hz / st.aRefHz);
        const int nearest = (int) std::lround (midiF);

        if (phase == Phase::PendingYin || phase == Phase::Idle)
        {
            if (phase == Phase::PendingYin && ! clean) return;
            if (nearest < rangeLowEff - 1 || nearest > rangeHighEff + 1) return;
            if (nearest == fbCand) ++fbCount; else { fbCand = nearest; fbCount = 1; }
            if (fbCount >= 2)
            {
                const double period = fs / res.hz;
                if (phase == Phase::PendingYin) handleDecision (nearest, period, DbgDecideFallback);
                else decideWithoutOnset (nearest, period);
            }
            return;
        }
        if (phase != Phase::Active || curNote < 0 || ! clean) return;

        const float d = midiF - (float) curNote;
        const bool sameNoteish = std::abs (d) < 0.5f;
        const bool young = n - noteT0 < (int64_t) (0.120 * fs);

        // 1) confirmation / correction de la décision précoce
        if (! yinConfirmed)
        {
            if (sameNoteish) yinConfirmed = true;
            else if (young && std::abs (midiF - (float) nearest) < 0.35f)
            {
                if (nearest == contraNote) ++contraCount; else { contraNote = nearest; contraCount = 1; }
                if (contraCount >= 3)
                {
                    const double period = fs / res.hz;
                    const bool octave = ((nearest - curNote) % 12 + 12) % 12 == 0;
                    Event ev; ev.time = n - L; ev.type = EvRestart; ev.note = nearest; ev.period = period;
                    ev.from = curCents; ev.fade = fadeLegato;
                    if (octave)
                    {
                        ++stats.octaveFixes;
                        log (DbgOctaveFix, n, nearest, curCents, 0.f);
                        ev.to = curCents; ev.glide = 1;
                    }
                    else
                    {
                        ++stats.earlyDecisionErrors;
                        const float nc = centsFor (nearest);
                        log (DbgCorrect, n, nearest, nc, (float) curNote);
                        ev.to = nc; ev.glide = (int) std::lround (0.010 * fs);   // glissement de 10 ms
                        curCents = nc;
                    }
                    curNote = nearest; curPeriod = period;
                    yinConfirmed = true;
                    pushEvent (ev);
                }
            }
            if (! yinConfirmed) return;
        }

        // 2) legato : un saut net vers une autre note (hammer-on, pull-off, glissé par cases).
        //    Un bend passe par toutes les valeurs intermédiaires, un saut presque pas : on compte les analyses
        //    « entre deux notes » depuis la dernière fois qu'on était sur la note courante.
        const bool nearOld = std::abs (d) < 0.3f;
        const bool nearNew = nearest != curNote && std::abs (midiF - (float) nearest) < 0.3f && std::abs (d) > 0.65f;
        if (nearOld) { interCount = 0; legCand = -1; legCount = 0; farTime = 0; return; }
        if (! nearNew) { ++interCount; }
        else
        {
            if (nearest == legCand) ++legCount; else { legCand = nearest; legCount = 1; }
            if (legCount >= 2 && interCount <= 2 && ((nearest - curNote) % 12 + 12) % 12 != 0)
            {
                legatoTo (nearest, fs / res.hz);
                return;
            }
        }
        // 3) secours : très loin de la note pendant 60 ms (erreur de suivi), quelle que soit la façon
        if (std::abs (d) > 2.5f && ((nearest - curNote) % 12 + 12) % 12 != 0)
        {
            farTime += (n - noteT0 < (int64_t) (0.040 * fs)) ? hopFast : hopSlow;
            if (farTime > (int) (0.060 * fs)) legatoTo (nearest, fs / res.hz);
        }
    }

    void legatoTo (int note, double period) noexcept
    {
        ++stats.legatoChanges;
        const float nc = centsFor (note);
        log (DbgLegato, n, note, nc, (float) curNote);
        Event ev; ev.time = n - L; ev.type = EvRestart; ev.note = note; ev.period = period;
        ev.from = curCents; ev.to = nc; ev.glide = std::max (1, (int) std::lround (st.glideMs * 0.001 * fs)); ev.fade = fadeLegato;
        pushEvent (ev);
        curNote = note; curPeriod = period; curCents = nc;
        uiDecisionMs.store (-1.f, std::memory_order_relaxed);
        uiDecisionKind.store (DbgLegato, std::memory_order_relaxed);
        legCand = -1; legCount = 0; interCount = 0; farTime = 0;
    }

    // ------------------------------------------------------------------ événements (temps de sortie)
    void pushEvent (const Event& e) noexcept
    {
        if (nEvents >= kMaxEvents) return;   // ne devrait pas arriver (quelques événements par note)
        int k = nEvents++;
        while (k > 0 && events[(size_t) k - 1].time > e.time) { events[(size_t) k] = events[(size_t) k - 1]; --k; }
        events[(size_t) k] = e;
    }

    void runEvents (int64_t p) noexcept
    {
        while (nEvents > 0 && events[0].time <= p)
        {
            const Event e = events[0];
            for (int k = 1; k < nEvents; ++k) events[(size_t) k - 1] = events[(size_t) k];
            --nEvents;
            execute (e, p);
        }
    }

    void execute (const Event& e, int64_t p) noexcept
    {
        switch (e.type)
        {
            case EvAttack:
                att.trigger ((int) std::max<int64_t> (1, noteT0 - p));   // la pré-rampe se termine à t0
                break;

            case EvNoteStart:
            {
                noteStartDone = true;
                oud.noteOnset();
                if (decidedForOnset && curNote >= 0)
                {
                    startSlot (std::abs (curCents) < 0.5f, curPeriod, curCents, curCents, 1, fadeAttack, curNote);
                    att.releaseHold();
                    log (DbgApplied, p, curNote, curCents, 0.f);
                }
                else
                    startSlot (true, 0.0, 0.f, 0.f, 1, fadeAttack, -1);
                break;
            }

            case EvApply:
            {
                Slot& d = slots[(size_t) dominant()];
                if (std::abs (e.to - (float) d.cents) < 0.5f && std::abs (e.to - (float) d.target) < 0.5f)
                    d.note = e.note, d.period = e.period;            // déjà au bon décalage (0 c)
                else
                    startSlot (false, e.period, e.from, e.to, e.glide, e.fade, e.note);
                att.releaseHold();
                log (DbgApplied, p, e.note, e.to, 0.f);
                break;
            }

            case EvRestart:
                startSlot (false, e.period, e.from, e.to, e.glide, e.fade, e.note);
                att.releaseHold();
                break;

            case EvRetarget:
            {
                Slot& d = slots[(size_t) dominant()];
                glideSlot (d, e.to, e.glide);
                if (e.note >= 0) d.note = e.note;
                break;
            }

            case EvRelease:
                att.releaseHold();
                log (DbgApplied, p, e.note, e.to, 0.f);
                break;
        }
    }

    // ------------------------------------------------------------------ slots
    int dominant() const noexcept
    {
        if (fading) return fadeIdx;
        int best = 0;
        for (int k = 1; k < (int) slots.size(); ++k) if (slots[(size_t) k].gain > slots[(size_t) best].gain) best = k;
        return best;
    }

    double currentOutputCents() const noexcept { return slots[(size_t) dominant()].cents; }

    void startSlot (bool dryKind, double period, float c0, float c1, int glide, int fade, int note) noexcept
    {
        int idx = -1;
        for (int k = 0; k < (int) slots.size(); ++k)
            if (slots[(size_t) k].gain <= 0.f && ! (fading && k == fadeIdx)) { idx = k; break; }
        if (idx < 0)
        {
            idx = 0;
            for (int k = 1; k < (int) slots.size(); ++k) if (slots[(size_t) k].gain < slots[(size_t) idx].gain) idx = k;
        }
        for (int k = 0; k < (int) slots.size(); ++k) slots[(size_t) k].base = k == idx ? 0.f : slots[(size_t) k].gain;
        Slot& s = slots[(size_t) idx];
        s.gain = 0.f; s.note = note;
        s.period = period > 0.0 ? period : (curPeriod > 0.0 ? curPeriod : fs / 220.0);
        s.cents = c0; s.target = c1;
        s.rate = (c1 - c0) / std::max (1, glide);
        s.gliding = std::abs (c1 - c0) > 1e-6f;
        if (dryKind && std::abs (c0) < 0.5f && std::abs (c1) < 0.5f) s.sh.startDry (L);
        else s.sh.start (std::pow (2.0, c0 / 1200.0), s.period, L, minHalf);
        if (oud.active())
            s.course.start (std::pow (2.0, c0 / 1200.0) * oud.courseRatio(), s.period, L + oud.courseDelaySamples(), minHalf);
        fading = true; fadePos = 0; fadeLen = std::max (1, fade); fadeIdx = idx;
    }

    void glideSlot (Slot& s, float to, int glide) noexcept
    {
        if (s.sh.isDry())
        {
            if (std::abs (to) < 0.5f) return;
            startSlot (false, s.period, 0.f, to, glide, fadeAttack, s.note);   // délai pur -> shifter aligné
            return;
        }
        s.target = to;
        s.rate = (to - s.cents) / std::max (1, glide);
        s.gliding = std::abs (to - s.cents) > 1e-6;
    }

    // table (preset, pédale) changée pendant une note : glissement du slot qui sonne
    void retargetSlotsForTable() noexcept
    {
        Slot& d = slots[(size_t) dominant()];
        if (d.note >= 0)
        {
            const float want = centsFor (d.note);
            if (std::abs (want - (float) d.target) > 0.5f)
                glideSlot (d, want, std::max (1, (int) std::lround (st.glideMs * 0.001 * fs)));
        }
        if (curNote >= 0) curCents = centsFor (curNote);
        if (repeatHyp && prevNote >= 0) prevCents = centsFor (prevNote);
    }

    inline void renderSlots (float& main, float& course) noexcept
    {
        if (fading)
        {
            const float pp = (float) (fadePos + 1) / (float) fadeLen;
            const float sm = pp * pp * (3.f - 2.f * pp);
            for (int k = 0; k < (int) slots.size(); ++k)
                slots[(size_t) k].gain = k == fadeIdx ? sm : slots[(size_t) k].base * (1.f - sm);
            if (++fadePos >= fadeLen)
            {
                fading = false;
                for (int k = 0; k < (int) slots.size(); ++k) slots[(size_t) k].gain = k == fadeIdx ? 1.f : 0.f;
            }
        }
        const bool withCourse = oud.active();
        const double cr = withCourse ? oud.courseRatio() : 1.0;
        for (auto& s : slots)
        {
            if (s.gain <= 0.f) continue;
            if (s.gliding)
            {
                s.cents += s.rate;
                if ((s.rate > 0.0 && s.cents >= s.target) || (s.rate <= 0.0 && s.cents <= s.target)) { s.cents = s.target; s.gliding = false; }
                const double r = std::pow (2.0, s.cents / 1200.0);
                s.sh.setRatio (r);
                s.course.setRatio (r * cr);
            }
            main += s.gain * s.sh.process (ring);
            if (withCourse)
            {
                if (s.course.isDry()) s.course.start (s.sh.ratio() * cr, s.period, L + oud.courseDelaySamples(), minHalf);
                course += s.gain * s.course.process (ring);
            }
        }
    }

    // changement d'anticipation : fondu de sortie 3 ms, changement de L, fondu d'entrée 3 ms
    void updateMaster() noexcept
    {
        if (masterState == 0) return;
        const float step = 1.f / (float) (0.003 * fs);
        if (masterState == 1)
        {
            masterGain -= step;
            if (masterGain <= 0.f)
            {
                masterGain = 0.f;
                L = targetL;
                Slot& d = slots[(size_t) dominant()];
                fading = false;
                for (auto& s : slots) s.gain = 0.f;
                d.gain = 1.f;
                if (d.sh.isDry() || std::abs (d.cents) < 0.5) d.sh.startDry (L);
                else d.sh.start (std::pow (2.0, d.cents / 1200.0), d.period, L, minHalf);
                d.course.startDry (L);
                masterState = 2;
            }
        }
        else
        {
            masterGain += step;
            if (masterGain >= 1.f) { masterGain = 1.f; masterState = 0; }
        }
    }

    // ------------------------------------------------------------------ filtre de la chaîne YIN
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        inline float tick (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    void designLowpass (double fc)
    {
        const double q[2] = { 0.5412, 1.3066 };
        const double w0 = 2.0 * kPi * fc / fs, c = std::cos (w0);
        for (size_t k = 0; k < 2; ++k)
        {
            const double alpha = std::sin (w0) / (2.0 * q[k]), a0 = 1.0 + alpha;
            lp[k].b0 = (float) ((1 - c) / 2 / a0); lp[k].b1 = (float) ((1 - c) / a0); lp[k].b2 = lp[k].b0;
            lp[k].a1 = (float) (-2 * c / a0);      lp[k].a2 = (float) ((1 - alpha) / a0);
        }
    }

    // ------------------------------------------------------------------ état
    double fs = 48000.0, fsDet = 24000.0, minHalf = 144.0;
    Settings st;
    bool settingsDirty = true;
    float gateLin = 0.003f;
    int rangeLowEff = 40, rangeHighEff = 88;

    OnsetDetector onset;
    FastNoteDecider fast;
    SoftAttack att;
    OudColour oud;
    YinDetector yin;
    RingBuffer ring, detRing;
    std::vector<float> frame;
    std::array<Biquad, 2> lp;
    int dec = 2, decCount = 0, maxFrame = 2800, hopCounter = 0, hopSlow = 128, hopFast = 48;
    int64_t n = -1, detCount = 0;

    Phase phase = Phase::Idle;
    int curNote = -1, prevNote = -1;
    float curCents = 0.f, prevCents = 0.f;
    double curPeriod = 218.0, prevPeriod = 218.0;
    int64_t noteT0 = 0;
    bool repeatHyp = false, noteStartDone = true, decidedForOnset = false;

    float lastScore = 0.f;
    bool yinConfirmed = false;
    int contraNote = -1, contraCount = 0, octCount = 0, legCand = -1, legCount = 0, interCount = 0, farTime = 0;
    int fbCand = -1, fbCount = 0;

    static constexpr int kMaxEvents = 32;
    std::array<Event, kMaxEvents> events {};
    int nEvents = 0;

    std::array<Slot, 3> slots;
    bool fading = false;
    int fadePos = 0, fadeLen = 96, fadeIdx = 0;
    int preLen = 48, fadeAttack = 96, fadeLegato = 240;

    int L = 240, targetL = 240, masterState = 0;
    float masterGain = 1.f;
};

} // namespace makam
