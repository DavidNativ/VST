// Harnais hors-ligne du moteur Makam Shifter (sans JUCE).
//
//   g++ -O2 -std=c++17 -ISource -Itests tests/offline_test.cpp -o offline_test
//
// Scénario synthétique :
//   ./offline_test --scenario A --sr 48000 --engine v02 --out runs/A_48k_v02 [--block 256|rand] [--set clé=valeur ...]
// Fichier réel (DI) :
//   ./offline_test --wav guitare.wav [--notes guitare.notes.txt] --out runs/guitare [--preset 1 --root 2]
//   Sans --notes, le harnais cherche <guitare>.notes.txt ; s'il n'existe pas, lancer d'abord
//   python3 tests/analyze.py detect guitare.wav   (détection automatique, à corriger à la main).
//
// Sorties dans --out : in.wav, out.wav (flottant 32 bits, alignés sur l'entrée par la latence annoncée
// indiquée dans meta.txt), notes.txt (notes attendues), events.txt (journal du moteur), meta.txt.
// L'analyse (tests/analyze.py) est indépendante du moteur : elle ne lit que les WAV et notes.txt
// (events.txt ne sert qu'au temps de décision et au compteur earlyDecisionErrors).
#ifndef MAKAM_V01_ONLY
#include "dsp/MakamEngine.h"
#endif
#include "legacy/MakamEngine_v01.h"
#include "dsp/MakamPresets.h"
#include "scenarios.h"
#include "wav.h"
#include <atomic>
#include <chrono>
#include <new>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <filesystem>

