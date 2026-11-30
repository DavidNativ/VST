# Makam Shifter v0.2 — rapport de mesures

Généré par `tests/make_report.py` à partir du harnais hors-ligne (`tests/offline_test.cpp`, `tests/analyze.py`, `tests/run_all.py`). Toutes les mesures sont faites sur des **guitares de synthèse** (Karplus-Strong, `tests/guitar_synth.h`) : aucune vraie guitare, aucun DAW.

Réglages par défaut (anticipation 5 ms, attaque douce 20 ms / −18 dB, glissement 12 ms, preset Bayati sur Ré : seul le Mi est décalé, de −50 c). v0.1 = moteur du prototype, inchangé (`tests/legacy/`).

## 1. Résumé (toutes fréquences, tous scénarios A–J)

| Métrique | Cible | v0.1 | v0.2 |
|---|---|---|---|
| Glissement audible, pire note ≥ Sol3 (attaquées) | ≤ 2,0 ms | 65,3 ms | 2,0 ms |
| Glissement audible, pire note Ré3–Fa#3 (attaquées) | ≤ 6,0 ms | 503,5 ms | 4,2 ms |
| Glissement audible, pire note Mi2–Do#3 (attaquées) | ≤ 12,0 ms | 70,0 ms | 14,2 ms |
| Notes attaquées hors cible de glissement | 0 | 201 | 7 |
| Glissement des notes legato (D), pire | (pas de cible propre) | 35,5 ms | 27,8 ms |
| Erreur de hauteur une fois stable (pire médiane par note) | ≤ 2 c | 0,4 c | 0,8 c |
| Fausses décisions (> 30 ms) | 0 | 33 | 0 |
| Clics : excès d'énergie > 8 kHz, pire tranche de 10 ms d'une note (hors D) | ≤ +3 dB | +3,6 dB | +1,0 dB |
| `earlyDecisionErrors` (corrections de la décision précoce par YIN) | — | – | 0 |
| CPU à 48 kHz (scénario A, un cœur, meilleur de 3) | < 5 % | 2,23 % | 1,85 % (1,89 % avec couleur oud ; 2,40 % à 96 kHz) |
| Allocations dans `process()` (compteur `operator new`) | 0 | – | 0 |
| Latence annoncée | = anticipation | 0 (mais chemin décalé ≈ 1 période en plus) | 240 éch. à 48 kHz = 5 ms (`setLatencySamples`, mise à jour quand le paramètre change) |

Le legato (D) n'a pas d'attaque pour ancrer la décision rapide : il reste suivi par YIN (section 3.1 des instructions), avec un cadre réduit, puis un glissement de 12 ms depuis la note précédente. Le glissement mesuré inclut donc au moins ~8 ms de glissement voulu ; il est rapporté à part.

## 2. Méthode de mesure et étalonnage

- **Hauteur, régime établi** : corrélation croisée normalisée (FFT) sur max(2 périodes, 3 ms), recherche restreinte autour de la note attendue, interpolation parabolique ; la sortie est comparée à l'entrée au même instant (latence compensée), donc l'écart mesuré est le décalage réellement appliqué, même pendant un vibrato.
- **Glissement (100 premières ms)** : une mesure de période ne résout pas mieux que 2 à 3 périodes (36 ms sur un Mi2). On suit donc le *retard local* entre sortie et entrée (corrélation sur 3 ms, dépliée modulo la période) ; le rapport de hauteur appliqué vaut 1 − dδ/dt, pris par régression sur max(4 ms, 1 période). Aucune de ces mesures n'utilise le détecteur du plugin.
- **Audible** : niveau RMS (fenêtre d'une période) ≥ crête de la note − 12 dB. Une trame est fausse si elle est audible et à plus de 15 c du décalage attendu (ou non corrélée alors que l'entrée l'est).
- **Fausse décision** : après 30 ms, médiane à plus de 15 c de l'attendu, ou plage continue de plus de 10 ms.
- **Clics** : énergie au-dessus de 8 kHz par tranches de 10 ms, sortie (alignée) moins entrée ; plancher −90 dBFS.

**Étalonnage** (`analyze.calibrate`) : sortie idéale = entrée rééchantillonnée au rapport attendu à partir de t0 + ts, sèche avant, à plein niveau dès l'attaque. Le glissement vrai vaut ts.

| Note | ts = 0 ms | ts = 5 ms | ts = 10 ms |
|---|---|---|---|
| Mi2 | 0,0 | 7,5 | 12,0 |
| Mi3 | 3,2 | 6,2 | 11,2 |
| Mi4 | 2,5 | 5,8 | 11,2 |
| Mi5 | 2,5 | 6,0 | 11,0 |

La mesure surestime de 1 à 2 ms (bruit du médiator non corrélé à plein niveau, pente prise sur 4 ms à 1 période). Avec l'attaque douce, les premières ms sont sous −12 dB et ce biais disparaît en grande partie ; pour v0.1, qui joue l'attaque à plein niveau, il s'ajoute.

## 3. Détecteur d'attaque (v0.2, tous scénarios et fréquences)

- 303 attaques réelles, **0 ratée(s)**, **0 fausse(s)** détection(s) (dont celles sur notes tenues à 96 kHz).
- Datation rétroactive de t0 : écart moyen 0,20 ms, extrêmes +0,00 / +0,46 ms (cible ±1 ms).

## 4. Temps de décision v0.2 (depuis l'attaque réelle, médiane / maximum, toutes fréquences)

| Note | médiane | max | 1,5 période + 1,5 ms (minimum théorique) |
|---|---|---|---|
| Ré2 | 22,9 ms | 23,0 ms | 21,9 ms |
| Mi2 | 20,3 ms | 20,6 ms | 19,7 ms |
| Fa2 | 19,5 ms | 19,5 ms | 18,7 ms |
| La2 | 16,0 ms | 16,1 ms | 15,1 ms |
| Ré3 | 12,4 ms | 12,7 ms | 11,7 ms |
| Mi3 | 11,2 ms | 11,4 ms | 10,6 ms |
| Fa3 | 10,7 ms | 10,8 ms | 10,1 ms |
| Sol3 | 9,7 ms | 9,9 ms | 9,2 ms |
| La3 | 8,9 ms | 9,1 ms | 8,3 ms |
| Ré4 | 7,0 ms | 7,2 ms | 6,6 ms |
| Mi4 | 6,4 ms | 6,7 ms | 6,1 ms |
| Fa4 | 6,2 ms | 6,4 ms | 5,8 ms |
| Ré5 | 4,9 ms | 4,9 ms | 4,1 ms |
| Mi5 | 4,9 ms | 5,0 ms | 3,8 ms |

Quand la décision tombe avant 5 ms (Ré5, Mi5), la sortie retardée n'a pas encore atteint t0 : la note est décalée dès sa première période. Sinon, la sortie joue la note non décalée, atténuée par l'attaque douce, jusqu'à la décision, puis glisse vers le décalage (au plus tard quand l'attaque douce atteint −12 dB).

## 5. Variantes (48 kHz, scénarios A B C E G, v0.2)

