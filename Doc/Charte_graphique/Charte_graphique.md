# Charte graphique de la gamme Rand

Cette charte reprend les instructions d'origine ([Instructions_integration_JUCE.md](Instructions_integration_JUCE.md)) et le pack de graphismes ([RandGamme_assets/](RandGamme_assets/LISEZMOI.md)). Elle les complète avec les trois plugins dessinés après coup : RandSpark, RandFlamenco et RandTaraf. Elle décrit ce qui est codé dans `Shared/RandUI/`, et en particulier `RandTheme.h`, qui fait référence.

## 1. Principes

- **Hasard déterministe.** Chaque plugin a son attracteur étrange, tracé en fond à partir de la graine du moteur. Une même graine donne le même fond. RESET tire une nouvelle graine : le moteur repart et le fond est redessiné.
- **Deux apparences sur un même châssis : sobre et psy.** Seuls le fond, la couleur d'accent et la couleur du RESET changent. L'apparence est un réglage de session (enregistré avec le projet, non automatisable).
- **Un seul accent par plugin.** Il sert aux LED, aux repères, aux valeurs et au bouton RESET, et à rien d'autre.
- **La lumière indique l'état.** Un élément allumé est actif ; un élément éteint reste visible.
- **Un type de contrôle par usage.**
  - Interrupteur : on/off d'un module ou choix entre deux valeurs.
  - Sélecteur segmenté : au-delà de deux choix.
  - Potard bipolaire : seulement pour les valeurs signées (profondeur, biais, vitesse, octave).
  - Fader : seulement pour des poids relatifs, toujours avec son icône.
- **Valeurs** en JetBrains Mono, dans la couleur d'accent, sous l'étiquette. Format français : virgule décimale, unités ms, s, dB, Hz, c, dt, %.

## 2. Identité de chaque plugin

Le fond sobre est toujours `#141414`. Le RESET psy est toujours `#d61fb0`.

| Plugin | Sous-titre | Attracteur | Accent sobre | RESET sobre | Accent psy | Fond psy |
| --- | --- | --- | --- | --- | --- | --- |
| RandLFO | LFO aléatoire par événements | Lorenz | `#5cc8ff` (cyan) | `#1f6fd6` | `#3fe9ff` (neon-cyan) | néon, sur `#10051f` |
| RandSynth / FX | Synthèse stochastique · 4 voix | Aizawa | `#5fe0c0` (vert-eau) | `#1b9a82` | `#3fe9ff` (neon-cyan) | taches, sur `#2a0c55` |
| RandGuitar | Distorsion aléatoire · Découpeur granulaire | Rössler | `#ff6b78` (rouge) | `#c8283c` | `#ffe14a` (jaune) | arc-en-ciel + rayures, sur `#0b0612` |
| RandSpark | Étincelles sonores · Glitch humanoïde | Halvorsen (a = 1,4) | `#ffb347` (ambre) | `#d9771f` | `#b8ff3c` (acide) | éclairs, sur `#0d0618` |
| RandFlamenco | Compás vivo · Palmas · Abanico · Segunda | Thomas (b = 0,19) | `#f2b84b` (oro) | `#b3261e` (rouge flamenco) | `#ff3355` (clavel) | lunares + abanicos, sur `#7a0f1c` |
| RandTaraf | Cordes sympathiques · Guitare | Dadras | `#8fa2ff` (indigo) | `#3c46a8` | `#ffb000` (safran) | cordes, sur `#1b0a33` |

Les noms entre parenthèses sont les suffixes des fichiers de filmstrips (`potard_62_oro@2x.png`, `led_clavel@2x.png`…). Les accents d'origine viennent du pack. Pour ambre, acide, oro, clavel, indigo et safran, j'ai recoloré les filmstrips d'origine. Ils sont dans `Shared/RandUI/assets/`.

Les captures de référence de chaque plugin, dans les deux apparences, se trouvent dans [docs/interface/](../../docs/interface/). Les fonds de référence (graine 427) sont dans [docs/fonds/](../../docs/fonds/) et [RandGamme_assets/fonds/](RandGamme_assets/fonds/).

## 3. Typographie

| Usage | Police | Taille, graisse, interlettrage | Couleur |
| --- | --- | --- | --- |
| Nom du plugin (en-tête) | Barlow Condensed | 28 px, 800, 0,06 em | `#141414` |
| Sous-titre (en-tête) | Barlow Condensed | 12 px, 600, capitales, 0,18 em | `#3a3a3a` |
| Titre de section | Barlow Condensed | 13 px, 600, capitales, 0,24 em, suivi d'un filet | `#ece9e4` |
| Étiquettes | Barlow Condensed | 600, capitales | `#b9b5af` |
| Valeurs, graine, afficheurs | JetBrains Mono | 15 px pour la graine | accent |

Les polices sont sous licence OFL : `Shared/RandUI/assets/OFL_*.txt`.

## 4. Couleurs du châssis

