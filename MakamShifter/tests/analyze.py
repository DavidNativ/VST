#!/usr/bin/env python3
"""Analyse indépendante du moteur (n'utilise ni YIN ni le décideur du plugin).

Hauteur : corrélation croisée normalisée (NCCF) calculée par FFT sur une fenêtre de max(2 périodes, 3 ms),
recherche restreinte autour de la note attendue (±160 c pour l'entrée, ±250 c pour la sortie), interpolation
parabolique. La sortie est comparée à l'entrée au même instant (la latence annoncée est compensée) : l'écart
mesuré est le décalage réellement appliqué, ce qui reste juste pendant un vibrato ou un bend.

Utilisation :
  python3 analyze.py run  <dossier>            -> métriques par note (results.json + tableau)
  python3 analyze.py detect <fichier.wav>      -> fichier compagnon <fichier>.notes.txt (à corriger à la main)

Métriques (section 2 des instructions) :
  glissement audible : durée où la sortie est au-dessus de (crête de la note - 12 dB) ET à plus de 15 c du
                       décalage attendu (ou non voisée alors que l'entrée l'est)
  erreur stable      : médiane |écart - attendu| de t0 + 40 ms à la fin - 20 ms
  fausse décision    : après t0 + 30 ms, médiane à plus de 15 c de l'attendu, ou une plage continue de
                       plus de 10 ms à plus de 15 c
  clics              : énergie > 8 kHz par tranche de 10 ms, sortie vs entrée (dB), maximum sur la note
Résolution temporelle de la hauteur : ~1 période (une hauteur ne se définit pas sur moins).
"""
import sys, os, json
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

NAMES = ["Do", "Do#", "Ré", "Mib", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "Sib", "Si"]


def note_name(m):
    return f"{NAMES[m % 12]}{m // 12 - 1}"


def midi_hz(m, aref=440.0):
    return aref * 2.0 ** ((m - 69) / 12.0)


def load_wav(path):
    fs, x = wavfile.read(path)
    if x.dtype.kind == "i":
        x = x.astype(np.float64) / float(np.iinfo(x.dtype).max + 1)
    x = x.astype(np.float64)
    if x.ndim > 1:
        x = x.mean(axis=1)
    return fs, x


