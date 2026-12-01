# Manuel des plugins — RandSynth, RandSynth FX, RandGuitar, RandFlamenco, Makam Shifter

> Export du doc « Manuel des plugins » (29 nov. 2026). Il décrit RandSynth / RandSynth FX / RandGuitar v0.6 et Makam Shifter v0.2, avec l'interface d'avant la v0.8. Pour le coupe-bas (v0.6.1), les presets (v0.7), la nouvelle interface (v0.8), RandSpark (v0.9), RandFlamenco et RandTaraf (v0.10), voir le [README](../README.md) à la racine.

## Vue d'ensemble

Quatre plugins, tous pensés pour une guitare : deux synthés aléatoires (instrument et effet), un effet aléatoire pour la guitare elle-même, et un décaleur microtonal pour jouer des makams. Tous existent en VST3 et en application autonome (Standalone) ; Makam Shifter existe aussi en AU sur Mac.

| Plugin | Version | Où le poser dans Live | Ce qu'il fait |
| --- | --- | --- | --- |
| RandSynth | 0.6.0 | piste MIDI (instrument) | synthé à 4 voix dont les formes d'onde changent au hasard à chaque « événement » ; LFO interne, vocodeur, suivi de hauteur ; la guitare arrive par le sidechain |
| RandSynth FX | 0.6.0 | piste audio de la guitare (effet) | le même synthé, mais la guitare est l'entrée de la piste : elle module le vocodeur, joue le synthé par le suivi de hauteur, et passe en direct |
| RandGuitar | 0.6.0 | piste audio de la guitare (effet) | distorsion aléatoire (une courbe tirée au sort à chaque événement) et découpeur granulaire sur 8 s de tampon |
| Makam Shifter | 0.2.0 | piste audio de la guitare, en premier effet | reconnaît la note jouée et la décale de quelques cents selon le makam (Mi demi-bémol en Bayati…), avec une attaque douce type oud |

**Lequel choisir**

- Faire sonner un synthé avec la guitare, sur la même piste : **RandSynth FX**.
- Garder la guitare et le synthé sur deux pistes (mixage séparé, synthé joué aussi au clavier) : **RandSynth** sur une piste MIDI, guitare en sidechain. Le panneau Sidechain d'un instrument VST3 dans Live 11 n'a pas été vérifié ; s'il n'apparaît pas, utiliser RandSynth FX.
- Transformer le son de la guitare elle-même (saturation qui change, hachage, grains rejoués) : **RandGuitar**.
- Jouer des quarts de ton ou des komas sur une guitare à frettes : **Makam Shifter**, toujours en premier sur la piste.

Le vocabulaire commun : un **événement** est une tranche de temps de durée tirée au sort (entre une durée min et max, ou calée sur le tempo, ou sur les attaques de la guitare) ; à chaque événement, le plugin tire de nouveaux réglages. La **graine** fixe la suite de tirages : avec *Graine fixe*, le même passage rejoue la même suite à chaque lancement du transport ou à chaque Reset.

## Installation

Les plugins sont livrés en sources : on les compile une fois, puis on copie les fichiers `.vst3` dans le dossier VST3 du système. Deux projets : `RandSynth_VST_v0.6.0.zip` (RandSynth, RandSynth FX, RandGuitar) et `MakamShifter_v0.2.zip`.

### Compiler sous Windows

1. Installer **Build Tools for Visual Studio 2026** (charge de travail « Développement Desktop en C++ ») et **Git**. Avec VS Code, ajouter l'extension **CMake Tools** ; Visual Studio complet marche aussi.
2. Ouvrir le dossier du projet. VS Code : kit « Visual Studio Build Tools 2026 Release – amd64 », variante **Release**, puis **F7**. Visual Studio : configuration **x64-Release**, puis **Générer > Générer tout** (Ctrl+Maj+B).
3. JUCE est téléchargé au premier passage (8.0.10 pour RandSynth, 8.0.4 pour Makam Shifter) : il faut une connexion.

En ligne de commande (invite « x64 Native Tools Command Prompt »), dans le dossier du projet :

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Sans rien installer, le projet RandSynth peut aussi être poussé sur GitHub : l'onglet *Actions* produit l'artefact Windows (`.vst3` et `.exe`).

### Compiler sur Mac

Xcode et CMake, puis les mêmes commandes (`-G Xcode` ou Ninja). Seul Makam Shifter a une cible AU (`MakamShifter_AU`). La compilation sur Mac n'a pas été essayée.

### Où sont les fichiers produits

| Plugin | VST3 | Standalone (Windows) |
| --- | --- | --- |
| RandSynth | `build/RandSynth_artefacts/Release/VST3/RandSynth.vst3` | `build/RandSynth_artefacts/Release/Standalone/RandSynth.exe` |
| RandSynth FX | `build/RandSynthFX_artefacts/Release/VST3/RandSynth FX.vst3` | `…/Standalone/RandSynth FX.exe` |
| RandGuitar | `build/RandGuitar_artefacts/Release/VST3/RandGuitar.vst3` | `…/Standalone/RandGuitar.exe` |
| Makam Shifter | `build/MakamShifter_artefacts/Release/VST3/Makam Shifter.vst3` | `…/Standalone/Makam Shifter.exe` |

