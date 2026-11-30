# Passation : RandLFO / RandSynth → VST

Document destiné à l'instance de Claude qui portera ces devices Max for Live en plugin VST3 (JUCE conseillé).
Utilisateur : ingénieur audio/DSP, francophone, sous Ableton Live 11 Suite (Windows). Il connaît le DSP ; il veut des livrables qui marchent, testés.

## 1. Contenu du dossier

| Fichier | Rôle |
| --- | --- |
| `RandLFO.amxd`, `RandSynth.amxd` | Devices Max for Live (référence fonctionnelle) |
| `rlfo_engine.genexpr` | Code gen~ complet du LFO (GenExpr, proche du C) |
| `rsynth_engine.genexpr` | Code gen~ complet du synthé |
| `*.maxpat` | Patchs Max en JSON (interface, routage, mapping Live) |
| `LISEZMOI.md` | Mode d'emploi utilisateur |
| `reference/rand_ref.py` | **Implémentation de référence en Python** des deux moteurs, traduite échantillon par échantillon du code gen~ actuel |
| `reference/vectors/*.txt` | Vecteurs de référence générés par `rand_ref.py` (une valeur par ligne, 48 kHz) |
| `source/build.py` | Générateur des `.amxd` / `.maxpat` (interface Max, plages et valeurs par défaut de chaque potard) |
| `source/gen_*.genexpr` | Morceaux du code gen~ que `build.py` assemble |

Le code GenExpr est la **spécification de référence** : il se traduit presque ligne à ligne en C++. Les fonctions communes (`lcg`, `seedfrom`, `blep`, `blamp`, `rwave`, `pickshape`, `phinv`) sont en tête des deux fichiers.

## 2. État de validation

- **RandLFO** : fonctionne dans Live (moteur, affichage, 3 slots de mapping). Validé à l'écran par l'utilisateur.
- **RandSynth v13** : compilé et entendu dans Live (Drone, Dirty/Clean 0/50/100 %).
- **RandSynth v15** (version actuelle du zip) : ajoute la remise à zéro de la mémoire au chargement et des garde-fous NaN, suite à un bug « muet après réouverture du set ». **Confirmé par l'utilisateur** : compile, et redémarre sans problème après fermeture et réouverture de Live.
- Le moteur a été vérifié par simulation Python : continuité aux jonctions, signal borné dans [−1, 1], aucun NaN sur les cas de test.
- `reference/rand_ref.py` reproduit le code gen~ **actuel** (Silence, Cycles, Sync, distribution Expo, mode Phase, Dirty/Clean, suréchantillonnage, décimation, filtre anti-continu, Drone, graine par note). Il n'a pas été comparé échantillon par échantillon à la sortie réelle de Live : c'est une traduction relue du code gen~, pas un enregistrement.

## 3. Le moteur d'événements (cœur commun)

Le signal est une suite d'**événements**. À chaque jonction (`remain <= 0`) :

1. **Durée** : log-uniforme `lo·(hi/lo)^u`, ou exponentielle `−m·ln(1−0,999u)` bornée à [lo, hi] avec `m = √(lo·hi)`.
   - LFO : en ms. Option Sync : arrondi à `grille·60000/tempo`, grille = 2^(index−3) temps.
   - Synthé : en périodes de la note (`nlen = per·SR/f0`), option « Entières » (arrondi, ≥ 1).
2. **Fréquence** :
   - LFO : Hz log-uniforme, ou mode Cycles (`f = cycles/durée`).
   - Synthé : `f0·2^(spread·(2u−1)/12)` ; option Harm. = arrondi à l'harmonique (≥1) ou sous-harmonique (1/n).
   - Incrément de phase plafonné à 0,45.
