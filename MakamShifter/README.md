# Makam Shifter v0.2 — VST3 / AU / Standalone

Plugin pour guitare jouée note à note : il reconnaît la note et, si elle doit être microtonale dans le makam
choisi (par ex. le Mi en Bayati sur Ré), la décale de quelques cents (−50 c, une koma, ce que vous voulez).
On joue la frette normale, le plugin fait le reste.

**v0.2 : la latence de décision devient inaudible** pour un son à attaque molle de type oud. Le décalage n'arrivait
qu'après 20 à 30 ms en v0.1 : la note glissait de façon audible. Il est maintenant en place sous l'attaque :

| Glissement audible (pire note, guitare de synthèse, 44,1 / 48 / 96 kHz) | Cible | v0.1 | v0.2 |
|---|---|---|---|
| notes à partir de Sol3 | ≤ 2 ms | 65 ms | 2,0 ms |
| Ré3 – Fa#3 | ≤ 6 ms | 504 ms (bend pris pour une autre note) | 4,2 ms |
| Mi2 – Do#3 | ≤ 12 ms | 70 ms | 14,2 ms (12,0 ms avec 8 ms d'anticipation) |
| fausses décisions | 0 | 33 | 0 |
| clics (> 8 kHz, sortie − entrée) | ≤ +3 dB | +3,6 dB | +1,0 dB |
| CPU à 48 kHz | < 5 % | 2,3 % | 1,6 % (2,5 % avec la couleur oud) |

Tout le détail, note par note et par fréquence d'échantillonnage, est dans [`tests/REPORT.md`](tests/REPORT.md),
avec la méthode de mesure, son étalonnage, et les limites restantes.

## Fonctionnement

```
                       ┌─ passe-haut 2 kHz ─> attaque (t0 daté à ±0,5 ms) ─────────────┐
guitare ─┬─> analyse ──┼─ détection rapide : quelle note ? dès 1,5 période après t0 ─────┤ décision datée
         │  (temps n)  └─ YIN, cadre réduit : legato, confirmation ──────────────────────┘ dans le flux
         │                                                                               │
         └─> tampon ─────> flux unique retardé de L (anticipation, 5 ms) <── événements ─┘
                (temps n − L) │
                              ├─> shifter 2 têtes (centré sur L, ratio variable = glissement)
                              ├─> couleur oud (option)
                              └─> attaque douce (gain −18 dB → 0, passe-bas qui s'ouvre) ─> sortie
```

* **Anticipation** : tout le son (sec ou décalé) est retardé de L, annoncé à l'hôte (`setLatencySamples`).
  Une décision prise à t0 + Δ s'applique à partir de la position de t0 dans le flux retardé : si Δ ≤ L
  (notes aiguës), la note est décalée dès sa première période.
* **Détection rapide** (`FastNoteDecider.h`) : on ne cherche pas la hauteur exacte, seulement laquelle des notes
  tempérées est jouée, par corrélation normalisée sur tout ce qui a été joué depuis l'attaque (après 1,5 ms de bruit
  de médiator). Une note est évaluable dès 1,5 période : 4 à 6 ms dans l'aigu, 11 ms pour un Mi3, 20 ms pour un Mi2.
* **Attaque douce** : à chaque attaque, le volume part de −18 dB et le son est assombri, puis tout s'ouvre en 20 ms.
  C'est le son « oud », et cela masque la phase où la note n'est pas encore reconnue. Tant que la décision n'est pas
  prise, le volume reste sous −6 dB (au plus 30 ms).
* **Glissement** : un changement de décalage (legato, pédale, preset) glisse en 12 ms au lieu d'un fondu.
* **Mémoire de note répétée** : une note rejouée est reconnue dès ~1,2 période.
* **Legato** (hammer-on, pull-off, glissé de case en case) : suivi par YIN, cadre réduit autour de la note courante ;
  un bend ne change jamais de note.

## Réglages pour un son oud

Point de départ : **Attaque** Durée 20–30 ms, Profondeur −18 à −24 dB, Couleur de départ 1–1,5 kHz, Attendre la
décision activé ; **Oud** Couleur oud activée, Mélange 1, Chœur 4–7 c, Sustain « moyen ». Pas de réverbération dans
le plugin : la mettre dans le DAW, après.

* **Plus « oud »** : allonger la Durée (30–40 ms) et baisser la Couleur de départ (800 Hz–1 kHz) ; Sustain vers
  « court ». Une attaque plus longue masque aussi mieux la décision dans le grave.
* **Notes graves (corde de Mi, de La)** : monter l'**Anticipation** à 8–10 ms. Le Mi2 a besoin de 20 ms pour être
  reconnu ; avec 5 ms d'anticipation il s'entend ~10 ms non décalé (14 ms mesurés), avec 8 ms : 12 ms mesurés,
  avec 12 ms : 8,5 ms. Le prix : autant de latence de jeu en plus.