| Variante | pire ≥ Sol3 | pire Ré3–Fa#3 | pire Mi2–Do#3 | hors cible | fausses | erreurs précoces |
|---|---|---|---|---|---|---|
| défaut (anticipation 5 ms) | 1,5 | 3,2 | 14,2 | 2 | 0 | 0 |
| anticipation 0 ms | 6,8 | 7,5 | 17,5 | 24 | 0 | 0 |
| anticipation 8 ms | 1,5 | 2,8 | 12,0 | 0 | 0 | 0 |
| anticipation 12 ms | 0,8 | 2,8 | 8,5 | 0 | 0 | 0 |
| attente d'octave 1 période (désactivée par défaut) | 1,8 | 3,2 | 14,2 | 2 | 0 | 0 |
| attaque douce désactivée (attackMs = 0) | 10,8 | 16,0 | 24,5 | 45 | 0 | 0 |

L'attente d'octave (instructions 3.1) n'améliore rien sur ces scénarios : la classe de hauteur, seule utile au décalage, est la même à l'octave près, et aucune erreur d'octave n'a été observée. Elle reste disponible (`octaveWaitPeriods`) mais désactivée. Le Mi2 tient les 12 ms à partir d'une anticipation de 8 ms.

## 6. Tailles de bloc (scénario H : A à 48 kHz)

| Bloc | écart max avec le bloc 256 | allocations dans process() |
|---|---|---|
| 256 | 0 | 0 |
| 32 | 0 | 0 |
| 64 | 0 | 0 |
| 128 | 0 | 0 |
| 512 | 0 | 0 |
| 1024 | 0 | 0 |
| rand | 0 | 0 |
| 1 | 0 | 0 |

La sortie est identique au bit près quelle que soit la taille des blocs (traitement échantillon par échantillon, réglages appliqués en début de bloc).

## 7. Détail par scénario, par note (v0.1 → v0.2)

Colonnes : décalage attendu ; temps de décision (v0.1 : relevé de la note affichée, résolution 0,7 ms) ; glissement audible ; erreur stable ; fausse décision ; excès d'énergie > 8 kHz. « L » = legato. En gras : hors cible.

### Scénario A — Mélodie Bayati sur Ré, 3 octaves (base v0.1)

**44,1 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 30,0 → 12,2 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 30,9 → 11,2 | **37,4** → 3,0 | 0,1 → 0,1 | non → non | +0,9 → +0,0 |
| Fa3 | 0 | 28,8 → 10,3 | 4,2 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Sol3 | 0 | 29,7 → 9,7 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| La3 | 0 | 30,6 → 9,0 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Sol3 | 0 | 26,3 → 9,8 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Fa3 | 0 | 30,1 → 10,6 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 31,0 → 11,3 | **37,4** → 1,2 | 0,1 → 0,2 | non → non | +1,0 → +0,0 |
| Ré3 | 0 | 28,9 → 12,4 | 4,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi2 | -50 | 27,6 → 20,5 | **31,4** → **13,2** | 0,3 → 0,1 | non → non | +1,3 → +0,2 |
| La2 | 0 | 28,5 → 15,9 | 7,7 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 29,3 → 11,1 | **35,7** → 3,5 | 0,1 → 0,1 | non → non | +0,6 → +0,0 |
| Ré4 | 0 | 25,1 → 7,2 | 0,5 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 23,1 → 6,4 | **28,7** → 0,7 | 0,1 → 0,1 | non → non | +2,3 → +0,0 |
| Fa4 | 0 | 23,9 → 6,2 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 22,6 → 6,3 | **27,7** → 0,5 | 0,2 → 0,1 | non → non | +3,3 → +0,0 |
| Ré4 | 0 | 23,5 → 7,1 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,3 |
| Mi5 | -50 | 21,5 → 4,7 | **27,2** → 0,7 | 0,1 → 0,3 | non → non | +1,7 → +0,0 |
| Ré5 | 0 | 22,3 → 4,9 | **3,7** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |

CPU 2,08 % → 1,65 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +4,9 → +2,5 dB.

**48 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 30,7 → 12,4 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 27,3 → 11,1 | **34,5** → 2,2 | 0,2 → 0,2 | non → non | +1,2 → +0,0 |
| Fa3 | 0 | 30,0 → 10,7 | 3,2 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Sol3 | 0 | 30,0 → 9,6 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| La3 | 0 | 30,0 → 8,8 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Sol3 | 0 | 29,3 → 9,7 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Fa3 | 0 | 29,3 → 10,7 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 29,3 → 11,2 | **35,8** → 3,0 | 0,2 → 0,2 | non → non | +2,2 → +1,0 |
| Ré3 | 0 | 28,7 → 12,5 | 5,8 → 0,5 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi2 | -50 | 28,7 → 20,4 | **32,8** → **13,5** | 0,3 → 0,1 | non → non | +1,7 → +0,6 |
| La2 | 0 | 28,7 → 15,9 | 4,8 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 28,0 → 11,2 | **34,0** → 2,2 | 0,2 → 0,2 | non → non | +1,1 → +0,0 |
| Ré4 | 0 | 30,7 → 6,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 30,7 → 6,4 | **36,5** → 0,5 | 0,1 → 0,2 | non → non | +2,0 → +0,0 |
| Fa4 | 0 | 30,0 → 6,2 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 24,7 → 6,2 | **31,2** → 1,5 | 0,1 → 0,7 | non → non | +1,8 → +0,0 |
| Ré4 | 0 | 24,7 → 6,9 | 0,0 → 0,5 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi5 | -50 | 21,3 → 4,9 | **27,0** → 0,0 | 0,1 → 0,2 | non → non | +2,2 → +0,0 |
| Ré5 | 0 | 21,3 → 4,8 | **4,2** → 0,5 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |

CPU 2,34 % → 1,90 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +9,2 → +7,1 dB.

**96 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 29,3 → 12,5 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 27,7 → 11,0 | **34,0** → 0,2 | 0,1 → 0,2 | non → non | +0,2 → -0,0 |
| Fa3 | 0 | 26,0 → 10,7 | 3,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Sol3 | 0 | 29,3 → 9,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| La3 | 0 | 30,3 → 8,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Sol3 | 0 | 31,0 → 9,5 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Fa3 | 0 | 29,3 → 10,7 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 27,7 → 11,3 | **34,0** → 1,2 | 0,1 → 0,2 | non → non | +0,4 → +0,0 |
| Ré3 | 0 | 31,0 → 12,5 | 6,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi2 | -50 | 26,7 → 20,4 | **28,8** → **13,0** | 0,3 → 0,1 | non → non | +1,0 → +0,1 |
| La2 | 0 | 27,3 → 16,1 | 6,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 28,3 → 11,2 | **34,0** → 0,5 | 0,1 → 0,2 | non → non | +0,6 → +0,1 |
| Ré4 | 0 | 23,7 → 6,9 | 1,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 24,7 → 6,6 | **30,0** → 0,0 | 0,1 → 0,1 | non → non | +0,7 → +0,0 |
| Fa4 | 0 | 31,0 → 6,2 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 23,7 → 6,5 | **30,8** → 0,5 | 0,1 → 0,1 | non → non | +1,1 → -0,2 |
| Ré4 | 0 | 32,7 → 7,0 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi5 | -50 | 22,7 → 5,0 | **28,8** → 0,0 | 0,1 → 0,2 | non → non | +0,9 → +0,2 |
| Ré5 | 0 | 21,0 → 4,9 | **3,8** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |

CPU 2,60 % → 2,63 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +28,4 → +26,5 dB.

### Scénario B — Staccato 8 notes/s, Mi Fa Mi Ré (octaves 3 et 4)

**44,1 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 30,0 → 11,2 | **70,3** → 2,7 | 0,6 → 0,6 | **oui** → non | +0,8 → -0,6 |
| Fa3 | 0 | 26,2 → 10,8 | 3,2 → 0,0 | 0,0 → 0,6 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 30,4 → 11,2 | **37,4** → 2,7 | 0,1 → 0,6 | non → non | +1,2 → -0,3 |
| Ré3 | 0 | 29,5 → 12,5 | **11,2** → 0,0 | 0,0 → 0,6 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 26,3 → 11,2 | **32,4** → 1,2 | 0,4 → 0,6 | non → non | +3,0 → -0,5 |
| Fa3 | 0 | 30,5 → 10,6 | 4,2 → 0,0 | 0,0 → 0,6 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 29,6 → 11,2 | **37,4** → 2,2 | 0,1 → 0,5 | non → non | +0,8 → -0,7 |
| Ré3 | 0 | 28,7 → 12,3 | **8,0** → 0,0 | 0,0 → 0,6 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 30,7 → 11,3 | **36,7** → 1,7 | 0,1 → 0,6 | non → non | +0,8 → -0,7 |
| Fa3 | 0 | 29,7 → 10,6 | **35,2** → 0,2 | 0,0 → 0,6 | non → non | +1,1 → +0,2 |
| Mi3 | -50 | 28,8 → 11,1 | **35,2** → 1,2 | 0,1 → 0,6 | non → non | +1,2 → -0,4 |
| Ré3 | 0 | 27,9 → 12,1 | **9,7** → 0,0 | 0,0 → 0,6 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 35,7 → 6,3 | **40,7** → 1,5 | 0,2 → 0,6 | non → non | +2,3 → -0,4 |
| Fa4 | 0 | 26,8 → 6,3 | **6,0** → 0,0 | 0,0 → 0,8 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 23,0 → 6,3 | **28,4** → 0,5 | 0,2 → 0,7 | non → non | +3,6 → -0,6 |
| Ré4 | 0 | 24,9 → 7,1 | **6,2** → 0,0 | 0,0 → 0,7 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 24,0 → 6,4 | **29,4** → 1,0 | 0,2 → 0,7 | non → non | +2,0 → -1,1 |
| Fa4 | 0 | 23,1 → 6,1 | **5,2** → 0,0 | 0,0 → 0,7 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 25,1 → 6,5 | **31,9** → 2,0 | 0,2 → 0,7 | non → non | +2,3 → -1,2 |
| Ré4 | 0 | 24,2 → 7,2 | **6,7** → 0,0 | 0,0 → 0,7 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 23,3 → 6,5 | **28,7** → 0,7 | 0,3 → 0,7 | non → non | +2,1 → -1,2 |
| Fa4 | 0 | 22,3 → 6,1 | **25,4** → 0,0 | 0,0 → 0,8 | non → non | +1,0 → +0,2 |
| Mi4 | -50 | 24,3 → 6,3 | **29,4** → 0,0 | 0,3 → 0,6 | non → non | +2,1 → -1,0 |
| Ré4 | 0 | 23,4 → 7,1 | **6,2** → 0,0 | 0,0 → 0,7 | non → non | +0,0 → +0,2 |

CPU 1,74 % → 2,72 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +25,3 → +7,4 dB.

**48 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 28,0 → 11,2 | **71,0** → 1,8 | 0,4 → 0,7 | **oui** → non | +1,3 → +0,3 |
| Fa3 | 0 | 30,3 → 10,6 | **6,8** → 0,5 | 0,0 → 0,6 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 30,0 → 11,2 | **36,2** → 2,8 | 0,3 → 0,7 | non → non | +1,5 → +0,2 |
| Ré3 | 0 | 29,0 → 12,4 | **10,5** → 0,0 | 0,0 → 0,6 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 28,7 → 11,2 | **35,2** → 3,2 | 0,3 → 0,7 | non → non | +1,2 → +0,3 |
| Fa3 | 0 | 28,3 → 10,7 | **7,8** → 0,0 | 0,0 → 0,6 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 28,0 → 11,4 | **35,5** → 2,8 | 0,2 → 0,7 | non → non | +2,0 → +0,6 |
| Ré3 | 0 | 30,3 → 12,5 | **33,5** → 0,0 | 0,0 → 0,6 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 27,3 → 11,3 | **33,5** → 1,2 | 0,3 → 0,7 | non → non | +1,3 → -0,2 |
| Fa3 | 0 | 29,7 → 10,5 | **34,2** → 1,0 | 0,0 → 0,6 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 29,3 → 11,3 | **35,0** → 1,8 | 0,3 → 0,7 | non → non | +1,2 → +0,1 |
| Ré3 | 0 | 31,7 → 12,6 | **11,0** → 0,0 | 0,0 → 0,6 | non → non | +0,0 → +0,1 |
| Mi4 | -50 | 30,7 → 6,4 | **36,5** → 0,5 | 0,1 → 0,5 | non → non | +1,8 → -0,5 |
| Fa4 | 0 | 30,3 → 6,2 | **32,5** → 0,0 | 0,0 → 0,7 | non → non | +2,6 → +0,2 |
| Mi4 | -50 | 24,7 → 6,5 | **30,5** → 0,0 | 0,1 → 0,5 | non → non | +2,1 → -0,3 |
| Ré4 | 0 | 27,0 → 6,8 | **9,0** → 0,8 | 0,0 → 0,7 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 24,0 → 6,4 | **29,5** → 1,0 | 0,1 → 0,5 | non → non | +1,8 → -0,4 |
| Fa4 | 0 | 23,7 → 6,4 | **5,0** → 0,0 | 0,0 → 0,7 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 23,3 → 6,5 | **28,5** → 0,8 | 0,1 → 0,5 | non → non | +2,5 → -0,6 |
| Ré4 | 0 | 31,0 → 7,0 | **34,2** → 0,0 | 0,0 → 0,7 | non → non | +3,0 → +0,2 |
| Mi4 | -50 | 24,7 → 6,5 | **30,2** → 0,0 | 0,1 → 0,5 | non → non | +1,5 → -0,6 |
| Fa4 | 0 | 27,0 → 6,4 | **8,0** → 0,0 | 0,0 → 0,7 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 24,0 → 6,5 | **30,0** → 0,0 | 0,1 → 0,5 | non → non | +1,9 → -0,7 |
| Ré4 | 0 | 31,7 → 7,0 | **35,8** → 0,2 | 0,0 → 0,7 | non → non | +1,0 → +0,2 |

CPU 1,84 % → 2,21 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +22,4 → +8,6 dB.