3. **Forme** tirée selon 6 poids : 0 sinus, 1 triangle, 2 rampe ↗, 3 rampe ↘, 4 carré, 5 silence. Tous les poids à 0 = sinus.
4. **Amplitude** A uniforme dans [amplo, amphi] (en %).
5. **Placement** — formule unique : `y = fold(v0 + K·(w(φ) − w0), −1, 1)` (repli réfléchissant), avec `v0` = dernière valeur de sortie.
   - **Décalage** : φ0 aléatoire, `K = A`. « Rappel » p ∈ [0, 1] : avec la probabilité 0,5 + 0,5p, on décale φ0 de 0,5 pour que `sign(w0) = sign(v0)` (l'événement ramène vers 0). Toutes les formes vérifient `sign(w(φ+0,5)) = −sign(w(φ))`.
   - **Phase** : `Ae = clamp(max(A, |v0|), 1e−4, 1)`, signe aléatoire `sg` (sinus et triangle seulement), puis φ0 = `phinv(forme, v0/(sg·Ae))` (2 solutions tirées au hasard pour sinus et triangle) et `K = sg·Ae`. Résultat borné sans repli.
   - **Carré en mode Phase** : alterne entre v0 et une cible `tg·A`, `K = (v0 − tg·A)·w0·0,5`.
   - **Silence** : `K = 0`, `v0 = 0`. Fondu minimal de 3 ms.
6. **Lissage** : l'ancien événement **continue de tourner** (sa phase avance) et on fait un fondu demi-cosinus vers le nouveau sur `xlen = lissage%·nlen` échantillons (lissage ≤ 50 %, donc le fondu finit avant la jonction suivante). À 0 %, la valeur est continue mais la pente casse.

**Hasard** : générateur Park-Miller `s = s·16807 mod (2^31−1)`, exact en double. `seedfrom(a) = (⌊|a|⌋·7919 + 12345) mod (2^31−2) + 1`. Ordre des tirages par événement : durée, fréquence, forme, amplitude, u5, u6, u7. **Garder cet ordre** pour qu'une même graine donne la même courbe.

Format d'état par voix (16 champs) : phase, inc, forme, K, v0, w0, restant, xlen, xpos, puis les mêmes pour l'ancien événement (phase, inc, forme, K, v0, w0), puis dernière valeur.

## 4. RandLFO (spécificités)

- **Avance (lookahead)** : le moteur tourne L échantillons devant la sortie (0 / 0,25 / 0,5 / 1 / 2 s) dans un tampon circulaire de 262 144 échantillons. Il rattrape à 8 pas par échantillon maximum, donc un reset ou une hausse de L ne crée pas de saut. La sortie lit `wp − ahead`. Sert uniquement à afficher la courbe à venir.
- **Reset** : au bouton, et au lancement du transport si Graine fixe ou Sync est actif (remise à zéro de l'état, nouvelle graine si Fixe).
- **Affichage** : 400 points, 3 s de passé + 1 s à venir, courbe brute dans [−1, 1].
- **3 slots** : `sortie = pmin + (pmax − pmin)·clamp(offset + prof·0,5·y, 0, 1)`, avec prof dans [−1, 1]. Ces réglages s'appliquent sans le retard de l'Avance.
- Tous les paramètres, plages et valeurs par défaut sont dans les `Param` en tête de `rlfo_engine.genexpr`, et dans `build.py` côté interface (dans le zip, voir les `.maxpat`).

**Point à trancher avec l'utilisateur pour le VST** : un VST ne peut pas moduler les paramètres d'un autre plugin. Options déjà discutées avec lui :
1. **Sortie MIDI CC** (universel ; 7 bits = marches audibles, 14 bits/NRPN rarement supporté).
2. **Paramètre de sortie** lié par l'hôte (Reaper : parameter link ; Bitwig : modulateurs).
3. **Héberger le plugin cible** dans le LFO (JUCE `AudioPluginFormatManager`) : le plus puissant, mais le plus lourd.
4. **Effet intégré** (filtre, VCA, pan) modulé en interne.

Ne pas choisir à sa place.

## 5. RandSynth (spécificités)

- **4 voix**, allocation « voix libre relâchée depuis le plus longtemps, sinon la plus ancienne ». Note-on = compteur de déclenchement par voix ; si l'enveloppe est à ~0, l'état de la voix est remis à zéro.
- **Graine fixe** : graine par note = `seed·131 + ⌊pitch⌋ (+ vi·977 en drone)`, donc une même note donne toujours le même timbre. Sinon, graine tirée du générateur global.
- **Enveloppe** linéaire attaque/release (ms), vélocité mémorisée au note-on.
- **Mode Drone** : les `nd` premières voix jouent sans MIDI, à la hauteur `dpitch + detune_cents·0,01·cpos`, avec cpos réparti dans [−1, 1]. Les voix en drone ignorent le MIDI.
- **Suivi de hauteur** : si f0 change en cours d'événement (modulation de Hauteur), on multiplie l'incrément courant et l'ancien par `f0/f0_précédent`.
- **Stéréo** : pan fixe par voix (−1, 1, −0,33, 0,33) × Largeur, loi en racine carrée.
- **Sortie** : filtre anti-continu (`y = x − x1 + 0,995·y1`, protégé NaN) puis `tanh(· × vol·0,02)`.
- **Dirty/Clean** (0–100 %) :
  - `kb = clamp(c/50, 0, 1)` : dose de PolyBLEP sur rampes et carré ;
  - `ka = clamp((c−50)/25, 0, 1)` : dose de PolyBLAMP sur le triangle (coins à 0,25/0,75, saut de pente ±8, correction `ka·8·dt·(blamp(p−0,75) − blamp(p−0,25))`) et fondu minimal de `ka·8` échantillons aux jonctions ;
  - **c ≥ 75 %** : suréchantillonnage ×2 (le moteur tourne à 2·SR, les longueurs sont remises à l'échelle quand le taux change), puis décimation par un filtre FIR demi-bande de 47 coefficients (remez, bandes 0–0,2 / 0,3–0,5, environ 82 dB ; coefficients dans le code).
  - Mesures (Python, rampe à 2,6 kHz, 48 kHz) : aliasing −12 dB (Dirty), −28 dB (BLEP), −44 dB (×2). Triangle : BLAMP +3 à 4 dB seulement, ×2 environ −52 dB.
  - Le repli (mode Décalage) n'est pas corrigé directement.

## 6. Pièges rencontrés (à éviter dans le portage)

- **Mémoire non initialisée → NaN → silence permanent** (le filtre anti-continu reste bloqué en NaN). Tout initialiser explicitement, et garder des garde-fous NaN par voix et en sortie.
- **Sous Max** : le compilateur gen~ en mode runtime refuse certaines boucles dans des `if` (sans objet en C++). Les fichiers externes `.js` n'étaient pas trouvés par Live (sans objet en VST).
- **Mapping Live** : appliquer la prise de contrôle avec un délai (`deferlow`) après la notification. Utile seulement si on fait une version Live/Max.
- **Paramètres du moteur** lus seulement à la création d'un événement, sauf Prof./Offset/Volume (immédiats) et Hauteur (suivi continu). Prévoir un lissage des paramètres continus dans le VST.

## 7. Pistes demandées par l'utilisateur (pas encore faites)

- Silence en mode **Tenue** pour le LFO (la courbe se fige au lieu de revenir au centre).
- **Sauvegarde du mapping** (dans le VST : état du plugin).
- **Idées rythmiques et glitch** proposées : graine par pas en séquence qui boucle, probabilité de silence par note, durées d'événements calées sur le tempo.

## 8. Démarche conseillée

1. Porter d'abord **RandSynth** (VST3 instrument, JUCE) : c'est le port le plus direct, sans le problème de la cible de modulation.
2. Écrire le moteur en C++ pur, indépendant de JUCE, et le tester hors DAW contre `reference/rand_ref.py` : même graine et mêmes paramètres, même signal à la précision double près. Les cas sont dans `CASES` en bas du fichier ; les vecteurs sont dans `reference/vectors/`. LFO = courbe brute du moteur (sans Avance ni slots). Synthé = canal gauche après `tanh`, MIDI appliqué au début de l'échantillon indiqué, allocation des voix selon le modèle de `[poly 4 1]`.
3. Lire la position du transport via `AudioPlayHead` (tempo, lecture) pour Sync et le reset.
4. Trancher avec l'utilisateur la sortie de RandLFO (section 4) avant de le coder.