Un `.vst3` est un dossier : le copier en entier. Le runtime C++ est lié statiquement, rien d'autre à installer sur une autre machine.

### Rassembler les fichiers compilés (script)

`tools\collecter_binaires.bat` (double-clic) copie tous les `.vst3` et `.exe` compilés par Visual Studio (gamme Rand et Makam Shifter, configuration Release) dans `compiled_latest\VST3` et `compiled_latest\Standalone`. Il fouille `build\`, `MakamShifter\build\` et `out\build\` (Visual Studio en mode « Ouvrir un dossier »), et remplace les anciennes versions.

```
tools\collecter_binaires.bat D:\Musique\Plugins          (dossier de destination au choix)
tools\collecter_binaires.bat D:\Musique\Plugins Debug    (autre configuration)
powershell -ExecutionPolicy Bypass -File tools\collecter_binaires.ps1 -Destination D:\Plugins -InstallVst3
```

`-InstallVst3` copie en plus les `.vst3` dans `C:\Program Files\Common Files\VST3\` (demande les droits administrateur) ; il reste à relancer l'analyse des plugins dans Live.

### Installer dans Live

1. Copier les `.vst3` dans `C:\Program Files\Common Files\VST3\` (Mac : `~/Library/Audio/Plug-Ins/VST3/`, l'AU dans `~/Library/Audio/Plug-Ins/Components/`).
2. Live : **Préférences > Plug-Ins**, activer « Utiliser le dossier système VST3 », puis **Relancer l'analyse**.
3. Les plugins apparaissent dans le navigateur, rubrique Plug-Ins, sous le fabricant « D » (Makam Shifter) et sous RandSynth (les trois autres).

### Carte son et latence

- Tampon de 64 ou 128 échantillons pour jouer en direct (Préférences > Audio). Sous Windows, utiliser le pilote ASIO de la carte son.
- Latence ajoutée par les plugins, annoncée à Live (qui la compense à l'enregistrement) : RandSynth 12 échantillons en ×2 (0 sinon) ; RandGuitar 28 échantillons quel que soit le réglage ; Makam Shifter = l'anticipation, 5 ms par défaut.

## Commun à tous les plugins Rand

- **Onglets** : les plugins à plusieurs pages (RandSynth, RandSynth FX, RandFlamenco) affichent leurs pages en haut à gauche, sous le nom du plugin. La page active est soulignée.
- **Aide contextuelle** : la barre du bas décrit le réglage survolé (rôle, plage, valeur par défaut, valeur actuelle). Le bouton **?** ouvre l'aide générale du plugin ; un clic la ferme.
- **Potards modulés** (RandSynth, RandSynth FX) : un réglage visé par un slot du LFO bouge en direct avec la modulation ; un petit triangle marque la valeur réglée.

## RandSynth et RandSynth FX

Un synthé à 4 voix dont chaque voix enchaîne des événements : à chaque événement, une forme d'onde, une amplitude et un petit écart de hauteur sont tirés au sort. Les deux plugins ont le même moteur et la même interface ; seul le chemin de la guitare change.

|  | RandSynth (instrument) | RandSynth FX (effet) |
| --- | --- | --- |
| Piste Live | MIDI | audio (la guitare) |
| Notes | MIDI, Drone, ou suivi de hauteur | MIDI reçu par « MIDI To », Drone, ou suivi de hauteur |
| Guitare | entrée sidechain (panneau Sidechain du plugin) | entrée de la piste |
| Réglage de la guitare en direct | Sidechain (dry), 0 % par défaut | Guitare, 100 % par défaut |

### Le moteur en bref

- **Événement** : sa durée se compte en périodes de la note (Pér. min → Pér. max). À 220 Hz, 8 périodes font 36 ms : le timbre change plusieurs dizaines de fois par seconde, d'où le grain très vivant.
- **Forme** : tirée selon 6 poids (sinus, triangle, rampe montante, rampe descendante, carré, silence). Tous les poids à 0 = sinus.
- **Enchaînement** : chaque événement repart de la dernière valeur de sortie (pas de saut). Départ *Phase* raccorde aussi la pente ; *Décal.* décale la forme, et Rappel ramène vers zéro.
- **Graine** : avec Graine fixe, une même note MIDI donne toujours le même timbre ; sans, chaque note est différente.
- **Voix** : 4 voix, la plus anciennement relâchée est réutilisée. Chaque voix a son pan fixe, écarté par Largeur.

### Page SYNTHÉ

| Section | Réglage | Plage (défaut) | Effet |
| --- | --- | --- | --- |
| Événements | Pér. min / Pér. max | 0,25–256 périodes (1 / 8) | durée d'un événement, en périodes de la note |
|  | Distribution | Log, Expo (Log) | Log : durées réparties uniformément en log ; Expo : beaucoup de courtes, quelques longues |
|  | Entières | Off/On (Off) | arrondit la durée à un nombre entier de périodes (son plus stable, plus « numérique ») |
|  | Lissage | 0–50 % (10 %) | fondu entre deux événements, en part de la durée ; 0 = pente cassée, plus brillant |
| Hauteur | Dispersion | 0–24 demi-tons (0) | écart de hauteur tiré à chaque événement, de ±Dispersion |
|  | Harmoniques | Off/On (Off) | arrondit cet écart à une harmonique (×2, ×3…) ou une sous-harmonique (÷2, ÷3…) |
| Amplitude | Amp min / Amp max | 0–100 % (30 / 100) | amplitude tirée à chaque événement |
| Départ | Départ | Décal., Phase (Phase) | façon de raccorder un événement au précédent |
|  | Rappel | 0–100 % (30 %) | mode Décal. : probabilité que l'événement reparte vers zéro (évite que le signal colle d'un côté) |
| Enveloppe | Attaque / Release | 0,5–2000 ms (5) / 1–5000 ms (200) | enveloppe linéaire de chaque note |
| Formes | Sinus, Triangle, Rampe montante, Rampe descendante, Carré, Silence | 0–100 % chacun (100, 100, 100, 100, 0, 0) | poids du tirage de forme ; Silence crée des trous rythmiques |
| Drone | Drone | Off/On (Off) | les voix jouent sans MIDI, en continu |
|  | Hauteur drone | notes MIDI 24–108 (48, affiché C2) | note du drone, continue (pas seulement des demi-tons) |
|  | Désaccord | 0–100 c (12) | écart entre les voix du drone, réparti de −Désaccord à +Désaccord |
|  | Voix drone | 1–4 (2) | nombre de voix prises par le drone ; les autres restent au MIDI |
| Sortie | Dirty/Clean | 0–100 % (50 %) | anti-repliement : 0 = brut, replié et dur ; 50 = PolyBLEP (rampes, carré) ; 100 = + PolyBLAMP (triangle) |
|  | Suréchantillonnage | Off, ×2 (Off) | moteur à double fréquence (−44 dB de repliement au lieu de −28) ; 12 échantillons de latence ; non automatisable |
|  | Largeur | 0–100 % (50 %) | écart stéréo des 4 voix ; 0 = mono centré |
|  | Volume | 0–100 % (50 %) | volume avant la saturation douce de sortie |

En haut à droite : **Graine** (0–9999, défaut 1) et **Graine fixe** (On), puis les 4 voyants de voix. L'écran central montre la sortie (page Synthé), la courbe du LFO, les bandes du vocodeur ou la hauteur suivie, selon la page.

### Page LFO

Un LFO aléatoire interne, le moteur de RandLFO : lui aussi enchaîne des événements, chacun avec sa forme, sa fréquence et son amplitude.

| Réglage | Plage (défaut) | Effet |
| --- | --- | --- |
| Durée min / max | 10 ms–60 s (250 ms / 2 s) | durée d'un événement du LFO |
| Distribution | Log, Expo (Log) | comme sur le synthé |
| Sync / Grille | Off ; 1/32 à 1 mesure (1/4) | durées arrondies à la grille du tempo de Live |
| Mode fréq. | Hz, Cycles (Hz) | Hz : fréquence tirée entre Fréq min et max ; Cycles : nombre de cycles par événement |
| Fréq min / max | 0,01–40 Hz (0,2 / 4) |  |
| Cycles min / max | 0,05–32 (0,5 / 2) |  |
| Amp min / max | 0–100 % (30 / 100) |  |
| Départ, Rappel, Lissage | Décal. (défaut ici), Phase ; 30 % ; 20 % | comme sur le synthé |
| 6 poids de forme | 0–100 % | Silence ramène le LFO au centre |
| Graine / Graine fixe / Reset | 1, On | avec Graine fixe, Reset et le lancement du transport rejouent la même courbe |
| Mode | Global, Par voix (Global) | Par voix : un LFO par voix, relancé à chaque note |

**3 slots de modulation** : Cible, Prof. (−100 à +100 %), Offset (50 %). Avec Offset 50 %, le potard reste la valeur centrale et Prof. 100 % balaie ± la moitié de la plage. Plusieurs slots sur une même cible s'additionnent.

- Cibles appliquées en continu (lissées 2 ms) : Hauteur, Volume, Largeur, Dirty/Clean, Désaccord, **Voc. Formants**.
- Cibles lues au début de chaque événement du synthé : Dispersion, Pér. min/max, Amp min/max, les 6 poids, Rappel, Lissage.
- Voc. Formants suit toujours le LFO global, même en mode Par voix.
- À l'écran, chaque potard ou fader ciblé suit la modulation en direct (LFO global, ou celui de la voix 1 en mode Par voix) ; le triangle blanc marque la valeur réglée, celle que l'on tourne.

### Page VOCODEUR

Un banc de filtres : les bandes d'un signal « pilote » ouvrent les mêmes bandes du synthé.

| Section | Réglage | Plage (défaut) | Effet |
| --- | --- | --- | --- |
| Banc | Vocodeur | Off/On |  |
|  | Bandes | 8, 16, 24, 32 (16) | plus de bandes = plus intelligible, plus fin |
|  | Fréq min / max | 20–2000 Hz (100) / 1–20 kHz (8 kHz) | étendue du banc |
|  | Largeur | 0,25–4 × (1) | 1 = bandes jointives ; plus large = plus doux, moins précis |
|  | Formants | ±24 demi-tons (0) | décale les bandes du synthé : voix plus grave ou plus aiguë |
| Enveloppe | Attaque / Release | 0,1–200 ms (5) / 1–2000 ms (60) | vitesse des enveloppes ; release long = traînées, nappes |
|  | Aplatissement | 0–100 % (50 %) | égalise les bandes du synthé pour qu'un drone pauvre remplisse tout le banc ; fort = son pointu, crêtes hautes |
|  | Niveau auto | Off/On (On) | le vocodé suit le niveau moyen du pilote (guitare) ou du synthé (sources internes) |
| Pilotage | Source | Guitare, Voyelles (LFO), Bruit (aléatoire) | ce qui ouvre les bandes |
|  | Voyelle | A → U (A) | position centrale (Voyelles) |
|  | Vitesse / Prof. / Forme | 0,02–20 Hz (0,5) / 0–100 % (50 %) / Sinus, Triangle, Aléatoire | LFO propre au vocodeur ; Prof. 100 % = ±2 voyelles |
|  | Vit. bruit / Densité | 0,1–50 Hz (4) / 0–100 % (50 %) | Bruit : rythme des ouvertures et part des bandes ouvertes |
| Sortie | Sibilances | 0–100 % (0) | hautes fréquences de la guitare passées directement (attaques, bruits de médiator) |
|  | Mix | 0–100 % (100 %) | synthé seul ↔ vocodé |
|  | Guitare / Sidechain | 0–100 % (100 % FX, 0 % instrument) | guitare en direct dans la sortie |
|  | Gain | ±24 dB (0) |  |

Avec Voyelles ou Bruit, le vocodeur se pilote seul : pas besoin de guitare. Le niveau auto vise alors le niveau du synthé sans dépasser ses crêtes ; avec Aplatissement au-delà de 25 %, le son baisse beaucoup (−14 à −19 dB à 50 %) : remonter Gain, ou baisser l'aplatissement.

### Page SUIVI

La guitare joue le synthé, sans MIDI. Monophonique, du Ré grave (Drop D) au Mi aigu de la 24e case. Le suivi remplace le MIDI tant qu'il est actif.

| Réglage | Plage (défaut) | Effet |
| --- | --- | --- |
| Suivi | Off/On |  |
| Sensibilité | −70 à −10 dB (−45) | seuil de jeu ; juste au-dessus du bruit de la guitare au repos |
| Confiance | 0–100 % (60 %) | exigence de périodicité avant de jouer une note |
| Legato | Rejoue, Glisse (Rejoue) | Rejoue : un hammer-on ou pull-off relance une note ; Glisse : tout passe en glissement de hauteur |
| Glisse | 0–1000 ms (0) | portamento |
| Quantif. | Off, Demi-ton (Off) | Off : bends et vibrato suivis ; Demi-ton : hauteur ramenée au demi-ton |
| Octave / Transpo | ±2 / ±12 (0) | décale la note jouée par le synthé |

Délai avant la note : environ 10 ms sur les cordes aiguës, 16 à 18 ms en moyenne, 30 à 34 ms sur le Mi et le Ré graves. La vélocité vient de la force d'attaque. Les notes alternent entre les voix, donc entre gauche et droite : Largeur à 0 pour un son centré.

## RandGuitar

Un effet pour la guitare elle-même, en deux modules en série : une distorsion qui change de courbe à chaque événement, et un découpeur qui rejoue des grains pris dans les 8 dernières secondes. Chaque module a sa propre horloge d'événements. Latence fixe de 28 échantillons, annoncée à Live.

### Réglages globaux (en haut à droite)

| Réglage | Plage (défaut) | Effet |
| --- | --- | --- |
| Ordre | Distorsion → Granulaire, Granulaire → Distorsion | grains de son saturé, ou saturation de grains |
| Graines (Reset) | bouton | relance les deux horloges sur leur graine |
| Seuil att. | −70 à −10 dB (−50) | niveau minimal pour compter une attaque (mode Attaque) |
| Sens. att. | 0–100 % (95 %) | sensibilité du détecteur d'attaques ; haute pour attraper les notes douces jouées après des fortes |
| Sortie | −24 à +12 dB (0) |  |

### Déclenchement (une section par module)

| Réglage | Plage (défaut distorsion / granulaire) | Effet |
| --- | --- | --- |
| Mode | Libre, Tempo, Attaque (Libre) | Libre : durées tirées entre min et max ; Tempo : durées en multiples de la Grille, calées sur le transport de Live ; Attaque : un événement à chaque note jouée |
| Durée min / max | 1 ms–10 s (100 / 800 ms) ; 5 ms–4 s (80 / 400 ms) | en granulaire, c'est la longueur des grains |
| Distrib. | Log, Expo (Log) |  |
| Grille | 1/32 à 1 mesure (1/16) | mode Tempo |
| Lissage | 0–500 ms (10 ms) | fondu entre deux événements (au moins 2 ms) |
| Graine : Valeur / Fixe / Module | 1 ; On | chaque module a sa graine ; Fixe : même suite à chaque Reset ; Module : allume ou coupe le module (Dist. On / Gran. On) |

### Page DISTORSION

À chaque événement, une famille de courbe est tirée selon les poids, puis un drive, un biais, un ton et un paramètre propre à la courbe. **La LED sous chaque fader de famille s'allume quand cette famille est tirée** : on voit la distorsion changer de courbe au fil des événements.

| Réglage | Plage (défaut) | Effet |
| --- | --- | --- |
| Saturation | 0–100 % (100) | tanh, chaude |
| Écrêtage | 0–100 % (60) | coupure dure |
| Repli | 0–100 % (40) | wavefolder, métallique |
| Asym. | 0–100 % (60) | courbe dissymétrique (harmoniques paires, type ampli à lampe poussé) |
| Redress. | 0–100 % (30) | redressement : octave au-dessus, son de fuzz « octavia » |
| Bits/Fréq. | 0–100 % (20) | réduction de bits et de fréquence d'échantillonnage |
| Silence | 0–100 % (0) | passe le son clair : alterne propre / saturé |
| Drive min / max | −12 à +48 dB (+6 / +30) | gain d'entrée tiré par événement |
| Biais | 0–100 % (40 %) | dissymétrie maximale tirée |
| Ton min / max | 200 Hz–20 kHz (2 / 12 kHz) | passe-bas tiré par événement |
| Compens. | Off/On (On) | garde un niveau proche d'une courbe à l'autre (±1,8 dB mesuré) |
| Qualité | Dirty ×1, Clean ×2, Clean ×4 (×4) | suréchantillonnage : repliement −16 / −36 / −48 dB ; latence identique ; non automatisable, à régler hors prise |
| Mix / Niveau | 0–100 % (100) / ±24 dB |  |

### Page GRANULAIRE

Un tampon de 8 s enregistre la guitare en permanence. À chaque événement, un grain est lu un peu en arrière, à une vitesse et dans un sens tirés au sort. **L'écran TAMPON** (panneau TAMPON & SORTIE) montre les 8 dernières secondes de guitare (la plus récente à droite), la zone teintée où les grains vont chercher (Recul min / max), un trait par couche pour le grain en lecture, et GEL quand le tampon est figé.

| Réglage | Plage (défaut) | Effet |
| --- | --- | --- |
| Recul min / max | 0,01–8 s (0,05 / 2 s) | jusqu'où le grain va chercher dans le passé |
| Vitesse min / max | ±24 demi-tons (−12 / +12) | transposition du grain |
| Harm. | Off/On (On) | vitesses limitées aux intervalles consonants (octaves, quintes…) |
| Envers | 0–100 % (25 %) | probabilité qu'un grain soit lu à l'envers |
| Enveloppe | Aléatoire, Plate, Hann, Percussive, Inverse | forme de chaque grain |
| Gain min / max | −24 à +6 dB (−6 / 0) |  |
| Silence | 0–100 % (0) | probabilité qu'un grain soit muet : trous rythmiques |
| Couches | 1–4 (1) | grains superposés, chacun avec ses tirages |
| Gel | Off/On | fige le tampon : on rejoue ce qui y est, la guitare continue à côté |
| Mix / Niveau | 0–100 % (60 %) / ±24 dB |  |

Un grain ne dépasse jamais la tête d'enregistrement : il ne lit pas le « futur ». CPU mesuré : granulaire 4 couches environ 1,5 % d'un cœur, distorsion ×4 environ 4,5 à 7 %.

## RandFlamenco : motifs rythmiques personnalisés

Onglet **MOTIFS** : chaque palo (soleá, bulería, alegrías, seguiriya, tangos, rumba, samba, partido alto) a son motif d'origine, et peut recevoir un motif **PERSO**.

- **Grille** : une colonne par pas du cycle (croches ; doubles croches en samba), les numéros des temps comptés comme le palo (le 12 en tête en bulería), le pas en cours éclairé.
- **Ligne ACCENTS** : un bloc par temps. Les accents perso servent au métronome (clic fort), à l'horloge du compás et au suivi SEGUIR, qui aligne le premier temps sur eux.
- **Lignes d'instruments** : palmas claras, palmas sordas, cajón grave, cajón slap (samba : surdo, tamborim, ganzá, agogô). Clic : `.` → `x` (faible) → `X` (fort) → `?` (coup possible, tiré selon VARIATION). Clic droit ou Ctrl : en arrière. Glisser : peint la même valeur.
- **ORIGINE / PERSO** : bascule le palo entre son motif d'origine et le motif perso. Toute modification passe le palo en PERSO (le motif d'origine est copié d'abord). **COPIER L'ORIGINE** repart du motif d'origine, **TOUT EFFACER** d'une grille vide.
- PALMEROS, VARIATION, REMATE et HUMAIN s'appliquent aussi au motif perso ; SON choisit les instruments qui jouent (le clic suit les temps et leurs accents).
- Les motifs perso sont enregistrés avec la session (état du plugin) et avec les presets enregistrés ; un preset sans motif perso remet les motifs d'origine. Le nombre de temps et la subdivision restent ceux du palo.

## Makam Shifter

On joue la frette normale, le plugin reconnaît la note et la décale de la valeur prévue pour sa classe de hauteur (par ex. Mi → −50 c en Bayati sur Ré). Le son entier est retardé de l'anticipation (5 ms) : une note reconnue avant ce délai est décalée dès sa première période, les autres glissent vers leur décalage sous une attaque douce qui masque l'attente.

### Table de décalage et presets

- **12 curseurs** (Do … Si) : décalage en cents de chaque classe de hauteur, −100 à +100 c. Double-clic = 0. La note reconnue s'allume.
- **Preset + tonique + Appliquer** remplit les 12 curseurs. Presets : Rast, Bayati, Saba, Sikah, Huzam, Iraq (arabe, quarts de ton −50 c) ; Rast et Uşşak turcs (théorie AEU, en komas, valeurs indicatives) ; Quart de ton partout ; Tempéré. 1 koma ≈ 22,6 c.
- **En haut** : la note reconnue, son décalage, sa fréquence, et le **temps de décision** de la dernière note avec le chemin pris (rapide, note répétée, YIN de secours, legato).

### Section JEU

| Réglage | Plage (défaut) | Effet |
| --- | --- | --- |
| Pédale (manuel) | Off/On | ajoute le décalage Manuel à toutes les notes ; aussi par CC64 (sustain) envoyé au plugin |
| Manuel | ±100 c (−50) |  |
| Mémoire de note répétée | Off/On (On) | une note rejouée est reconnue dès ~1,2 période |
| La réf. | 415–466 Hz (440) |  |
| Seuil | −80 à −20 dB (−50) | juste au-dessus du bruit de la guitare au repos |
| Sens. attaque | +3 à +12 dB (+6) | plus bas = attaques au doigt mieux vues ; plus haut = moins de fausses attaques |
| Accordage | Standard, Drop D, DADGAD, Oud sur guitare (Do Fa La Ré Sol Do), Personnalisé | fixe la note la plus grave reconnue |
| Grave (personnalisé) / Aigu | notes MIDI (Mi2 / Mi6) | tessiture ; Grave ne sert qu'en Personnalisé |

### Section ATTAQUE

| Réglage | Plage (défaut) | Effet |
| --- | --- | --- |
| Attendre la décision | Off/On (On) | volume ≤ −6 dB tant que la note n'est pas reconnue (au plus 30 ms) |
| Durée | 0–60 ms (20) | attaque douce à chaque note ; 0 = attaque normale |
| Profondeur | −40 à 0 dB (−18) | volume au début de l'attaque |
| Couleur de départ | 500 Hz–8 kHz (1,5 kHz) | passe-bas à l'attaque, qui s'ouvre jusqu'à 8 kHz puis disparaît |
| Glissement | 0–40 ms (12) | durée d'un changement de décalage (legato, pédale, preset) |
| Anticipation | 0–12 ms (5) | latence annoncée à Live ; plus = notes graves mieux masquées ; non automatisable, la changer coupe le son 6 ms |

### Section OUD

| Réglage | Plage (défaut) | Effet |
| --- | --- | --- |
| Couleur oud | Off/On (Off) | cordes doublées, caisse (+3 dB vers 250 Hz, −4 dB vers 3,5 kHz, coupe-bas 70 Hz), sustain raccourci |
| Mélange | 0–1 (1) | son du shifter seul ↔ son coloré |
| Chœur | 0–15 c (5) | désaccord de la 2e voix (même décalage microtonal), 1,2 ms plus tard |
| Sustain | court … long (moyen) | court : décroissance ajoutée dès 200 ms ; moyen : 400 ms ; tout à droite : rien n'est ajouté |

Mesuré sur guitares de synthèse, réglages par défaut : glissement audible ≤ 2 ms à partir de Sol3, ≤ 4,2 ms de Ré 3 à Fa#3, 13 à 14 ms sur le Mi2 (12 ms avec 8 ms d'anticipation). Legato : 17 à 28 ms. Un bend ne change jamais de note : il garde le décalage de la note de départ.

## Utilisation en Standalone

Chaque plugin est aussi livré en application autonome (.exe sous Windows, .app sur Mac). On l'utilise pour jouer sans DAW, régler un son avant une session, tester la guitare et la carte son, ou faire des démos rapides. Le son et les réglages sont exactement ceux du VST3.

### Premier lancement

1. Brancher la guitare sur une entrée instrument (Hi-Z) de la carte son.
2. Ouvrir l'application, puis **Options → Audio/MIDI Settings** (bouton en haut à gauche).
3. Choisir le pilote **ASIO** de la carte (Windows) ou CoreAudio (Mac). Éviter les pilotes « Windows Audio »/DirectSound : trop de latence pour jouer.
4. **Entrée** : activer seulement l'entrée de la guitare (le plugin lit l'entrée 1 ; si la guitare est sur l'entrée 2, désactiver la 1 ou inverser dans le panneau de la carte).
5. **Taille de buffer** : 64 à 128 échantillons à 48 kHz pour jouer confortablement.
6. Cocher **Mute audio input** seulement si le retour direct de la carte est déjà actif (sinon on entend deux fois la guitare, décalée). Dans le cas inverse, couper le monitoring direct de la carte pour n'entendre que le plugin.

Les réglages audio sont mémorisés d'une session à l'autre. **Options → Save/Load current state** enregistre et recharge un son complet dans un fichier.

### Selon le plugin

| Plugin | Entrée utile | Particularités en Standalone |
| --- | --- | --- |
| RandSynth | MIDI (clavier) et/ou guitare | choisir le clavier dans **MIDI Input** ; sans clavier, le synthé joue via le Suivi guitare ou en mode Libre. L'horloge Tempo suit le BPM interne (pas de transport) |
| RandSynth FX | guitare | le vocodeur en source Guitare utilise l'entrée comme modulateur ; les sources Voyelles et Bruit marchent sans rien jouer d'autre que la porteuse |
| RandGuitar | guitare | en mode Tempo, l'horloge suit le BPM interne ; Gel et granulaire utilisables comme en VST |
| Makam Shifter | guitare | le plus simple pour vérifier la reconnaissance : regarder la note et le temps de décision affichés en jouant chaque corde. La pédale de décalage manuel peut venir d'un pédalier MIDI (CC64) |

### Enchaîner plusieurs plugins sans DAW

Le Standalone ne contient qu'un plugin. Pour une chaîne (par ex. Makam Shifter → RandGuitar) sans DAW, utiliser un hôte léger gratuit qui charge des VST3 (Cantabile Lite, LiveProfessor, Element…), ou simplement Live (voir la section suivante).

## Recettes avec guitare dans Ableton Live

### Mise en place commune

- **Préférences → Audio** : pilote ASIO, buffer 64–128, 48 kHz. Activer « Compensation de latence des devices » (par défaut).
- **Piste guitare** : piste audio, Entrée = l'entrée de la guitare en **mono** (1 seul canal, pas la paire stéréo), Monitoring = **In** (ou Auto avec la piste armée).
- Couper le monitoring direct de la carte son pour n'entendre que Live.
- Garder un **Tuner** de Live avant les plugins de suivi : une guitare juste améliore la reconnaissance.
- **Makam Shifter toujours en premier** dans la chaîne : il doit recevoir la guitare sèche, sans distorsion ni délai devant.

### 1. Guitare oud : Makam Shifter + réverbération

Chaîne : `Makam Shifter → EQ Eight → Hybrid Reverb`.

- Preset **Bayati**, tonique Ré, Appliquer. Couleur oud On, Chœur 5–8 c, Sustain court.
- Jouer au médiator, notes détachées, plutôt dans les aigus (réponse la plus rapide).
- EQ : léger creux vers 800 Hz, coupe-haut vers 9 kHz. Réverbération de pièce courte (0,8–1,2 s), 20 % de mix.
- Variante live : mapper **Pédale (manuel)** sur un pédalier (CC64 ou mapping MIDI de Live) pour descendre une note d'un quart de ton à la demande.
- Changer de makam au milieu d'un morceau : automatiser les 12 curseurs dans un clip (enveloppes), ou garder deux pistes avec deux presets et basculer avec les boutons d'activation.

### 2. Makam Shifter → RandGuitar : nuage microtonal

Chaîne : `Makam Shifter → RandGuitar`.

- RandGuitar en granulaire, mode **Tempo** (suit le tempo et le transport de Live), mélange 40–60 %.
- Les grains reprennent les notes déjà décalées : le nuage reste dans le makam.
- Activer **Gel** sur une note longue pour poser un drone dans le mode, puis improviser par-dessus.
- Mapper Gel sur une pédale ou un bouton du contrôleur (clic droit → Map, ou Ctrl/Cmd+M).

### 3. La guitare joue le synthé : RandSynth en suivi

Chaîne sur la piste guitare : `RandSynth FX` (page **Suivi** activée).

- Suivi On, **Quantif.** sur la gamme du morceau pour éviter les notes entre deux. Seuil juste au-dessus du bruit.
- Le synthé suit la hauteur ; les événements aléatoires de RandSynth varient le timbre à chaque note.
- Doser le direct guitare / synthé avec le mix. Synthé seul : mix à fond, guitare en sourdine, jeu en notes simples.
- Jouer monophonique et proprement : les accords ne sont pas suivis.

### 4. Guitare qui parle : vocodeur, source Guitare

La guitare donne l'enveloppe, le synthé donne la porteuse.

- `RandSynth FX` sur la piste guitare, page **Vocodeur**, Pilotage = **Guitare**.
- Porteuse : un son de RandSynth riche (scie, bruit), notes tenues ou bourdon. Gratter en palm-mute ou en rythmique : chaque coup de médiator dessine le spectre.
- Plus de bandes = plus intelligible ; plus de Q = plus « robot ».
- Variante en instrument : RandSynth (instrument) sur une piste MIDI, sidechain = la piste guitare (menu d'entrée sidechain dans le device). On joue la porteuse au clavier pendant que la guitare articule.

### 5. Vocodeur sans modulateur : Voyelles + LFO sur Formants

- Pilotage = **Voyelles**, Vitesse lente (0,2–0,5 Hz), Profondeur 70 %.
- Page LFO : cible **Voc. Formants**, quantité 30–50 % : les formants montent et descendent, effet de bouche qui s'ouvre.
- Sur une guitare en accords tenus (piste guitare + RandSynth FX), donne un chœur vocal qui bouge tout seul.
- Pilotage = **Bruit** : bandes aléatoires échantillonnées-bloquées, Densité basse pour des éclats, haute pour un grain continu. Synchroniser la vitesse au tempo pour un effet rythmique.
- Pour retrouver le même motif à chaque lecture : Graine fixe, le motif repart au démarrage du transport.

### 6. RandGuitar : pad gelé et textures

- Mode **Libre** + Gel : on joue un accord, on gèle, on joue une mélodie sèche par-dessus (mélange à 50 %).
- Mode **Attaque** sur un jeu staccato : chaque attaque déclenche un événement, les variations suivent le rythme de la main droite.
- Distorsion + granulaire en Tempo avec Live en lecture : textures rythmées synchronisées à la batterie.

### 7. Chaîne parallèle avec un Audio Effect Rack

Ctrl/Cmd+G sur les devices pour créer un Rack, puis trois chaînes :

| Chaîne | Contenu | Rôle |
| --- | --- | --- |
| Direct | Amp + Cabinet de Live | la guitare normale |
| Oud | Makam Shifter (Couleur oud) | doublure microtonale |
| Nuage | RandGuitar granulaire Gel, Reverb | fond |

Attention : la chaîne Makam est retardée de 5 ms ; Live compense la latence entre chaînes du Rack, donc le direct est retardé lui aussi. Pour garder le direct sans latence, mettre Makam sur une piste séparée qui reçoit la guitare (Entrée = piste guitare, Post FX ou Pre FX).

### 8. Resampling et enregistrement

- Pour garder la guitare sèche et pouvoir changer les réglages ensuite : enregistrer la piste guitare avec les plugins en place (Live enregistre l'entrée brute, les plugins restent actifs à la lecture).
- Pour figer un résultat aléatoire qu'on aime : nouvelle piste audio, Entrée = **Resampling** ou la piste guitare (Post FX), enregistrer. Ou clic droit → Freeze puis Flatten.
- Graine fixe dans RandSynth/RandGuitar : la même suite d'événements à chaque lecture depuis le début, utile pour un mixage reproductible.

### Flux du signal

```
Guitare (mono) → [Tuner] → Makam Shifter → RandSynth FX (Suivi / Vocodeur) → RandGuitar → Reverb → Sortie
                                    ↑
                         RandSynth (instrument) ← sidechain de la piste guitare
