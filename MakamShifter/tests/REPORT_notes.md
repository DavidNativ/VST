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
