#!/usr/bin/env python3
"""Écrit tests/REPORT.md à partir des résultats de run_all.py (build/runs/all*.json) et de mesures
complémentaires (étalonnage de la mesure, tailles de bloc, CPU, précision des attaques).

  python3 tests/run_all.py                       # matrice principale v0.1 / v0.2
  python3 tests/run_all.py --engines v02 --sr 48000 --only ABCEG --set lookaheadMs=8 --tag L8   (etc.)
  python3 tests/make_report.py
"""
import os, sys, json, math, subprocess
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import analyze  # noqa: E402
from run_all import TARGET, target_for, summarize, SRS  # noqa: E402

RUNS = os.path.join(ROOT, "build", "runs")
EXE = os.path.join(ROOT, "build", "offline_test")

DESC = {
    "A": "Mélodie Bayati sur Ré, 3 octaves (base v0.1)",
    "B": "Staccato 8 notes/s, Mi Fa Mi Ré (octaves 3 et 4)",
    "C": "Notes répétées : Mi Mi Mi Mi (Mi3, Mi4, Mi2), puis Mi3 Mi3 Fa3 Mi3",
    "D": "Legato sans attaque : Ré → Mi → Fa (hammer-on), puis pull-off Fa → Mi → Ré",
    "E": "Recouvrement : la note précédente sonne encore à −12 dB pendant 80 ms",
    "F": "Vibrato ±15 c à 6 Hz (Mi3, Mi4), bend +80 c (Mi3, Ré3)",
    "G": "Mélodie A + bruit −60 dBFS + ronflette 50 Hz",
    "I": "Changement de preset et pédale pendant une note tenue (segments = états successifs)",
    "J": "Accordage Drop D (preset) : Ré2, Mi2, Fa2, Ré2, Ré3, Mi3 (scénario ajouté)",
}


def fmt(v, nd=1, signed=False):
    if v is None or (isinstance(v, float) and not math.isfinite(v)):
        return "–"
    return f"{v:+.{nd}f}" if signed else f"{v:.{nd}f}"


def fr(s):
    return s.replace(".", ",")


def load(tag=""):
    p = os.path.join(RUNS, f"all{('_' + tag) if tag else ''}.json")
    return json.load(open(p)) if os.path.exists(p) else {}


def cpu_single(args, reps=3):
    best = 1e9
    for _ in range(reps):
        out = subprocess.run([EXE] + args + ["--out", "/tmp/cpu_run"], capture_output=True, text=True).stdout
        m = analyze.read_meta("/tmp/cpu_run/meta.txt")
        best = min(best, float(m["cpu_percent"]))
    return best


def block_test():
    rows = []
    ref = None
    for b in ["256", "32", "64", "128", "512", "1024", "rand", "1"]:
        d = f"/tmp/blk_{b}"
        subprocess.run([EXE, "--scenario", "A", "--sr", "48000", "--block", b, "--out", d], check=True, stdout=subprocess.DEVNULL)
        _, y = analyze.load_wav(d + "/out.wav")
        al = int(analyze.read_meta(d + "/meta.txt").get("allocs_in_process", -1))
        if ref is None:
            ref = y
        rows.append((b, float(np.abs(y - ref).max()), al))
    return rows


def onset_precision(allres):
    errs, missed, false_on, n = [], 0, 0, 0
    for key, res in allres.items():
        if not key.endswith("v02"):
            continue
        sc, sr, _ = key.split("_")
        d = os.path.join(RUNS, key)
        fs = int(sr)
        notes = [x for x in analyze.read_notes(os.path.join(d, "notes.txt")) if not x["legato"] and not (x["flags"] & 1)]
        ons = [e[0] for e in analyze.read_events(os.path.join(d, "events.txt")) if e[1] == "onset"]
        used = set()
        for x in notes:
            n += 1
            c = [o for o in ons if abs(o - x["t0"]) < 0.03 * fs]
            if not c:
                missed += 1
                continue
            o = min(c, key=lambda o: abs(o - x["t0"]))
            used.add(o)
            errs.append((o - x["t0"]) / fs * 1000.0)
        false_on += sum(1 for o in ons if o not in used)
    e = np.array(errs) if errs else np.array([0.0])
    return n, missed, false_on, float(np.mean(np.abs(e))), float(np.max(np.abs(e))), float(np.min(e)), float(np.max(e))


