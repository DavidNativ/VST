# Instructions VST : LFO interne et suivi de hauteur dans RandSynth, nouveau plugin guitare

Ce document s'adresse à la session de Claude qui porte RandLFO / RandSynth en VST3. Lis d'abord `HANDOFF_VST.md` : le moteur d'événements décrit là-bas (tirages, modes Décalage/Phase, Lissage, Silence, graines, Dirty/Clean) est la base de tout ce qui suit.

L'utilisateur (D) est ingénieur audio/DSP et guitariste. Il travaille sous Ableton Live 11 Suite, sous Windows, et communique en français. Il veut des plugins qui marchent : teste ce que tu livres (rendu hors DAW, vecteurs de référence, mesures) et dis clairement ce qui n'a pas été testé dans Live.

Il y a trois demandes :
1. un **LFO interne** dans RandSynth (section 0) ;
2. une option de **suivi de hauteur** dans RandSynth, adaptée à la guitare (section 1) ;
3. un **nouveau plugin d'effet** pour guitare, avec **distorsion aléatoire** et **découpeur granulaire**, construit sur le même moteur (section 2).

Avant de coder, pose à D les questions marquées **[À demander]**. Pour le reste, fais des choix raisonnables et signale-les.

---

## 0. RandSynth : LFO interne

### Objectif
Intégrer RandLFO dans RandSynth pour moduler directement ses paramètres. Pas de mapping externe : la question « un VST ne peut pas piloter un autre plugin » ne se pose plus pour le synthé, et la modulation est précise à l'échantillon.

### LFO
- **2 LFO internes** (**[À demander]** : 1 ou 2), chacun avec exactement le moteur et les réglages de RandLFO : Durée min/max, Distribution, Fréq. (Hz ou Cycles), Amp min/max, poids des 6 formes (dont Silence), Départ (Décalage/Phase), Rappel, Lissage, Graine, Graine fixe, Sync + Grille, Reset.
- **Pas de lookahead** : il ne servait qu'à l'affichage dans RandLFO. Un petit écran de la courbe récente (passé seulement) suffit.
- **Mode par voix** (option par LFO) : soit un LFO global, soit une instance par voix avec sa propre graine (graine du LFO + numéro de voix). En Drone sur plusieurs voix, chaque voix dérive alors indépendamment.

### Slots de modulation
- **3 slots par LFO.** Chaque slot a une **cible** (menu), une **Prof.** de −100 à +100 % et un **Offset**, avec la même formule que RandLFO, appliquée à la plage du paramètre cible.
- **Cibles** : Hauteur (Drone), Dispersion, Pér. min, Pér. max, Amp min, Amp max, chacun des 6 poids de forme, Rappel, Lissage, Volume, Largeur, Dirty/Clean, Désaccord. Possibilité d'ajouter l'autre LFO en cible (Prof. ou durées), si le coût est raisonnable.
- **Modulation additive** : la modulation s'ajoute à la valeur du potard, sans la remplacer. Le potard reste la valeur centrale, et l'utilisateur peut encore le tourner. Le résultat est borné à la plage du paramètre.

### Quand la modulation s'applique
- **En continu** (à chaque échantillon, lissée) : Hauteur, Volume, Largeur, Désaccord. La Hauteur passe par le suivi de f0 existant (incréments multipliés par `f0/f0_précédent`).
- **Au début de chaque événement** pour tout le reste, puisque le moteur ne lit ces paramètres qu'à la création d'un événement. Ça colle à la logique de l'algorithme : chaque événement « photographie » l'état de la modulation.
- **Dirty/Clean modulé** : attention au passage du seuil de suréchantillonnage (75 %), qui remet les longueurs à l'échelle. Ajoute une hystérésis, ou limite la modulation de Dirty/Clean aux doses BLEP/BLAMP sans changer le taux.

### Reproductibilité
Avec Graine fixe, rendu identique à chaque lecture : les LFO se réinitialisent au lancement du transport (comme RandLFO), et les LFO par voix au note-on.

