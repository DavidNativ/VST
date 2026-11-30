// Fond génératif de la gamme Rand : attracteurs étranges (Lorenz, Rössler, Aizawa), versions sobre et psy.
// Portage exact de sources/maquette_randlfo.js (rng, attractor, fitPts/fitPaths, chaos, chaosPsy, splat,
// scratches) et du gabarit SVG de sources/generer_fonds.js (fond uni, tracés, points, vignettage).
// Même PRNG (mulberry32, graine × 2654435761), même ordre des tirages, même intégration RK4 :
// une graine donne exactement les mêmes tracés que la maquette.
#pragma once

#include <juce_graphics/juce_graphics.h>
#include <array>
#include <cmath>
#include <vector>

namespace randui
{
// halvorsen et eclairs : ajouts pour RandSpark (hors maquette, même construction)
// ajouts hors maquette : halvorsen / eclairs (RandSpark), thomas / lunares (RandFlamenco), dadras / cordes (RandTaraf)
enum class Attractor { lorenz, rossler, aizawa, halvorsen, thomas, dadras };
enum class PsyStyle { none, neon, taches, arcenciel, eclairs, lunares, cordes };

namespace bg
{
// mulberry32, avec la graine multipliée comme dans la maquette (seed * 2654435761 >>> 0)
struct Rng
{
    explicit Rng (int seed) : a ((uint32_t) (((uint64_t) (uint32_t) seed * 2654435761ull) & 0xffffffffull)) {}
    double operator()() noexcept
    {
        a += 0x6D2B79F5u;
        uint32_t t = (a ^ (a >> 15)) * (1u | a);
        t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t;
        return (double) (t ^ (t >> 14)) / 4294967296.0;
    }
    uint32_t a;
};

using Pt = std::array<double, 2>;
using Strand = std::vector<Pt>;

// arrondi de toFixed(n) (les tracés de la maquette sont écrits au dixième de pixel)
inline double fixed (double v, int n)
{
    const double m = n == 1 ? 10.0 : n == 2 ? 100.0 : 1000.0;
    return std::round (v * m) / m;
}

struct AttractorResult
{
    std::vector<Strand> strands;
    Rng R;
};

inline AttractorResult attractor (Attractor kind, int seed)
{
    Rng R (seed + 83);
    struct P { double dt, s0[3], sp; };
    const P p = kind == Attractor::lorenz ? P { 0.005, { 1, 1, 20 }, 2 }
              : kind == Attractor::rossler ? P { 0.02, { 1, 1, 0 }, 1.5 }
              : kind == Attractor::halvorsen ? P { 0.005, { -1.48, -1.51, 2.04 }, 2.0 }
              : kind == Attractor::thomas ? P { 0.08, { 1.1, 1.1, -0.01 }, 1.5 }
              : kind == Attractor::dadras ? P { 0.006, { 1.1, 2.1, -2.0 }, 1.0 }
                                           : P { 0.01, { 0.1, 0, 0 }, 0.3 };
    auto f = [kind] (double x, double y, double z, double* o)
    {
        // même ordre d'opérations que le JavaScript (pas de réassociation)
        if (kind == Attractor::lorenz)
        {
            o[0] = 10 * (y - x); o[1] = x * (28 - z) - y; o[2] = x * y - 8.0 / 3.0 * z;
        }
        else if (kind == Attractor::rossler)
        {
            o[0] = -y - z; o[1] = x + 0.2 * y; o[2] = 0.2 + z * (x - 5.7);
        }
        else if (kind == Attractor::thomas)
        {
            // Thomas (b = 0,19) : symétrie cyclique, brins tressés
            constexpr double b = 0.19;
            o[0] = std::sin (y) - b * x; o[1] = std::sin (z) - b * y; o[2] = std::sin (x) - b * z;
        }
        else if (kind == Attractor::dadras)
        {
            // Dadras (a 3, b 2,7, c 1,7, d 2, e 9) : quatre ailes
            o[0] = y - 3.0 * x + 2.7 * y * z; o[1] = 1.7 * y - x * z + z; o[2] = 2.0 * x * y - 9.0 * z;
        }
        else if (kind == Attractor::halvorsen)
        {
            // Halvorsen (a = 1,4, régime chaotique) : symétrie d'ordre 3 autour de l'axe (1, 1, 1)
            constexpr double a = 1.4;
            o[0] = -a * x - 4 * y - 4 * z - y * y;
            o[1] = -a * y - 4 * z - 4 * x - z * z;
            o[2] = -a * z - 4 * x - 4 * y - x * x;
        }
        else
        {
            o[0] = (z - 0.7) * x - 3.5 * y;
            o[1] = 3.5 * x + (z - 0.7) * y;
            o[2] = 0.6 + 0.95 * z - z * z * z / 3 - (x * x + y * y) * (1 + 0.25 * z) + 0.1 * z * x * x * x;
        }
    };
    auto proj = [kind] (double x, double y, double z, double c, double sn) -> Pt
    {
        if (kind == Attractor::lorenz) return { x * c + y * sn, -z };
        if (kind == Attractor::rossler) return { x * c + y * sn, -(y * 0.75 + z * 0.45) };
        if (kind == Attractor::thomas)
        {
            const double u = (x - y) * 0.7071067811865476, v = (x + y - 2 * z) * 0.4082482904638631;
            return { u * c + v * sn, -(v * c - u * sn) };
        }
        if (kind == Attractor::dadras) return { x * c + y * sn, -(z + (y * c - x * sn) * 0.3) };
        if (kind == Attractor::halvorsen)
        {
            // vue le long de l'axe de symétrie : les trois branches en étoile
            const double u = (x - y) * 0.7071067811865476, v = (x + y - 2 * z) * 0.4082482904638631;
            return { u * c + v * sn, -(v * c - u * sn) };
        }
        return { x * c + y * sn, -(z * 0.95 + (y * c - x * sn) * 0.35) };
    };
    const double ang = (R() - 0.5) * 0.9, c = std::cos (ang), sn = std::sin (ang);
    std::vector<Strand> strands;
    for (int k = 0; k < 16; ++k)
    {
        double x = p.s0[0] + (R() - 0.5) * p.sp;
        double y = p.s0[1] + (R() - 0.5) * p.sp;
        double z = p.s0[2] + (R() - 0.5) * p.sp;
        Strand pts;
        const int steps = 3800 + (int) std::floor (R() * 1400);
        pts.reserve ((size_t) steps / 5);
        const double h = p.dt;
        double a[3], b[3], d[3], e[3];
        for (int i = 0; i < steps; ++i)
        {
            f (x, y, z, a);
            f (x + a[0] * h / 2, y + a[1] * h / 2, z + a[2] * h / 2, b);
            f (x + b[0] * h / 2, y + b[1] * h / 2, z + b[2] * h / 2, d);
            f (x + d[0] * h, y + d[1] * h, z + d[2] * h, e);
            x += h / 6 * (a[0] + 2 * b[0] + 2 * d[0] + e[0]);
            y += h / 6 * (a[1] + 2 * b[1] + 2 * d[1] + e[1]);
            z += h / 6 * (a[2] + 2 * b[2] + 2 * d[2] + e[2]);
            if (i > 600 && i % 5 == 0)
                pts.push_back (proj (x, y, z, c, sn));
        }
        strands.push_back (std::move (pts));
    }
    return { std::move (strands), R };
}

// fitPts / fitPaths : cadrage dans W × H, arrondi au dixième
inline std::vector<Strand> fit (const std::vector<Strand>& strands, double W, double H, double zoom, double ox, double oy)
{
    double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    for (auto& st : strands)
        for (auto& q : st)
        {
            x0 = std::min (x0, q[0]); x1 = std::max (x1, q[0]);
            y0 = std::min (y0, q[1]); y1 = std::max (y1, q[1]);
        }
    const double sc = std::min (W / (x1 - x0), H / (y1 - y0)) * zoom, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    std::vector<Strand> out;
    for (auto& st : strands)
    {
        Strand s;
        s.reserve (st.size());
        for (auto& q : st)
            s.push_back ({ fixed (W / 2 + ox + (q[0] - cx) * sc, 1), fixed (H / 2 + oy + (q[1] - cy) * sc, 1) });
        out.push_back (std::move (s));
    }
    return out;
}

// une forme : tracé (trait et/ou remplissage) ou point
struct Shape
{
    std::vector<Pt> pts;
    bool closed = false;
    juce::Colour fill, stroke;
    float fillOpacity = 0, strokeWidth = 0, strokeOpacity = 0;
};
struct Dot
{
    double x, y, r;
    juce::Colour c;
    float o;
};

inline juce::Colour hex (const char* h) { return juce::Colour::fromString (juce::String ("ff") + (h + 1)); }

// hsl(h, s%, l%) comme le navigateur
inline juce::Colour hsl (double h, double s, double l)
{
    s /= 100.0; l /= 100.0;
    auto k = [&] (double n) { return std::fmod (n + h / 30.0, 12.0); };
    const double a = s * std::min (l, 1 - l);
    auto ch = [&] (double n) { return l - a * std::max (-1.0, std::min ({ k (n) - 3, 9 - k (n), 1.0 })); };
    auto to8 = [] (double v) { return (juce::uint8) juce::jlimit (0, 255, (int) std::round (v * 255.0)); };
    return juce::Colour (to8 (ch (0)), to8 (ch (8)), to8 (ch (4)));
}

inline double zoomFor (Attractor k) { return k == Attractor::lorenz ? 1.45 : k == Attractor::rossler ? 1.25 : k == Attractor::halvorsen ? 1.2 : k == Attractor::thomas ? 1.15 : k == Attractor::dadras ? 1.1 : 1.2; }

inline std::vector<Shape> splat (int seed, double k)
{
    Rng R (seed + 41);
    static const char* pal[] = { "#c13cff", "#ff3fcf", "#3a2bd6", "#2ec8ff", "#9a6bff", "#e7ff6a" };
    std::vector<Shape> out;
    for (int i = 0; i < 70; ++i)
    {
        const double x = R() * 1000, y = R() * 700, r = 20 + R() * 90;
        Shape s;
        for (int a = 0; a <= 24; ++a)
        {
            const double t = a / 24.0 * 6.2832, rr = r * (0.6 + 0.5 * R());
            s.pts.push_back ({ fixed (x + rr * std::cos (t), 1), fixed (y + rr * std::sin (t), 1) });
        }
        s.closed = true;
        s.fill = hex (pal[(int) std::floor (R() * 6)]);
        s.fillOpacity = (float) fixed (0.55 * k, 2);
        out.push_back (std::move (s));
    }
    return out;
}

inline void scratches (int seed, juce::Colour col, std::vector<Shape>& lines, std::vector<Dot>& specks)
{
    Rng R (seed + 67);
    for (int c = 0; c < 7; ++c)
    {
        const double cx = R() * 1000, cy = R() * 700;
        const int n = 2 + (int) std::floor (R() * 5);
        for (int i = 0; i < n; ++i)
        {
            const double a = R() * 3.14, l = 60 + R() * 380, ox = (R() - 0.5) * 40, oy = (R() - 0.5) * 40;
            Shape s;
            s.pts.push_back ({ fixed (cx + ox - std::cos (a) * l / 2, 1), fixed (cy + oy - std::sin (a) * l / 2, 1) });
            s.pts.push_back ({ fixed (cx + ox + std::cos (a) * l / 2, 1), fixed (cy + oy + std::sin (a) * l / 2, 1) });
            s.stroke = col;
            s.strokeWidth = (float) fixed (0.6 + R() * 1.4, 2);
            s.strokeOpacity = 0.35f;
            lines.push_back (std::move (s));
        }
    }
    for (int i = 0; i < 260; ++i)
    {
        const double x = fixed (R() * 1000, 1), y = fixed (R() * 700, 1), r = fixed (0.5 + R() * 1.3, 2);
        specks.push_back ({ x, y, r, col, 0.4f });
    }
}

// gerbes d'étincelles (fond psy de RandSpark) : rayons courts autour d'un point, puis un noyau lumineux
inline void sparkBursts (int seed, double k, std::vector<Shape>& lines, std::vector<Dot>& dots)
{
    Rng R (seed + 97);
    static const char* pal[] = { "#b8ff3c", "#ff2bd6", "#35e0ff", "#ffe14a", "#f6f2ff" };
    for (int b = 0; b < 90; ++b)
    {
        const double cx = R() * 1000, cy = R() * 700;
        const int n = 5 + (int) std::floor (R() * 9);
        const auto col = hex (pal[(int) std::floor (R() * 5)]);
        const double big = R() < 0.15 ? 2.2 : 1.0;   // quelques grandes gerbes
        for (int i = 0; i < n; ++i)
        {
            const double a = R() * 6.2832, r0 = 2 + R() * 4, l = (4 + R() * 28) * big;
            Shape s;
            s.pts.push_back ({ fixed (cx + std::cos (a) * r0, 1), fixed (cy + std::sin (a) * r0, 1) });
            s.pts.push_back ({ fixed (cx + std::cos (a) * (r0 + l), 1), fixed (cy + std::sin (a) * (r0 + l), 1) });
            s.stroke = col;
            s.strokeWidth = (float) fixed (0.6 + R() * 1.2, 2);
            s.strokeOpacity = (float) fixed ((0.35 + 0.5 * R()) * k, 3);
            lines.push_back (std::move (s));
        }
        dots.push_back ({ fixed (cx, 1), fixed (cy, 1), fixed ((0.8 + R() * 1.8) * big, 2), hex ("#fffbe8"), (float) (0.75 * k) });
    }
}

// cercle approché (tracé fermé)
inline Shape disc (double cx, double cy, double r, juce::Colour c, float o)
{
    Shape s;
    for (int a = 0; a <= 28; ++a)
    {
        const double t = a / 28.0 * 6.2832;
        s.pts.push_back ({ fixed (cx + r * std::cos (t), 1), fixed (cy + r * std::sin (t), 1) });
    }
    s.closed = true;
    s.fill = c;
    s.fillOpacity = o;
    return s;
}

// lunares : pois en quinconce, légèrement irréguliers (bold = robe à pois du fond psy)
inline void lunares (int seed, double k, bool bold, std::vector<Shape>& out)
{
    Rng R (seed + 101);
    const double step = bold ? 74.0 : 56.0;
    for (int row = 0; row * step * 0.87 < 760; ++row)
        for (int col = 0; col * step < 1060; ++col)
        {
            const double x = col * step + (row % 2 ? step * 0.5 : 0) + (R() - 0.5) * 10;
            const double y = row * step * 0.87 + (R() - 0.5) * 10;
            const double r = bold ? 11 + R() * 9 : 6 + R() * 3;
            const bool black = bold && R() < 0.18;
            out.push_back (disc (x, y, r, hex (black ? "#120606" : "#f6efe4"), (float) ((bold ? 0.78 : 1.0) * k)));
        }
}

// abanicos : éventails ouverts (demi-disques à baleines), noirs et or, à moitié transparents
inline void abanicos (int seed, std::vector<Shape>& out)
{
    Rng R (seed + 113);
    for (int f = 0; f < 5; ++f)
    {
        const double cx = 80 + R() * 840, cy = 120 + R() * 520, r = 90 + R() * 120;
        const double a0 = -2.6 - R() * 0.5, span = 2.2 + R() * 0.8;
        const auto lace = hex (R() < 0.5 ? "#120606" : "#f2b84b");
        Shape leaf;   // toile de l'éventail (dentelle)
        leaf.pts.push_back ({ cx, cy });
        for (int i = 0; i <= 24; ++i)
        {
            const double a = a0 + span * i / 24.0, rr = r * (0.96 + 0.04 * std::cos (i * 3.1416));   // bord festonné
            leaf.pts.push_back ({ fixed (cx + rr * std::cos (a), 1), fixed (cy + rr * std::sin (a), 1) });
        }
        leaf.closed = true;
        leaf.fill = lace;
        leaf.fillOpacity = 0.42f;
        out.push_back (std::move (leaf));
        for (int i = 0; i <= 12; ++i)   // baleines
        {
            const double a = a0 + span * i / 12.0;
            Shape s;
            s.pts.push_back ({ cx, cy });
            s.pts.push_back ({ fixed (cx + r * 0.98 * std::cos (a), 1), fixed (cy + r * 0.98 * std::sin (a), 1) });
            s.stroke = hex ("#f6efe4");
            s.strokeWidth = 1.2f;
            s.strokeOpacity = 0.55f;
            out.push_back (std::move (s));
        }
    }
}

// cordes : lignes en ondes stationnaires (fond psy de RandTaraf)
inline void cordes (int seed, std::vector<Shape>& out)
{
    Rng R (seed + 127);
    static const char* pal[] = { "#ffb000", "#c9a6ff", "#35e0ff", "#ff8be6", "#f6f2ff" };
    for (int i = 0; i < 26; ++i)
    {
        const double y0 = 20 + i * 26 + (R() - 0.5) * 8, amp = 4 + R() * 22, modes = 1 + std::floor (R() * 4), tilt = (R() - 0.5) * 120;
        const auto col = hex (pal[(int) std::floor (R() * 5)]);
        for (int env = 0; env < 2; ++env)   // deux enveloppes de l'onde (haut / bas)
        {
            Shape s;
            for (int x = -10; x <= 1010; x += 10)
            {
                const double u = (x + 10) / 1020.0;
                const double y = y0 + tilt * (u - 0.5) + (env ? -1 : 1) * amp * std::sin (3.1416 * modes * u);
                s.pts.push_back ({ (double) x, fixed (y, 1) });
            }
            s.stroke = col;
            s.strokeWidth = (float) fixed (0.6 + R() * 0.9, 2);
            s.strokeOpacity = (float) fixed (0.25 + 0.35 * R(), 3);
            out.push_back (std::move (s));
        }
    }
}

struct Scene
{
    juce::Colour background;
    std::vector<Shape> shapes;
    std::vector<Dot> dots;
};

// chaos / chaosPsy de la maquette, plus les rayures de RandGuitar psy
inline Scene makeScene (Attractor kind, PsyStyle psy, int seed, bool rayures)
{
    constexpr double k = 0.9;  // « fond » par défaut de la maquette
    Scene sc;
    auto A = attractor (kind, seed);
    auto& R = A.R;
    const double zoom = zoomFor (kind);
    const double ox = (R() - 0.5) * 160;
    const double oy = (R() - 0.5) * 80;
    const auto pts = fit (A.strands, 1000, 700, zoom, ox, oy);
    auto line = [] (const Strand& st, juce::Colour c, double sw, double o)
    {
        Shape s;
        s.pts = st;
        s.stroke = c;
        s.strokeWidth = (float) sw;
        s.strokeOpacity = (float) o;
        return s;
    };

    if (psy == PsyStyle::none)
    {
        static const char* lor[] = { "#1d4fd8", "#2f86e8", "#47b4f0", "#8fe0ff", "#3a6bff" };
        static const char* ros[] = { "#e0303f", "#ff6b6b", "#f4f1ee", "#b8202e", "#ff9a9a" };
        static const char* aiz[] = { "#2bb89a", "#5fe0c0", "#a9f0dc", "#e9e0c4", "#1f8f7a" };
        static const char* hal[] = { "#ff9f1c", "#ffbf69", "#ffe2b8", "#f4f1ee", "#c8641a" };   // ambre (RandSpark)
        static const char* tho[] = { "#c8102e", "#f2b84b", "#f4f1ee", "#8e0c22", "#e05a47" };   // rouge, or, ivoire (RandFlamenco)
        static const char* dad[] = { "#8fa2ff", "#5b6be0", "#c9d1ff", "#f4f1ee", "#3c46a8" };   // indigo (RandTaraf)
        const char* const* pal = kind == Attractor::lorenz ? lor : kind == Attractor::rossler ? ros : kind == Attractor::halvorsen ? hal
                               : kind == Attractor::thomas ? tho : kind == Attractor::dadras ? dad : aiz;
        // RandFlamenco sobre : lunares à peine visibles sous les tracés
        if (kind == Attractor::thomas) lunares (seed, 0.05, false, sc.shapes);
        sc.background = hex ("#141414");
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const auto col = hex (pal[(int) std::floor (R() * 5)]);
            if (i < 3)
                sc.shapes.push_back (line (pts[i], col, 5, fixed (0.12 * k, 3)));
            const double sw = fixed (0.7 + R() * 1.1, 2);
            const double o = fixed ((0.4 + 0.55 * R()) * k, 3);
            sc.shapes.push_back (line (pts[i], col, sw, o));
        }
    }
    else if (psy == PsyStyle::arcenciel)
    {
        sc.background = hex ("#0b0612");
        for (size_t si = 0; si < pts.size(); ++si)
        {
            const auto& st = pts[si];
            const double h0 = R() * 360, w = fixed (0.9 + R() * 1.2, 2), o = fixed ((0.55 + 0.4 * R()) * k, 3);
            for (size_t j = 0; j + 1 < st.size(); j += 36)
            {
                Strand ch (st.begin() + (long) j, st.begin() + (long) std::min (st.size(), j + 37));
                const double hue = std::fmod (h0 + (double) j * 0.9, 360.0);
                const double hr = std::round (hue);  // toFixed(0)
                if (si < 4)
                    sc.shapes.push_back (line (ch, hsl (hr, 100, 60), 6, fixed (0.13 * k, 3)));
                sc.shapes.push_back (line (ch, hsl (hr, 100, 64), w, o));
            }
        }
    }
    else if (psy == PsyStyle::lunares)
    {
        // RandFlamenco psy : robe à pois (lunares) sur rouge, éventails (abanicos), tracés or et noir
        sc.background = hex ("#7a0f1c");
        lunares (seed, 1.0, true, sc.shapes);
        abanicos (seed, sc.shapes);
        static const char* gold[] = { "#f2b84b", "#ffd88a", "#1a0a0a", "#f4f1ee", "#ff3355" };
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const auto col = hex (gold[(int) std::floor (R() * 5)]);
            if (i < 3) sc.shapes.push_back (line (pts[i], col, 6, fixed (0.16 * k, 3)));
            const double sw = fixed (0.8 + R() * 1.2, 2);
            const double o = fixed ((0.5 + 0.45 * R()) * k, 3);
            sc.shapes.push_back (line (pts[i], col, sw, o));
        }
    }
    else if (psy == PsyStyle::cordes)
    {
        // RandTaraf psy : cordes en ondes stationnaires (safran, violet, turquoise), puis l'attracteur par-dessus
        sc.background = hex ("#1b0a33");
        cordes (seed, sc.shapes);
        static const char* saf[] = { "#ffb000", "#ffd36b", "#35e0ff", "#c9a6ff", "#f6f2ff" };
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const auto col = hex (saf[(int) std::floor (R() * 5)]);
            if (i < 4) sc.shapes.push_back (line (pts[i], col, 6, fixed (0.13 * k, 3)));
            const double sw = fixed (0.7 + R() * 1.1, 2);
            const double o = fixed ((0.45 + 0.45 * R()) * k, 3);
            sc.shapes.push_back (line (pts[i], col, sw, o));
        }
    }
    else if (psy == PsyStyle::eclairs)
    {
        // RandSpark psy : tracés électriques (acide, magenta, cyan) et gerbes d'étincelles par-dessus
        static const char* elec[] = { "#b8ff3c", "#ff2bd6", "#35e0ff", "#ffe14a", "#f6f2ff" };
        sc.background = hex ("#0d0618");
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const auto col = hex (elec[(int) std::floor (R() * 5)]);
            if (i < 5)
                sc.shapes.push_back (line (pts[i], col, 7, fixed (0.14 * k, 3)));
            const double sw = fixed (0.7 + R() * 1.1, 2);
            const double o = fixed ((0.45 + 0.45 * R()) * k, 3);
            sc.shapes.push_back (line (pts[i], col, sw, o));
        }
        sparkBursts (seed, k, sc.shapes, sc.dots);
    }
    else
    {
        static const char* neon[] = { "#ff2bd6", "#35e0ff", "#b44bff", "#ffe14a", "#ff8be6" };
        static const char* light[] = { "#f6f2ff", "#35e0ff", "#ffe14a", "#ff8be6", "#c9a6ff" };
        sc.background = hex (psy == PsyStyle::neon ? "#10051f" : "#2a0c55");
        if (psy == PsyStyle::taches)
            sc.shapes = splat (seed, k * 0.5);
        const char* const* pal = psy == PsyStyle::taches ? light : neon;
        const size_t glows = psy == PsyStyle::neon ? 7 : 3;
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const auto col = hex (pal[(int) std::floor (R() * 5)]);
            if (i < glows)
                sc.shapes.push_back (line (pts[i], col, 7, fixed (0.14 * k, 3)));
            const double sw = fixed (0.8 + R() * 1.2, 2);
            const double o = fixed ((0.5 + 0.45 * R()) * k, 3);
            sc.shapes.push_back (line (pts[i], col, sw, o));
        }
    }
    if (rayures)
        scratches (seed, hex ("#f2eee8"), sc.shapes, sc.dots);
    return sc;
}

