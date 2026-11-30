# Makam Shifter v0.2 — Instructions de développement

> À joindre avec `MakamShifter.zip` (prototype v0.1). Lis d'abord `README.md` et `Source/dsp/*.h`.
> Objectif principal : **rendre la latence de décision inaudible**, pour un son à attaque molle de type oud.

---

## 1. Contexte

Le plugin JUCE (VST3, AU, Standalone) prend une guitare jouée note à note. Il détecte la note et décale
certaines notes de quelques cents, selon une table de 12 valeurs (une par note), pour jouer des makams
(par ex. Mi → −50 c en Bayati sur Ré).

État v0.1 (`Source/dsp/MakamEngine.h`) :
- **Détection** : YIN 70–1400 Hz sur un signal passe-bas puis décimé (~24 kHz), une analyse toutes les 2,7 ms. Le cadre d'analyse est fixe, ~29 ms.
- **Décision** : note tempérée la plus proche, 2 confirmations, hystérésis de ±0,65 demi-ton. Les sauts d'octave sans nouvelle attaque sont ignorés.
- **Shifter** (`SyncShifter.h`) : deux têtes de lecture à délai variable, décalées de D/2 = k périodes entières (elles restent en phase).
- **Chemin sec** à latence 0, fondu croisé de 8 ms vers le chemin décalé.
- **« Attaque naturelle »** : retour au sec à chaque attaque.
- **Mesure actuelle** : le décalage n'est en place que **20–30 ms après l'attaque** (glissement audible).

D'où vient cette latence :

| Poste | Durée |
|---|---|
| Attente après l'attaque (le cadre doit se vider de l'ancienne note) | ~17 ms |
| 2 confirmations | ~5 ms |
| Fondu | 8 ms |
| Cadre fixe dimensionné pour le Mi grave (70 Hz), même pour une note aiguë | — |

Le coût CPU n'est pas le problème (~3 % d'un cœur). **Le problème, c'est la quantité de signal attendue avant de décider.**

---

## 2. Objectifs mesurables (critères d'acceptation)

Mesurés par le harnais hors-ligne (section 5), à 44,1, 48 et 96 kHz, avec les réglages par défaut
(anticipation 5 ms, attaque douce 20 ms) :

| Métrique | Cible |
|---|---|
| **Glissement audible** : durée pendant laquelle la sortie est ≥ −12 dB sous le pic de la note **et** à plus de 15 c de la hauteur cible | ≤ 2 ms pour les notes ≥ Sol3 · ≤ 6 ms pour ≥ Ré3 · ≤ 12 ms pour Mi2–Do#3 |
| Erreur de hauteur une fois stable | ≤ 2 c |
| Fausses décisions : note décalée à tort, ou note à décaler non décalée, au-delà de 30 ms | 0 sur l'ensemble des tests |
| Clics (énergie > 8 kHz, sortie vs entrée, par tranche de 10 ms), réglages hors « couleur oud » | ≤ +3 dB |
| CPU à 48 kHz | < 5 % d'un cœur |
| Allocation ou verrou dans le thread audio | aucun |
| Latence annoncée à l'hôte | égale à l'anticipation réelle (`setLatencySamples`) |

Produis un **tableau avant/après** (v0.1 vs v0.2), note par note, dans `tests/REPORT.md`.

---

## 3. Modifications à implémenter (par ordre de priorité)

### 3.1 Détection rapide à hypothèses discrètes, ancrée sur l'attaque ⭐ priorité 1

Idée : on n'a pas besoin de la hauteur exacte pour décider. Il suffit de savoir **laquelle des notes
possibles** est jouée, ce qui demande une précision d'un demi-ton (~6 % d'écart de période).

**Candidats.** Toutes les notes tempérées entre `rangeLow` et `rangeHigh` (paramètres ; défaut Mi2–Mi6),
avec leur période théorique `T_n = fs / f_n` (f_n calculée avec le La de référence).

**Fenêtre qui grandit depuis l'attaque.** À l'attaque t0, on n'utilise **que les échantillons postérieurs à
t0 + ~1,5 ms** (on saute le bruit du plectre). Pas de cadre fixe, pas d'attente que la fenêtre se vide.

**Score par candidat**, calculé toutes les ~0,5–1 ms (le calcul est bon marché : peu de retards à tester) :
- NSDF / corrélation normalisée : `r(τ) = 2·Σ x[j]·x[j+τ] / Σ (x[j]² + x[j+τ]²)` sur ce qui est disponible depuis t0.
- On l'évalue à `τ = T_n` et sur ±3 % autour, en prenant le maximum, pour absorber le désaccord et la mise en vibration.
- Il faut **au moins 1,5 période** de signal propre pour évaluer un candidat. Les candidats graves deviennent donc évaluables plus tard ; c'est normal.