### Tests attendus
Ajoute des cas aux vecteurs de référence (`reference/rand_ref.py`, en réutilisant `lfo_render` et `engine_step`) : un LFO global sur Dispersion, un LFO par voix sur Hauteur en Drone. Vérifie l'absence de clic et de NaN, et mesure le CPU avec 4 voix et 2 LFO par voix.

---

## 1. RandSynth : suivi de hauteur pour guitare

### Objectif
La guitare jouée en direct pilote RandSynth sans MIDI. La hauteur détectée remplace la note MIDI (f0), et chaque note jouée déclenche une note-on, avec sa graine par note si Graine fixe est actif.

### Routage
Dans Live, un instrument VST3 qui reçoit de l'audio passe par une entrée sidechain, ce qui est peu pratique. Je recommande d'ajouter une **variante effet audio** (par exemple « RandSynth FX ») à placer directement sur la piste guitare : l'entrée sert à la détection, la sortie mélange guitare (dry) et synthé (wet). Le moteur reste le même.

**[À demander]** : D préfère-t-il cette variante effet, l'instrument avec sidechain, ou les deux ?

### Détection
- **Monophonique.** Le polyphonique passe déjà par le MIDI d'un micro hexaphonique (Roland GK, Fishman), qui pilote RandSynth tel quel.
- **Plage** : de E2 (82 Hz) à environ E6 (1,3 kHz), avec une marge basse pour les accordages graves (jusqu'à environ 55 Hz, A1). **[À demander]** l'accordage le plus grave utilisé.
- **Algorithme** : YIN ou MPM (McLeod), avec filtrage passe-bas préalable, seuil de confiance et protection contre les erreurs d'octave (hystérésis sur les sauts d'octave, préférence pour la période la plus longue en cas de doute).
- **Latence** : une détection fiable demande environ 2 périodes (≈ 25 ms sur le mi grave). Donne une estimation de hauteur rapide à l'attaque, affinée ensuite, et documente le compromis latence/fiabilité.
- **Attaques (onsets)** : détection sur le flux spectral ou l'énergie haute fréquence, avec période réfractaire, pour déclencher une note-on même quand la hauteur ne change pas (même note rejouée).
- **Fin de note** : quand le niveau passe sous un seuil (avec hystérésis), ou quand la hauteur devient instable.
- **Vélocité** : déduite de l'enveloppe à l'attaque.

### Comportement dans le moteur
- **Hauteur suivie en continu** (bends, vibrato) grâce au mécanisme existant : à chaque changement de f0, l'incrément de phase courant et l'ancien sont multipliés par `f0/f0_précédent`.
- **Nouvelle note détectée** : même logique qu'un note-on MIDI (compteur de déclenchement, graine par note arrondie au demi-ton si Graine fixe).

