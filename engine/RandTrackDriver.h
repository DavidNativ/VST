// Liaison suivi de hauteur -> RandSynth (C++ pur) : partagée par le plugin et les tests.
//  - note détectée -> note-on sur la note entière (graine par note si Graine fixe), la précédente est relâchée ;
//  - hauteur suivie en continu -> décalage (bend) de la voix jouée : bends, vibrato ;
//  - Quantif. (Off / demi-ton), Octave, Transpo, Glisse (portamento, lissage de la hauteur).
#pragma once

#include "RandSynth.h"
#include "RandTracker.h"

namespace rnd
{

struct TrackDriverParams
{
    bool enabled = false;
    bool quantize = false;   // true : demi-ton
    int octave = 0;          // -2..+2
    int transpose = 0;       // -12..+12 demi-tons
    double glideMs = 0.0;    // 0 = hauteur brute
    TrackerParams tracker;
};

class TrackDriver
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        tracker.prepare (sr);
        reset();
    }

    void reset()
    {
        tracker.reset();
        voice = -1; note = -1; glided = 0.0; hasPitch = false;
    }

    void setParams (const TrackDriverParams& p) noexcept
    {
        P = p;
        tracker.setParams (p.tracker);
        aGlide = p.glideMs > 0.0 ? 1.0 - std::exp (-1.0 / (p.glideMs * 0.001 * sr)) : 1.0;
    }

    // Suivi désactivé en cours de note : on relâche la note jouée.
    // Octave modulée (LFO), appliquée à l'échantillon suivant sans recalculer le reste des réglages.
    void setOctave (int o) noexcept { P.octave = o; }

    void release (RandSynth& s) noexcept
    {
        s.releaseVoice (voice);
        voice = -1; note = -1;
    }

    // Un échantillon d'entrée (guitare), avant RandSynth::renderSample().
    void process (double in, RandSynth& s) noexcept
    {
        const TrackEvent ev = tracker.push (in);
        if (ev.type == TrackEvent::NoteOn)
        {
            const double target = mapPitch (ev.pitch);
            const int base = (int) std::lround (std::fmin (127.0, std::fmax (0.0, target)));
            if (! hasPitch || P.glideMs <= 0.0) glided = target;  // portamento : on part de la hauteur précédente
            hasPitch = true;
            // nouvelle note d'abord (sur une autre voix), puis relâche de l'ancienne : les releases se chevauchent
            const int old = voice;
            note = base;
            voice = s.noteOn (base, std::max (1, ev.velocity));
            if (old >= 0 && old != voice) s.releaseVoice (old);
        }
        else if (ev.type == TrackEvent::NoteOff)
        {
            s.releaseVoice (voice);
            voice = -1; note = -1;
        }
        if (voice >= 0)
        {
            const double target = tracker.active() ? mapPitch (tracker.pitch()) : glided;
            glided += aGlide * (target - glided);
            s.setBend (voice, glided - note);
        }
    }

    const RandTracker& trackerState() const noexcept { return tracker; }
    bool playing() const noexcept { return voice >= 0; }
    double outputPitch() const noexcept { return glided; }

private:
    double mapPitch (double p) const noexcept
    {
        if (P.quantize) p = std::round (p);
        return p + 12.0 * P.octave + P.transpose;
    }

    TrackDriverParams P;
    RandTracker tracker;
    double sr = 48000.0, aGlide = 1.0, glided = 0.0;
    int voice = -1, note = -1;
    bool hasPitch = false;
};

} // namespace rnd