**Règle de décision précoce.** On décide la note n* quand toutes ces conditions sont réunies :
- `r(T_n*) ≥ 0,85` ;
- marge ≥ 0,08 sur le meilleur voisin à ±1 et ±2 demi-tons ;
- **contrôle d'octave** : si `r(2·T_n*)` est aussi élevé et que le candidat à l'octave inférieure est évaluable, préférer l'octave inférieure ; si l'octave inférieure n'est **pas encore** évaluable, attendre au plus 1 période de plus ;
- la décision reste stable sur 2 évaluations consécutives (~1–2 ms, au lieu de 2 sauts de 2,7 ms).

**Raccourci.** Si la classe de hauteur gagnante n'a pas de décalage (0 c) **et** qu'aucun voisin proche n'en a,
la décision « ne rien faire » peut être prise plus tôt, avec une marge plus faible. Ça réduit les
fausses alertes, pas la latence des notes concernées.

**Ensuite.** Le YIN fin actuel continue de tourner pour le suivi pendant la note : legato, glissés, vibrato,
et confirmation de la décision précoce. Si YIN contredit la décision précoce de façon stable (≥ 3 analyses),
il faut corriger la décision avec un glissement de 10 ms et incrémenter un compteur `earlyDecisionErrors`, qui doit apparaître dans le rapport.

**Legato** (changement de note sans attaque, par hammer-on, pull-off ou glissé) : il reste géré par YIN avec
hystérésis comme en v0.1, mais en réduisant le cadre à `max(2·période courante, 8 ms)` au lieu du cadre
fixe calé sur 70 Hz.

Mets ça dans un nouveau fichier `Source/dsp/FastNoteDecider.h` (header-only, sans JUCE, sans allocation dans `process`).

### 3.2 Détecteur d'attaque plus rapide et plus fiable ⭐ priorité 1

L'attaque sert maintenant d'ancre (t0). Il faut qu'elle soit précise à ±1 ms et sans fausses détections.
- Signal passé dans un passe-haut à ~2 kHz : l'attaque du plectre est large bande, alors que les notes tenues ont peu d'énergie là-haut.
- Comparer une crête rapide (0,3 ms) à une crête lente (50 ms / 300 ms), avec un seuil réglable `onsetSensitivity` (défaut +6 dB).
- Période réfractaire de 40 ms.
- **Datation rétroactive** : t0 = début de la montée (premier échantillon au-dessus de 25 % de la crête), pas le moment où le seuil est franchi.
- Corriger la fausse attaque observée à 96 kHz pendant les notes tenues en v0.1.

### 3.3 Anticipation (délai constant) ⭐ priorité 1