// glyphe de la maquette : premier brin, 260 points, cadré dans 110 × 44 ; renvoie le tracé SVG
inline juce::String glyphPath (Attractor kind, int seed)
{
    auto A = attractor (kind, seed);
    std::vector<Strand> one { Strand (A.strands[0].begin(), A.strands[0].begin() + (long) std::min<size_t> (260, A.strands[0].size())) };
    const auto f = fit (one, 110, 44, 0.92, 0, 0);
    juce::String d;
    for (size_t i = 0; i < f[0].size(); ++i)
        d << (i ? "L" : "M") << juce::String (f[0][i][0], 1) << " " << juce::String (f[0][i][1], 1);
    return d;
}

// Rendu dans une image de (1000 × scale) × (700 × scale). Appelable depuis n'importe quel fil.
inline juce::Image render (const Scene& sc, float scale)
{
    const int W = juce::roundToInt (1000.0f * scale), H = juce::roundToInt (700.0f * scale);
    juce::Image img (juce::Image::ARGB, juce::jmax (1, W), juce::jmax (1, H), true, juce::SoftwareImageType());
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale ((float) W / 1000.0f, (float) H / 700.0f));
    g.setColour (sc.background);
    g.fillRect (0.0f, 0.0f, 1000.0f, 700.0f);
    const juce::PathStrokeType stroke (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    for (auto& s : sc.shapes)
    {
        juce::Path p;
        if (s.pts.empty()) continue;
        p.startNewSubPath ((float) s.pts[0][0], (float) s.pts[0][1]);
        for (size_t i = 1; i < s.pts.size(); ++i)
            p.lineTo ((float) s.pts[i][0], (float) s.pts[i][1]);
        if (s.closed) p.closeSubPath();
        if (s.fillOpacity > 0)
        {
            g.setColour (s.fill.withAlpha (s.fillOpacity));
            g.fillPath (p);
        }
        if (s.strokeWidth > 0 && s.strokeOpacity > 0)
        {
            g.setColour (s.stroke.withAlpha (s.strokeOpacity));
            g.strokePath (p, juce::PathStrokeType (s.strokeWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    juce::ignoreUnused (stroke);
    for (auto& d : sc.dots)
    {
        g.setColour (d.c.withAlpha (d.o));
        g.fillEllipse ((float) (d.x - d.r), (float) (d.y - d.r), (float) (2 * d.r), (float) (2 * d.r));
    }
    // vignettage : dégradé radial (cx 50 %, cy 55 %, r 70 % de la boîte, donc elliptique),
    // transparent jusqu'à 55 % du rayon, puis noir à 55 % d'opacité au bord
    {
        juce::Graphics::ScopedSaveState s (g);
        const float cx = 500.0f, cy = 385.0f, rx = 700.0f, ry = 490.0f;
        g.addTransform (juce::AffineTransform::scale (1.0f, ry / rx, cx, cy));
        juce::ColourGradient gr (juce::Colours::transparentBlack, cx, cy, juce::Colours::black.withAlpha (0.55f), cx + rx, cy, true);
        gr.addColour (0.55, juce::Colours::transparentBlack);
        g.setGradientFill (gr);
        g.fillRect (-200.0f, -400.0f, 1400.0f, 1600.0f);
    }
    return img;
}
} // namespace bg
} // namespace randui