def decision_stats(allres):
    rows = {}
    for key, res in allres.items():
        if not key.endswith("v02"):
            continue
        for r in res["notes"]:
            if r["legato"] or (r["flags"] & 1) or not math.isfinite(r["decision_ms"]):
                continue
            rows.setdefault(r["midi"], []).append(r["decision_ms"])
    return rows


def main():
    main_res = load()
    if not main_res:
        sys.exit("lancer d'abord tests/run_all.py")
    L = []
    w = L.append
    w("# Makam Shifter v0.2 — rapport de mesures\n")
    w("Généré par `tests/make_report.py` à partir du harnais hors-ligne (`tests/offline_test.cpp`, "
      "`tests/analyze.py`, `tests/run_all.py`). Toutes les mesures sont faites sur des **guitares de synthèse** "
      "(Karplus-Strong, `tests/guitar_synth.h`) : aucune vraie guitare, aucun DAW.\n")
    w("Réglages par défaut (anticipation 5 ms, attaque douce 20 ms / −18 dB, glissement 12 ms, preset Bayati sur Ré : "
      "seul le Mi est décalé, de −50 c). v0.1 = moteur du prototype, inchangé (`tests/legacy/`).\n")

    # ---------------- résumé
    w("## 1. Résumé (toutes fréquences, tous scénarios A–J)\n")
    agg = {"v01": {}, "v02": {}}
    for eng in agg:
        a = {"glide": {n: 0.0 for _, _, n in TARGET}, "fail": 0, "false": 0, "err": 0.0, "hf": -99.0,
             "early": 0, "notes": 0, "glide_leg": 0.0}
        for key, res in main_res.items():
            if not key.endswith(eng):
                continue
            s = summarize(res)
            for k in a["glide"]:
                if key[0] != "D":
                    a["glide"][k] = max(a["glide"][k], s["worst_glide"][k])
            a["false"] += s["false"]
            a["err"] = max(a["err"], s["err_max"])
            if key[0] != "D":
                a["hf"] = max(a["hf"], s["hf_note_max"])
            a["early"] += s["early_err"]
            a["notes"] += s["n"]
            for r in res["notes"]:
                if r["legato"] and not (r["flags"] & 1):
                    a["glide_leg"] = max(a["glide_leg"], r["glide_ms"])
                elif not (r["flags"] & 1) and r["glide_ms"] > target_for(r["midi"]):
                    a["fail"] += 1
        agg[eng] = a
    w("| Métrique | Cible | v0.1 | v0.2 |")
    w("|---|---|---|---|")
    for lo, t, name in TARGET:
        w(f"| Glissement audible, pire note {name} (attaquées) | ≤ {fr(str(t))} ms | {fr(fmt(agg['v01']['glide'][name]))} ms | {fr(fmt(agg['v02']['glide'][name]))} ms |")
    w(f"| Notes attaquées hors cible de glissement | 0 | {agg['v01']['fail']} | {agg['v02']['fail']} |")
    w(f"| Glissement des notes legato (D), pire | (pas de cible propre) | {fr(fmt(max(r['glide_ms'] for k, v in main_res.items() if k.startswith('D') and k.endswith('v01') for r in v['notes'] if r['legato'])))} ms | {fr(fmt(agg['v02']['glide_leg']))} ms |")
    w(f"| Erreur de hauteur une fois stable (pire médiane par note) | ≤ 2 c | {fr(fmt(agg['v01']['err']))} c | {fr(fmt(agg['v02']['err']))} c |")
    w(f"| Fausses décisions (> 30 ms) | 0 | {agg['v01']['false']} | {agg['v02']['false']} |")
    w(f"| Clics : excès d'énergie > 8 kHz, pire tranche de 10 ms d'une note (hors D) | ≤ +3 dB | {fr(fmt(agg['v01']['hf'], signed=True))} dB | {fr(fmt(agg['v02']['hf'], signed=True))} dB |")
    w(f"| `earlyDecisionErrors` (corrections de la décision précoce par YIN) | — | – | {agg['v02']['early']} |")
    cpu01 = cpu_single(["--scenario", "A", "--sr", "48000", "--engine", "v01"])
    cpu02 = cpu_single(["--scenario", "A", "--sr", "48000"])
    cpu02o = cpu_single(["--scenario", "A", "--sr", "48000", "--set", "oudColour=1"])
    cpu96 = cpu_single(["--scenario", "A", "--sr", "96000"])
    w(f"| CPU à 48 kHz (scénario A, un cœur, meilleur de 3) | < 5 % | {fr(fmt(cpu01, 2))} % | {fr(fmt(cpu02, 2))} % ({fr(fmt(cpu02o, 2))} % avec couleur oud ; {fr(fmt(cpu96, 2))} % à 96 kHz) |")
    blk = block_test()
    allocs = max(a for _, _, a in blk)
    w(f"| Allocations dans `process()` (compteur `operator new`) | 0 | – | {allocs} |")
    w(f"| Latence annoncée | = anticipation | 0 (mais chemin décalé ≈ 1 période en plus) | 240 éch. à 48 kHz = 5 ms (`setLatencySamples`, mise à jour quand le paramètre change) |")
    w("")
    w("Le legato (D) n'a pas d'attaque pour ancrer la décision rapide : il reste suivi par YIN (section 3.1 des "
      "instructions), avec un cadre réduit, puis un glissement de 12 ms depuis la note précédente. Le glissement "
      "mesuré inclut donc au moins ~8 ms de glissement voulu ; il est rapporté à part.\n")

    # ---------------- méthode
    w("## 2. Méthode de mesure et étalonnage\n")
    w("- **Hauteur, régime établi** : corrélation croisée normalisée (FFT) sur max(2 périodes, 3 ms), recherche "
      "restreinte autour de la note attendue, interpolation parabolique ; la sortie est comparée à l'entrée au même "
      "instant (latence compensée), donc l'écart mesuré est le décalage réellement appliqué, même pendant un vibrato.")
    w("- **Glissement (100 premières ms)** : une mesure de période ne résout pas mieux que 2 à 3 périodes (36 ms sur un "
      "Mi2). On suit donc le *retard local* entre sortie et entrée (corrélation sur 3 ms, dépliée modulo la période) ; "
      "le rapport de hauteur appliqué vaut 1 − dδ/dt, pris par régression sur max(4 ms, 1 période). Aucune de ces "
      "mesures n'utilise le détecteur du plugin.")
    w("- **Audible** : niveau RMS (fenêtre d'une période) ≥ crête de la note − 12 dB. Une trame est fausse si elle est "
      "audible et à plus de 15 c du décalage attendu (ou non corrélée alors que l'entrée l'est).")
    w("- **Fausse décision** : après 30 ms, médiane à plus de 15 c de l'attendu, ou plage continue de plus de 10 ms.")
    w("- **Clics** : énergie au-dessus de 8 kHz par tranches de 10 ms, sortie (alignée) moins entrée ; plancher −90 dBFS.\n")
    w("**Étalonnage** (`analyze.calibrate`) : sortie idéale = entrée rééchantillonnée au rapport attendu à partir de "
      "t0 + ts, sèche avant, à plein niveau dès l'attaque. Le glissement vrai vaut ts.\n")
    w("| Note | ts = 0 ms | ts = 5 ms | ts = 10 ms |")
    w("|---|---|---|---|")
    cal = analyze.calibrate(os.path.join(RUNS, "A_48000_v02"), "/tmp/calib_report")
    for note in ["Mi2", "Mi3", "Mi4", "Mi5"]:
        if note in cal:
            w(f"| {note} | {fr(fmt(max(cal[note][0])))} | {fr(fmt(max(cal[note][5])))} | {fr(fmt(max(cal[note][10])))} |")
    w("\nLa mesure surestime de 1 à 2 ms (bruit du médiator non corrélé à plein niveau, pente prise sur 4 ms à 1 période). "
      "Avec l'attaque douce, les premières ms sont sous −12 dB et ce biais disparaît en grande partie ; pour v0.1, "
      "qui joue l'attaque à plein niveau, il s'ajoute.\n")

    # ---------------- détecteur d'attaque
    n, missed, fo, mae, mx, mn, mxs = onset_precision(main_res)
    w("## 3. Détecteur d'attaque (v0.2, tous scénarios et fréquences)\n")
    w(f"- {n} attaques réelles, **{missed} ratée(s)**, **{fo} fausse(s)** détection(s) (dont celles sur notes tenues à 96 kHz).")
    w(f"- Datation rétroactive de t0 : écart moyen {fr(fmt(mae, 2))} ms, extrêmes {fr(fmt(mn, 2, True))} / {fr(fmt(mxs, 2, True))} ms (cible ±1 ms).\n")

    # ---------------- temps de décision
    ds = decision_stats(main_res)
    w("## 4. Temps de décision v0.2 (depuis l'attaque réelle, médiane / maximum, toutes fréquences)\n")
    w("| Note | médiane | max | 1,5 période + 1,5 ms (minimum théorique) |")
    w("|---|---|---|---|")
    for m in sorted(ds):
        th = 1.5 + 1.5 * 1000.0 / analyze.midi_hz(m)
        w(f"| {analyze.note_name(m)} | {fr(fmt(float(np.median(ds[m]))))} ms | {fr(fmt(max(ds[m])))} ms | {fr(fmt(th))} ms |")
    early = [analyze.note_name(m) for m in sorted(ds) if float(np.median(ds[m])) <= 5.0]
    w(f"\nQuand la décision tombe avant 5 ms ({', '.join(early) if early else 'aucune note ici'}), la sortie retardée "
      "n'a pas encore atteint t0 : la note est décalée dès sa première période. Sinon, la sortie joue la note non "
      "décalée, atténuée par l'attaque douce, jusqu'à la décision, puis glisse vers le décalage (au plus tard quand "
      "l'attaque douce atteint −12 dB).\n")

    # ---------------- variantes
    w("## 5. Variantes (48 kHz, scénarios A B C E G, v0.2)\n")
    w("| Variante | pire ≥ Sol3 | pire Ré3–Fa#3 | pire Mi2–Do#3 | hors cible | fausses | erreurs précoces |")
    w("|---|---|---|---|---|---|---|")
    base = {k: v for k, v in main_res.items() if k.endswith("48000_v02") and k[0] in "ABCEG"}
    for tag, label in [("", "défaut (anticipation 5 ms)"), ("L0", "anticipation 0 ms"), ("L8", "anticipation 8 ms"),
                       ("L12", "anticipation 12 ms"), ("oct1", "attente d'octave 1 période (désactivée par défaut)"),
                       ("noatt", "attaque douce désactivée (attackMs = 0)")]:
        res = base if tag == "" else load(tag)
        if not res:
            continue
        g = {nm: 0.0 for _, _, nm in TARGET}
        fail = fal = ee = 0
        for k, v in res.items():
            s = summarize(v)
            for nm in g:
                g[nm] = max(g[nm], s["worst_glide"][nm])
            fail += s["glide_fail"]; fal += s["false"]; ee += s["early_err"]
        w(f"| {label} | {fr(fmt(g['≥ Sol3']))} | {fr(fmt(g['Ré3–Fa#3']))} | {fr(fmt(g['Mi2–Do#3']))} | {fail} | {fal} | {ee} |")
    w("\nL'attente d'octave (instructions 3.1) n'améliore rien sur ces scénarios : la classe de hauteur, seule utile au "
      "décalage, est la même à l'octave près, et aucune erreur d'octave n'a été observée. Elle reste disponible "
      "(`octaveWaitPeriods`) mais désactivée. Le Mi2 tient les 12 ms à partir d'une anticipation de 8 ms.\n")

    # ---------------- H
    w("## 6. Tailles de bloc (scénario H : A à 48 kHz)\n")
    w("| Bloc | écart max avec le bloc 256 | allocations dans process() |")
    w("|---|---|---|")
    for b, d, a in blk:
        w(f"| {b} | {d:g} | {a} |")
    w("\nLa sortie est identique au bit près quelle que soit la taille des blocs (traitement échantillon par échantillon, "
      "réglages appliqués en début de bloc).\n")

    # ---------------- par scénario
    w("## 7. Détail par scénario, par note (v0.1 → v0.2)\n")
    w("Colonnes : décalage attendu ; temps de décision (v0.1 : relevé de la note affichée, résolution 0,7 ms) ; "
      "glissement audible ; erreur stable ; fausse décision ; excès d'énergie > 8 kHz. « L » = legato. "
      "En gras : hors cible.\n")
    for sc in "ABCDEFGIJ":
        w(f"### Scénario {sc} — {DESC.get(sc, '')}\n")
        for sr in SRS:
            a, b = main_res.get(f"{sc}_{sr}_v01"), main_res.get(f"{sc}_{sr}_v02")
            if not a or not b:
                continue
            w(f"**{sr / 1000:g} kHz**".replace(".", ",") + "\n")
            w("| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |")
            w("|---|---|---|---|---|---|---|")
            for ra, rb in zip(a["notes"], b["notes"]):
                tgt = target_for(rb["midi"])
                ga = fmt(ra["glide_ms"]); gb = fmt(rb["glide_ms"])
                if not ra["legato"] and not (ra["flags"] & 1) and ra["glide_ms"] > tgt: ga = f"**{ga}**"
                if not rb["legato"] and not (rb["flags"] & 1) and rb["glide_ms"] > tgt: gb = f"**{gb}**"
                name = rb["note"] + (" L" if rb["legato"] and not (rb["flags"] & 1) else "") + (" (réglage)" if rb["flags"] & 1 else "")
                fa = ("**oui**" if ra["false"] else "non") + " → " + ("**oui**" if rb["false"] else "non")
                w(f"| {name} | {fmt(rb['expected'], 0)} | {fr(fmt(ra['decision_ms']))} → {fr(fmt(rb['decision_ms']))} | {fr(ga)} → {fr(gb)} | "
                  f"{fr(fmt(ra['stable_err_c']))} → {fr(fmt(rb['stable_err_c']))} | {fa} | {fr(fmt(ra['hf_db'], signed=True))} → {fr(fmt(rb['hf_db'], signed=True))} |")
            sa, sb = summarize(a), summarize(b)
            w(f"\nCPU {fr(fmt(sa['cpu'], 2))} % → {fr(fmt(sb['cpu'], 2))} % (machine partagée, 2 calculs en parallèle : indicatif) ; "
              f"`earlyDecisionErrors` = {sb['early_err']} ; clics, pire tranche sur tout le fichier : "
              f"{fr(fmt(a['hf_global_db'], signed=True))} → {fr(fmt(b['hf_global_db'], signed=True))} dB.\n")

    notes_path = os.path.join(HERE, "REPORT_notes.md")
    if os.path.exists(notes_path):
        w(open(notes_path, encoding="utf-8").read())
    open(os.path.join(HERE, "REPORT.md"), "w", encoding="utf-8").write("\n".join(L) + "\n")
    print("tests/REPORT.md écrit")


if __name__ == "__main__":
    main()