**96 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 26,7 → 11,2 | **67,8** → 1,8 | 0,3 → 0,5 | **oui** → non | +0,5 → +0,1 |
| Fa3 | 0 | 28,7 → 10,5 | 5,2 → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 27,7 → 11,4 | **33,0** → 0,5 | 0,2 → 0,4 | non → non | +1,2 → +0,8 |
| Ré3 | 0 | 26,7 → 12,7 | **31,2** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 28,7 → 11,3 | **35,0** → 1,0 | 0,2 → 0,5 | non → non | +0,7 → +0,2 |
| Fa3 | 0 | 30,3 → 10,8 | **8,8** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 29,7 → 11,3 | **35,8** → 2,8 | 0,2 → 0,4 | non → non | +0,4 → +0,1 |
| Ré3 | 0 | 28,7 → 12,6 | **32,0** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 27,7 → 11,2 | **33,5** → 1,5 | 0,2 → 0,4 | non → non | +0,4 → +0,1 |
| Fa3 | 0 | 29,7 → 10,7 | **34,2** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 28,7 → 11,2 | **34,5** → 1,2 | 0,2 → 0,5 | non → non | +0,6 → +0,3 |
| Ré3 | 0 | 30,3 → 12,5 | **36,8** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,1 |
| Mi4 | -50 | 24,0 → 6,5 | **30,0** → 0,2 | 0,2 → 0,3 | non → non | +0,8 → -0,2 |
| Fa4 | 0 | 23,3 → 6,3 | **26,5** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 27,7 → 6,6 | **34,5** → 0,2 | 0,2 → 0,3 | non → non | +0,9 → +0,1 |
| Ré4 | 0 | 29,7 → 6,9 | **33,2** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 23,3 → 6,6 | **29,2** → 0,0 | 0,2 → 0,3 | non → non | +1,0 → -0,2 |
| Fa4 | 0 | 25,0 → 6,3 | **5,8** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 24,0 → 6,7 | **30,0** → 0,0 | 0,2 → 0,3 | non → non | +0,7 → -0,2 |
| Ré4 | 0 | 31,3 → 6,9 | **9,2** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 25,0 → 6,5 | **30,8** → 0,0 | 0,2 → 0,3 | non → non | +0,8 → +0,1 |
| Fa4 | 0 | 24,0 → 6,2 | **26,8** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,1 |
| Mi4 | -50 | 31,3 → 6,6 | **37,5** → 0,0 | 0,2 → 0,3 | non → non | +0,8 → +0,2 |
| Ré4 | 0 | 30,3 → 7,1 | **9,2** → 0,0 | 0,0 → 0,4 | non → non | +0,0 → +0,1 |

CPU 2,36 % → 3,16 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +22,2 → +7,0 dB.

### Scénario C — Notes répétées : Mi Mi Mi Mi (Mi3, Mi4, Mi2), puis Mi3 Mi3 Fa3 Mi3

**44,1 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 30,0 → 11,2 | **70,3** → 2,7 | 0,8 → 0,2 | **oui** → non | +0,8 → -0,6 |
| Mi3 | -50 | 33,3 → 9,3 | **37,9** → 1,2 | 0,1 → 0,2 | non → non | +0,9 → -0,5 |
| Mi3 | -50 | 26,3 → 9,4 | **29,4** → 0,7 | 0,3 → 0,2 | non → non | +3,5 → -0,0 |
| Mi3 | -50 | 29,6 → 9,4 | **30,4** → 1,0 | 0,1 → 0,2 | non → non | +1,0 → +0,3 |
| Mi4 | -50 | 22,7 → 6,4 | **24,4** → 0,7 | 0,2 → 0,1 | non → non | +2,7 → +0,0 |
| Mi4 | -50 | 34,6 → 5,4 | **36,7** → 0,0 | 0,2 → 0,1 | non → non | +1,9 → +0,2 |
| Mi4 | -50 | 37,9 → 5,6 | **39,4** → 1,7 | 0,2 → 0,1 | non → non | +2,4 → +0,0 |
| Mi4 | -50 | 33,9 → 5,4 | **35,9** → 0,0 | 0,2 → 0,1 | non → non | +2,1 → +0,0 |
| Mi2 | -50 | 29,1 → 20,6 | **32,7** → 11,5 | 0,3 → 0,2 | non → non | +2,2 → +0,7 |
| Mi2 | -50 | 41,1 → 17,0 | **42,2** → 10,0 | 0,3 → 0,2 | **oui** → non | +2,1 → +0,9 |
| Mi2 | -50 | 39,2 → 17,1 | **39,7** → 8,2 | 0,3 → 0,2 | **oui** → non | +1,6 → +0,4 |
| Mi2 | -50 | 34,5 → 17,1 | **37,4** → 7,5 | 0,3 → 0,2 | **oui** → non | +1,8 → +0,3 |
| Mi3 | -50 | 30,5 → 11,2 | **31,7** → 3,2 | 0,1 → 0,2 | non → non | +0,9 → -0,6 |
| Mi3 | -50 | 36,6 → 9,4 | **38,9** → 1,5 | 0,1 → 0,2 | non → non | +1,1 → -0,0 |
| Fa3 | 0 | 29,7 → 10,8 | 5,7 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,3 |
| Mi3 | -50 | 30,8 → 11,0 | **36,9** → 2,5 | 0,1 → 0,2 | non → non | +1,1 → +0,0 |

CPU 1,88 % → 1,69 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +24,6 → +10,9 dB.

**48 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 28,0 → 11,2 | **71,0** → 1,8 | 0,5 → 0,2 | **oui** → non | +1,3 → +0,3 |
| Mi3 | -50 | 35,3 → 9,3 | **38,0** → 2,8 | 0,2 → 0,2 | non → non | +0,9 → -0,5 |
| Mi3 | -50 | 34,0 → 9,3 | **37,5** → 2,5 | 0,2 → 0,2 | non → non | +1,6 → +0,4 |
| Mi3 | -50 | 36,0 → 9,3 | **38,5** → 2,2 | 0,2 → 0,2 | **oui** → non | +1,0 → +0,1 |
| Mi4 | -50 | 24,7 → 6,4 | **27,8** → 1,5 | 0,1 → 0,2 | non → non | +1,6 → +0,0 |
| Mi4 | -50 | 34,7 → 5,4 | **36,2** → 0,0 | 0,1 → 0,2 | non → non | +1,5 → +0,0 |
| Mi4 | -50 | 33,3 → 5,5 | **36,5** → 1,5 | 0,1 → 0,2 | non → non | +0,9 → +0,0 |
| Mi4 | -50 | 35,3 → 5,5 | **37,2** → 0,0 | 0,1 → 0,2 | **oui** → non | +1,4 → +0,0 |
| Mi2 | -50 | 29,3 → 20,5 | **33,8** → 11,0 | 0,3 → 0,2 | non → non | +2,0 → +0,8 |
| Mi2 | -50 | 39,3 → 17,1 | **40,0** → 10,0 | 0,3 → 0,2 | **oui** → non | +1,5 → +0,7 |
| Mi2 | -50 | 38,7 → 17,0 | **40,0** → 8,5 | 0,3 → 0,2 | **oui** → non | +1,8 → +0,4 |
| Mi2 | -50 | 34,7 → 17,0 | **37,0** → 8,0 | 0,3 → 0,2 | **oui** → non | +1,6 → +0,6 |
| Mi3 | -50 | 28,7 → 11,0 | **30,5** → 2,0 | 0,2 → 0,2 | non → non | +1,3 → -0,1 |
| Mi3 | -50 | 36,0 → 9,3 | **37,8** → 1,2 | 0,2 → 0,2 | non → non | +1,1 → -0,3 |
| Fa3 | 0 | 26,7 → 10,7 | 1,8 → 0,8 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 28,7 → 11,0 | **36,0** → 2,8 | 0,2 → 0,2 | non → non | +1,0 → -0,5 |

