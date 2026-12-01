# Gamme Rand — plugins VST3 / Standalone (JUCE 8)

> Toute la documentation (manuel, cahiers des charges, charte, rapports de tests) est réunie dans [Doc/](Doc/README.md).

Ce dépôt contient la gamme de plugins **Rand** (CMake à la racine) et **Makam Shifter** (projet séparé, dossier
[`MakamShifter/`](MakamShifter/README.md)).

| Plugin | Rôle |
| --- | --- |
| RandSynth / RandSynth FX | synthé stochastique 4 voix, LFO, vocodeur, suivi de guitare |
| RandGuitar | distorsion aléatoire + découpeur granulaire |
| RandSpark | étincelles sonores, glitch humanoïde |
| RandFlamenco | compás vivo : suivi des attaques, métronome flamenco, palmas, cajón, samba, jaleo, abanico, segunda |
| RandTaraf | cordes sympathiques pour guitare |
| Makam Shifter | décalage microtonal des notes de guitare (makams, son d'oud) |

Compiler la gamme Rand : `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`
(JUCE est téléchargé automatiquement, ou `-DJUCE_DIR=<chemin>`). Makam Shifter se compile de la même façon depuis
`MakamShifter/`.

## Nouveautés v0.11 (interface)

- **Onglets** des pages en haut à gauche, dans l'en-tête (RandSynth, RandSynth FX, RandFlamenco).
- **Aide contextuelle** dans toute la gamme : la barre du bas décrit le réglage survolé (rôle, plage, défaut, valeur) ;
  le bouton **?** ouvre l'aide générale du plugin.
- **RandSynth / FX** : les potards et faders visés par le LFO bougent en direct ; un triangle marque la valeur réglée.
- **RandGuitar** : une LED sous chaque famille de distorsion s'allume quand elle est tirée ; écran **TAMPON** du
  granulaire (8 s de guitare, zone de recul, une tête de lecture par couche, GEL).
- **RandFlamenco** : onglet **MOTIFS**, motifs rythmiques personnalisables par palo (accents et grille de chaque
  instrument), enregistrés avec la session et les presets.
- `tools/collecter_binaires.bat` / `.ps1` : copie les `.vst3` et `.exe` compilés par Visual Studio dans un dossier
  au choix (`compiled_latest` par défaut), avec installation facultative dans le dossier VST3 de Windows.

## Les plugins en images

Chaque plugin existe en deux apparences, **sobre** et **psy** (réglage de session). Cliquer sur une image pour l'agrandir.

<table>
<tr><th></th><th>Sobre</th><th>Psy</th></tr>
<tr><th>RandSynth</th><td><a href="docs/interface/randsynth_sobre_synthe@2x.png"><img src="docs/interface/randsynth_sobre_synthe@2x.png" alt="RandSynth sobre" width="400"></a></td><td><a href="docs/interface/randsynth_psy_synthe@2x.png"><img src="docs/interface/randsynth_psy_synthe@2x.png" alt="RandSynth psy" width="400"></a></td></tr>
<tr><th>RandSynth FX</th><td><a href="docs/interface/randsynthfx_sobre_vocodeur@2x.png"><img src="docs/interface/randsynthfx_sobre_vocodeur@2x.png" alt="RandSynth FX sobre" width="400"></a></td><td><a href="docs/interface/randsynthfx_psy_vocodeur@2x.png"><img src="docs/interface/randsynthfx_psy_vocodeur@2x.png" alt="RandSynth FX psy" width="400"></a></td></tr>
<tr><th>RandGuitar</th><td><a href="docs/interface/randguitar_sobre@2x.png"><img src="docs/interface/randguitar_sobre@2x.png" alt="RandGuitar sobre" width="400"></a></td><td><a href="docs/interface/randguitar_psy@2x.png"><img src="docs/interface/randguitar_psy@2x.png" alt="RandGuitar psy" width="400"></a></td></tr>
<tr><th>RandSpark</th><td><a href="docs/interface/randspark_sobre@2x.png"><img src="docs/interface/randspark_sobre@2x.png" alt="RandSpark sobre" width="400"></a></td><td><a href="docs/interface/randspark_psy@2x.png"><img src="docs/interface/randspark_psy@2x.png" alt="RandSpark psy" width="400"></a></td></tr>
<tr><th>RandFlamenco</th><td><a href="docs/interface/randflamenco_sobre@2x.png"><img src="docs/interface/randflamenco_sobre@2x.png" alt="RandFlamenco sobre" width="400"></a></td><td><a href="docs/interface/randflamenco_psy@2x.png"><img src="docs/interface/randflamenco_psy@2x.png" alt="RandFlamenco psy" width="400"></a></td></tr>
<tr><th>RandTaraf</th><td><a href="docs/interface/randtaraf_sobre@2x.png"><img src="docs/interface/randtaraf_sobre@2x.png" alt="RandTaraf sobre" width="400"></a></td><td><a href="docs/interface/randtaraf_psy@2x.png"><img src="docs/interface/randtaraf_psy@2x.png" alt="RandTaraf psy" width="400"></a></td></tr>
</table>

RandFlamenco · onglet MOTIFS :

<table>
<tr><th></th><th>Sobre</th><th>Psy</th></tr>
<tr><th>RandFlamenco · Motifs</th><td><a href="docs/interface/randflamenco_sobre_motifs@2x.png"><img src="docs/interface/randflamenco_sobre_motifs@2x.png" alt="RandFlamenco motifs sobre" width="400"></a></td><td><a href="docs/interface/randflamenco_psy_motifs@2x.png"><img src="docs/interface/randflamenco_psy_motifs@2x.png" alt="RandFlamenco motifs psy" width="400"></a></td></tr>
</table>

Pages supplémentaires de RandSynth et RandSynth FX :

<table>
<tr><th></th><th>Sobre</th><th>Psy</th></tr>
<tr><th>RandSynth · LFO</th><td><a href="docs/interface/randsynth_sobre_lfo@2x.png"><img src="docs/interface/randsynth_sobre_lfo@2x.png" alt="RandSynth LFO sobre" width="400"></a></td><td><a href="docs/interface/randsynth_psy_lfo@2x.png"><img src="docs/interface/randsynth_psy_lfo@2x.png" alt="RandSynth LFO psy" width="400"></a></td></tr>
<tr><th>RandSynth · Vocodeur</th><td><a href="docs/interface/randsynth_sobre_vocodeur@2x.png"><img src="docs/interface/randsynth_sobre_vocodeur@2x.png" alt="RandSynth Vocodeur sobre" width="400"></a></td><td><a href="docs/interface/randsynth_psy_vocodeur@2x.png"><img src="docs/interface/randsynth_psy_vocodeur@2x.png" alt="RandSynth Vocodeur psy" width="400"></a></td></tr>
<tr><th>RandSynth FX · LFO</th><td><a href="docs/interface/randsynthfx_sobre_lfo@2x.png"><img src="docs/interface/randsynthfx_sobre_lfo@2x.png" alt="RandSynth FX LFO sobre" width="400"></a></td><td><a href="docs/interface/randsynthfx_psy_lfo@2x.png"><img src="docs/interface/randsynthfx_psy_lfo@2x.png" alt="RandSynth FX LFO psy" width="400"></a></td></tr>
<tr><th>RandSynth FX · Synthé</th><td><a href="docs/interface/randsynthfx_sobre_synthe@2x.png"><img src="docs/interface/randsynthfx_sobre_synthe@2x.png" alt="RandSynth FX Synthé sobre" width="400"></a></td><td><a href="docs/interface/randsynthfx_psy_synthe@2x.png"><img src="docs/interface/randsynthfx_psy_synthe@2x.png" alt="RandSynth FX Synthé psy" width="400"></a></td></tr>
</table>

Makam Shifter (interface v0.2, hors charte Rand) :

<a href="MakamShifter/demos/interface_v0.2.png"><img src="MakamShifter/demos/interface_v0.2.png" alt="Makam Shifter" width="600"></a>

# RandSynth — VST3

Portage en plugin VST3 (JUCE 8) de l'instrument Max for Live **RandSynth** : 4 voix, moteur d'événements aléatoires,
LFO interne, vocodeur et suivi de hauteur pour guitare. Deux plugins sont compilés à partir des mêmes sources :

| Plugin | Type | Modulateur du vocodeur |
| --- | --- | --- |
| **RandSynth** | instrument (piste MIDI) | entrée sidechain |
| **RandSynth FX** | effet audio (piste guitare) | entrée de la piste ; la guitare passe aussi en dry |
| **RandGuitar** | effet audio (piste guitare) | — : distorsion aléatoire + découpeur granulaire, voir plus bas |
| **RandFlamenco** | effet audio (piste guitare) | — : compás vivant (suivi des attaques, Live ou métronome), palmas / cajón / samba, jaleo, abanico, segunda, voir plus bas |
| **RandTaraf** | effet audio (piste guitare) | — : cordes sympathiques, voir plus bas |
| **RandSpark** | effet audio (n'importe quelle piste) | babil synthétique, entrée, voyelles ou bruit : étincelles sonores, glitch humanoïde, voir plus bas |

La même entrée sert au vocodeur et au suivi de hauteur.
Le moteur est une traduction échantillon par échantillon de `rsynth_engine.genexpr` / `reference/rand_ref.py`.

## RandFlamenco (v0.10) — compás vivo

![RandFlamenco sobre](docs/interface/randflamenco_sobre@2x.png)
![RandFlamenco psy](docs/interface/randflamenco_psy@2x.png)

Effet sans latence sur la piste guitare (moteur `engine/RandFlamenco.h`). Pensé pour un micro dans la caisse : la
détection travaille sur un signal passe-haut 150 Hz (le « boum » de la caisse est retiré), et la force d'une attaque
est la crête large bande des 15 ms qui suivent, golpe compris.

| Module | Ce qu'il fait |
| --- | --- |
| **COMPÁS** | horloge du cycle pour 8 palos : soleá, bulería (comptée à partir de 12), alegrías (12 temps, accents 3 6 8 10 12), seguiriya (2+2+3+3+2), tangos, rumba (4 temps), samba et partido alto (2 × 2/4, doubles croches). **SEGUIR** : le tempo vient des écarts entre attaques (score de chaque tempo de 50 à 280 bpm, a priori autour du tempo du palo pour lever l'ambiguïté double / moitié), une boucle de phase se cale sur les croches, le premier temps est retrouvé en alignant l'énergie des attaques sur les accents du palo (et une demi-pulsation de décalage est corrigée). **LIVE** : tempo et position de l'hôte. **FIJO** : **métronome flamenco classique** (tempo fixe, accents du palo, son CLIC, PALMAS ou CAJÓN). **UNO** : le temps en cours devient le premier compté. ATTENDRE : en SEGUIR, rien ne joue tant que le compás n'est pas trouvé. |
| **PERCUSIÓN** | synthèse (aucun échantillon) : palmas claras (micro-impacts des doigts) et sordas, 1 à 3 palmeros décalés, cajón (grave qui chute, claque avec timbre), samba (surdo, tamborim, ganzá, agogô) ; motifs par palo, VARIATION (coups ajoutés / retirés), REMATE (fin de compás doublée), HUMAIN (décalages, nuances). |
| **JALEO** | en fin de compás, au hasard : « ¡olé! », « ¡eso! », « ¡agua! » en synthèse vocale (formants qui glissent, cri qui monte puis retombe). |
| **ABANICO** | chaque doigt d'un rasgueado (énergie aiguë par blocs de 2 ms, un doigt = bloc nettement plus fort que les trois précédents) est déployé en éventail : 0 à 12 copies retardées, désaccordées, ouvertes alternativement à gauche et à droite. Mode TODO : sur toutes les attaques. |
| **SEGUNDA** | une deuxième guitare répond aux falsetas (au moins 3 notes dans le compás, suivi de hauteur de RandSynth) un compás (ou ½, ou 2) plus tard : la phrase est rejouée note par note, décalée en hauteur dans la gamme (ANDALUZ, FRIGIO, MAYOR, MENOR, tonique au choix) : TERCERA et SEXTA (en dessous, voix de segunda), OCTAVA, ESPEJO (intervalles inversés autour de la première note), ECO, selon cinq poids. |

**Interface** (hors maquette, iconographie flamenca) : attracteur de **Thomas** (b = 0,19 : une rose tressée),
accents **or** `#f2b84b` (sobre, RESET rouge `#b3261e`) et **œillet** `#ff3355` (psy), lunares discrets sous les
tracés en sobre ; fond psy **lunares** (robe à pois sur rouge `#7a0f1c`) avec **abanicos** de dentelle. Écran
**HORLOGE DU COMPÁS** : la roue des temps (12 en haut), les accents du palo en grands points, l'aiguille qui suit la
phase, les éclairs de la percussion, les points des attaques de la guitare, au centre le palo, le tempo, l'état du
suivi (anneau de confiance), les jaleos et les réponses de la segunda. Écran **ABANICO** : l'éventail s'ouvre selon
le nombre de copies, une baleine s'allume par copie.

**Motifs perso** (onglet MOTIFS) : pour chaque palo, une grille éditable (ligne ACCENTS + une ligne par instrument ;
cases `.` `x` `X` `?`). Les accents perso pilotent le métronome, l'horloge et le suivi SEGUIR. Stockés hors paramètres
(élément `PATTERNS` de l'état et des presets enregistrés), lus sans verrou par le moteur (`rnd::FlamencoCustom`).

**Presets** (13) : Métronome (soleá, bulería, seguiriya, palmas por tangos), Compás vivo (Soleá por medio, Bulería de
fiesta, Alegrías de Cádiz, Tangos), Samba (Samba de roda, Partido alto), Abanico (Abanico abierto, Rasgueado infinito),
Segunda (Segunda guitarra). `flamenco_demo <dossier>` rend chaque preset en WAV avec une guitare flamenca de synthèse.

| Vérification (`tests/test_flamenco.cpp`) | Résultat |
| --- | --- |
| Métronome (FIJO, soleá 120) | un clic par temps à l'échantillon près, accents sur 3 6 8 10 12 |
| UNO | le compteur repart du premier temps |
| SEGUIR, guitare de synthèse démarrant en milieu de cycle | bulería 215 → 215,0 bpm ; soleá 130 → 130,0 ; tangos 112 → 112,0 ; premier temps exact sur la seconde moitié, compás trouvé en 2 à 3 cycles |
| Abanico | 6 copies (50 %) sur un rasgueado, rien sur une note seule |
| Motifs perso | copie du motif d'origine ; métronome sur les accents perso ; une seule case de cajón = un coup par compás ; retour au motif d'origine |
| Segunda | sol joué → mi répondu un compás plus tard (tierce de l'andalou), mesuré 63,95 (MIDI 64 attendu) |
| Déterminisme, bornes | sortie identique au bit près ; crête ≤ 0 dBFS |
| CPU (suivi, percussion, abanico, segunda) | 13 à 14 % d'un cœur sur cette machine (surtout le suivi de hauteur de la segunda) |

Limites : suivi monophonique pour la segunda (une falseta, pas des accords) ; le suivi du compás suppose des accents
marqués (golpes, rasgueados) : sur un jeu sans accents, utiliser UNO, LIVE ou FIJO. Pas vérifié : une vraie guitare
avec ton micro dans la caisse, Live, Windows et macOS.

## RandTaraf (v0.10) — cordes sympathiques

![RandTaraf sobre](docs/interface/randtaraf_sobre@2x.png)
![RandTaraf psy](docs/interface/randtaraf_psy@2x.png)

Effet sans latence (moteur `engine/RandTaraf.h`) : 6 à 16 cordes (guides d'onde de Karplus-Strong), accordées sur une
gamme (andalou, phrygien, majeur, mineur, pentatonique, accord) depuis une tonique, dans un registre grave / médium /
aigu, excitées par la guitare : une corde ne s'éveille que si la guitare joue près de sa hauteur. CHŒUR (cordes
doublées, désaccordées), JAWARI (grésillement du chevalet du sitar), DÉRIVE (chaque corde respire autour de sa
hauteur), PLUIE (cordes effleurées seules, au hasard). Interface : attracteur de **Dadras** (quatre ailes), accents
**indigo** `#8fa2ff` / **safran** `#ffb000`, fond psy « cordes » (ondes stationnaires), écran **CORDES** (une ligne par
corde, nom de la note, onde qui vibre selon le niveau). Presets (9) : Mi andalou, La phrygien, Sitar, Oud, Viole
d'amour, Ré majeur ouvert, Samba sympathique, Pluie de cordes, Halo.

| Vérification (`tests/test_taraf.cpp`) | Résultat |
| --- | --- |
| Accordage (mi andalou, médium) | mi fa sol# la si do ré… |
| Sympathie | corde accordée 23 dB au-dessus d'une note entre deux cordes |
| Résonance 3 s | T60 mesuré 2,98 s |
| Pluie, déterminisme, bornes (réglages extrêmes, entrée forte) | halo audible ; identique au bit près ; crête ≤ 0 dBFS |
| CPU (16 cordes doublées, jawari) | 6,5 % d'un cœur |

Interface au repos : RandFlamenco 1,9 %, RandTaraf 1,7 % d'un cœur. pluginval niveau 10 réussi pour les deux.

Chaque plugin n'embarque que ses accents (`rand_ui_assets` dans `CMakeLists.txt`). Les filmstrips des nouveaux accents
(or, œillet, indigo, safran, ambre, acide) sont recolorées depuis les filmstrips rouges de la charte.

## RandSpark (v0.9) — étincelles sonores, glitch humanoïde

![RandSpark sobre](docs/interface/randspark_sobre@2x.png)
![RandSpark psy](docs/interface/randspark_psy@2x.png)

Effet stéréo sans latence, quatre étages (moteur `engine/RandSpark.h`, C++ pur, sans allocation dans le traitement) :

| Étage | Ce qu'il fait | Réglages |
| --- | --- | --- |
| **ÉTINCELLES** | fragments très courts du passé de l'entrée (tampon de 4 s), à l'envers ou à l'endroit, transposés, bégayés en rafales (chaque répétition un peu plus faible, parfois un demi-ton plus haut ou plus bas), parfois écrasés (bits, fréquence) | DENSITÉ, RAFALE, LONG. MIN / MAX, PROFONDEUR, ENVERS, HAUT. MIN / MAX, HARM. / LIBRE, BÉGAIEMENT, CRAQUEMENT, ÉCLAT, NIVEAU |
| **CRIS** | petites créatures synthétiques : source glottique (dent de scie à bande limitée + souffle) dans trois formants qui glissent d'une voyelle à l'autre ; contour de hauteur tiré selon cinq poids (montée, descente, arche, trille, marches) ; une fois sur quatre, une autre créature répond | FRÉQUENCE, DURÉE MIN / MAX, HAUT. MIN / MAX, ÉTENDUE, RAUCITÉ, TAILLE, NIVEAU, 5 faders de CONTOURS |
| **VOIX HUMANOÏDE** | vocodeur de RandSynth dont la porteuse est le mélange étincelles + cris, et le modulateur un **babil** synthétique (syllabes : consonne fricative ou plosive, voyelle qui glisse, silences, intonation par phrase), l'entrée, les voyelles ou le bruit : le glitch prend la forme d'une parole | ON, BANDES, source BABIL / ENTRÉE / VOYELLES / BRUIT, DÉBIT, FORMANTS, RELEASE, SIBIL., MIX |
| **MOUVEMENT** | trois dérives aléatoires lissées (densité, hauteur, formants), affichées en direct ; déclenchement LIBRE (Poisson + rafales), TEMPO (pas de grille, probabilité = densité × durée du pas) ou ATTAQUE (attaques de l'entrée) | DÉRIVE, VITESSE, SEUIL, GRILLE, DRY/WET, LARGEUR, VOLUME |

Même graine, même suite d'événements (FIXE : relance au démarrage du transport) ; RESET tire une nouvelle graine et
relance les générateurs. La sortie passe par un anti-continu et une saturation douce au-delà de −3 dBFS (les rafales
peuvent s'empiler).

**Interface** : charte de la gamme, avec une identité propre (hors maquette) : attracteur de **Halvorsen** (a = 1,4,
vu le long de son axe de symétrie : trois branches), accents **ambre** `#ffb347` (sobre, RESET `#d9771f`) et **acide**
`#b8ff3c` (psy, RESET `#d61fb0`), fond psy « éclairs » (tracés électriques et 90 gerbes d'étincelles sur `#0d0618`),
glyphe tiré du premier brin de l'attracteur (graine 427). Les filmstrips ambre et acide sont recolorées à partir des
filmstrips rouges de la charte (teinte, saturation et valeur des pixels colorés, le reste intact), en palette comme les
originaux. Écran **CONSTELLATION** : les 4 dernières secondes d'événements, en direct (file sans verrou depuis le fil
audio) : une gerbe par étincelle à sa hauteur, un chevron si elle est lue à l'envers, un point par répétition, la
courbe de hauteur de chaque cri.

**Presets** (11) : Étincelles (Braises, Court-circuit, Rembobinage, Tempête électrique), Créatures (Volière robotique,
Petits gremlins), Humanoïdes (Babil d'androïde, Conciliabule, La machine parle — la guitare articule le glitch),
Rythmiques (Morse cassé — au tempo, Attaques étincelantes — sur les attaques). Niveaux calés : RMS −23 à −26 dBFS,
crête ≤ −1,5 dBFS avec la guitare de synthèse à −10,5 dBFS crête. `RANDM4L_DEMO_DIR=<dossier> preset_check_spark`
écrit le rendu de chaque preset en WAV.

| Vérification | Résultat |
| --- | --- |
| `tests/test_spark.cpp` | même graine → sortie identique au bit près ; graine différente → sortie différente ; défaut : crête −0,1 dBFS, RMS −20 dBFS ; fragments à l'envers lus en descendant, à l'endroit en montant (rampe en entrée, 100 %) ; cris audibles sans entrée ; voix finie et non muette pour les 4 sources ; mode tempo : toutes les étincelles sur la grille (± 1,5 ms) ; mode attaque : rien sur le silence |
| CPU (moteur, densité 20 Hz, rafales 100 %, cris 4 Hz, 32 bandes) | 3,8 % d'un cœur |
| CPU de l'interface au repos | 1,6 % d'un cœur |
| pluginval niveau 10, interface comprise | réussi |

Pas vérifié : l'écoute (seuls des spectrogrammes et des mesures ont été regardés), Live, une vraie guitare, Windows
et macOS.

## Interface (v0.8) — charte de la gamme Rand

![RandSynth sobre](docs/interface/randsynth_sobre_synthe@2x.png)
![RandSynth psy](docs/interface/randsynth_psy_synthe@2x.png)
![RandGuitar sobre](docs/interface/randguitar_sobre@2x.png)
![RandGuitar psy](docs/interface/randguitar_psy@2x.png)

Toutes les captures (pages LFO et VOCODEUR, RandSynth FX) sont dans `docs/interface/`. Elles sont produites par la
Standalone : `RandSynth --snapshot <dossier>` écrit sans fenêtre un PNG @2x par page et par apparence, graine 427.

**Châssis** (code commun `Shared/RandUI/`) : repère 1000 × 700, redimensionnable de 75 à 150 % à proportions fixes ;
en-tête « affiche » (nom, sous-titre, glyphe de l'attracteur, pastille GRAINE / FIXE / SYNC / RESET) ; panneaux
translucides sur le fond génératif ; les pages en onglets dans l'en-tête (v0.11) ; une barre en bas pour les presets, l'aide contextuelle et l'apparence **SOBRE / PSY**.
L'apparence est un réglage de session (propriété `appearance` de l'état), pas un paramètre : aucune automation, et
les sessions existantes s'ouvrent en sobre.

**Contrôles** : potards (filmstrips de 101 images, 40 / 52 / 62 px, bipolaires pour les valeurs signées), faders de
poids avec icône, interrupteurs à levier (normal, compact, une ou deux étiquettes, LED), sélecteurs segmentés,
listes. Glisser vertical (150 px pour la course, Maj = réglage fin × 1/8), double-clic = valeur par défaut, molette,
infobulle avec le nom complet. Valeurs au format français (virgule, « − », unités ms, s, dB, Hz, c, dt, %).
Liaison par `juce::ParameterAttachment` (la classe sur laquelle reposent `SliderAttachment` et `ButtonAttachment`) :
gestes d'automation corrects, aucun accès au fil audio.

**Fond génératif** : portage C++ exact de `maquette_randlfo.js` (mulberry32, RK4, mêmes tirages, mêmes couleurs).
RESET tire une nouvelle graine (formule de la maquette), relance le moteur et redessine le fond. Le rendu se fait
dans un `ThreadPool` à la résolution réelle (échelle × facteur d'affichage), échangé de façon atomique ; le fond, les
panneaux et les titres sont mis en cache dans une seule image, refaite seulement si la graine, l'apparence, la page
ou la taille changent. Un seul `Timer` (30 Hz) par éditeur.

| Mesure | Résultat |
| --- | --- |
| Fond C++ vs SVG de référence (graine 427, rastérisé en vraies couleurs par rsvg) | écart moyen 0,79 à 1,40 / 255, pixels à plus de 24 d'écart : ≤ 0,02 % (`docs/interface/test_fond_svg.txt`) |
| Fond C++ vs PNG de référence du zip | 2,75 à 5,36 / 255 (`test_fond_png.txt`) : ces PNG sont en palette (91 à 256 couleurs), l'écart vient surtout de leur quantification |
| Temps de calcul d'un fond | 35 à 80 ms (1×), 85 à 170 ms (@2x), hors fil de messages |
| CPU de l'interface au repos (Standalone, fenêtre ouverte, Linux, rendu logiciel) | RandSynth 1,8 %, RandGuitar 1,6 % d'un cœur |
| pluginval niveau 10, interface comprise | réussi (RandSynth, RandSynth FX, RandGuitar) |

**Correspondance avec la maquette.** Les captures des maquettes n'ont pas été fournies : la disposition suit le texte
des instructions. Écarts voulus ou imposés par le moteur :

| Plugin | Élément | Choix |
| --- | --- | --- |
| tous | barre du bas | ajoutée : pages, presets, SOBRE / PSY (pas de place dans l'en-tête) |
| tous | SYNC de l'en-tête | grisé : pas de synchronisation de graine dans le moteur |
| RandSynth | CLEAN / DIRTY | lié à Dirty/Clean (0 ou 100 %) ; réglage fin sur le potard DIRTY/CLEAN (VOIX) |
| RandSynth | faders | RAMPE ↗ et RAMPE ↘ au lieu de RAMPE et ALÉA (le moteur n'a pas de forme aléatoire) |
| RandSynth | GLISSE (MOTEUR), SPREAD (VOIX) | grisés : pas de paramètre |
| RandSynth | LFO INTERNES (2 LFO) | le moteur a un LFO et 3 slots : une ligne pour le LFO, une pour les 3 slots (cible, PROF., OFFSET) |
| RandSynth | QUANTIF. GAMME | segment grisé (le moteur ne quantifie qu'au demi-ton) |
| RandSynth | ajoutés | HARM., ENTIÈRES, SURÉCH., COUPE-BAS, GRAINE, LEGATO, TRANSPO ; pages LFO (COURBE : 3 s de passé, pas d'avance) et VOCODEUR |
| RandSynth | SORTIES (page LFO) | MAP, MIN, MAX grisés ; AVANCE grisé |
| RandGuitar | CLEAN / DIRTY | sélecteur DIRTY / X2 / X4 (trois qualités) |
| RandGuitar | TONALITÉ | deux potards TON MIN / TON MAX ; VITESSE en VIT. MIN / VIT. MAX |
| RandGuitar | LONGUEUR, TAMPON, LARGEUR, MIX | grisés (longueur = durée des événements du granulaire, vue GRAN du DÉCLENCHEMENT) |
| RandGuitar | DÉCLENCHEMENT | sélecteur DIST / GRAN : les deux modules ont leur horloge ; ajoutés GRILLE, LISSAGE, SEUIL, GRAINE, FIXE |
| RandGuitar | graine de l'en-tête | celle de la distorsion ; RESET change les deux graines et relance les événements |
| RandGuitar | ajoutés | NIVEAU (deux modules), ENVELOPPE, COUCHES, GAIN MIN / MAX, SILENCE, GEL |

Polices : Barlow Condensed 600 / 800 et JetBrains Mono 400 (licence OFL, `Shared/RandUI/assets/OFL_*.txt`),
converties en TTF depuis les paquets npm @fontsource (sous-ensemble latin). Les flèches (→ ↗ ↘) n'y sont pas : JUCE
les prend dans une police du système.

**Pas vérifié** : compilation macOS (Xcode) et Windows (MSVC 2022) de cette version, AU (non configuré dans ce
projet), affichage dans Live, HiDPI réel (seules les captures @2x l'ont simulé), CPU sous Windows et macOS.

## Presets (v0.7)

RandSynth, RandSynth FX et RandGuitar ont une barre de presets sous le titre : `<` et `>` passent au preset
précédent ou suivant, la liste les classe par catégorie, et `•••` ouvre le menu. Un `*` après le nom signale que
les réglages ont changé depuis le chargement ou l'enregistrement. Le nom du preset est gardé dans la session Live.

Menu `•••` :

| Commande | Effet |
| --- | --- |
| Enregistrer « nom » / Enregistrer... | écrase le preset perso en cours, sinon demande un nom |
| Enregistrer sous... | nouveau preset perso (confirmation si le nom existe) |
| Supprimer « nom » | presets perso seulement |
| Charger ce preset à l'ouverture du plugin | une nouvelle instance démarre avec ce preset (une session Live garde ses propres réglages) |
| Ouverture avec les réglages par défaut | annule le choix précédent |
| Réinitialiser | tous les paramètres à leur valeur par défaut |
| Ouvrir le dossier des presets / Actualiser la liste | après avoir copié des fichiers à la main |

**Presets perso** : un fichier XML par preset dans `Documents/RandM4L/RandSynth/Presets` (partagé par RandSynth et
RandSynth FX) et `Documents/RandM4L/RandGuitar/Presets`. On peut les copier d'une machine à l'autre.

**Presets d'usine** : intégrés au plugin à la compilation, à partir des fichiers de `presets/RandSynth/` et
`presets/RandGuitar/` (ordre = ordre alphabétique des noms de fichiers, d'où les numéros). Pour transformer un
réglage en preset d'usine :

1. l'enregistrer depuis le plugin ;
2. copier le fichier de `Documents/RandM4L/<plugin>/Presets` dans `presets/<plugin>/`, en le préfixant d'un numéro ;
3. dans le fichier, changer `category="Perso"` en catégorie voulue (ex. `category="Drones"`) ;
4. recompiler (la liste des fichiers est relue automatiquement).

Un preset d'usine peut ne contenir que quelques `<PARAM id=".." value=".."/>` : les paramètres absents prennent leur
valeur par défaut. Les valeurs sont dans l'unité du réglage (%, ms, Hz, dB ; index pour les listes, 0/1 pour les
interrupteurs). Le bouton momentané Reset (LFO Reset, Reset des graines) n'est jamais enregistré.

Presets livrés :

| RandSynth / RandSynth FX | RandGuitar |
| --- | --- |
| Drones : Drone doux, Drone sale | Distorsion : Crunch vivant, Fuzz chaotique, Lo-fi |
| Textures : Cloches harmoniques, Arpèges aléatoires, Pulsation tempo | Granulaire : Bégaiement tempo, Nuage, Envers, Pad à geler |
| Vocodeur (guitare) : Voix robot, Guitare qui parle | Distorsion + granulaire : Attaques découpées |
| Vocodeur (autonome) : Chœur voyelles, Bruit spectral | |
| Guitare (suivi) : Synthé guitare, Basse octave | |

Les presets « Vocodeur (guitare) » et « Guitare (suivi) » ont besoin de la guitare : en entrée dans RandSynth FX, en
sidechain dans RandSynth. Vérification (`preset_check_synth`, `preset_check_fx`, `preset_check_guitar`, avec
`-DRANDSYNTH_BUILD_HOST_CHECK=ON`) : chaque paramètre des fichiers existe et est dans sa plage, rendu de 6 s avec une
guitare de synthèse en entrée, fini, non muet, crête ≤ 0 dBFS (RandSynth FX : −4,7 à −0,0 dBFS ; RandGuitar :
−10,9 à −7,2 dBFS, au niveau de l'entrée à −10,5 dBFS), puis enregistrer → modifier → recharger, nom conservé dans la session, preset de
démarrage. La variable d'environnement `RANDM4L_NO_STARTUP_PRESET=1` désactive le preset de démarrage (tests).

## Coupe-bas de sortie (v0.6.1)

RandSynth et RandSynth FX, page Synthé, section Sortie : **Coupe-bas**, 20 Hz (Off) à 2 kHz, filtre passe-haut
Butterworth 12 dB/oct (SVF), lissé, automatisable. Placé sur la sortie du synthé, après le vocodeur et avant le
mélange guitare/sidechain (le direct n'est pas filtré). Mesuré à fc = 200 Hz : −3,0 dB à 200 Hz, −12,3 dB à 100 Hz,
−24,1 dB à 50 Hz, −0,3 dB à 400 Hz.

## Arborescence

| Dossier | Contenu |
| --- | --- |
| `engine/` | Moteur en C++ pur, sans JUCE (`RandEngine.h` : formes, hasard, un pas du moteur ; `RandLfo.h` : LFO ; `RandMod.h` : cibles et slots ; `RandSynth.h` : voix, MIDI, modulation, suréchantillonnage, sortie ; `RandVocoder.h` : vocodeur ; `RandTracker.h` : suivi de hauteur ; `RandTrackDriver.h` : liaison suivi → synthé) |
| `plugin/` | Processeur JUCE (paramètres, MIDI, lissage, état) |
| `Shared/RandUI/` | Interface commune de la gamme Rand (charte) : thème, LookAndFeel, contrôles à filmstrips, châssis, fond génératif, presets, Standalone `--snapshot` ; `assets/` : filmstrips @2x, glyphes, polices OFL |
| `plugin/PluginEditor.*` | Interface de RandSynth / RandSynth FX (pages SYNTHÉ, LFO, VOCODEUR) |
| `engine/RandEvents.h`, `RandOversampler.h`, `RandDistortion.h`, `RandGranular.h`, `RandGuitar.h`, `RandOnset.h` | Moteur de RandGuitar : horloge d'événements partagée, suréchantillonneur à latence fixe, distorsion, granulaire, chaîne complète, détecteur d'attaques (partagé avec le suivi) |
| `plugin_guitar/` | Processeur, paramètres et interface de RandGuitar |
| `engine/RandSpark.h`, `plugin_spark/` | Moteur, processeur, paramètres et interface de RandSpark |
| `presets/` | Presets d'usine (RandSynth, RandGuitar, RandSpark) intégrés à la compilation |
| `tests/` | Tests du moteur + vecteurs de référence de `rand_ref.py` |
| `tools/host_check.cpp` | Hôte de vérification : charge le `.vst3` comme un DAW et compare sa sortie au moteur |
| `tools/background_check.cpp`, `tools/preset_check.cpp` | Test du fond génératif (comparaison aux références) ; vérification des presets |
| `.github/workflows/build.yml` | Compilation Windows (artefact `.vst3`) et Linux, avec tests et pluginval |

## Compiler sous Windows (VS Code)

À installer : **Build Tools for Visual Studio 2026** (charge de travail « Développement Desktop en C++ »), **Git**, et dans VS Code l'extension **CMake Tools**.

1. Ouvrir ce dossier dans VS Code ; choisir le kit « Visual Studio Build Tools 2026 Release – amd64 ».
2. Passer la variante de **Debug** à **Release** (barre du bas), puis **F7**.

En ligne de commande (invite « x64 Native Tools Command Prompt ») :

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

JUCE 8.0.10 est téléchargé automatiquement au premier `cmake` (ou `-DJUCE_DIR=C:/chemin/JUCE` pour un dossier local).

Résultat : `build/RandSynth_artefacts/Release/VST3/RandSynth.vst3` et `build/RandSynthFX_artefacts/Release/VST3/RandSynth FX.vst3`, à copier dans `C:\Program Files\Common Files\VST3\`, puis relancer la recherche de plugins dans Live (Préférences → Plug-Ins, « VST3 personnalisé » ou dossier système).
Le runtime C++ est lié statiquement : le `.vst3` marche sur une autre machine sans redistribuable Visual C++.
`build/RandSynth_artefacts/Release/Standalone/RandSynth.exe` permet d'essayer le synthé sans DAW.

**Sans rien installer** : pousser ce dossier sur un dépôt GitHub ; l'onglet *Actions* produit l'artefact `RandSynth-windows-x64` (le `.vst3` et l'`.exe`).

## LFO interne (v0.2)

Un LFO, avec exactement le moteur et les réglages de RandLFO (Durée min/max, Distribution, Fréq. en Hz ou en Cycles, Amp min/max, 6 poids dont Silence, Départ, Rappel, Lissage, Graine, Graine fixe, Sync + Grille, Reset). Il n'y a pas d'Avance : l'écran montre les 3 dernières secondes. Tout est sur la page **LFO** de l'interface.

- **Mode** : *Global* (un LFO pour tout le synthé) ou *Par voix* (une instance par voix, graine = graine du LFO + 7919 × numéro de voix ; remise à zéro au note-on). En Drone sur plusieurs voix, chaque voix dérive indépendamment.
- **3 slots** : Cible, Prof. (−100 à +100 %), Offset (défaut 50 %). Cibles : Hauteur, Dispersion, Pér. min/max, Amp min/max, les 6 poids de forme, Rappel, Lissage, Volume, Largeur, Dirty/Clean, Désaccord.
- **Modulation additive**, dans l'espace normalisé 0–1 du paramètre (donc en suivant sa courbure, par exemple pour Pér. min/max) : `n = norm(potard) + offset + prof · 0,5 · y − 0,5`, borné à [0, 1]. Avec Offset = 50 %, le potard reste la valeur centrale, et Prof. 100 % balaie ± la moitié de la plage. Plusieurs slots sur une même cible s'additionnent.
- **Quand elle s'applique** : en continu, lissée sur 2 ms, pour Hauteur, Volume, Largeur, Désaccord et Dirty/Clean ; au début de chaque événement pour le reste (le moteur ne lit ces paramètres qu'à ce moment-là).
- **Hauteur** : module la hauteur du drone (± 42 demi-tons à Prof. 100 %) ; les notes MIDI sont décalées du même nombre de demi-tons. La graine par note reste calculée sur la note non modulée.
- **Volume modulé** : appliqué comme gain par voix avant la saturation `tanh`.
- **Dirty/Clean modulé** : sans risque, puisque le suréchantillonnage est un sélecteur séparé (il n'y a plus de seuil à 75 %).
- **Transport** : le LFO global repart au lancement de la lecture si Graine fixe ou Sync est actif ; Sync suit le tempo de l'hôte.

## Vocodeur (v0.3)

Banc de filtres : la guitare (modulateur) « parle » à travers le synthé (porteuse). Page **Vocodeur** de l'interface.

- **Banc** : 8, 16, 24 ou 32 bandes réparties en log entre Fréq min et Fréq max ; passe-bandes du 4e ordre ; Largeur (1 = bandes jointives) ; Formants (±24 demi-tons, décale le banc de la porteuse).
- **Enveloppe** : attaque et release des suiveurs d'enveloppe du modulateur.
- **Aplatissement** (défaut 50 %) : égalise les bandes de la porteuse, pour qu'un drone grave, pauvre en harmoniques, remplisse tout le banc. Le gain par bande est plafonné à +20 dB. À fort aplatissement, une porteuse harmonique devient proche d'un train d'impulsions : le facteur de crête monte (environ 16 dB à 0 %, 24 dB à 50 %, 31 dB à 100 %, mesuré). Un plafond doux protège la sortie (transparent jusqu'à 0 dBFS, jamais au-delà de +6 dB).
- **Niveau auto** (défaut On) : le vocodé suit le niveau moyen de la guitare (mesure sur 2 s, gain lissé sur 2 s, figé quand la guitare se tait). Les nuances de jeu restent ; seul le niveau moyen est aligné.
- **Sortie** : Sibilances (hautes fréquences de la guitare passées directement), Mix (synthé seul ↔ vocodé), Guitare (dry), Gain.
- Les fréquences, la largeur et les formants glissent vers leur nouvelle valeur (environ 20 ms) ; changer le nombre de bandes remet le banc à zéro proprement.

### Sources de pilotage et formants modulés (v0.6)

La guitare n'est plus le seul moyen de piloter le vocodeur. Section **PILOTAGE**, sélecteur **Source** :

| Source | Ce qui ouvre les bandes | Réglages |
| --- | --- | --- |
| **Guitare** | le spectre de la guitare (comme avant) | — |
| **Voyelles (LFO)** | les formants des voyelles A E I O U (table de formants de voix d'homme de Csound, 5 formants), balayés par un LFO propre au vocodeur : le synthé « parle » sans guitare | Voyelle (position centrale A → U), Vitesse (0,02–20 Hz), Prof. (100 % = ±2 voyelles), Forme (sinus, triangle, aléatoire lissé) |
| **Bruit (aléatoire)** | chaque bande s'ouvre et se ferme au hasard (échantillonné-bloqué, durées tirées entre 0,5 et 1,5 / Vitesse) | Vit. bruit (0,1–50 Hz), Densité (probabilité qu'une bande soit ouverte) |

- Avec une source interne, le vocodeur se pilote seul : pas besoin de guitare ni de sidechain. Attaque et Release lissent les ouvertures de bandes ; Sibilances ne s'applique qu'à la guitare.
- **Niveau auto avec une source interne** : le vocodé vise le niveau moyen du synthé, **sans dépasser ses crêtes**. Le gain part de −18 dB et remonte en 2 s. Un drone fortement aplati devient presque un train d'impulsions (facteur de crête du vocodé jusqu'à 34 dB, contre 6,5 dB pour le drone) : le niveau auto le baisse alors beaucoup pour ne pas saturer. Mesuré sur le drone par défaut (−7,6 dB RMS, crête −1,1 dBFS), en régime établi :

  | Aplatissement | Voyelles : RMS / crête | Bruit : RMS / crête |
  | --- | --- | --- |
  | 0 % | −15,3 dB / −0,7 dBFS | −13,7 dB / +0,8 dBFS |
  | 50 % (défaut) | −21,8 dB / +3,4 dBFS | −26,3 dB / +3,5 dBFS |
  | 100 % | −31,0 dB / +2,8 dBFS | −35,0 dB / +0,6 dBFS |

  Des crêtes isolées passent encore au-dessus de 0 dBFS (le plafond doux les arrondit, jamais au-delà de +6 dB). Pour les sources internes, **Aplatissement 0–25 %** donne un niveau proche du synthé ; au-delà, monter Gain ou baisser le volume du synthé.
- Les sources internes suivent la **graine du LFO** : avec Graine fixe, même suite à chaque Reset du LFO et à chaque lancement du transport.
- **Formants par le RandLFO** : nouvelle cible **Voc. Formants** dans les slots de modulation de la page LFO (±24 demi-tons autour du potard Formants, même formule que les autres cibles). Elle suit toujours le LFO global, même en mode « par voix ». La modulation passe sans le lissage de 20 ms du potard (seulement 2 ms) : un LFO rapide reste audible.
- La cible a été ajoutée en fin de liste : les sessions existantes gardent leurs cibles ; une automation de l'hôte sur « Cible » verrait ses valeurs normalisées décalées d'un cran sur 19.

Mesures (`tests/test_vocoder.cpp`) :

| Point | Résultat |
| --- | --- |
| Niveau d'une source interne plate vs guitare (bruit blanc de même puissance), 8 / 16 / 32 bandes | +0,15 / −0,01 / −0,12 dB (après étalonnage du suiveur : −2,8 dB ±0,35 sur 36 combinaisons bandes × largeur × aplatissement) |
| Voyelles sur porteuse bruit blanc | F2 de E 29 dB au-dessus de celui de O ; F1 de A 56 dB au-dessus de celui de I ; corrélation max entre deux voyelles 0,86 |
| LFO des voyelles à 2 Hz | brillance périodique, période mesurée 0,50 s |
| Bruit, densité 50 % / 20 % | 45 % / 18 % de bandes ouvertes ; 1,8 / 3,1 bascules par seconde et par bande (attendu 2 / 3,2) |
| Graine fixe | sortie identique d'un rendu à l'autre ; autre graine : différente |
| Sans guitare (porteuse bruit blanc) | mode Guitare : silence ; Voyelles / Bruit : RMS de la porteuse à −1,8 dB près, crête ≤ 1,05 fois celle de la porteuse |
| Formants +7 par le LFO vs potard à +7 | identiques en régime établi |
| Formants balayés ±12 demi-tons à 8 Hz | crête 0,51 contre 0,48 au réglage fixe, rien de non fini |
| Dans un hôte (`tools/host_check.cpp`, les deux variantes) | Voyelles + RandLFO sur Voc. Formants (mode par voix), et Bruit : le `.vst3` donne exactement la sortie du moteur seul |

**Routage dans Live**
- *RandSynth FX* : poser le plugin sur la piste guitare. Le synthé joue en Drone, ou en MIDI : sur une piste MIDI, « MIDI To » → la piste guitare → RandSynth FX. Le suivi de hauteur (prochaine étape) le fera jouer directement depuis la guitare.
- *RandSynth* (instrument) : la guitare arrive par l'entrée sidechain (bus auxiliaire VST3). Je ne sais pas si Live 11 affiche le panneau Sidechain pour un instrument : **à vérifier**. Sinon, utiliser RandSynth FX.

## Suivi de hauteur (v0.4)

La guitare joue le synthé sans MIDI (page **Suivi**). Le suivi remplace le MIDI tant qu'il est actif.

- **Détection** : monophonique, de 65 Hz (ré grave en Drop D, avec marge) à 1,45 kHz (au-delà du mi aigu à la 24e case). Passe-bas 2,2 kHz du 4e ordre, décimation vers environ 16 kHz, YIN.
- **Latence** : après une attaque, une note est jouée dès que deux périodes ont été vues et que l'octave inférieure a pu être vérifiée, avec deux estimations concordantes. Médiane mesurée : 16 à 18 ms ; environ 10 ms sur les cordes aiguës, 30 à 34 ms sur le mi grave et le ré grave. C'est le compromis latence/fiabilité de base : on ne peut pas affirmer une hauteur avant d'avoir vu deux périodes.
- **Attaques** : énergie au-dessus de 1 kHz et énergie large bande (front montant, avec hystérésis de réarmement et 50 ms de période réfractaire) ; une même note rejouée relance une note.
- **Fin de note** : niveau 6 dB sous la Sensibilité pendant 40 ms, ou hauteur introuvable pendant 150 ms.
- **Erreurs d'octave** : la demi-période est vérifiée au note-on ; pendant une note, un saut vers une harmonique (×2, ×3, ×4, ×3/2, ×4/3) est refusé tant que la période courante reste périodique, et un saut d'octave sans attaque doit persister 30 ms.
- **Legato** : *Rejoue* (défaut) relance une note sur un changement rapide et stable de plus de 0,7 demi-ton (hammer-on, pull-off) ; *Glisse* laisse tout passer en glissement de hauteur.
- **Hauteur jouée** : continue (bends, vibrato) ou quantifiée au demi-ton ; Glisse (portamento, 0 à 1 s) ; Octave (±2) ; Transpo (±12). La graine par note utilise la note entière du note-on.
- **Vélocité** : crête des 15 premières ms, de la Sensibilité (1) à −6 dBFS (127).
- **Voix** : chaque nouvelle note démarre sur une autre voix avant que l'ancienne soit relâchée, donc les releases se chevauchent. Comme le pan dépend de la voix, les notes alternent gauche/droite selon Largeur : mets Largeur à 0 pour un son centré.

### Mesures sur guitare de synthèse (`tests/test_tracker.cpp`)

La guitare de synthèse est un Karplus-Strong à retard fractionnaire, juste à 1,5 cent près, avec un micro simulé (peigne + passe-haut) qui affaiblit la fondamentale.

| Cas | Résultat (48 kHz et 44,1 kHz) |
| --- | --- |
| 33 notes isolées (6 cordes, cases 0 à 12, ré grave, mi aigu cases 17 et 24) | 33/33 ; justesse 1,5 c (95 %) ; 1 erreur d'octave au note-on à 48 kHz (la 5), 0 à 44,1 kHz |
| Note rejouée 4 fois, puis 7 notes enchaînées sans silence | 11/11, aucune erreur |
| Legato (hammer-on, pull-off) | 10/10, aucune erreur |
| Bend d'un ton + vibrato | suivi à 10 c près (95 %), sans nouvelle note |
| Coups étouffés (cordes mortes) | 0 note sur 8 coups |
| Palm mute (l'accord sonne environ 200 ms) | 2 notes sur 8 coups (l'accord a réellement une hauteur) |
| **Validation** : 150 notes aléatoires par fréquence (non utilisées pour le réglage) | 146 à 147/150 ; justesse 4 c (95 %) ; 2 à 3 % d'erreurs d'octave au note-on ; 1 à 3 % de notes parasites |
| Deux cordes qui se recouvrent (l'ancienne sonne encore à −6 dB) | 52/60, environ 12 % de trames fausses : la limite d'un suivi monophonique |
| Intégration : la guitare pilote RandSynth (Octave −1, Transpo +7) | voix jouée à 0,1 c (médiane), 6,6 c (95 %) ; quantifié : demi-tons exacts ; Glisse 100 ms : 63 % du chemin en 100 ms |
| CPU | environ 1,2 à 1,5 % d'un cœur |

Les seuils des tests de validation sont fixés à la performance mesurée : ils détectent une régression, ils ne garantissent pas un objectif. **Rien n'a encore été mesuré sur une vraie guitare.**

## RandGuitar (v0.5)

Effet pour piste guitare, deux modules en série (ordre au choix : Distorsion → Granulaire ou l'inverse), qui partagent la même horloge d'événements que le synthé.

**Déclenchement** (par module) : *Libre* (durées tirées entre min et max, distribution Lin/Log/Expo), *Tempo* (durées multiples de la grille, calées sur la position du transport de Live), *Attaque* (un événement à chaque attaque détectée ; Seuil et Sensibilité dans GLOBAL). Graine fixe/module et bouton Reset comme dans RandSynth.

**Distorsion aléatoire** : à chaque événement, une famille est tirée selon les poids (Saturation, Écrêtage, Repli, Asymétrique, Redressement, Bits/Fréquence, Silence = passe le son clair), puis drive, biais, ton et paramètre propre à la courbe. Fondu entre courbes (Lissage). Compensation de niveau optionnelle. Qualité : *Dirty ×1* (repliement assumé), *Clean ×2*, *Clean ×4* (FIR de Kaiser). La latence est **28 échantillons quel que soit le réglage** : changer la qualité ne décale jamais la piste.

**Découpeur granulaire** : tampon circulaire de 8 s ; chaque événement lance un grain dont la longueur est celle de l'événement ; recul, vitesse (±12 demi-tons, option harmonique = intervalles consonants), probabilité d'envers, enveloppe, gain et probabilité de silence sont tirés par grain. 1 à 4 couches indépendantes. *Gel* fige le tampon. La tête de lecture ne dépasse jamais la tête d'écriture.

### Mesures (`tests/test_distortion.cpp`, `tests/test_granular.cpp`, `tools/host_check_guitar.cpp`)

| Point | Résultat |
| --- | --- |
| Repliement (sinus 4,1 kHz, écrêtage dur +24 dB) | −16 dB en ×1, −36 dB en ×2, −48 dB en ×4 |
| Latence | 28 échantillons en ×1, ×2, ×4 (mesurée par impulsion), signalée à l'hôte |
| Famille Silence, mix 100 % | sortie = entrée retardée de 28 échantillons |
| Compensation de niveau | ±1,8 dB entre familles et drives sur guitare de synthèse |
| Mode Tempo | 1/16 à 120 BPM pendant 10 s : toutes les jonctions sur la grille (0 échantillon d'écart) |
| Mode Attaque | 12 attaques sur 12 sur guitare de synthèse (notes douces après notes fortes comprises, d'où la sensibilité par défaut à 95 %) |
| Granulaire | vitesses justes (sinus 440 Hz à −7, 0 et +12 demi-tons), interpolation d'Hermite : résidu −77 dB, aucun clic aux bords de grain, gel stable |
| Dans un hôte | le `.vst3` donne la sortie de la classe à 0 près, la classe celle du moteur à 1e-8 près, dans les trois réglages de qualité |
| CPU | granulaire 4 couches ≈ 1,5 % d'un cœur ; distorsion ×4 ≈ 4,5 à 7 % |
| pluginval niveau 10 | réussi |

Pas vérifié : l'écoute dans Live, une vraie guitare (la compensation de niveau est calée sur une guitare de synthèse), le mode Tempo avec le transport de Live (seul l'hôte de test l'a simulé). Changer la qualité alloue de la mémoire dans le fil audio : c'est rare et précédé d'un fondu, mais à éviter pendant une prise.


## Vérifications faites (Linux, GCC 13)

- **Vocodeur** (`tests/test_vocoder.cpp`) :
  - bruit blanc en modulateur et en porteuse : sortie plate à 1 à 2 dB près à 16 et 32 bandes (8 dB à 8 bandes, inhérent : chaque bande couvre près d'une octave), niveau à ±0,6 dB du modulateur ;
  - voyelle « a » de synthèse : enveloppe spectrale transmise (corrélation 0,87 à 0,90) ; Formants +12 : l'enveloppe monte d'une octave ;
  - guitare de synthèse (Karplus-Strong) sur porteuse RandSynth : niveau auto à ±1,5 dB de la guitare, quel que soit l'aplatissement ;
  - modulateur silencieux : sortie < −90 dBFS ; potard Fréq max balayé brutalement de 20 kHz à 50 Hz : crête identique au réglage fixe ; réglages extrêmes changés toutes les 100 ms : jamais de NaN ;
  - CPU : environ 2,5 % d'un cœur pour 32 bandes en stéréo.
- **RandSynth FX dans un hôte** : guitare en entrée, vocodeur en marche, drone, ×2, et suivi de hauteur (la guitare joue le synthé, le MIDI est ignoré) : le `.vst3` donne exactement la sortie du moteur seul (synthé + vocodeur + suivi + dry).
- **pluginval** au niveau 10 : réussi pour les trois plugins.

- **LFO contre RandLFO** : `lfo_default`, `lfo_phase_expo_silence` et `lfo_sync_cycles` identiques au bit près (192 000 échantillons chacun).
- **Modulation contre `rand_ref.py`** (étendu, voir `tests/rand_ref.py`) : `synth_lfo_global_spread` (LFO global sur Dispersion) et `synth_lfo_pervoice_pitch_drone` (LFO par voix sur Hauteur et Volume, en drone sur 4 voix) identiques au bit près. Les anciens vecteurs sont régénérés à l'identique par le script étendu.
- **Contrôles indépendants de la référence** : la Hauteur modulée fait bien varier la fréquence (3 à 10 passages par zéro par 50 ms, contre 6 à 7 sans LFO) ; en mode par voix, les 4 LFO dérivent indépendamment ; un LFO carré sur Volume, Largeur et Hauteur ne clique pas (saut max 0,084, contre 0,67 sans le lissage de 2 ms et 0,044 pour le drone sans LFO, dont le volume est plus bas) ; 18 cibles × 2 modes à profondeurs extrêmes sans NaN ; avec Graine fixe, deux rendus sont identiques et Reset redonne la même courbe.
- **Dans un hôte** : avec LFO par voix et LFO global, le `.vst3` donne exactement la sortie du moteur seul.

- **Moteur vs `rand_ref.py`** (mode compatible M4L) : `synth_drone_dirty` et `synth_notes_glitch` identiques au bit près ; `synth_drone_clean100` à 8,9e-16 près. Cet écart vient de `sum()` de Python ≥ 3.12, qui fait une somme compensée dans le FIR ; le C++, comme gen~, somme directement.
- **Hôte de vérification** : le `.vst3` chargé comme dans un DAW (blocs de 1 à 512 échantillons, MIDI en milieu de bloc, vol de voix, ×2, drone) donne **exactement** la sortie du moteur seul.
- **pluginval** au niveau de rigueur 10 : réussi (état, automation, fil de paramètres, éditeur pendant le traitement, fuzz des paramètres).
- **Mode plugin** : aucune valeur non finie sur 16 combinaisons de modes extrêmes ; bascule ×1/×2 sans clic (saut maximal 0,051, identique au signal normal, contre 1,85 avec la bascule brute du device M4L).
- CPU (48 kHz, 4 voix) : 1 à 2,5 % d'un cœur sans LFO, environ 3 % avec LFO par voix et 3 slots, environ 4 % en plus avec ×2. Mesures un peu bruitées sur la machine de test.

Pas encore vérifié : la compilation MSVC (le workflow la fait), l'écoute dans Live, le panneau Sidechain de l'instrument dans Live 11, et le vocodeur comme le suivi de hauteur sur une vraie guitare (seulement des guitares de synthèse ici).
Sous MSVC, `sin`/`pow`/`log` ne sont pas ceux de la glibc : le test de référence peut y montrer des écarts de l'ordre de 1e-15, ou plus si un arrondi de durée (`floor`) bascule. Le son n'est pas en cause.

## Différences avec le device M4L (choix validés)

| Point | M4L | VST |
| --- | --- | --- |
| Suréchantillonnage | ×2 automatique dès Dirty/Clean ≥ 75 % | Sélecteur **Suréch.** Off/×2 séparé, non automatisable |
| Dirty/Clean | BLAMP complet à 75 % | BLEP complet à 50 %, BLAMP complet à 100 % (`ka = (c−50)/50`) |
| Changement de taux | immédiat, vieux échantillons dans le FIR → clic | fondu 5 ms, FIR vidé pendant le silence, fondu 5 ms |
| Anti-continu | coefficient fixe 0,995 : −2,8 dB à 40 Hz à 48 kHz, −6,7 dB à 96 kHz | coupure 5 Hz calée sur la fréquence d'échantillonnage : −0,06 dB à 40 Hz |
| MIDI | par bloc Max | précis à l'échantillon |
| Paramètres continus | appliqués tels quels | Volume, Largeur, Hauteur et Désaccord du drone, Dirty/Clean lissés sur 20 ms |
| Valeurs des paramètres | — | ramenées à 1e-4 près : supprime le bruit des conversions normalisées de l'hôte, pour qu'une même graine donne la même courbe dans tous les DAW |
| Latence | non signalée | 12 échantillons signalés à l'hôte en ×2 (retard du demi-bande : 11,5) |

Le mode exact du device reste disponible dans le moteur (`SynthOptions::compatM4L`) : c'est lui que vérifie le test de référence.

## Ce qui reste à faire

- Valider le suivi de hauteur et le vocodeur sur de vrais enregistrements de guitare (DI).
- Valider RandGuitar sur une vraie guitare dans Live (niveaux, mode Tempo, réglages par défaut).
- Pédale de sustain, pitch bend, MPE : absents du device, donc non portés.

## Licence de JUCE

JUCE 8 est sous double licence (AGPLv3 ou licence commerciale JUCE). Pour un usage personnel, aucune démarche. Pour diffuser un binaire sans publier les sources, vérifier les conditions sur juce.com. Le SDK VST3 est sous licence MIT depuis la version 3.8.