* **Jeu plus percussif** (attaque plus franche) : Durée 8–12 ms, Profondeur −10 dB. La phase de reconnaissance est
  alors moins masquée sous Sol3 (réglages non mesurés ; sans attaque douce du tout, 11 à 25 ms de glissement
  mesurés) : compenser par l'Anticipation.
* **Comparer avec une attaque normale** : Durée = 0.
* **Chœur** : à 0 c, les deux voix ne diffèrent que de 1,2 ms (filtre en peigne fixe) ; 4–7 c donne le battement
  lent des cordes doublées ; 10–15 c, un son plus large.
* **Sustain** : « long » (tout à droite) = la guitare n'est pas raccourcie.

## Paramètres

Les paramètres v0.1 gardent leur identifiant (les sessions se rouvrent). « Attaque naturelle » et « Fondu » (v0.1)
sont conservés mais sans effet, et masqués dans l'interface : l'attaque douce et le glissement les remplacent.

| Paramètre | Plage | Défaut | Rôle |
|---|---|---|---|
| Décalage par note (×12) | −100 … +100 c | preset | table de décalage par classe de hauteur |
| Pédale / Manuel | on-off / ±100 c | off / −50 | décalage ajouté à toutes les notes (CC64 aussi) |
| La réf. | 415–466 Hz | 440 | |
| Seuil | −80 … −20 dB | −50 | juste au-dessus du bruit de la guitare au repos |
| Sens. attaque | +3 … +12 dB | +6 | plus bas = plus sensible (attaques au doigt) ; plus haut = moins de fausses attaques |
| Accordage | Standard, Drop D, DADGAD, Oud sur guitare, Personnalisé | Standard | fixe la note la plus grave reconnue |
| Grave (personnalisé) / Aigu | MIDI | Mi2 / Mi6 | tessiture : moins de candidats, moins d'erreurs |
| Mémoire de note répétée | on-off | on | |
| Durée (attaque) | 0–60 ms | 20 | 0 = attaque normale |
| Profondeur | −40 … 0 dB | −18 | volume au début de l'attaque |
| Couleur de départ | 500 Hz–8 kHz | 1,5 kHz | fréquence du passe-bas à l'attaque, s'ouvre jusqu'à 8 kHz puis disparaît |
| Attendre la décision | on-off | on | volume ≤ −6 dB tant que la note n'est pas reconnue (≤ 30 ms) |
| Glissement | 0–40 ms | 12 | durée d'un changement de décalage |
| Anticipation | 0–12 ms | 5 | latence annoncée ; non automatisable |
| Couleur oud / Mélange | on-off / 0–1 | off / 1 | |
| Chœur | 0–15 c | 5 | 2e voix (cordes doublées), même décalage + ce désaccord, 1,2 ms plus tard |
| Sustain | court … long | moyen | raccourcit la tenue de la guitare (oud) |

L'interface affiche la note reconnue, son décalage, et le **temps de décision** de la dernière note (depuis
l'attaque) avec le chemin pris (rapide, note répétée, YIN de secours, legato).

## Compiler

