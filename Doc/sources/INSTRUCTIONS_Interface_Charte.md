# Gamme Rand — instructions d'intégration de l'interface (JUCE)

> À joindre à ce message :
> 1. **RandGamme_assets.zip** : graphismes, fonds, glyphes, banc d'essai, générateurs. Lis d'abord son `LISEZMOI.md`.
> 2. **Captures des maquettes**, exportées du canevas de design : RandLFO, RandSynth et RandGuitar, en versions sobre et psy. Elles font foi pour la disposition. En cas d'écart avec ce document, ce sont les captures qui ont raison.
> 3. **Le code actuel des plugins** (zip du projet), s'il n'est pas déjà dans ta session.
>
> Objectif : remplacer l'interface actuelle de chaque plugin de la gamme Rand par l'interface de la charte, sans toucher au DSP.

---

## 0. Avant de coder : questions à poser à D

Pose ces questions **en une seule fois**, puis avance avec des choix raisonnables que tu signales.

- **[À demander]** Quels plugins existent déjà en VST3 (RandLFO, RandSynth, RandGuitar) ? Lesquels faut-il habiller dans cette session ?
- **[À demander]** Les polices ne sont pas dans le zip. D peut-il fournir les TTF de **Barlow Condensed** (600, 800) et de **JetBrains Mono** (400) ? Ces trois polices sont sous licence OFL. Sinon, et si tu as accès au réseau, télécharge-les depuis Google Fonts ou GitHub.
- **[À demander]** Pour le choix sobre / psy : un simple réglage d'apparence enregistré avec la session, non automatisable (c'est ce que je recommande), ou un paramètre ?

---

## 1. Principe de la charte (à respecter partout)

- **Hasard déterministe** : une même graine donne le même résultat. Chaque plugin a son **attracteur étrange**, tracé en fond à partir de la graine du moteur. Quand on appuie sur **RESET**, la nouvelle graine relance le moteur et **redessine le fond**.
- Chaque plugin a **deux apparences sur un même châssis** : *sobre* et *psy*. Seuls le fond et la couleur d'accent changent.

| Plugin | Attracteur | Accent sobre | Bouton RESET (sobre) | Accent psy | RESET (psy) | Fond psy |
|---|---|---|---|---|---|---|
| RandLFO | Lorenz | `#5cc8ff` (fichiers `cyan`) | `#1f6fd6` | `#3fe9ff` (`neon-cyan`) | `#d61fb0` | néon, sur `#10051f` |
| RandSynth | Aizawa | `#5fe0c0` (`vert-eau`) | `#1b9a82` | `#3fe9ff` (`neon-cyan`) | `#d61fb0` | taches, sur `#2a0c55` |
| RandGuitar | Rössler | `#ff6b78` (`rouge`) | `#c8283c` | `#ffe14a` (`jaune`) | `#d61fb0` | arc-en-ciel + rayures, sur `#0b0612` |

Le fond sobre est toujours `#141414`.

**Règles :**
- **Un seul accent par plugin.** Il sert aux LED, aux repères, aux valeurs et au bouton RESET, et à rien d'autre.
- **La lumière indique l'état.** Un élément allumé est actif ; un élément éteint reste visible.
- **Interrupteur** : pour l'on/off d'un module, ou pour un choix entre deux valeurs. Au-delà de deux choix, utiliser un **sélecteur segmenté**.
- **Potard bipolaire** : uniquement pour les valeurs signées (profondeur, biais, vitesse, octave).
- **Faders** : uniquement pour des poids relatifs, toujours avec leur icône.
- **Valeurs** : en JetBrains Mono, dans la couleur d'accent, sous l'étiquette. Unités en français : ms, s, dB, Hz, c, dt, %.

---

## 2. Châssis (identique pour tous)