// Compteur d'allocations : toute allocation pendant process() est une faute temps réel.
#if defined(__GNUC__) && ! defined(__clang__)
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
static std::atomic<bool> gInProcess { false };
static std::atomic<long> gAllocsInProcess { 0 };
void* operator new (std::size_t n)
{
    if (gInProcess.load (std::memory_order_relaxed)) gAllocsInProcess.fetch_add (1);
    if (void* p = std::malloc (n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

namespace {

struct LogLine { long sample; std::string type; int note; float cents; float value; float aux = 0.f; };

// Interface commune aux deux versions du moteur
struct EngineIf
{
    virtual ~EngineIf() = default;
    virtual void prepare (double fs) = 0;
    virtual void setTable (const std::array<float, 12>& t, bool manual) = 0;
    virtual void processAudio (const float* in, float* out, int n) = 0;          // seul ce qui est chronométré
    virtual void drain (long pos, int n, std::vector<LogLine>& log) = 0;          // journal (hors temps réel)
    virtual int latency() const = 0;
    virtual std::string extraMeta() const { return {}; }
};

struct EngineV01 : EngineIf
{
    makam_v01::MakamEngine e;
    makam_v01::Settings st;
    int lastNote = -2;
    void prepare (double fs) override { e.prepare (fs); e.setSettings (st); }
    void setTable (const std::array<float, 12>& t, bool manual) override
    {
        st.offsetsCents = t; st.manualOn = manual; e.setSettings (st);
    }
    std::vector<std::pair<long, int>> pend;   // (fin de sous-bloc, note) relevés pendant processAudio
    long cursor = 0;
    EngineV01() { pend.reserve (1 << 20); }
    void processAudio (const float* in, float* out, int n) override
    {
        // v0.1 n'a pas de journal : on lit uiNote tous les 32 échantillons (sortie indépendante du découpage)
        for (int k = 0; k < n; k += 32)
        {
            const int len = std::min (32, n - k);
            e.process (in + k, out + k, len);
            const int note = e.uiNote.load();
            if (note != lastNote) { if (note >= 0 && pend.size() < pend.capacity()) pend.push_back ({ cursor + k + len, note }); lastNote = note; }
        }
        cursor += n;
    }
    void drain (long, int, std::vector<LogLine>& log) override
    {
        for (auto& [t, note] : pend) log.push_back ({ t, "decide", note, 0.f, 0.f });
        pend.clear();
    }
    int latency() const override { return 0; }
};

#ifndef MAKAM_V01_ONLY
struct EngineV02 : EngineIf
{
    makam::MakamEngine e;
    makam::Settings st;
    std::map<std::string, std::string> overrides;

    void applyOverrides()
    {
        for (auto& [k, v] : overrides)
        {
            const float f = std::strtof (v.c_str(), nullptr);
            if (! makam::setSettingByName (st, k, f)) std::fprintf (stderr, "réglage inconnu : %s\n", k.c_str());
        }
    }
    void prepare (double fs) override { applyOverrides(); e.setSettings (st); e.prepare (fs); }
    void setTable (const std::array<float, 12>& t, bool manual) override
    {
        st.offsetsCents = t; st.manualOn = manual; e.setSettings (st);
    }
    void processAudio (const float* in, float* out, int n) override { e.process (in, out, n); }
    void drain (long, int, std::vector<LogLine>& log) override
    {
        makam::DebugEvent ev;
        while (e.debugLog.pop (ev))
            log.push_back ({ (long) ev.sample, makam::debugTypeName (ev.type), ev.note, ev.cents, ev.value, ev.aux });
    }
    int latency() const override { return e.latencySamples(); }
    std::string extraMeta() const override
    {
        std::ostringstream o;
        o << "early_decision_errors=" << e.stats.earlyDecisionErrors << "\n"
          << "octave_fixes=" << e.stats.octaveFixes << "\n"
          << "onsets=" << e.stats.onsets << "\n"
          << "decisions_early=" << e.stats.decisionsEarly << "\n"
          << "decisions_repeat=" << e.stats.decisionsRepeat << "\n"
          << "decisions_fallback=" << e.stats.decisionsFallback << "\n"
          << "legato_changes=" << e.stats.legatoChanges << "\n";
        return o.str();
    }
};
#endif

void usage()
{
    std::fprintf (stderr, "usage : offline_test (--scenario X | --wav f.wav [--notes f.notes.txt]) --out dir "
                          "[--sr 48000] [--engine v02|v01] [--block N|rand] [--set clé=valeur] [--preset i --root r] [--pcm16]\n");
}

bool readCompanion (const std::string& path, double fs, std::vector<gsynth::Truth>& notes, long total)
{
    std::ifstream f (path);
    if (! f) return false;
    std::string line;
    struct Raw { double t; int midi; bool legato; };
    std::vector<Raw> raw;
    while (std::getline (f, line))
    {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream is (line);
        Raw r { 0, 0, false };
        std::string flag;
        if (! (is >> r.t >> r.midi)) continue;
        if (is >> flag) r.legato = flag == "legato";
        if (r.midi > 0) raw.push_back (r);
    }
    for (size_t k = 0; k < raw.size(); ++k)
    {
        gsynth::Truth t;
        t.t0 = (long) std::lround (raw[k].t * fs);
        t.tEnd = k + 1 < raw.size() ? (long) std::lround (raw[k + 1].t * fs) : total;
        t.midi = raw[k].midi; t.legato = raw[k].legato;
        notes.push_back (t);
    }
    return true;
}

} // namespace

int main (int argc, char** argv)
{
    std::string scenario, wavIn, notesIn, outDir, engineName = "v02", blockArg = "256";
    int sr = 48000, presetIdx = 1, root = 2;
    bool pcm16 = false;
    std::map<std::string, std::string> overrides;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&] { return i + 1 < argc ? std::string (argv[++i]) : std::string(); };
        if (a == "--scenario") scenario = next();
        else if (a == "--wav") wavIn = next();
        else if (a == "--notes") notesIn = next();
        else if (a == "--out") outDir = next();
        else if (a == "--sr") sr = std::atoi (next().c_str());
        else if (a == "--engine") engineName = next();
        else if (a == "--block") blockArg = next();
        else if (a == "--preset") presetIdx = std::atoi (next().c_str());
        else if (a == "--root") root = std::atoi (next().c_str());
        else if (a == "--pcm16") pcm16 = true;
        else if (a == "--set")
        {
            const std::string kv = next();
            const auto eq = kv.find ('=');
            if (eq != std::string::npos) overrides[kv.substr (0, eq)] = kv.substr (eq + 1);
        }
        else { usage(); return 1; }
    }
    if (outDir.empty() || (scenario.empty() && wavIn.empty())) { usage(); return 1; }
    std::error_code ec;
    std::filesystem::create_directories (outDir, ec);

    // ----- entrée -----
    scen::Scenario sc;
    if (! wavIn.empty())
    {
        std::string err;
        if (! wav::read (wavIn, sc.r.x, sr, err)) { std::fprintf (stderr, "%s\n", err.c_str()); return 1; }
        if (notesIn.empty()) notesIn = wavIn.substr (0, wavIn.rfind ('.')) + ".notes.txt";
        if (! readCompanion (notesIn, sr, sc.r.notes, (long) sc.r.x.size()))
        {
            std::fprintf (stderr, "fichier compagnon absent : %s\n(lancer : python3 tests/analyze.py detect %s)\n", notesIn.c_str(), wavIn.c_str());
            return 1;
        }
        sc.name = "wav";
        sc.timeline.push_back ({ 0.0, scen::presetTable (presetIdx, root), false });
        scen::assignExpected (sc, sr);
    }
    else
    {
        sc = scen::make (scenario, sr);
        if (sc.r.x.empty()) { std::fprintf (stderr, "scénario inconnu : %s\n", scenario.c_str()); return 1; }
    }

    std::unique_ptr<EngineIf> eng;
    if (engineName == "v01") eng = std::make_unique<EngineV01>();
#ifndef MAKAM_V01_ONLY
    else
    {
        auto e = std::make_unique<EngineV02>();
        for (auto& [k, v] : sc.settings) e->overrides[k] = std::to_string (v);   // réglages du scénario
        for (auto& [k, v] : overrides) e->overrides[k] = v;                      // puis ceux de la ligne de commande
        eng = std::move (e);
    }
#else
    else { std::fprintf (stderr, "v02 non compilé\n"); return 1; }
#endif
    eng->prepare (sr);

    // ----- traitement -----
    const auto& x = sc.r.x;
    std::vector<float> y (x.size(), 0.f);
    std::vector<LogLine> log;
    std::mt19937 rng (1234);
    std::uniform_int_distribution<int> randBlock (1, 1024);
    size_t tl = 0;
    double busy = 0.0;
    std::vector<long> appliedAt;   // instants réels d'application des changements de réglage
    for (size_t pos = 0; pos < x.size();)
    {
        // changements de réglage : appliqués au début du bloc (comme un hôte)
        while (tl < sc.timeline.size() && (long) std::lround (sc.timeline[tl].t * sr) <= (long) pos)
        {
            eng->setTable (sc.timeline[tl].offsets, sc.timeline[tl].manual);
            appliedAt.push_back ((long) pos);
            ++tl;
        }
        int n = blockArg == "rand" ? randBlock (rng) : std::atoi (blockArg.c_str());
        n = (int) std::min<size_t> ((size_t) n, x.size() - pos);
        if (tl < sc.timeline.size())   // couper le bloc au prochain changement
            n = (int) std::min<long> (n, std::max<long> (1, (long) std::lround (sc.timeline[tl].t * sr) - (long) pos));
        const auto t0 = std::chrono::steady_clock::now();
        gInProcess = true;
        eng->processAudio (x.data() + pos, y.data() + pos, n);
        gInProcess = false;
        busy += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        eng->drain ((long) pos, n, log);
        pos += (size_t) n;
    }

    // ----- sorties -----
    wav::write (outDir + "/in.wav", x, sr, pcm16);
    wav::write (outDir + "/out.wav", y, sr, pcm16);
    {
        std::ofstream f (outDir + "/notes.txt");
        f << "# t0 tEnd (échantillons) midi legato attendu(c) flags\n";
        for (auto& n : sc.r.notes)
            f << n.t0 << " " << n.tEnd << " " << n.midi << " " << (n.legato ? 1 : 0) << " " << n.expectedCents << " " << n.flags << "\n";
    }
    {
        std::ofstream f (outDir + "/events.txt");
        f << "# échantillon type note cents valeur\n";
        for (auto& l : log) f << l.sample << " " << l.type << " " << l.note << " " << l.cents << " " << l.value << " " << l.aux << "\n";
    }
    const double audio = (double) x.size() / sr;
    {
        std::ofstream f (outDir + "/meta.txt");
        f << "scenario=" << (sc.name.empty() ? scenario : sc.name) << "\nsr=" << sr << "\nengine=" << engineName
          << "\nblock=" << blockArg << "\nlatency=" << eng->latency() << "\ncpu_percent=" << 100.0 * busy / audio
          << "\nduration=" << audio << "\nallocs_in_process=" << gAllocsInProcess.load() << "\n" << eng->extraMeta();
        for (auto& [k, v] : overrides) f << "set_" << k << "=" << v << "\n";
    }
    std::printf ("%s %s %d Hz : %.1f s, latence %d, allocations dans process %ld, CPU %.2f %%\n", (sc.name.empty() ? scenario : sc.name).c_str(),
                 engineName.c_str(), sr, audio, eng->latency(), gAllocsInProcess.load(), 100.0 * busy / audio);
    return 0;
}