Prérequis : CMake ≥ 3.22, Git, et un compilateur (Xcode sur Mac, Visual Studio 2022 « Développement Desktop C++ »
sur Windows). JUCE 8.0.4 est téléchargé automatiquement (ou `-DJUCE_PATH=/chemin/vers/JUCE`).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target MakamShifter_VST3      # + MakamShifter_AU sur Mac
```

Le plugin se trouve dans `build/MakamShifter_artefacts/Release/VST3/Makam Shifter.vst3` :
* Mac : copier dans `~/Library/Audio/Plug-Ins/VST3/` (l'AU dans `~/Library/Audio/Plug-Ins/Components/`)
* Windows : copier dans `C:\Program Files\Common Files\VST3\`

Version **Standalone** : `--target MakamShifter_Standalone`.

## Tests (moteur seul, sans JUCE)

```bash
g++ -O2 -std=c++17 -ISource -Itests tests/offline_test.cpp -o build/offline_test
python3 tests/run_all.py            # scénarios A-J, 44,1 / 48 / 96 kHz, v0.1 et v0.2 (~2 min)
python3 tests/make_report.py        # -> tests/REPORT.md (+ CPU, étalonnage, tailles de bloc)
python3 tests/make_demos.py         # -> demos/*.wav (A, B, C : entrée, v0.1, v0.2, v0.2 + oud)
g++ -O1 -g -std=c++17 -fsanitize=address,undefined -ISource -Itests tests/fuzz_test.cpp -o build/fuzz_test && build/fuzz_test
```

`run_all.py` accepte `--set clé=valeur` (par ex. `--set lookaheadMs=8`), `--only ABC`, `--sr 48000`.
Python : numpy et scipy.

**Vos enregistrements (DI)** :
```bash
python3 tests/analyze.py detect maguitare.wav           # crée maguitare.notes.txt (attaques + notes), à corriger
build/offline_test --wav maguitare.wav --out runs/maguitare [--preset 1 --root 2] [--set clé=valeur]
python3 tests/analyze.py run runs/maguitare             # métriques par note
```
Le fichier compagnon a une ligne par note : `instant(s) note_MIDI [legato]` ; `0` comme note pour ignorer une
ligne. Les décalages attendus viennent du preset (`--preset`, `--root` : indices de `MakamPresets.h`, Bayati sur
Ré par défaut).

## Utilisation (Ableton Live)

1. Piste audio, entrée = la guitare, monitoring « In ». Mettre Makam Shifter en premier effet
   (avant la distorsion, le chorus, la réverb : la détection a besoin d'un signal propre).
2. Choisir le makam et la tonique, cliquer **Appliquer** → les 12 curseurs se remplissent.
   On peut ensuite ajuster chaque note à l'oreille (double-clic = 0).
3. **Pédale (manuel)** : à mapper sur un footswitch (MIDI Map d'Ableton sur le paramètre, ou CC64 envoyé au plugin).
4. Régler **Seuil** juste au-dessus du bruit de la guitare au repos, et l'**Accordage** si vous n'êtes pas en standard.
5. Taille de buffer de la carte son : 64 ou 128 échantillons. Le plugin ajoute l'anticipation (5 ms par défaut) à la
   latence de jeu ; Live la compense à l'enregistrement. **Régler l'anticipation avant de jouer** : la changer coupe
   le son 6 ms et Live recalcule la compensation.

Presets : Rast, Bayati, Saba, Sikah, Huzam, Iraq (arabe, quarts de ton −50 c) ; Rast et Uşşak turcs (théorie AEU,
en komas, valeurs indicatives) ; « Quart de ton partout » ; « Tempéré ». 1 koma ≈ 22,6 c.

## Vérifié / non vérifié

Vérifié sous Linux (GCC 13, JUCE 8.0.4) : compilation du VST3 et du Standalone **sans avertissement** avec les
drapeaux recommandés de JUCE ; **pluginval niveau 10** réussi, tests d'interface compris ; harnais : 0 allocation
dans `process()`, sortie identique au bit près pour des blocs de 1 à 1024 échantillons et des tailles aléatoires,
fuzz des réglages sans erreur mémoire ni valeur non finie (AddressSanitizer, 22,05 à 192 kHz).

**Pas vérifié** :
* compilation **macOS (Xcode)** et **Windows (MSVC 2022)**, donc pas de build **AU** ;
* test dans un **DAW** ;
* **vraie guitare** : toutes les mesures sont faites sur des guitares de synthèse (Karplus-Strong avec dureté d'attaque,
  surtension, legato, vibrato, bend, bruit, ronflette). Les seuils de décision (score 0,88) sont réglés sur elles ;
* les démos ont été analysées, pas écoutées.

## Limites connues

* **Monophonique** : un accord ou deux cordes qui sonnent ensemble perturbent la détection (le recouvrement de
  80 ms d'une note à −12 dB est géré).
* **Mi2 – Fa2** avec l'anticipation par défaut : ~13–14 ms de glissement audible mesuré (cible 12 ms) ; monter
  l'anticipation à 8 ms.
* **Legato** : 17 à 28 ms (v0.1 : 33 à 36), dont les 12 ms du glissement voulu. Pas d'attaque pour ancrer la
  détection rapide.
* **Bends** : la note reste celle de départ, quelle que soit l'amplitude du bend.
* Le shifter lit jusqu'à L en avance (fenêtre centrée sur l'anticipation) : un transitoire au milieu d'une note
  décalée peut s'entendre jusqu'à ~5 ms trop tôt, à faible niveau. Pour l'attaque suivante, c'est corrigé.
* Dans le grave (sous ~Sol3), le chemin décalé a plus de latence que l'anticipation (une période) : l'étouffement
  d'une note grave décalée arrive jusqu'à une période plus tard (6 à 12 ms sur un Mi2).

Détails et écarts aux instructions (seuils modifiés, avec les mesures qui les justifient) : `tests/REPORT.md`,
sections 8 à 10.

## Pistes d'amélioration

* Relancer la détection rapide sur une « rupture de période » pour le legato (en la distinguant d'un bend).
* TD-PSOLA pour réduire la latence du chemin décalé dans le grave.
* Capteur hexaphonique (Roland GK, Boss) : une détection par corde → polyphonie possible.
* Choix des notes décalées selon le sens de la phrase (montée/descente), comme le Si𝄳 de Rast qui devient Si♭ en descente.
* Import de fichiers Scala (.scl) pour les tempéraments en 53-TET.