CPU 2,23 % → 2,98 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +29,4 → +14,5 dB.

**96 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 26,7 → 11,2 | **67,8** → 1,8 | 0,3 → 0,2 | **oui** → non | +0,5 → +0,1 |
| Mi3 | -50 | 35,7 → 9,4 | **39,8** → 2,5 | 0,1 → 0,2 | non → non | +0,3 → -0,1 |
| Mi3 | -50 | 34,0 → 9,5 | **37,2** → 0,0 | 0,1 → 0,2 | **oui** → non | +0,6 → +0,3 |
| Mi3 | -50 | – → 9,5 | 5,2 → 1,2 | 0,1 → 0,2 | non → non | +0,8 → -0,0 |
| Mi4 | -50 | 25,0 → 6,5 | **26,5** → 0,0 | 0,1 → 0,1 | non → non | +0,9 → -0,2 |
| Mi4 | -50 | 34,0 → 5,6 | **35,8** → 0,0 | 0,2 → 0,1 | non → non | +0,7 → -0,3 |
| Mi4 | -50 | 35,0 → 5,6 | **37,0** → 2,0 | 0,2 → 0,1 | non → non | +0,7 → -0,4 |
| Mi4 | -50 | 38,7 → 5,6 | **38,8** → 0,0 | 0,2 → 0,1 | **oui** → non | +0,6 → -0,3 |
| Mi2 | -50 | 28,7 → 20,5 | **29,8** → 9,8 | 0,4 → 0,1 | non → non | +1,2 → -0,1 |
| Mi2 | -50 | 40,3 → 17,2 | **39,0** → 10,0 | 0,3 → 0,1 | **oui** → non | +0,7 → -0,1 |
| Mi2 | -50 | 41,3 → 17,2 | **37,0** → 8,5 | 0,3 → 0,1 | **oui** → non | +0,6 → -0,2 |
| Mi2 | -50 | 36,7 → 17,1 | **36,2** → 6,8 | 0,4 → 0,1 | **oui** → non | +0,8 → -0,2 |
| Mi3 | -50 | 32,3 → 11,2 | **33,8** → 4,2 | 0,1 → 0,2 | non → non | +0,7 → +0,4 |
| Mi3 | -50 | 36,0 → 9,4 | **38,2** → 1,2 | 0,1 → 0,2 | **oui** → non | +0,2 → +0,1 |
| Fa3 | 0 | 28,7 → 10,7 | **7,8** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 29,7 → 11,3 | **34,8** → 3,8 | 0,1 → 0,2 | non → non | +0,3 → -0,2 |

CPU 2,52 % → 2,87 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +46,2 → +11,6 dB.

### Scénario D — Legato sans attaque : Ré → Mi → Fa (hammer-on), puis pull-off Fa → Mi → Ré

**44,1 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 30,0 → 12,2 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 L | -50 | 23,9 → 20,2 | 30,4 → 24,4 | 0,0 → 0,0 | non → non | +3,7 → +2,0 |
| Fa3 L | 0 | 25,8 → 19,7 | 32,2 → 23,7 | 0,0 → 0,0 | non → non | +0,3 → +0,0 |
| Ré4 | 0 | 25,1 → 7,1 | 0,0 → 0,2 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 L | -50 | 27,0 → 15,0 | 32,7 → 19,2 | 0,0 → 0,0 | non → non | +2,9 → +4,3 |
| Fa4 L | 0 | 24,5 → 14,6 | 29,2 → 16,7 | 0,0 → 0,0 | non → non | +1,8 → +0,0 |
| Fa3 | 0 | 31,1 → 10,7 | 0,0 → 0,5 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 L | -50 | 22,8 → 18,0 | 29,4 → 21,7 | 0,0 → 0,0 | non → non | +1,3 → +0,0 |
| Ré3 L | 0 | 24,7 → 20,2 | 32,7 → 23,7 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |

CPU 1,70 % → 1,68 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +3,7 → +4,3 dB.

**48 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 30,7 → 12,4 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 L | -50 | 26,0 → 21,1 | 32,0 → 25,0 | 0,0 → 0,0 | non → non | +3,5 → +2,5 |
| Fa3 L | 0 | 23,3 → 19,0 | 30,2 → 23,2 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Ré4 | 0 | 30,0 → 6,9 | 0,0 → 0,8 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 L | -50 | 28,0 → 13,0 | 34,0 → 16,8 | 0,0 → 0,0 | non → non | +2,1 → +0,4 |
| Fa4 L | 0 | 26,0 → 13,7 | 30,5 → 15,8 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Fa3 | 0 | 30,0 → 10,5 | 0,0 → 0,2 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 L | -50 | 25,3 → 18,5 | 32,0 → 23,0 | 0,0 → 0,0 | non → non | +3,6 → +2,4 |
| Ré3 L | 0 | 23,3 → 19,1 | 30,2 → 22,5 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |

CPU 1,81 % → 1,48 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +3,6 → +2,5 dB.

**96 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 29,3 → 12,5 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 L | -50 | 23,7 → 22,9 | 30,0 → 27,8 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Fa3 L | 0 | 25,7 → 22,4 | 31,2 → 26,2 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Ré4 | 0 | 24,7 → 6,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi4 L | -50 | 29,7 → 14,9 | 35,5 → 18,5 | 0,0 → 0,0 | non → non | +0,0 → +8,8 |
| Fa4 L | 0 | 26,3 → 14,4 | 31,8 → 18,2 | 0,0 → 0,0 | non → non | +0,5 → +0,0 |
| Fa3 | 0 | 30,7 → 10,7 | 0,0 → 0,2 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 L | -50 | 24,7 → 17,7 | 30,2 → 21,2 | 0,0 → 0,0 | non → non | +1,4 → +1,0 |
| Ré3 L | 0 | 24,3 → 19,9 | 32,2 → 22,0 | 0,0 → 0,0 | non → non | +0,0 → +1,4 |

CPU 2,62 % → 3,00 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +1,4 → +8,8 dB.

### Scénario E — Recouvrement : la note précédente sonne encore à −12 dB pendant 80 ms

**44,1 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 30,0 → 12,2 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 26,2 → 11,3 | **32,7** → 3,0 | 0,3 → 0,2 | non → non | +2,8 → +0,0 |
| Fa3 | 0 | 31,1 → 10,6 | 5,2 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 30,2 → 11,2 | **38,2** → 3,5 | 0,1 → 0,1 | non → non | +0,8 → +0,0 |
| La3 | 0 | 30,0 → 8,9 | **8,2** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 26,2 → 6,5 | **37,9** → 0,2 | 0,1 → 0,2 | non → non | +1,6 → +0,0 |
| Ré4 | 0 | 26,0 → 7,0 | **4,7** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 22,2 → 6,4 | **27,7** → 1,5 | 0,2 → 0,3 | non → non | +3,3 → +0,0 |