```

Makam en tête, les effets aléatoires après, la spatialisation en dernier.

## Dépannage et limites

### Problèmes courants

| Symptôme | Cause probable | Solution |
| --- | --- | --- |
| Le plugin n'apparaît pas dans Live | VST3 mal placé ou dossier VST3 système désactivé | copier le .vst3 dans `C:\Program Files\Common Files\VST3` (Mac : `~/Library/Audio/Plug-Ins/VST3`), Préférences → Plug-ins → activer « Use VST3 System Folders », Rescan |
| Aucun son de la guitare | entrée stéréo avec la guitare sur l'autre canal, ou monitoring Off | entrée mono sur le bon canal, Monitoring In |
| Guitare entendue deux fois, décalée | monitoring direct de la carte + monitoring de Live | couper l'un des deux |
| Le suivi ou Makam ne reconnaît pas les notes | Seuil trop haut, signal trop faible, guitare désaccordée, distorsion avant le plugin | baisser le Seuil, monter le gain d'entrée, accorder, placer le plugin en premier |
| Fausses notes au relâchement | bruit de fin de note au-dessus du seuil | monter le Seuil, étouffer les cordes |
| Makam : attaques au doigt ratées | Sens. attaque trop haute | la descendre vers +3/+4 dB |
| Makam : grave qui « glisse » au début | décision lente sur le Mi2 | monter Anticipation à 8 ms, ou Attendre la décision On |
| Makam : mauvaise note sur un bend | normal : la note de départ est gardée | rejouer la note cible plutôt que la bender |
| Vocodeur trop faible en Voyelles/Bruit | Aplatir élevé, peu de bandes actives | baisser Aplatir, monter le gain de sortie |
| Craquements | buffer trop petit, CPU saturé | buffer 128–256, geler les autres pistes |
| Aléatoire différent à chaque lecture | Graine fixe désactivée | activer Graine fixe |
| Mode Tempo ne suit pas | transport de Live arrêté | lancer la lecture ; en Standalone, régler le BPM interne |

### Limites connues

- **Monophonique** : le Suivi de RandSynth et Makam Shifter ne gèrent qu'une note à la fois. Un accord donne une note au hasard ou rien.
- **Makam** : sur le Mi2 à l'anticipation par défaut, 13 à 14,5 ms de glissement (objectif 12 ms) ; legato 17 à 28 ms. Les bends ne changent pas de décalage.
- **Makam** : les valeurs turques (komas) des presets sont indicatives ; ajuster à l'oreille selon l'école.
- **Vocodeur, sources internes avec Aplatir élevé** : niveau RMS bas et crêtes isolées jusqu'à +3,5 dBFS. Mettre un Limiter après si on pousse ces réglages.
- **Latences** : Makam ajoute l'anticipation (5 ms par défaut), annoncée à l'hôte et compensée par Live.

### Ce qui n'a pas été vérifié

Tous les plugins ont passé les tests automatiques (compilation, tests unitaires, vérifications d'hôte, pluginval en sévérité 10), et les mesures de Makam viennent de guitares de synthèse. Rien n'a encore été essayé dans Ableton Live ni avec une vraie guitare : les recettes ci-dessus décrivent l'usage prévu, les réglages conseillés sont des points de départ à confirmer à l'oreille. Signaler toute différence (reconnaissance, niveaux, latence) pour corriger les valeurs par défaut.