### Paramètres à ajouter
| Paramètre | Rôle |
| --- | --- |
| Suivi (on/off) | Active le suivi de hauteur (remplace le MIDI) |
| Sensibilité | Seuil d'entrée (gate) pour les attaques et la fin de note |
| Confiance | Seuil de fiabilité de la hauteur |
| Glisse | Lissage de la hauteur suivie (0 = brut, plus haut = portamento) |
| Quantif. | Off / demi-ton / gamme (**[À demander]** s'il veut des gammes) |
| Octave / Transpo | Décalage de la hauteur envoyée au moteur |
| Dry / Wet | Mélange guitare et synthé (variante effet) |

### Tests attendus
- Fichiers de guitare de test (notes isolées sur chaque corde, legato, bends, accords étouffés) ; demande à D d'en fournir ou synthétise-en à défaut.
- Mesures : erreur de hauteur en cents, taux d'erreurs d'octave, latence de détection.
- Aucun NaN, et le CPU mesuré.

---

## 2. Nouveau plugin d'effet guitare (nom de travail : « RandGuitar »)

Effet audio stéréo, construit sur le **même noyau C++** que RandSynth (moteur d'événements partagé, pas recopié). Deux modules enchaînables, chacun avec Dry/Wet et by-pass, ordre réglable.

### Déclenchement des événements (commun aux deux modules)
- **Libre** : durées aléatoires (ms), comme le LFO.
- **Tempo** : durées calées sur la grille de l'hôte (via `AudioPlayHead`).
- **Attaque** : chaque coup de médiator détecté lance un nouvel événement (même détecteur d'attaque qu'en section 1).
- Graine, Graine fixe et Reset comme dans les autres devices. Un poids **Silence** = événement sans effet (signal sec) pour le module concerné.

### 2a. Distorsion aléatoire
Chaque événement tire une **courbe de transfert** au lieu d'une forme d'onde.
- **Familles de courbes** (avec un poids par famille) : saturation douce (tanh), écrêtage dur, wavefolder, asymétrique (biais), redresseur demi ou double alternance, réduction de bits ou de fréquence d'échantillonnage.
- **Paramètres tirés par événement** : drive (plage min/max), biais/asymétrie, tonalité (filtre post-distorsion).
- **Jonctions** : pendant le Lissage, la guitare passe par l'ancienne et la nouvelle courbe, puis fondu demi-cosinus entre les deux sorties. Jamais de saut de courbe instantané.
- **Anti-aliasing** : reprends le principe du Dirty/Clean de RandSynth (0 % = brut ; Clean = suréchantillonnage ×4 conseillé pour la distorsion, avec ses filtres).
- **Volume** : compensation automatique du niveau (optionnelle), filtre anti-continu, garde-fous NaN.

### 2b. Découpeur granulaire
Un tampon circulaire enregistre les dernières secondes de guitare (4 à 8 s ; **[À demander]** la durée souhaitée). Chaque événement est un **grain** relu depuis ce tampon.
- **Tirés par événement** : position de lecture (à quel point remonter dans le passé, min/max), longueur, vitesse en demi-tons (plage, avec option Harm. : octaves et quintes), probabilité de lecture à l'envers, forme d'enveloppe du grain, gain.
- **Continuité** : équivalent du « départ depuis la dernière valeur » et du Lissage. Fondu entre le grain sortant (qui continue de jouer) et le grain entrant. Aucun clic aux jonctions.
- **Gel (Freeze)** : arrête l'écriture dans le tampon, les grains rejouent un moment figé (bouton, mappable sur un footswitch).
- **Densité** : un seul grain à la fois (fidèle au moteur), avec une option de 2 à 4 couches superposées pour les textures. **[À demander]** si les couches l'intéressent.
- **Interpolation** : interpolation de qualité pour les changements de vitesse (Hermite au minimum).

### Interface et intégration
- Paramètres automatisables et mappables à la souris ou au pied dans Live (pédale d'expression, footswitch pour Freeze, Reset, Graine fixe).
- Indicateur visuel des événements (forme de courbe active, position du grain dans le tampon).
- Latence déclarée correctement à l'hôte (suréchantillonnage, détection).

### Tests attendus
- Rendus hors DAW sur de vrais fichiers de guitare, avec graine fixe pour pouvoir les reproduire.
- Mesures : aliasing de la distorsion selon Dirty/Clean, absence de clics aux jonctions (pic de dérivée), CPU, latence.
- Liste claire de ce qui a été testé dans Live et de ce qui ne l'a pas été.

---

## 3. Ordre de travail proposé
1. Finir le portage VST3 de RandSynth (d'après `HANDOFF_VST.md`), validé contre `reference/rand_ref.py`.
2. Ajouter le LFO interne (section 0).
3. Ajouter le suivi de hauteur (section 1), avec la variante effet si D la valide.
4. Extraire le moteur d'événements en bibliothèque C++ partagée.
5. RandGuitar, en commençant par la distorsion aléatoire (2a), puis le découpeur granulaire (2b).

À chaque étape, livre une version qui fonctionne, avec ce qui a été mesuré, et pose les questions **[À demander]** de l'étape avant de la coder.
