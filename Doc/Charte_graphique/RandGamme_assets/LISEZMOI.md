# Gamme Rand — graphismes d'interface

Graphismes de RandLFO, RandSynth, RandGuitar, et de Makam Shifter plus tard. Ils sont générés à partir du code de la maquette, ce qui garantit un rendu identique.
Chaque image existe en deux résolutions : **1x** et **@2x** (écrans HiDPI / Retina).

## Contenu

| Dossier | Contenu |
|---|---|
| `potards/` | Filmstrips verticales de **101 images** (0 % → 100 %), pour les diamètres 40, 52, 62 et 76 px, en version normale et **bipolaire** (les LED partent du centre). Le cadre est carré, de (diamètre + 24) px de côté, pour laisser la place à l'ombre et au halo. `potard_XX_socle.png` contient le potard sans repère ni LED allumée, pour dessiner la valeur en code. |
| `faders/` | Filmstrip verticale de 101 images (cadre 40 × 100), plus le rail et le curseur séparés. |
| `interrupteurs/` | Interrupteur à levier chromé, en **2 images (off, puis on)**. Normal : cadre 46 × 76. Compact : cadre 30 × 50. Le dossier contient aussi les LED (off, on) par couleur. |
| `fonds/` | Fonds 1000 × 700 en SVG (vectoriel) et en PNG, graine 427. Il y a une version sobre et une version psy par plugin, plus les explorations A à D. Les couleurs de fond et d'accent sont dans `couleurs.json`. |
| `glyphes/` | Logos-glyphes au trait (Lorenz, Rössler, Aizawa), en noir pour l'en-tête « affiche » et en blanc. |
| `banc_essai.html` | Banc d'essai : ouvre-le dans un navigateur pour manipuler les filmstrips sur les vrais fonds, plugin par plugin, en 1x ou @2x. |
| `max/rand_filmstrip.js` | Script `jsui` pour afficher et piloter une filmstrip dans Max for Live (pas encore testé dans Max). |
| `sources/` | Les générateurs : code de la maquette, rendu des contrôles et rendu des fonds. |
| `filmstrips.json` | La liste des filmstrips, avec leur nombre d'images, la taille du cadre et l'accent. |

## Couleurs d'accent

| Plugin | Sobre | Psy |
|---|---|---|
| RandLFO (Lorenz) | `cyan` #5cc8ff | `neon-cyan` #3fe9ff |
| RandSynth (Aizawa) | `vert-eau` #5fe0c0 | `neon-cyan` #3fe9ff |
| RandGuitar (Rössler) | `rouge` #ff6b78 | `jaune` #ffe14a |

## Utilisation dans JUCE

```cpp
// Dans le LookAndFeel. Charger l'image @2x avec ImageCache::getFromMemory (BinaryData::...).
void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                       float pos, float, float, juce::Slider&) override
{
    constexpr int nbImages = 101;
    const int i  = juce::jlimit (0, nbImages - 1, (int) std::round (pos * (nbImages - 1)));
    const int fw = strip.getWidth();                     // côté d'une image dans la bande
    g.drawImage (strip, x, y, w, h, 0, i * fw, fw, fw);  // découpe l'image n° i
}
```
L'interrupteur se gère de la même façon avec un `ToggleButton` : l'image 0 pour off, l'image 1 pour on.

**Fonds :** les PNG correspondent à la graine 427. Pour que RESET redessine le fond comme dans la maquette, porte en C++ les fonctions de `sources/maquette_randlfo.js` (`attractor`, `chaos`, `chaosPsy`). C'est quelques milliers de pas de Runge-Kutta, calculés une seule fois par reset, dans une `juce::Image` hors du thread audio.

## Utilisation dans Max for Live

1. Copie le PNG (par exemple `potard_62_cyan@2x.png`) et `max/rand_filmstrip.js` dans le dossier du device (ou dans un dossier du chemin de recherche de Max).
2. Dans le patch, crée un objet `jsui`. Dans l'inspecteur, règle **JavaScript File** sur `rand_filmstrip.js` et **Arguments** sur `potard_62_cyan@2x.png 101 dial`.
3. Donne à l'objet la taille d'un cadre 1x : 86 × 86 pour un potard de 62, 40 × 100 pour un fader, 46 × 76 pour un interrupteur normal (avec les arguments `interrupteur_normal@2x.png 2 toggle`).
4. La sortie donne un float de 0 à 1. Branche-la sur un `scale`, puis sur ton paramètre. Pour que Live mémorise la valeur, garde un `live.numbox` (caché en mode Présentation) relié dans les deux sens.

⚠️ Script non testé dans Max. Si l'image n'apparaît pas ou se décale, essaie d'abord de supprimer la ligne `mgraphics.translate(...)` (voir le commentaire dans le script).

## Régénérer

```bash
node sources/generer_fonds.js <Main.dc.html> <dossier>   # fonds + glyphes (SVG)
python3 sources/generer_controles.py                       # filmstrips (Playwright + Chrome)
```