| Élément | Couleur |
| --- | --- |
| Texte / secondaire / tertiaire | `#ece9e4` / `#b9b5af` / `#8e8b86` |
| En-tête « affiche » | fond `#e9e8e5`, encre `#141414` et `#3a3a3a` |
| Pastille de l'en-tête (GRAINE, FIXE, SYNC, RESET) | `rgba(10,10,11,0.9)`, rayon 10 |
| Panneaux | fond `rgba(13,13,14,0.84)`, bord `rgba(255,255,255,0.07)`, rayon 10, ombre douce |
| Filets | `rgba(255,255,255,0.14)`, 1 px |
| Écrans et afficheurs | fond `#050506`, bord `#1f1f22`, rayon 6 |
| Sélecteur segmenté | bord `#2c2c30`, rayon 6 ; segment actif : fond `#26262a`, texte en accent ; les autres en `#8e8b86` |

## 5. Châssis

- **Fenêtre** : 1000 × 700 px logiques, redimensionnable de 75 à 150 % à proportions fixes.
- **Marges et colonnes** : marge extérieure 16, gouttière 12. Colonne gauche flexible (≈ 596 px), colonne droite de 360 px.
- **En-tête** de 64 px, de gauche à droite :
  - nom et sous-titre, avec un filet de 1,5 px dessous ;
  - glyphe de l'attracteur (110 × 44) ;
  - pastille GRAINE / FIXE / SYNC / RESET.
- **Panneaux** : marge intérieure 14. Le fond génératif reste visible à travers.
- **Pages en plus** (RandSynth : SYNTHÉ / LFO / VOCODEUR ; RandSpark, RandFlamenco, RandTaraf : selon le plugin) : sélecteur de mode sous l'en-tête, même châssis.
- **Barre de presets** : dans le châssis, même style que les sélecteurs.

## 6. Composants

| Composant | Graphisme | Tailles |
| --- | --- | --- |
| Potard | filmstrip `potard_<taille>_<accent>[_bipolaire]@2x.png`, 101 images | 76, 62, 52, 40 |
| Fader | `fader_<accent>@2x.png`, icône de forme au-dessus de l'étiquette | 40 × 100 |
| Interrupteur | `interrupteur_<normal|compact>@2x.png` + LED `led_<accent>@2x.png` ; variante à deux étiquettes, l'active en accent | 46 × 76, 30 × 50 |
| Sélecteur segmenté | dessiné | — |
| Bouton d'action (RESET, MAP, presets) | dessiné ; le RESET prend sa couleur propre | — |

**Interaction :**
- glisser verticalement, environ 150 px pour toute la course ;
- Maj pour le réglage fin (× 1/8) ;
- double-clic pour revenir à la valeur par défaut ;
- molette ;
- infobulle avec le nom complet.

Seules les versions @2x sont intégrées ; elles sont réduites à l'affichage.

## 7. Fonds génératifs

- C'est un portage exact de `RandGamme_assets/sources/maquette_randlfo.js` : PRNG mulberry32, intégration RK4, mêmes paramètres, mêmes couleurs. Les fonds de `fonds/` (graine 427) servent de référence.
- **Vignettage** : dégradé radial, transparent jusqu'à 40 %, puis noir à 55 % d'opacité sur les bords.
- **Rendu** :
  - hors du thread audio et du thread de messages (ThreadPool), avec échange atomique de l'image ;
  - recalcul seulement quand la graine, l'apparence ou la taille changent.
- **Fonds psy** :
  - néon (RandLFO) ;
  - taches (RandSynth) ;
  - arc-en-ciel + rayures (RandGuitar) ;
  - éclairs : décharges ramifiées autour de l'attracteur (RandSpark) ;
  - lunares : robe à pois en quinconce, avec abanicos (éventails) et tracés or et noir (RandFlamenco) ;
  - cordes : lignes en ondes stationnaires safran, violet et turquoise, attracteur par-dessus (RandTaraf).

## 8. Écrans propres aux nouveaux plugins

Ils restent dans la charte : fond d'écran `#050506`, tracés en accent, un halo léger, rafraîchissement à 30 Hz par le timer unique de l'éditeur.

| Plugin | Écran | Ce qu'il montre |
| --- | --- | --- |
| RandSpark | Constellation | 4 s d'événements : étincelles en gerbes de rayons à leur hauteur (chevron si lu à l'envers, points de bégaiement), cris en contour de hauteur |
| RandSpark | Dérives (MOUVEMENT) | trois aiguilles centrées |
| RandFlamenco | Horloge du compás | roue des temps (12 en haut pour les palos de 12), accents du palo en grands points, aiguille de phase, éclairs des percussions, attaques de la guitare ; au centre le palo, le tempo, l'état du suivi, les jaleos et la segunda |
| RandFlamenco | Éventail | une baleine par copie de l'abanico, qui s'allume |
| RandTaraf | Cordes | une ligne par corde sympathique |

## 9. Contraintes

- L'interface ne touche au thread audio que par des atomics ou une FIFO sans verrou.
- **Caches** :
  - fond et panneaux statiques mis en cache ;
  - seuls les contrôles modifiés et les écrans sont redessinés.
- Un seul Timer à 30 Hz par éditeur.
- Objectif : moins de 2 % d'un cœur au repos. Mesuré : 1,6 à 1,9 %.
- Aucun nouvel avertissement de compilation.