- **Fenêtre** : 1000 × 700 px logiques, marge extérieure 16, gouttière 12. Colonne gauche flexible (≈ 596), colonne droite **360**.
- **Mise à l'échelle** : redimensionnable de 75 à 150 %, proportions fixes (`setResizeLimits`, `getConstrainer()->setFixedAspectRatio`). Tout est positionné dans un repère 1000 × 700, puis mis à l'échelle par `AffineTransform`.
- **En-tête « affiche »** (64 px, rayon 8, fond `#e9e8e5`), de gauche à droite :
  - le nom du plugin (Barlow Condensed 800, 28 px, interlettrage 0,06 em, couleur `#141414`) ;
  - le sous-titre en capitales (600, 12 px, interlettrage 0,18 em, `#3a3a3a`) ;
  - un filet de 1,5 px sous ce bloc ;
  - le **glyphe** de l'attracteur (`glyphes/glyphe_<attracteur>_noir.svg`, 110 × 44, chargé en `juce::Drawable`) ;
  - à droite, une pastille sombre (`rgba(10,10,11,0.9)`, rayon 10) qui contient : « GRAINE » suivi de la graine sur 4 chiffres (JetBrains Mono 15, accent, sur un afficheur `#050506`), puis les interrupteurs compacts **FIXE** et **SYNC**, puis le bouton **RESET**.
- **Panneaux** : fond `rgba(13,13,14,0.84)`, bord `rgba(255,255,255,0.07)`, rayon 10, marge intérieure 14, ombre portée douce. Le fond génératif doit rester visible à travers.
- **Titre de section** : Barlow Condensed 600, 13 px, capitales, interlettrage 0,24 em, suivi d'un filet de 1 px (`rgba(255,255,255,0.14)`). Les contrôles d'en-tête de section (on/off du module, choix à deux valeurs) se placent à droite du filet.
- **Couleurs de texte** : texte `#ece9e4`, secondaire `#b9b5af`, tertiaire `#8e8b86`. Écrans et afficheurs : fond `#050506`, bord `#1f1f22`, rayon 6.
- **Sélecteur segmenté** : bord `#2c2c30`, rayon 6. Le segment actif a un fond `#26262a` et un texte de la couleur d'accent ; les autres, un texte `#8e8b86`.

---

## 3. Composants (code partagé)

Crée un dossier commun `Shared/RandUI/`, utilisé par tous les plugins. Ne le copie pas dans chaque projet : pointe vers ce dossier ou fais-en un module JUCE.

