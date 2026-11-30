#pragma once
// Moteur complet : détection de note -> table de décalage par classe de hauteur -> pitch-shift.
// Mono, temps réel, aucune allocation dans process().
#include "YinDetector_v01.h"
#include "SyncShifter_v01.h"
#include <array>
#include <atomic>

namespace makam_v01 {

struct Settings
{
    std::array<float, 12> offsetsCents {};   // décalage par classe de hauteur (0 = Do ... 11 = Si)
    bool  manualOn      = false;             // décalage manuel (pédale) ajouté à toutes les notes
    float manualCents   = -50.f;
    float aRefHz        = 440.f;
    float gateDb        = -50.f;
    bool  naturalAttack = true;              // l'attaque passe non traitée, le décalage s'engage après détection
    float xfadeMs       = 8.f;
};

class MakamEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        // La détection tourne à ~22-24 kHz (décimation + passe-bas) : 4 à 16x moins de calcul.
        dec = std::max (1, (int) std::floor (fs / 22000.0));
        fsDet = fs / dec;
        designLowpass (0.2 * fsDet);
        yin.prepare (fsDet, 70.f, 1400.f, 0.15f);
        frame.assign ((size_t) yin.frameSize(), 0.f);
        detRing.allocate (yin.frameSize() * 2);
        frameFull = (int) frame.size() * dec;
        hop = std::max (32, (int) std::lround (fs * 0.0027));        // ~2,7 ms
        minHalfWindow = fs * 0.004;                                  // D/2 >= 4 ms
        const double maxPeriod = fs / 70.0;
        int needed = yin.frameSize() + (int) (2.0 * std::ceil (minHalfWindow / maxPeriod + 1) * maxPeriod) + 64;
        ring.allocate (needed * 2);
        reset();
    }

    void reset()
    {
        ring.clear(); detRing.clear();
        for (auto& b : lp) b.z1 = b.z2 = 0.f;
        decCount = 0; detFilled = 0;
        filled = 0; hopCounter = 0;
        currentNote = -1; candidate = -1; candidateCount = 0; noteBeforeOnset = -1;
        appliedCents = 0.f; lastPeriod = fs / 220.0;
        slots[0].dry = slots[1].dry = true;
        active = 0; fading = false; fadePos = 0;
        envFast = envSlow = 0.f; refractory = 0; sinceOnset = 1 << 30;
    }

    void setSettings (const Settings& s) noexcept { st = s; }

    void process (const float* in, float* out, int n) noexcept
    {
        const float gateLin = std::pow (10.f, st.gateDb / 20.f);
        // deux suiveurs de crête : le facteur de crête de la forme d'onde s'annule dans le rapport
        const float aFastA = coef (0.0005), aFastR = coef (0.020);
        const float aSlowA = coef (0.050),  aSlowR = coef (0.300);
        fadeLen = std::max (1, (int) (st.xfadeMs * 0.001 * fs));

        for (int i = 0; i < n; ++i)
        {
            const float x = in[i];
            ring.push (x);
            if (filled < ring.size()) ++filled;
            const float xf = lp[1].tick (lp[0].tick (x));
            if (++decCount >= dec)
            {
                decCount = 0;
                detRing.push (xf);
                if (detFilled < detRing.size()) ++detFilled;
            }

            // --- détection d'attaque (crête rapide > 2 x crête lente, soit +6 dB) ---
            const float ax = std::abs (x);
            envFast += (ax - envFast) * (ax > envFast ? aFastA : aFastR);
            envSlow += (ax - envSlow) * (ax > envSlow ? aSlowA : aSlowR);
            if (refractory > 0) --refractory;
            ++sinceOnset;
            if (refractory == 0 && envFast > gateLin && envFast > 2.0f * envSlow + 1e-6f)
                onOnset();

            // --- analyse de hauteur tous les 'hop' échantillons ---
            if (++hopCounter >= hop)
            {
                hopCounter = 0;
                if (detFilled >= (int) frame.size())
                    analyse (gateLin);
            }

            // --- rendu : fondu croisé entre deux "slots" (sec ou décalé) ---
            float y = render (slots[(size_t) active]);
            if (fading)
            {
                const float t = (float) fadePos / (float) fadeLen;
                const float g = 0.5f - 0.5f * std::cos (3.14159265f * t);
                y = (1.f - g) * y + g * render (slots[(size_t) (1 - active)]);
                if (++fadePos >= fadeLen) { fading = false; active = 1 - active; }
            }
            out[i] = y;
        }
    }

    // Lecture pour l'interface (thread audio -> GUI)
    std::atomic<int>   uiNote  { -1 };
    std::atomic<float> uiCents { 0.f };
    std::atomic<float> uiHz    { 0.f };