- Nouveau paramètre `lookaheadMs` : 0–12 ms, **défaut 5 ms**. Annoncer la latence avec `setLatencySamples`, et la mettre à jour quand le paramètre change.
- **Tous** les chemins (sec et décalé) sont retardés de L. Il n'y a plus de chemin sec à latence 0 : un seul flux, toujours retardé de L.
- Quand la décision tombe à `t0 + Δ`, la sortie est encore à `t0 + Δ − L`. **Le décalage est appliqué à partir de la position de t0 dans le flux retardé**. Si Δ ≤ L, la note est décalée dès sa première période.
- **Shifter** : centrer la plage de délai des têtes sur L. Utiliser `dMin = max(3, L − D/2)`, et choisir k pour que D/2 ≥ max(1 période, 3 ms). Si D/2 > L (graves), la latence du chemin décalé dépasse L pendant la note. C'est acceptable : la transition est masquée par l'attaque douce (3.4). Documente ce comportement.
- Envisager **TD-PSOLA** à la place du shifter à deux têtes, si ça réduit la latence du chemin décalé dans le grave (les marques de pitch peuvent utiliser l'anticipation). Optionnel : fais-le seulement si le temps le permet, et compare les deux dans le rapport.

### 3.4 Attaque douce déclenchée à chaque note (son oud) ⭐ priorité 1

L'utilisateur veut une **attaque molle, type oud**. Ça masque la phase où la note n'est pas encore reconnue.
- À chaque attaque (t0, dans le flux retardé) :
  - **enveloppe de volume** qui monte de `attackDepth` (défaut −18 dB) à 0 dB sur `attackMs` (défaut 20 ms, plage 0–60), en courbe exponentielle ;
  - **passe-bas qui s'ouvre** en même temps, de `attackToneStart` (défaut 1,5 kHz) à 8 kHz (ou neutre) : filtre résonant doux à 12 dB/octave, fréquence lissée par échantillon (pas d'effet d'escalier).
- **Option adaptative** (`attackHoldUntilDecision`, activée par défaut) : tant que la décision n'est pas prise, l'enveloppe ne dépasse pas −6 dB, avec un plafond de 30 ms après t0 pour ne jamais « avaler » une note.
- `attackMs` = 0 ramène le comportement à celui d'une attaque normale (utile pour comparer).

### 3.5 Glissement au lieu du fondu ⭐ priorité 2

- Le changement de décalage se fait par **glissement de hauteur** : le ratio du shifter varie de façon continue, sur `glideMs` (défaut 12 ms, plage 0–40).
- À une nouvelle attaque, le shifter est réinitialisé pour la nouvelle période, avec un fondu court de ≤ 3 ms. Ce fondu se fait pendant la phase où l'attaque douce est à bas niveau, donc il est inaudible.
- Le glissement part de la hauteur de la note précédente si c'est un legato, de 0 c si c'est une nouvelle attaque.
- Le SyncShifter doit accepter un ratio variable sans clic. Recalcule `inc` à chaque échantillon. Vérifie que la relation de phase entre les têtes (D/2 = k·T) n'est pas cassée par la variation du ratio.

### 3.6 Mémoire de note répétée ⭐ priorité 2

Si une nouvelle attaque arrive et que les premiers indices (dès ~1 période) concordent avec la note
précédente, on **garde le décalage dès l'attaque**, sans retour à 0 c. On revient au cas général si la
détection rapide contredit cette hypothèse avant 1,5 période.
En makam, les notes répétées sur la même hauteur microtonale sont très fréquentes.

### 3.7 Couleur « oud » (optionnelle, désactivable) — priorité 3

Ça n'améliore pas la latence, mais c'est le son recherché. Module séparé `Source/dsp/OudColour.h`,
placé **après** le shifter, avec un paramètre `oudColour` (on/off) et un `oudMix`.
- **Double chœur** : le oud a des cordes doublées. Ajouter une 2e voix à +4–7 c (réglable), retardée de 0,5–2 ms, au même niveau que la voix principale, et passant par le même décalage microtonal.
- **Caisse** : bosse en cloche de +3 dB vers 250 Hz (Q 1), plus un creux de −4 dB vers 3,5 kHz. Passe-haut à 70 Hz.
- **Sustain court** : expandeur ou enveloppe qui accélère la décroissance après ~400 ms (réglable `sustain`). La guitare tient beaucoup plus longtemps qu'un oud.
- Tout est réglé par défaut pour un rendu discret. Pas de réverbération : l'utilisateur la met dans son DAW.

### 3.8 Petites optimisations — priorité 2

- 1 seule confirmation quand la marge du score dépasse 0,15.
- Saut d'analyse ramené à ≤ 1 ms pendant les 40 ms suivant une attaque, puis 2,7 ms.
- Paramètres de tessiture (`rangeLow`, `rangeHigh`) + preset d'accordage (standard, Drop D, DADGAD, accordage oud sur guitare). Ils réduisent le nombre de candidats et les erreurs d'octave.
- Conserver tout le reste de v0.1 : table de 12 décalages, presets de makam, pédale (CC64 + paramètre), La de référence, seuil.

---

## 4. Nouveaux paramètres

Les IDs de v0.1 restent inchangés, pour que les sessions existantes se rouvrent correctement. Les nouveaux sont en `ParameterID{ id, 2 }`.

| ID | Plage | Défaut |
|---|---|---|
| `lookaheadMs` | 0–12 ms | 5 |
| `attackMs` | 0–60 ms | 20 |
| `attackDepth` | −40–0 dB | −18 |
| `attackToneStart` | 500 Hz–8 kHz | 1500 |
| `attackHoldUntilDecision` | bool | on |
| `glideMs` | 0–40 ms | 12 |
| `onsetSensitivity` | +3 à +12 dB | +6 |
| `rangeLow` / `rangeHigh` | notes MIDI | 40 / 88 |
| `tuningPreset` | choix | Standard |
| `repeatMemory` | bool | on |
| `oudColour` | bool | off |
| `oudMix` | 0–1 | 1 |
| `courseDetune` | 0–15 c | 5 |
| `sustain` | court–long | moyen |

`naturalAttack` (v0.1) est remplacé par l'attaque douce : garde le paramètre pour la compatibilité, mais masque-le dans l'interface.

**Interface** : ajoute une section « Attaque » (attackMs, attackDepth, glideMs, lookahead) et une section « Oud ».
Affiche aussi en direct le **temps de décision** de la dernière note, en ms, à côté de la note détectée. C'est très utile pour régler.

---

## 5. Harnais de test (à étendre, obligatoire)

Dans `tests/offline_test.cpp` + `tests/analyze.py` :

**1. Lecture de WAV.** L'utilisateur fournira des enregistrements de vraie guitare (DI) ; le traitement de fichiers réels doit marcher. Prévois un fichier compagnon avec les instants d'attaque et la note attendue, détectés automatiquement puis corrigibles à la main.

**2. Scénarios synthétiques** (Karplus-Strong, avec dureté d'attaque variable) :

| Scénario | Ce qu'il teste |
|---|---|
| A | Mélodie Bayati sur Ré sur 3 octaves (la base v0.1) |
| B | Staccato rapide, 8 notes/s, alternance Mi / Fa / Mi / Ré |
| C | Notes répétées : Mi Mi Mi Mi (mémoire de note répétée) |
| D | Legato sans attaque : Ré → Mi → Fa sur la même corde (changement de hauteur sans nouveau pincement) |
| E | Recouvrement : la note précédente sonne encore −12 dB pendant 80 ms |
| F | Vibrato ±15 c à 6 Hz sur un Mi tenu, et un bend de +80 c (ne doit pas changer de note) |
| G | Bruit de fond à −60 dBFS + ronflette 50 Hz |
| H | Tailles de bloc 32, 64, 128, 512, 1024, plus des tailles aléatoires |
| I | Changement de preset et pédale pendant une note tenue |

**3. Métriques par note** :
- temps de décision (depuis l'attaque réelle) ;
- **glissement audible** (définition de la section 2) ;
- erreur stable en cents ;
- énergie au-dessus de 8 kHz ;
- fausses décisions ;
- `earlyDecisionErrors`.

**4. Rapport** : `tests/REPORT.md`, avec un tableau par scénario et par fréquence d'échantillonnage, et la comparaison v0.1 / v0.2.

**5. Démos audio** : avant/après pour les scénarios A, B et C, avec et sans couleur oud.

Le harnais doit utiliser un estimateur de hauteur **indépendant** de celui du plugin (comme `analyze.py` en v0.1), sinon le test se vérifie lui-même.

---

## 6. Contraintes

- Le DSP reste **header-only, sans JUCE**, dans `Source/dsp/`, testable seul avec `g++`.
- Temps réel strict : aucune allocation, aucun verrou, aucune entrée/sortie dans `process()`. Toutes les tailles sont fixées dans `prepare()`. Les `std::vector` sont redimensionnés uniquement dans `prepare()`.
- Communication thread audio → interface uniquement par atomics.
- Compile sans avertissement nouveau, avec les flags recommandés de JUCE 8.0.4, sur macOS (Xcode) et Windows (MSVC 2022). Les formats restent VST3 / AU / Standalone.
- Commente en français les choix non évidents : en particulier pourquoi chaque seuil a sa valeur, et ce qui a été mesuré pour le choisir.
- Ne change pas la logique des presets de makam ni leurs valeurs.

---

## 7. Ordre de travail conseillé

1. Étendre le harnais et les métriques (section 5) **avant** de toucher au DSP. Mesurer v0.1 comme référence.
2. Attaque plus rapide (3.2) + anticipation (3.3).
3. Détection rapide à hypothèses discrètes (3.1).
4. Attaque douce (3.4) + glissement (3.5).
5. Mémoire de note répétée (3.6) + petites optimisations (3.8).
6. Couleur oud (3.7).
7. Interface, README mis à jour, `REPORT.md`, démos.

Après chaque étape, relancer tous les scénarios et noter l'effet dans le rapport. Si une modification
n'améliore pas les métriques, la laisser derrière un paramètre désactivé et le dire.

---

## 8. Livrables

- Le projet complet, avec les sources, le CMake, les tests et le README à jour, y compris la nouvelle section « Réglages pour un son oud ».
- `tests/REPORT.md`, avec les mesures avant/après et les limites restantes.
- Les WAV de démonstration.
- Une liste courte de ce qui n'a **pas** pu être vérifié : compilation Mac/Windows, test dans un DAW, vraie guitare. Ne jamais présenter comme validé ce qui ne l'a pas été.