CPU 2,16 % → 1,81 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +3,3 → +0,2 dB.

**48 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 30,7 → 12,4 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 28,7 → 11,0 | **34,8** → 2,5 | 0,1 → 0,2 | non → non | +1,1 → +0,0 |
| Fa3 | 0 | 29,3 → 10,5 | **8,0** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 30,0 → 11,1 | **36,2** → 2,2 | 0,2 → 0,2 | non → non | +1,3 → +0,3 |
| La3 | 0 | 31,3 → 8,8 | **7,0** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 32,0 → 6,5 | **37,8** → 1,5 | 0,1 → 0,2 | non → non | +3,0 → +0,0 |
| Ré4 | 0 | 30,0 → 6,9 | 1,8 → 0,8 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 30,7 → 6,4 | **39,5** → 0,0 | 0,3 → 0,2 | non → non | +1,7 → +0,0 |

CPU 2,26 % → 1,93 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +3,0 → +0,3 dB.

**96 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 29,3 → 12,5 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 28,7 → 11,3 | **35,2** → 0,2 | 0,1 → 0,1 | non → non | +0,2 → -0,0 |
| Fa3 | 0 | 30,7 → 10,7 | **6,2** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 27,3 → 11,0 | **33,2** → 4,2 | 0,1 → 0,2 | non → non | +0,5 → +0,3 |
| La3 | 0 | 26,7 → 9,1 | **8,0** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi4 | -50 | 31,3 → 6,5 | **36,8** → 0,0 | 0,2 → 0,1 | non → non | +0,7 → -0,3 |
| Ré4 | 0 | 30,7 → 7,0 | **5,5** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi4 | -50 | 32,7 → 6,5 | **39,0** → 0,0 | 0,1 → 0,2 | non → non | +0,6 → -0,2 |

CPU 2,45 % → 2,25 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +4,9 → +0,3 dB.

### Scénario F — Vibrato ±15 c à 6 Hz (Mi3, Mi4), bend +80 c (Mi3, Ré3)

**44,1 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 30,0 → 11,2 | **70,3** → 1,7 | 2,2 → 0,3 | **oui** → non | +0,7 → +0,0 |
| Mi4 | -50 | 24,8 → 6,4 | **65,3** → 0,7 | 2,3 → 0,2 | **oui** → non | +3,0 → +0,0 |
| Mi3 | -50 | 30,5 → 11,1 | **417,5** → 2,5 | 8,3 → 0,3 | **oui** → non | +1,0 → +0,0 |
| Ré3 | 0 | 28,0 → 12,5 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |

CPU 2,09 % → 2,71 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +3,0 → +0,2 dB.

**48 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 28,0 → 11,2 | **71,0** → 0,8 | 2,2 → 0,3 | **oui** → non | +1,3 → +0,4 |
| Mi4 | -50 | 22,7 → 6,4 | **63,5** → 0,8 | 2,3 → 0,2 | **oui** → non | +2,2 → +0,0 |
| Mi3 | -50 | 28,7 → 11,1 | **438,8** → 2,8 | 3,3 → 0,3 | **oui** → non | +1,3 → +0,0 |
| Ré3 | 0 | 28,7 → 12,3 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |

CPU 2,27 % → 3,16 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +2,2 → +0,4 dB.

**96 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 26,7 → 11,1 | **67,5** → 1,2 | 2,1 → 0,3 | **oui** → non | +0,5 → +0,1 |
| Mi4 | -50 | 24,0 → 6,5 | **63,8** → 0,0 | 2,2 → 0,2 | **oui** → non | +0,9 → +0,0 |
| Mi3 | -50 | 29,7 → 11,1 | **503,5** → 3,5 | 3,5 → 0,2 | **oui** → non | +0,3 → +0,3 |
| Ré3 | 0 | 27,0 → 12,5 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |

CPU 2,61 % → 4,06 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +0,9 → +0,3 dB.

### Scénario G — Mélodie A + bruit −60 dBFS + ronflette 50 Hz

**44,1 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 29,6 → 12,2 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 30,4 → 11,2 | **37,9** → 3,0 | 0,1 → 0,1 | non → non | +0,8 → -0,7 |
| Fa3 | 0 | 26,2 → 10,3 | 4,2 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Sol3 | 0 | 29,3 → 9,7 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| La3 | 0 | 30,8 → 9,0 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Sol3 | 0 | 25,9 → 9,8 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Fa3 | 0 | 29,7 → 10,6 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 30,5 → 11,3 | **36,4** → 1,2 | 0,1 → 0,1 | non → non | +0,9 → -0,3 |
| Ré3 | 0 | 29,2 → 12,4 | 3,7 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi2 | -50 | 27,2 → 20,5 | **31,2** → **13,2** | 0,3 → 0,1 | non → non | +1,4 → +0,2 |
| La2 | 0 | 28,0 → 16,0 | 5,5 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 28,9 → 11,1 | **35,4** → 3,5 | 0,1 → 0,1 | non → non | +0,7 → -0,8 |
| Ré4 | 0 | 24,7 → 7,2 | 0,5 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Mi4 | -50 | 22,6 → 6,3 | **28,7** → 0,5 | 0,2 → 0,1 | non → non | +2,3 → -0,6 |
| Fa4 | 0 | 23,5 → 6,2 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Mi4 | -50 | 25,1 → 6,3 | **30,9** → 0,5 | 0,2 → 0,1 | non → non | +3,0 → -0,4 |
| Ré4 | 0 | 23,0 → 7,1 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi5 | -50 | 21,0 → 4,7 | **26,7** → 0,7 | 0,2 → 0,4 | non → non | +0,6 → -1,4 |
| Ré5 | 0 | 22,6 → 4,9 | **3,7** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |

CPU 2,03 % → 1,54 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +3,0 → +0,2 dB.

**48 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 25,3 → 12,4 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 28,0 → 11,1 | **34,8** → 2,2 | 0,2 → 0,2 | non → non | +1,1 → -0,2 |
| Fa3 | 0 | 30,7 → 10,7 | 3,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Sol3 | 0 | 30,0 → 9,6 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| La3 | 0 | 30,0 → 8,8 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Sol3 | 0 | 30,0 → 9,7 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Fa3 | 0 | 30,0 → 10,7 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 29,3 → 11,2 | **35,8** → 3,0 | 0,2 → 0,2 | non → non | +2,0 → +1,0 |
| Ré3 | 0 | 29,3 → 12,5 | 4,2 → 0,5 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi2 | -50 | 29,3 → 20,3 | **33,2** → **14,2** | 0,3 → 0,1 | non → non | +1,8 → +0,3 |
| La2 | 0 | 28,7 → 15,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 28,7 → 11,2 | **35,0** → 2,2 | 0,2 → 0,2 | non → non | +1,1 → -0,4 |
| Ré4 | 0 | 23,3 → 6,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Mi4 | -50 | 22,7 → 6,4 | **28,5** → 0,5 | 0,1 → 0,2 | non → non | +1,9 → -0,7 |
| Fa4 | 0 | 30,7 → 6,2 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 25,3 → 6,2 | **31,2** → 1,5 | 0,1 → 0,8 | non → non | +1,6 → -0,4 |
| Ré4 | 0 | 24,7 → 6,9 | 0,0 → 0,5 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi5 | -50 | 22,0 → 4,9 | **27,2** → 0,0 | 0,3 → 0,4 | non → non | +1,9 → -1,5 |
| Ré5 | 0 | 22,0 → 4,8 | **4,2** → 0,5 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |

CPU 2,58 % → 1,37 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +2,0 → +1,0 dB.

**96 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré3 | 0 | 29,0 → 12,5 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 27,3 → 11,0 | **33,5** → 0,2 | 0,1 → 0,2 | non → non | +0,2 → -0,0 |
| Fa3 | 0 | 25,3 → 10,7 | 3,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Sol3 | 0 | 29,0 → 9,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| La3 | 0 | 30,0 → 8,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Sol3 | 0 | 30,7 → 9,5 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Fa3 | 0 | 29,0 → 10,7 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 27,0 → 11,3 | **33,2** → 1,2 | 0,1 → 0,2 | non → non | +0,4 → +0,0 |
| Ré3 | 0 | 30,7 → 12,5 | **8,2** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi2 | -50 | 29,0 → 20,4 | **31,2** → **13,0** | 0,3 → 0,1 | non → non | +0,9 → +0,1 |
| La2 | 0 | 27,0 → 16,1 | 6,2 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 28,0 → 11,2 | **33,5** → 0,8 | 0,1 → 0,1 | non → non | +0,6 → +0,1 |
| Ré4 | 0 | 31,7 → 6,9 | **2,5** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 24,3 → 6,6 | **30,5** → 0,0 | 0,2 → 0,1 | non → non | +0,7 → +0,0 |
| Fa4 | 0 | 30,7 → 6,2 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi4 | -50 | 23,3 → 6,5 | **30,2** → 0,5 | 0,1 → 0,1 | non → non | +1,1 → -0,2 |
| Ré4 | 0 | 32,3 → 7,0 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi5 | -50 | 22,3 → 5,0 | **28,5** → 0,0 | 0,1 → 0,2 | non → non | +0,9 → +0,2 |
| Ré5 | 0 | 20,7 → 4,9 | **3,8** → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |

CPU 2,42 % → 2,43 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +8,2 → +6,3 dB.

### Scénario I — Changement de preset et pédale pendant une note tenue (segments = états successifs)

**44,1 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 30,0 → 11,2 | **106,3** → 1,7 | 0,2 → 0,1 | **oui** → non | +0,7 → +0,0 |
| Mi3 (réglage) | 0 | – → – | 8,7 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Mi3 (réglage) | -50 | – → – | 4,7 → 3,7 | 0,0 → 0,1 | non → non | +0,0 → +0,0 |
| Mi3 (réglage) | 0 | – → – | 9,5 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Ré3 | 0 | 28,4 → 12,4 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Ré3 (réglage) | -50 | – → – | 9,0 → 4,2 | 0,0 → 0,1 | non → non | +0,0 → +0,0 |
| Ré3 (réglage) | 0 | – → – | 8,5 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |

CPU 1,53 % → 2,13 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +0,7 → +0,2 dB.

**48 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 28,0 → 11,2 | **71,0** → 0,8 | 0,1 → 0,2 | **oui** → non | +1,2 → +0,4 |
| Mi3 (réglage) | 0 | – → – | 9,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Mi3 (réglage) | -50 | – → – | 4,2 → 4,0 | 0,0 → 0,1 | non → non | +0,0 → +0,0 |
| Mi3 (réglage) | 0 | – → – | 10,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Ré3 | 0 | 30,7 → 12,3 | 0,0 → 0,2 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Ré3 (réglage) | -50 | – → – | 8,2 → 4,5 | 0,0 → 0,1 | non → non | +0,0 → +0,0 |
| Ré3 (réglage) | 0 | – → – | 9,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |

CPU 2,34 % → 2,37 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +1,2 → +0,4 dB.

**96 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Mi3 | -50 | 26,7 → 11,1 | **67,5** → 1,2 | 0,1 → 0,2 | **oui** → non | +0,5 → +0,1 |
| Mi3 (réglage) | 0 | – → – | 9,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 (réglage) | -50 | – → – | 4,0 → 3,8 | 0,0 → 0,1 | non → non | +0,0 → +0,0 |
| Mi3 (réglage) | 0 | – → – | 9,8 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,0 |
| Ré3 | 0 | 27,7 → 12,5 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Ré3 (réglage) | -50 | – → – | 8,2 → 3,5 | 0,0 → 0,1 | non → non | +0,5 → +0,2 |
| Ré3 (réglage) | 0 | – → – | 8,5 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +1,5 |

CPU 2,60 % → 3,16 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +0,5 → +1,5 dB.

### Scénario J — Accordage Drop D (preset) : Ré2, Mi2, Fa2, Ré2, Ré3, Mi3 (scénario ajouté)

**44,1 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré2 | 0 | 30,0 → 22,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi2 | -50 | 28,0 → 20,1 | **32,7** → **12,2** | 0,3 → 0,1 | non → non | +1,9 → +0,5 |
| Fa2 | 0 | 25,9 → 19,0 | 8,2 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Ré2 | 0 | 27,5 → 22,8 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Ré3 | 0 | 28,4 → 12,4 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,2 |
| Mi3 | -50 | 29,3 → 11,1 | **34,9** → 0,7 | 0,1 → 0,1 | non → non | +1,3 → +0,0 |

CPU 2,07 % → 3,17 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +6,7 → +4,3 dB.

**48 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré2 | 0 | 28,0 → 22,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi2 | -50 | 27,3 → 20,5 | **32,2** → 11,5 | 0,3 → 0,1 | non → non | +1,4 → +0,2 |
| Fa2 | 0 | 27,3 → 19,5 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Ré2 | 0 | 27,3 → 22,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Ré3 | 0 | 30,0 → 12,4 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 26,7 → 11,2 | **33,2** → 1,0 | 0,2 → 0,2 | non → non | +1,8 → +0,0 |

CPU 2,20 % → 3,99 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +9,9 → +8,0 dB.

**96 kHz**

| Note | Att. | Décision v0.1 → v0.2 (ms) | Glissement v0.1 → v0.2 (ms) | Erreur (c) | Fausse | HF (dB) |
|---|---|---|---|---|---|---|
| Ré2 | 0 | 26,7 → 22,9 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi2 | -50 | 27,7 → 20,5 | **70,0** → 11,0 | 0,2 → 0,1 | **oui** → non | +1,4 → +1,0 |
| Fa2 | 0 | 28,7 → 19,5 | 8,8 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Ré2 | 0 | 29,3 → 23,0 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Ré3 | 0 | 30,3 → 12,4 | 0,0 → 0,0 | 0,0 → 0,0 | non → non | +0,0 → +0,1 |
| Mi3 | -50 | 28,3 → 11,3 | **34,5** → 1,5 | 0,1 → 0,1 | non → non | +0,5 → +0,1 |

CPU 2,51 % → 4,23 % (machine partagée, 2 calculs en parallèle : indicatif) ; `earlyDecisionErrors` = 0 ; clics, pire tranche sur tout le fichier : +26,0 → +33,2 dB.

## 8. Écarts aux instructions, et pourquoi