private:
    struct Slot { bool dry = true; SyncShifter sh; };

    inline float render (Slot& s) noexcept
    {
        return s.dry ? ring.at (ring.writeIndex() - 1) : s.sh.process (ring);
    }

    float coef (double seconds) const { return (float) (1.0 - std::exp (-1.0 / (seconds * fs))); }

    float centsFor (int note) const noexcept
    {
        if (note < 0) return 0.f;
        float c = st.offsetsCents[(size_t) (note % 12)];
        if (st.manualOn) c += st.manualCents;
        return c;
    }

    void retarget (float cents, double period) noexcept
    {
        if (fading) { fading = false; active = 1 - active; }   // termine le fondu en cours
        const bool wantDry = std::abs (cents) < 0.5f;
        appliedCents = wantDry ? 0.f : cents;
        if (wantDry && slots[(size_t) active].dry) return;     // déjà sec

        Slot& nxt = slots[(size_t) (1 - active)];
        nxt.dry = wantDry;
        if (! wantDry) nxt.sh.start (std::pow (2.0, cents / 1200.0), period, minHalfWindow);
        fading = true; fadePos = 0;
    }

    void onOnset() noexcept
    {
        refractory = (int) (0.06 * fs);
        sinceOnset = 0;
        if (currentNote >= 0) noteBeforeOnset = currentNote;
        currentNote = -1; candidate = -1; candidateCount = 0;
        if (st.naturalAttack) retarget (0.f, lastPeriod);
    }

    void analyse (float gateLin) noexcept
    {
        // après une attaque, attendre que la fenêtre d'analyse contienne surtout la nouvelle note
        if (sinceOnset < (int) (0.6 * frameFull)) return;

        detRing.copyLatest (frame.data(), (int) frame.size());
        float e = 0.f;
        const int W = (int) frame.size() / 2;
        for (int k = (int) frame.size() - W; k < (int) frame.size(); ++k) e += frame[(size_t) k] * frame[(size_t) k];
        if (std::sqrt (e / (float) W) < gateLin) return;       // silence : on garde l'état

        const auto res = yin.analyze (frame.data());
        if (! res.voiced) return;

        uiHz.store (res.hz, std::memory_order_relaxed);
        const float midiF = 69.f + 12.f * std::log2 (res.hz / st.aRefHz);
        const int nearest = (int) std::lround (midiF);

        // Juste après une attaque, la fenêtre contient encore la note précédente :
        // on ignore cette note-là tant que la fenêtre n'est pas renouvelée.
        if (sinceOnset < frameFull && nearest == noteBeforeOnset) return;

        if (nearest != currentNote)
        {
            const bool farEnough = currentNote < 0 || std::abs (midiF - (float) currentNote) > 0.65f;
            if (farEnough)
            {
                if (nearest == candidate) ++candidateCount; else { candidate = nearest; candidateCount = 1; }
                if (candidateCount >= 2)
                {
                    // Même classe de hauteur sans nouvelle attaque = presque toujours une erreur
                    // d'octave du détecteur : on ne touche à rien.
                    if (currentNote >= 0 && (nearest - currentNote) % 12 == 0)
                    {
                        candidateCount = 0;
                    }
                    else
                    {
                        currentNote = nearest;
                        lastPeriod = fs / res.hz;
                        retarget (centsFor (currentNote), lastPeriod);
                    }
                }
            }
        }
        else
        {
            candidateCount = 0;
            // la table a peut-être changé (preset, pédale) pendant la note tenue
            const float want = centsFor (currentNote);
            if (std::abs (want - appliedCents) > 0.5f)
                retarget (want, fs / res.hz);
        }

        uiNote.store (currentNote, std::memory_order_relaxed);
        uiCents.store (appliedCents, std::memory_order_relaxed);
    }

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
        // Butterworth 4e ordre = deux biquads (Q = 0,541 et 1,307), formules RBJ
        const double q[2] = { 0.5412, 1.3066 };
        const double w0 = 2.0 * 3.14159265358979323846 * fc / fs, c = std::cos (w0);
        for (size_t k = 0; k < 2; ++k)
        {
            const double alpha = std::sin (w0) / (2.0 * q[k]), a0 = 1.0 + alpha;
            lp[k].b0 = (float) ((1 - c) / 2 / a0); lp[k].b1 = (float) ((1 - c) / a0); lp[k].b2 = lp[k].b0;
            lp[k].a1 = (float) (-2 * c / a0);      lp[k].a2 = (float) ((1 - alpha) / a0);
        }
    }

    double fs = 48000.0, fsDet = 24000.0, minHalfWindow = 192.0;
    int dec = 2, decCount = 0, detFilled = 0, frameFull = 2800;
    std::array<Biquad, 2> lp;
    RingBuffer detRing;
    Settings st;
    YinDetector yin;
    RingBuffer ring;
    std::vector<float> frame;
    int filled = 0, hop = 128, hopCounter = 0;

    int currentNote = -1, candidate = -1, candidateCount = 0, noteBeforeOnset = -1;
    float appliedCents = 0.f;
    double lastPeriod = 218.0;

    std::array<Slot, 2> slots;
    int active = 0, fadePos = 0, fadeLen = 384;
    bool fading = false;

    float envFast = 0.f, envSlow = 0.f;
    int refractory = 0, sinceOnset = 1 << 30;
};

} // namespace makam_v01