def nccf_track(x, centers, W, tlo, thi, lo, hi):
    """Hauteur aux instants `centers` (échantillons). Fenêtres gardées dans [lo, hi[ (bornes de la note)."""
    L = W + thi + 2
    centers = np.asarray(centers, dtype=np.int64)
    starts = centers - (W + (tlo + thi) // 2) // 2
    starts = np.clip(starts, lo, max(lo, hi - L))
    starts = np.clip(starts, 0, len(x) - L - 1)
    idx = starts[:, None] + np.arange(L)[None, :]
    S = x[idx]
    A = S[:, :W]
    nfft = 1 << int(np.ceil(np.log2(2 * L)))
    c = np.fft.irfft(np.fft.rfft(S, nfft, axis=1) * np.conj(np.fft.rfft(A, nfft, axis=1)), nfft, axis=1)[:, : thi + 2]
    e0 = np.sum(A * A, axis=1)
    cs = np.concatenate([np.zeros((S.shape[0], 1)), np.cumsum(S * S, axis=1)], axis=1)
    taus = np.arange(thi + 2)
    et = cs[:, taus + W] - cs[:, taus]
    n = c / np.sqrt(e0[:, None] * et + 1e-30)
    sub = n[:, tlo : thi + 1]
    k = np.argmax(sub, axis=1) + tlo
    r = n[np.arange(len(k)), k]
    km = np.clip(k - 1, 0, thi + 1)
    kp = np.clip(k + 1, 0, thi + 1)
    a, b, cc = n[np.arange(len(k)), km], r, n[np.arange(len(k)), kp]
    den = a - 2 * b + cc
    off = np.where(np.abs(den) > 1e-12, 0.5 * (a - cc) / den, 0.0)
    off = np.clip(off, -0.5, 0.5)
    tau = k + off
    return tau, r


def rate_track(xin, xout, lat, t0, t1, T, fs, step_s=0.00025, win_s=0.003):
    """Rapport de hauteur local sortie / entrée, par suivi du retard (fenêtres de 3 ms).

    La sortie à l'instant c (aligné par la latence) ressemble à l'entrée à c - δ(c). Le rapport de hauteur
    réellement appliqué vaut 1 - dδ/dc. On suit δ par corrélation normalisée sur ±T/2 autour de la valeur
    précédente (un signal périodique est ambigu à une période près : on « déplie »), puis on dérive par
    régression linéaire sur ±1,5 ms. Résolution ~3 ms quelle que soit la note, au lieu d'1 à 2 périodes
    pour une mesure de période : c'est ce qui permet de mesurer un glissement de 2 ms sur un Mi2 (12 ms).
    Indépendant du moteur (il ne connaît ni ses têtes ni ses décisions)."""
    # passe-bas commun (6 harmoniques, 400 Hz - 3 kHz) : les partiels aigus d'une corde ne sont pas
    # exactement harmoniques, deux têtes séparées de k périodes ne les remettent pas en phase, ce qui
    # bruitait la pente de ±20 c ; les premiers harmoniques suffisent pour suivre le retard
    fc = float(np.clip(6.0 * fs / T, 400.0, 3000.0))
    sos = butter(2, fc, "lowpass", fs=fs, output="sos")
    a0 = max(0, t0 - int(0.2 * fs))
    b0 = min(len(xin), t1 + int(0.2 * fs))
    xi = np.zeros_like(xin); xi[a0:b0] = sosfilt(sos, xin[a0:b0])
    xo = np.zeros_like(xout); xo[a0 + lat:b0 + lat] = sosfilt(sos, xout[a0 + lat:b0 + lat])
    xin, xout = xi, xo
    w = max(16, int(win_s * fs))
    K = int(np.ceil(T / 2)) + 2
    step = max(1, int(step_s * fs))
    cs = np.arange(t0, t1, step)
    deltas = np.zeros(len(cs))
    rs = np.zeros(len(cs))
    prev = 0.0
    ar = np.arange(w)
    for i, c in enumerate(cs):
        c = max(int(c), t0 + w // 2)   # fenêtres entièrement après l'attaque (sinon : note précédente)
        o0 = c - w // 2 + lat
        if o0 < 0 or o0 + w >= len(xout):
            deltas[i], rs[i] = prev, 0.0
            continue
        O = xout[o0 : o0 + w]
        base = int(round(prev))
        dl = np.arange(base - K, base + K + 1)
        idx = (c - w // 2 - dl)[:, None] + ar[None, :]
        idx = np.clip(idx, 0, len(xin) - 1)
        I = xin[idx]
        num = I @ O
        den = np.sqrt(np.sum(I * I, axis=1) * np.dot(O, O)) + 1e-20
        ncc = num / den
        k = int(np.argmax(ncc))
        d = float(dl[k])
        if 0 < k < len(ncc) - 1:
            a, b, cc = ncc[k - 1], ncc[k], ncc[k + 1]
            den2 = a - 2 * b + cc
            if abs(den2) > 1e-12:
                d += float(np.clip(0.5 * (a - cc) / den2, -0.5, 0.5))
        # dépliage modulo la période ; une trame peu corrélée (bruit du médiator, sortie très atténuée)
        # ne déplace pas la référence, sinon le suivi dérive de période en période
        if abs(d - prev) > T / 2:
            d -= round((d - prev) / T) * T
        deltas[i], rs[i] = d, ncc[k]
        if ncc[k] >= 0.7:
            prev = d
    # Le retard estimé sur 3 ms « ondule » à la période de la note (la forme d'onde d'une corde n'est pas
    # exactement retardée d'un bloc : partiels légèrement inharmoniques, têtes du shifter) : ±30 c mesurés
    # sur un Mi2. La pente est donc prise par régression linéaire sur max(4 ms, 1 période), fenêtre décalée
    # (et non tronquée) aux bords de la note pour garder sa longueur. Étalonnage (sortie idéale qui bascule
    # à un instant connu) : voir calibrate() et tests/REPORT.md.
    span = max(int(round(0.004 / step_s)), int(round(T / step)))
    cents = np.full(len(cs), np.nan)
    N = len(cs)
    for i in range(N):
        a = i - span // 2
        a = max(0, min(a, N - span))
        b = min(N, a + span)
        if b - a >= 3:
            x = cs[a:b].astype(float)
            sl = np.polyfit(x - x.mean(), deltas[a:b], 1)[0]
            cents[i] = 1200 * np.log2(max(1e-6, 1.0 - sl))
    return cs, cents, rs


def rms_track(x, centers, half, lo, hi):
    cs = np.concatenate([[0.0], np.cumsum(x * x)])
    a = np.clip(centers - half, lo, hi - 1)
    b = np.clip(centers + half, lo + 1, hi)
    b = np.maximum(b, a + 1)
    return np.sqrt((cs[b] - cs[a]) / (b - a))


_hp_cache = {}


def hf_db_slices(x, fs, start, end, slice_s=0.010):
    if fs not in _hp_cache:
        _hp_cache[fs] = butter(8, 8000.0, "highpass", fs=fs, output="sos")
    sos = _hp_cache[fs]
    seg = sosfilt(sos, x[max(0, start - 2048) : end])[min(start, 2048):]
    n = int(slice_s * fs)
    m = len(seg) // n
    if m == 0:
        return np.array([])
    e = np.mean(seg[: m * n].reshape(m, n) ** 2, axis=1)
    return 10 * np.log10(e + 1e-14)


def analyse_note(xin, xout, fs, lat, note, aref=440.0):
    t0, t1, midi, legato, exp_c = note["t0"], note["tEnd"], note["midi"], note["legato"], note["expected"]
    T = fs / midi_hz(midi, aref)
    W = int(max(2 * T, 0.003 * fs))
    end = min(t1, len(xin) - 1, len(xout) - lat - 1)
    if end - t0 < 0.02 * fs:
        return None
    # grille : 0,25 ms pendant 100 ms, puis 2 ms
    fine = np.arange(t0, min(end, t0 + int(0.1 * fs)), max(1, int(0.00025 * fs)))
    coarse = np.arange(t0 + int(0.1 * fs), end - int(0.005 * fs), int(0.002 * fs))
    centers = np.concatenate([fine, coarse]).astype(np.int64)
    dt = np.diff(np.concatenate([centers, [end]])) / fs * 1000.0  # ms représentées par chaque trame
    # entrée : ±160 c autour de la note ; sortie : ±250 c autour de la note décalée attendue
    tlo_i, thi_i = int(T * 2 ** (-160 / 1200)), int(np.ceil(T * 2 ** (160 / 1200))) + 1
    To = T * 2 ** (-exp_c / 1200)
    tlo_o, thi_o = int(To * 2 ** (-250 / 1200)), int(np.ceil(To * 2 ** (250 / 1200))) + 1
    tau_i, r_i = nccf_track(xin, centers, W, tlo_i, thi_i, t0, end)
    tau_o, r_o = nccf_track(xout, centers + lat, W, tlo_o, thi_o, t0 + lat, end + lat)
    dev = 1200 * np.log2(tau_i / tau_o)
    lvl = rms_track(xout, centers + lat, int(max(T, 0.001 * fs) / 2), t0 + lat, end + lat)
    peak = lvl.max() if len(lvl) else 0.0
    audible = lvl >= peak * 10 ** (-12 / 20)
    voiced_in = r_i >= 0.7
    bad = voiced_in & audible & ((r_o < 0.6) | (np.abs(dev - exp_c) > 15))
    # 100 premières ms : rapport de hauteur local (résolution ~3 ms) plutôt que la période (1-2 périodes)
    early_end = min(end - int(0.005 * fs), t0 + int(0.1 * fs))
    rc, rcents, rr = rate_track(xin, xout, lat, t0, early_end, T, fs)
    rlvl = rms_track(xout, rc + lat, int(max(T, 0.001 * fs) / 2), t0 + lat, end + lat)
    raud = rlvl >= peak * 10 ** (-12 / 20)
    rbad = raud & ((rr < 0.5) | ~np.isfinite(rcents) | (np.abs(rcents - exp_c) > 15))
    rdt = np.diff(np.concatenate([rc, [early_end]])) / fs * 1000.0
    late = centers >= early_end
    glide = float(np.sum(rdt[rbad]) + np.sum(dt[bad & late]))
    tms = (centers - t0) / fs * 1000.0
    stable = voiced_in & (tms >= 40) & (centers <= end - int(0.02 * fs)) & (r_o >= 0.6)
    stable_err = float(np.median(np.abs(dev[stable] - exp_c))) if stable.any() else float("nan")
    after = voiced_in & (tms >= 30) & (centers <= end - int(0.02 * fs))
    false_dec = False
    if after.any():
        med = np.median(dev[after & (r_o >= 0.6)]) if (after & (r_o >= 0.6)).any() else np.nan
        if not np.isfinite(med) or abs(med - exp_c) > 15:
            false_dec = True
        run, worst = 0.0, 0.0
        for k in np.where(after)[0]:
            if bad[k]:
                run += dt[k]
                worst = max(worst, run)
            else:
                run = 0.0
        if worst > 10.0:
            false_dec = True
    # clics : énergie > 8 kHz, sortie (alignée) vs entrée
    hi_in = hf_db_slices(xin, fs, t0, end)
    hi_out = hf_db_slices(xout, fs, t0 + lat, end + lat)
    m = min(len(hi_in), len(hi_out))
    if m:
        floor = -90.0
        d = np.maximum(hi_out[:m], floor) - np.maximum(hi_in[:m], floor)
        hf = float(np.max(d))
    else:
        hf = float("nan")
    return {
        "note": note_name(midi), "midi": midi, "t0_s": t0 / fs, "legato": bool(legato), "expected": exp_c,
        "flags": note.get("flags", 0), "glide_ms": glide, "stable_err_c": stable_err, "false": bool(false_dec),
        "hf_db": hf,
    }


def read_notes(path):
    out = []
    for line in open(path):
        if line.startswith("#") or not line.strip():
            continue
        p = line.split()
        out.append({"t0": int(p[0]), "tEnd": int(p[1]), "midi": int(p[2]), "legato": int(p[3]),
                    "expected": float(p[4]), "flags": int(p[5]) if len(p) > 5 else 0})
    return out


def read_events(path):
    ev = []
    if not os.path.exists(path):
        return ev
    for line in open(path):
        if line.startswith("#") or not line.strip():
            continue
        p = line.split()
        ev.append((int(p[0]), p[1], int(p[2]), float(p[3]), float(p[4])))
    return ev


def read_meta(path):
    m = {}
    for line in open(path):
        if "=" in line:
            k, v = line.strip().split("=", 1)
            m[k] = v
    return m


def decision_time(note, events, fs, next_t0):
    """Premier engagement d'une note par le moteur après l'attaque (ms), d'après son journal."""
    t0 = note["t0"]
    lo, hi = t0 - int(0.002 * fs), min(note["tEnd"], next_t0)
    for s, typ, n, c, v in events:
        if lo <= s < hi and (typ.startswith("decide") or typ == "legato"):
            return (s - t0) / fs * 1000.0, typ
    return float("nan"), ""


def run_dir(d, quiet=False):
    meta = read_meta(os.path.join(d, "meta.txt"))
    fs, xin = load_wav(os.path.join(d, "in.wav"))
    _, xout = load_wav(os.path.join(d, "out.wav"))
    lat = int(meta.get("latency", 0))
    notes = read_notes(os.path.join(d, "notes.txt"))
    events = read_events(os.path.join(d, "events.txt"))
    res = []
    for k, n in enumerate(notes):
        r = analyse_note(xin, xout, fs, lat, n)
        if r is None:
            continue
        nxt = notes[k + 1]["t0"] if k + 1 < len(notes) else len(xin)
        r["decision_ms"], r["decision_kind"] = decision_time(n, events, fs, nxt) if not (n["flags"] & 1) else (float("nan"), "")
        res.append(r)
    # clics globaux (toute la durée)
    hi_in = hf_db_slices(xin, fs, 0, len(xin) - lat - 1)
    hi_out = hf_db_slices(xout, fs, lat, len(xout) - 1)
    m = min(len(hi_in), len(hi_out))
    hf_global = float(np.max(np.maximum(hi_out[:m], -90) - np.maximum(hi_in[:m], -90))) if m else float("nan")
    out = {"meta": meta, "notes": res, "hf_global_db": hf_global}
    json.dump(out, open(os.path.join(d, "results.json"), "w"), indent=1)
    if not quiet:
        print(f"{d} : latence {lat}, CPU {float(meta.get('cpu_percent', 0)):.2f} %, clics max {hf_global:+.1f} dB")
        print(f"{'note':>6} {'att.':>5} {'décision':>9} {'gliss.':>7} {'err.':>6} {'faux':>5} {'HF':>6}")
        for r in res:
            print(f"{r['note']:>6} {r['expected']:5.0f} {r['decision_ms']:8.1f}  {r['glide_ms']:6.1f} {r['stable_err_c']:6.1f}"
                  f" {'OUI' if r['false'] else '':>5} {r['hf_db']:+6.1f}  {'legato' if r['legato'] else ''}")
    return out


def calibrate(src, outroot, switches_ms=(0, 5, 10)):
    """Étalonnage de la mesure : sortie idéale (entrée rééchantillonnée au rapport attendu à partir de
    t0 + ts, sèche avant) ; le glissement vrai vaut ts (pas d'attaque douce, niveau = entrée)."""
    from scipy.io import wavfile
    import shutil
    fs, x = load_wav(os.path.join(src, "in.wav"))
    notes = read_notes(os.path.join(src, "notes.txt"))
    table = {}
    for ts_ms in switches_ms:
        y = x.copy()
        for n in notes:
            if n["expected"] == 0 or n["legato"]:
                continue
            t0, t1 = n["t0"], n["tEnd"]
            r = 2 ** (n["expected"] / 1200)
            ts = t0 + int(ts_ms * fs / 1000)
            idx = np.arange(ts, t1)
            y[ts:t1] = np.interp(ts + (idx - ts) * r, np.arange(len(x)), x)
        d = os.path.join(outroot, f"calib_{ts_ms}ms")
        os.makedirs(d, exist_ok=True)
        wavfile.write(os.path.join(d, "in.wav"), fs, x.astype(np.float32))
        wavfile.write(os.path.join(d, "out.wav"), fs, y.astype(np.float32))
        shutil.copy(os.path.join(src, "notes.txt"), d)
        open(os.path.join(d, "meta.txt"), "w").write(f"latency=0\nsr={fs}\n")
        open(os.path.join(d, "events.txt"), "w").write("")
        res = run_dir(d, quiet=True)
        for r in res["notes"]:
            if r["expected"] != 0 and not r["legato"]:
                table.setdefault(r["note"], {}).setdefault(ts_ms, []).append(r["glide_ms"])
    return table


# ---------------------------------------------------------------------------------------------
# Détection automatique pour un enregistrement réel : attaques (flux spectral) + note (NCCF large bande)

def detect(path):
    fs, x = load_wav(path)
    hop = int(0.002 * fs)
    nwin = 1 << int(np.ceil(np.log2(0.023 * fs)))
    win = np.hanning(nwin)
    frames = (len(x) - nwin) // hop
    flux = np.zeros(frames)
    prev = None
    for k in range(frames):
        s = np.abs(np.fft.rfft(x[k * hop : k * hop + nwin] * win))
        s = np.log1p(1000 * s)
        if prev is not None:
            flux[k] = np.sum(np.maximum(s - prev, 0))
        prev = s
    med = np.convolve(flux, np.ones(51) / 51, mode="same")
    thr = med * 1.5 + np.percentile(flux, 60)
    onsets = []
    for k in range(1, frames - 1):
        if flux[k] > thr[k] and flux[k] >= flux[k - 1] and flux[k] > flux[k + 1]:
            t = (k * hop + nwin // 2) / fs
            if not onsets or t - onsets[-1] > 0.05:
                onsets.append(t)
    lines = ["# instant (s)  note MIDI  [legato]   - détecté automatiquement, à vérifier et corriger",
             "# une ligne par note ; 'legato' pour un changement de note sans attaque ; note 0 = ignorer"]
    for i, t in enumerate(onsets):
        a = int((t + 0.04) * fs)
        b = int(min(len(x) - 1, (onsets[i + 1] if i + 1 < len(onsets) else t + 0.5) * fs))
        b = min(b, a + int(0.2 * fs))
        if b - a < int(0.03 * fs):
            continue
        tlo, thi = int(fs / 1400), int(fs / 60)
        tau, r = nccf_track(x, np.array([(a + b) // 2]), min(b - a - thi - 4, int(0.04 * fs)) if b - a > thi + 64 else 64, tlo, thi, a, b)
        # premier pic proche du maximum (évite les erreurs d'octave vers le grave)
        midi = int(round(69 + 12 * np.log2(fs / tau[0] / 440))) if r[0] > 0.5 else 0
        lines.append(f"{t:.4f} {midi}   # {note_name(midi) if midi else '?'}  r={r[0]:.2f}")
    outp = path.rsplit(".", 1)[0] + ".notes.txt"
    open(outp, "w").write("\n".join(lines) + "\n")
    print(f"{len(lines) - 2} notes -> {outp}")


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "run":
        for d in sys.argv[2:]:
            run_dir(d)
    elif len(sys.argv) >= 3 and sys.argv[1] == "detect":
        detect(sys.argv[2])
    else:
        print(__doc__)
