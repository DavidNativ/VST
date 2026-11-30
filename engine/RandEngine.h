// RandSynth — moteur d'événements aléatoires (C++ pur, sans JUCE)
// Traduction échantillon par échantillon de rsynth_engine.genexpr / reference/rand_ref.py.
// L'ordre des opérations flottantes suit volontairement la référence : avec la même libm,
// la sortie est identique au bit près.
#pragma once

// Comparaisons flottantes exactes voulues : elles reproduisent le code gen~ (sign, compteurs, etc.).
#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wfloat-equal"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
#endif

#include <array>
#include <cmath>
#include <cstdint>

namespace rnd
{

// ------------------------------------------------------------------ utilitaires gen~
constexpr double kTwoPi = 6.283185307179586;  // == 2 * math.pi
constexpr double kPi = 3.141592653589793;
constexpr int64_t kM31 = 2147483647;

// modulo flottant façon Python (résultat du signe du diviseur)
inline double pymod (double a, double b) noexcept
{
    double m = std::fmod (a, b);
    if (m != 0.0)
    {
        if ((b < 0.0) != (m < 0.0))
            m += b;
    }
    else
        m = std::copysign (0.0, b);
    return m;
}

inline double wrap01 (double x) noexcept { return pymod (x, 1.0); }

inline double fold11 (double x) noexcept  // fold(x, -1, 1)
{
    double t = pymod (x + 1.0, 4.0);
    if (t > 2.0)
        t = 4.0 - t;
    return -1.0 + t;
}

inline double clampd (double x, double lo, double hi) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
inline double signd (double x) noexcept { return (double) ((x > 0.0) - (x < 0.0)); }
inline double mtof (double m) noexcept { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }
inline double maxd (double a, double b) noexcept { return a > b ? a : b; }  // max() Python : garde a si égalité
inline double mind (double a, double b) noexcept { return b < a ? b : a; }

// ------------------------------------------------------------------ hasard (Park-Miller)
inline double lcg (int64_t& s) noexcept
{
    s = (s * 16807) % kM31;
    return (double) s / (double) kM31;
}

inline int64_t seedfrom (double a) noexcept
{
    const auto f = (int64_t) std::floor (std::fabs (a));
    return (f * 7919 + 12345) % 2147483646 + 1;
}

// ------------------------------------------------------------------ formes
enum Shape : int { Sine = 0, Tri, SawUp, SawDown, Square, Silence };

inline double blep (double t, double dt) noexcept
{
    if (dt > 0.0)
    {
        if (t < dt)       { double x = t / dt;         return x + x - x * x - 1.0; }
        if (t > 1.0 - dt) { double x = (t - 1.0) / dt; return x * x + x + x + 1.0; }
    }
    return 0.0;
}

inline double blamp (double t, double dt) noexcept
{
    if (dt > 0.0)
    {
        if (t < dt)       { double x = t / dt - 1.0;         return -x * x * x / 3.0; }
        if (t > 1.0 - dt) { double x = (t - 1.0) / dt + 1.0; return x * x * x / 3.0; }
    }
    return 0.0;
}

inline double rwave (int sh, double p, double dt, double kb, double ka) noexcept
{
    switch (sh)
    {
        case Sine: return std::sin (kTwoPi * p);
        case Tri:
        {
            double y = p < 0.25 ? 4.0 * p : (p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0);
            return y + ka * 8.0 * dt * (blamp (wrap01 (p - 0.75), dt) - blamp (wrap01 (p - 0.25), dt));
        }
        case SawUp:   return 2.0 * p - 1.0 - kb * blep (p, dt);
        case SawDown: return 1.0 - 2.0 * p + kb * blep (p, dt);
        case Square:
        {
            double y = p < 0.5 ? 1.0 : -1.0;
            return y + kb * (blep (p, dt) - blep (wrap01 (p + 0.5), dt));
        }
        default: return 0.0;
    }
}

inline int pickshape (double u, const double (&w)[6]) noexcept
{
    double tot = 0.0;
    for (double wi : w)
        tot += wi;
    if (tot <= 0.0)
        return Sine;
    const double x = u * tot;
    double acc = 0.0;
    for (int i = 0; i < 5; ++i)
    {
        acc += w[i];
        if (x < acc)
            return i;
    }
    return Silence;
}

inline double phinv (int sh, double x, double u) noexcept
{
    double p;
    if (sh == Sine)     { double aa = std::asin (x) / kTwoPi; p = u < 0.5 ? aa : 0.5 - aa; }
    else if (sh == Tri) { p = u < 0.5 ? x / 4.0 : (2.0 - x) / 4.0; }
    else if (sh == SawUp) p = (x + 1.0) / 2.0;
    else                  p = (1.0 - x) / 2.0;
    return wrap01 (p);
}

// ------------------------------------------------------------------ paramètres
// Mêmes noms, unités et valeurs par défaut que les Param gen~ / build.py.
struct SynthParams
{
    double durlo = 1, durhi = 8, durdist = 0, intper = 0;
    double spread = 0, harm = 0, amplo = 30, amphi = 100;
    double wsin = 100, wtri = 100, wsaw = 100, wramp = 100, wsqr = 0, wsil = 0;
    double startmode = 1, pull = 30, smoo = 10;
    double atk = 5, rel = 200, vol = 50;
    double seed = 1, seedlock = 1;
    double drone = 0, dpitch = 48, dvoices = 2, detune = 12, width = 50;
    double clean = 50;
};

// ------------------------------------------------------------------ état d'un événement / d'une voix
struct Event
{
    double ph = 0, inc = 0, K = 0, v0 = 0, w0 = 0;
    int sh = Sine;
};

struct VoiceState
{
    Event cur, old;
    double rem = 0, xl = 0, xp = 0, last = 0;
    void clear() noexcept { *this = VoiceState(); }
};

// Un pas du moteur. `Timing` : (int64& r) -> {nlen, ninc}, partie propre au device.
struct TimingResult { double nlen, ninc; };

// `Params` : tout type qui fournit wsin..wsil, amplo, amphi, pull, startmode, smoo (SynthParams, LfoParams).
template <typename Params, typename Timing>
inline double engineStep (VoiceState& st, int64_t& r, const Params& P, Timing&& timing,
                          double kb, double ka, double SRX) noexcept
{
    if (st.rem <= 0.0)
    {
        const double vs = st.last;
        const TimingResult tr = timing (r);
        const double nlen = tr.nlen;
        const double w[6] = { P.wsin, P.wtri, P.wsaw, P.wramp, P.wsqr, P.wsil };
        const int nsh = pickshape (lcg (r), w);
        const double u4 = lcg (r);
        const double alo = clampd (mind (P.amplo, P.amphi) * 0.01, 0, 1);
        const double ahi = clampd (maxd (P.amplo, P.amphi) * 0.01, 0, 1);
        const double A = alo + (ahi - alo) * u4;
        const double u5 = lcg (r);
        const double u6 = lcg (r);
        const double u7 = lcg (r);
        const double pr = 0.5 + 0.5 * clampd (P.pull * 0.01, 0, 1);
        const double sv = signd (vs);
        double nph = u5, nw0 = 0.0, nK = A, nv0 = vs;

        if (nsh == Silence)
        {
            nw0 = 0.0; nK = 0.0; nv0 = 0.0;
        }
        else if (P.startmode < 0.5)
        {
            // Décalage + Rappel
            nw0 = rwave (nsh, nph, 0, 0, 0);
            const double sw = signd (nw0);
            if (sv != 0.0 && sw != 0.0)
            {
                const bool flip = (u6 < pr) ? (sw != sv) : (sw == sv);
                if (flip)
                {
                    nph = wrap01 (nph + 0.5);
                    nw0 = rwave (nsh, nph, 0, 0, 0);
                }
            }
        }
        else if (nsh == Square)
        {
            // Phase + carré : alterne entre v0 et une cible
            nw0 = rwave (nsh, nph, 0, 0, 0);
            double tg = u6 < 0.5 ? 1.0 : -1.0;
            if (sv != 0.0)
                tg = u6 < pr ? -sv : sv;
            nK = (vs - tg * A) * nw0 * 0.5;
        }
        else
        {
            // Phase : la forme passe par v0
            const double Ae = clampd (maxd (A, std::fabs (vs)), 0.0001, 1);
            const double sg = (nsh <= Tri && u7 >= 0.5) ? -1.0 : 1.0;
            const double xx = clampd (vs / (sg * Ae), -0.9999, 0.9999);
            nph = phinv (nsh, xx, u6);
            nw0 = rwave (nsh, nph, 0, 0, 0);
            nK = sg * Ae;
        }

        st.old = st.cur;
        st.cur.ph = nph; st.cur.inc = tr.ninc; st.cur.sh = nsh;
        st.cur.K = nK;   st.cur.v0 = nv0;      st.cur.w0 = nw0;
        st.rem = nlen;
        double xl = std::floor (clampd (P.smoo, 0, 50) * 0.01 * nlen);
        if (nsh == Silence)
            xl = maxd (xl, mind (std::floor (nlen * 0.5), std::floor (0.003 * SRX)));
        xl = maxd (xl, mind (std::floor (nlen * 0.5), std::floor (ka * 8.0)));
        st.xl = xl;
        st.xp = 0;
    }

    const Event& c = st.cur;
    const double yn = fold11 (c.v0 + c.K * (rwave (c.sh, c.ph, c.inc, kb, ka) - c.w0));
    double y = yn;
    if (st.xp < st.xl)
    {
        const Event& o = st.old;
        const double yo = fold11 (o.v0 + o.K * (rwave (o.sh, o.ph, o.inc, kb, ka) - o.w0));
        const double gg = 0.5 - 0.5 * std::cos (kPi * st.xp / st.xl);
        y = yo + (yn - yo) * gg;
        st.old.ph = wrap01 (st.old.ph + st.old.inc);
        st.xp += 1.0;
    }
    st.cur.ph = wrap01 (st.cur.ph + st.cur.inc);
    st.rem -= 1.0;
    st.last = y;
    return y;
}

} // namespace rnd

#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic pop
#endif