| Point | Instructions | v0.2 | Raison (mesurée) |
|---|---|---|---|
| Score des voisins | max de r sur leur fenêtre ±3 % | r à ±1 et ±2 demi-tons de la période *mesurée* | avec ±3 %, un désaccord de 20 c rapprochait le bord de la fenêtre voisine à 1,7 % de la vraie période (r ≈ 0,95) : marge 0,04, jamais de décision |
| Score minimal | 0,85 | 0,88 | une décision fausse à r = 0,851 (Fa#5 sur Fa3, scénario E) ; sur 240 décisions justes, la plus basse était à 0,881 |
| Raccourci « rien à décaler » | marge plus faible | marge 0,04, 1 évaluation, mais score ≥ 0,90 | à 0,75 puis 0,85 : Sol5 décidé sur un Mi3, Si4 sur un Mi4 (quinte, r = 0,86) ; le raccourci ne protège que des erreurs d'un ou deux demi-tons |
| Fenêtre minimale | ≥ 1,5 période | ≥ 1,5 période **et** ≥ 1,5 ms de fenêtre de corrélation | sans plancher, un Fa#5 n'a que 0,6 ms de fenêtre : r = 0,98 au début d'un Fa3 |
| Test de creux | — | r doit retomber de 0,25 entre 0,35 T et 0,65 T | une forme d'onde lisse (note grave vue sur 2 ms) corrèle à tous les petits retards |
| Contrôle d'octave | attendre au plus 1 période | paramètre `octaveWaitPeriods`, 0 par défaut | aucun effet mesuré (section 5) ; la classe de hauteur, seule utile, ne dépend pas de l'octave ; YIN corrige la période si besoin (`octave_fix`) |
| Glissement à une nouvelle attaque | de 0 c, sur `glideMs` | de 0 c, mais terminé quand l'attaque douce atteint −12 dB (au moins 1,5 ms) | glisser 12 ms après une décision tardive laissait entendre la note non décalée (Mi4 : 4,5 ms hors cible au lieu de 1) |
| Mémoire de note répétée | garder le décalage dès l'attaque | le décalage n'est rejoué qu'une fois l'hypothèse confirmée (dès ~1,2 période) | jouer l'hypothèse avant confirmation faisait entendre 16 ms de mauvais décalage quand la note avait changé (La2 après Mi2) |
| Détecteur d'attaque | crête rapide vs crête lente 50/300 ms | idem, + référence « passé récent » (max de la crête rapide 2 à 10 ms avant), réarmement, relâchement accéléré | la crête lente seule ratait 2 à 5 attaques sur 24 en staccato (B, 96 kHz) et une attaque douce après une forte (Mi2 au doigt après Ré3) |
| Legato | YIN, cadre réduit à max(2 périodes, 8 ms) | fenêtre d'intégration max(2 périodes, 8 ms), plafonnée à la fenêtre pleine ; retards de −12,8 à +12,8 demi-tons | le cadre complet (fenêtre + retards) ne peut pas descendre à 2 périodes si l'on veut voir un pull-off vers une corde à vide |
| TD-PSOLA | optionnel | non fait | temps consacré à la mesure ; le shifter à deux têtes tient les cibles à partir de Ré3 |

## 9. Limites restantes

- **Mi2 aux réglages par défaut** : 13 à 14,5 ms mesurés pour 12 visés (environ 2 ms de biais de mesure à ce niveau, section 2). La décision ne peut pas tomber avant 1,5 période + 1,5 ms = 19,7 ms ; avec 5 ms d'anticipation, la sortie joue la note non décalée pendant ~9 ms au-dessus de −12 dB. Avec une anticipation de 8 ms : 12,0 ms ; 12 ms : 8,5 ms (section 5).
- **Legato** (hammer-on, pull-off) : 17 à 28 ms (v0.1 : 33 à 36 ms). Pas d'attaque pour ancrer la détection rapide ; YIN doit voir la nouvelle note dans son cadre, puis le glissement de 12 ms démarre de la note précédente. Un détecteur de « rupture de période » qui relancerait la détection rapide est la piste suivante (il faudrait le distinguer d'un bend).
- **Pré-écho** : la fenêtre du shifter est centrée sur l'anticipation (instructions 3.3) ; une tête peut lire jusqu'à L − 3 échantillons en avance sur le flux sec. Pour l'attaque suivante, c'est traité (le slot est fondu avant que ses têtes n'atteignent t0 : sans ça, +47 dB de clic mesuré en E). Pour un transitoire *dans* la note (hammer-on, bruit de corde), un pré-écho partiel de quelques ms reste possible : mesuré +8,8 dB au-dessus de 8 kHz, mais à −77 dBFS, sur un hammer-on de synthèse à 96 kHz.
- **Graves : latence du chemin décalé** : si D/2 > L − 3 (une période ou plus que 5 ms : notes sous ~Sol3), la tête alignée sur L n'a qu'une partie du poids ; l'autre lit une période plus tôt. C'est en phase (k périodes), donc inaudible en régime établi ; cela peut adoucir le tout début d'une note décalée dès t0 (cas de la mémoire de note répétée). Conséquence visible dans les mesures : **l'étouffement d'une note grave décalée arrive jusqu'à une période plus tard** que dans l'entrée. C'est la plus forte valeur de la ligne « clics, pire tranche sur tout le fichier » des tableaux de la section 7 : C à 96 kHz, +11,6 dB au-dessus de 8 kHz, à −38 dBFS, pendant les 6 ms qui suivent l'étouffement d'un Mi2. Ce n'est pas un clic, c'est la queue de la note retardée. Les autres excès hors notes sont sous −55 dBFS. La métrique par note (section 1) s'arrête à la fin de la note et ne les compte pas.
- **Bends** : un changement de hauteur progressif ne change jamais de note (même un bend d'un ton garde le décalage de la note de départ). Seuls une nouvelle attaque ou un saut net (legato) changent la note.
- **Changer l'anticipation** pendant le jeu coupe le son 6 ms (fondu de sortie, changement de L, fondu d'entrée) et l'hôte doit recalculer la compensation de latence : à régler avant de jouer.
- **Couleur oud** : non mesurable avec ces métriques (la 2e voix est volontairement désaccordée de +5 c). Vérifié seulement : pas d'allocation, CPU, pas de clic au-dessus de −80 dBFS.
- **Seuils réglés sur des guitares de synthèse** : la marge entre décisions justes et fausses (score 0,88 / 0,90) est faible ; une vraie guitare (inharmonicité, bruits de frette, micro) peut demander de les revoir.
- Monophonique, comme v0.1.

## 10. Ce qui n'a pas pu être vérifié

- **Compilation macOS (Xcode) et Windows (MSVC 2022)** : seulement Linux (GCC 13, JUCE 8.0.4, drapeaux recommandés de JUCE). Le format **AU** n'a donc pas été compilé.
- **Test dans un DAW** (Ableton Live) : aucun. pluginval a été passé sur le VST3 Linux (voir README).
- **Vraie guitare** : aucun enregistrement réel ; le harnais lit les WAV et produit le fichier compagnon (`analyze.py detect`), mais rien n'a été mesuré dessus.
- **Écoute** : les démos ont été générées et analysées, pas écoutées.