| Classe | Rôle |
|---|---|
| `RandTheme` | Accent, couleur du RESET, couleur de fond, type d'attracteur, mode psy, noms des filmstrips |
| `RandLookAndFeel` | Polices, couleurs, dessin à partir des filmstrips |
| `RandKnob` (`juce::Slider`, rotatif) | Filmstrip `potards/potard_<taille>_<accent>[_bipolaire]@2x.png`, en 4 tailles : 76, 62, 52 et 40. L'étiquette et la valeur sont dessinées en texte sous le potard. |
| `RandFader` (`juce::Slider`, vertical) | Filmstrip `faders/fader_<accent>@2x.png`, avec l'icône de forme au-dessus de l'étiquette (icônes : voir `sources/maquette_randlfo.js` et le composant Fader) |
| `RandToggle` (`juce::ToggleButton`) | `interrupteurs/interrupteur_<normal|compact>@2x.png` (image 0 = off, image 1 = on), avec une LED ; variante à **deux étiquettes** (haut et bas, l'étiquette active en accent) |
| `RandSegmented` | Sélecteur à plus de deux choix, relié à un `AudioParameterChoice` |
| `RandPanel`, `RandSectionTitle`, `RandHeader`, `RandScreen` | Le châssis décrit en section 2 |
| `RandBackground` | Le fond génératif (voir section 4) |

**Filmstrips** : bandes verticales de **101 images**. Le cadre d'une image fait (diamètre + 24) px de côté pour les potards, 40 × 100 pour le fader, 46 × 76 pour l'interrupteur normal, 30 × 50 pour le compact. Intègre **uniquement les versions @2x** (`juce_add_binary_data`) et réduis-les à l'affichage. Le code de lecture se trouve dans le `LISEZMOI` du zip, section JUCE.

**Interaction** :
- glisser verticalement, sensibilité ≈ 150 px pour toute la course ;
- Maj : réglage fin (× 1/8) ;
- double-clic : valeur par défaut ;
- molette ;
- infobulle avec le nom complet ;
- `SliderAttachment` et `ButtonAttachment` sur l'APVTS existant.

**Formatage des valeurs** : passe par le `getText` des paramètres existants, et mets-le au format français si besoin (virgule décimale, unités de la section 1).

---

## 4. Fond génératif

- **Porte en C++** les fonctions `rng`, `attractor`, `fitPts`, `chaos` et `chaosPsy` de `sources/maquette_randlfo.js`, plus `splat` et `scratches` pour les fonds psy. Le résultat doit être **identique** à la maquette pour une même graine : même PRNG (mulberry32 avec la constante 2654435761), mêmes paramètres, même intégration RK4, mêmes couleurs. Les SVG et PNG de `fonds/` (graine 427) servent de **référence de test**.
- Le rendu se fait dans une `juce::Image` à la taille réelle (échelle × facteur d'affichage), **hors du thread audio et hors du thread de messages** (`juce::ThreadPool`). Le résultat s'échange de façon atomique.
- Recalcul uniquement quand la graine, l'apparence ou la taille changent. Pendant le calcul, garde l'ancienne image.
- La **graine** est celle du moteur. Lis-la côté interface, par un listener de paramètre ou un atomic. Elle ne doit jamais transiter par `processBlock`.
- Garde le **vignettage** : un dégradé radial, transparent jusqu'à 40 %, puis noir à 55 % d'opacité sur les bords.

---

## 5. Disposition par plugin

Les tailles sont les diamètres des potards. Les « (bip.) » sont des potards bipolaires. **Relie chaque contrôle à l'ID de paramètre existant.** Si un contrôle de la maquette n'a pas de paramètre, ne crée **pas** de DSP : laisse le contrôle grisé et note-le dans ton rapport. Si un paramètre existant n'a pas de contrôle, ajoute-le dans la section la plus proche et signale-le.

### RandLFO — sous-titre « LFO aléatoire par événements », glyphe Lorenz

- **Gauche**
  - **COURBE** : un écran de 566 × 176 qui montre 3 s de passé et 1 s à venir. La ligne « maintenant » est placée à 75 % de la largeur. La courbe passée est un trait plein dans la couleur d'accent, avec un léger halo ; la courbe à venir est en pointillés, à 45 % d'opacité. Un petit trait en bas marque chaque nouvel événement. Les données viennent du tampon d'avance existant, par une FIFO sans verrou, et l'écran se rafraîchit à 30 Hz.
  - **FORME** : en en-tête, deux interrupteurs compacts à deux étiquettes, **HZ / CYCLES** et **DÉCALAGE / PHASE**. Potards 62 : FRÉQ., AMP MIN, AMP MAX, LISSAGE, RAPPEL, DÉPART. Sous-titre « POIDS DES FORMES », puis 6 faders : SINUS, TRI, RAMPE, CARRÉ, ALÉA, SILENCE.
- **Droite**
  - **TEMPS** : potards 62 : DURÉE MIN, DURÉE MAX, DISTRIB., AVANCE.
  - **SORTIES** : 3 lignes. Chaque ligne a un interrupteur compact (numéro du slot), un bouton MAP, le nom de la cible, puis 4 potards 40 : PROF. (bip.), OFFSET, MIN, MAX.

### RandSynth — sous-titre « Synthèse stochastique · 4 voix », glyphe Aizawa

- **Gauche**
  - **MOTEUR** : en en-tête, l'interrupteur à deux étiquettes **CLEAN / DIRTY**. Potards 62 : PÉR. MIN, PÉR. MAX, DISPERSION, AMP MIN, AMP MAX, DISTRIB. Ensuite, 6 faders de formes (comme RandLFO), un séparateur, puis 4 potards 40 sur deux colonnes : LISSAGE, RAPPEL, DÉPART, GLISSE.
  - **LFO INTERNES** : 2 lignes. Chaque ligne a un interrupteur compact « LFO n » et la cible (« → Dispersion »), puis 6 potards 40 : DURÉE MIN, DURÉE MAX, PROF. (bip.), OFFSET, LISSAGE, GRAINE.
- **Droite**
  - **VOIX** : potards 62 : ATTAQUE, RELEASE, LARGEUR, VOLUME. Ensuite, l'interrupteur normal **DRONE**, puis 4 potards 52 : VOIX, HAUTEUR, DÉSACC., SPREAD.
  - **SUIVI GUITARE** : l'interrupteur normal **SUIVI**, puis 5 potards 40 : SENSIB., CONFIANCE, GLISSE, OCTAVE (bip.), DRY/WET. Enfin, le sélecteur QUANTIF. : OFF / DEMI-TON / GAMME.

### RandGuitar — sous-titre « Distorsion aléatoire · Découpeur granulaire », glyphe Rössler

- **Gauche**
  - **DISTORSION ALÉATOIRE** : en en-tête, l'interrupteur compact **ON** (activation du module) et l'interrupteur à deux étiquettes **CLEAN / DIRTY**. Potards 62 : DRIVE MIN, DRIVE MAX, BIAIS (bip.), TONALITÉ, LISSAGE, DRY/WET. Ensuite, 7 faders de familles : TANH, CLIP, FOLD, ASYM., REDRESS., BITS, SILENCE.
  - **DÉCOUPEUR GRANULAIRE** : en en-tête, l'interrupteur compact **ON** et l'interrupteur à deux étiquettes **HARM. / LIBRE**. Potards 62 : POS. MIN, POS. MAX, LONGUEUR, VITESSE (bip.), INVERSION, DRY/WET.
- **Droite**
  - **DÉCLENCHEMENT** : le sélecteur LIBRE / TEMPO / ATTAQUE, puis des potards 62 : DURÉE MIN, DURÉE MAX, SENSIB., DISTRIB.
  - **ROUTAGE & SORTIE** : l'interrupteur normal à deux étiquettes **DIST → GRAN / GRAN → DIST** et l'interrupteur normal **COMPENS.**, puis 4 potards 52 : TAMPON, LARGEUR, MIX, VOLUME.

Les valeurs affichées dans les maquettes sont fictives : affiche les vraies.

---

## 6. Contraintes

- **Aucun changement du DSP**, ni des IDs de paramètres, ni du format d'état. Les sessions existantes doivent se rouvrir à l'identique.
- **Aucun accès** au thread audio depuis l'interface, sauf par des atomics ou une FIFO sans verrou. Aucune allocation ni aucun verrou dans `processBlock`.
- **Performances** :
  - l'image de fond et les panneaux statiques sont mis en cache (`setBufferedToImage` ou image pré-rendue) ;
  - seuls les contrôles modifiés et les écrans sont redessinés ;
  - un seul `Timer` à 30 Hz par éditeur ;
  - objectif : moins de 2 % d'un cœur pour l'interface au repos.
- Le code doit compiler **sans nouvel avertissement** avec JUCE 8 (CMake), sur macOS (Xcode) et Windows (MSVC 2022), en VST3, AU et Standalone.
- Commente en français les choix qui ne sont pas évidents.

---

## 7. Vérification et livrables

1. **Captures automatiques.** Ajoute à la Standalone une option `--snapshot <dossier>` qui produit, sans fenêtre, un PNG @2x de chaque apparence (sobre et psy), graine 427, avec `createComponentSnapshot`. Ces images serviront aussi pour le README GitHub.
2. **Comparaison.** Mets ces captures côte à côte avec les maquettes et liste les écarts : position, taille, couleur, texte.
3. **Test du fond.** Pour la graine 427, compare le fond C++ au PNG de référence du zip. L'écart moyen doit être très faible ; donne la valeur mesurée.
4. **Livrables** :
   - le code (`Shared/RandUI/` + éditeurs) ;
   - le CMake mis à jour ;
   - les captures ;
   - une section « Interface » dans le README ;
   - la **liste de ce qui n'a pas pu être vérifié** : compilation Mac / Windows, test dans un DAW, HiDPI réel… Ne présente jamais comme validé ce qui ne l'a pas été.

Ordre conseillé :
1. `RandUI` et le banc de composants (un éditeur de test avec tous les contrôles) ;
2. le fond génératif et son test ;
3. RandLFO ;
4. RandSynth ;
5. RandGuitar ;
6. les captures et le README.