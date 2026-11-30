// rand_filmstrip.js — jsui pour Max for Live : affiche une filmstrip de la gamme Rand
// et la pilote à la souris.
// NON TESTÉ dans Max : à valider (voir LISEZMOI, section Max).
//
// Arguments de l'objet jsui (inspecteur > « Arguments ») :
//   1. nom du PNG (il doit être dans le chemin de recherche de Max, par ex. dans le dossier du projet)
//   2. nombre d'images : 101 pour un potard ou un fader, 2 pour un interrupteur
//   3. mode : dial | fader | toggle
// Exemple : potard_62_cyan@2x.png 101 dial
//
// Entrée : un float de 0 à 1 fixe la valeur et la renvoie ; « set <v> » la fixe sans rien renvoyer ; bang renvoie la valeur.
// Sortie : un float de 0 à 1 (0 ou 1 en mode toggle).
// Souris : glisser verticalement (Maj = réglage fin), double-clic = valeur par défaut, clic = bascule en mode toggle.

autowatch = 1;
inlets = 1;
outlets = 1;
mgraphics.init();
mgraphics.relative_coords = 0;
mgraphics.autofill = 0;

var img = null;
var frames = 101;
var mode = "dial";
var val = 0;
var defaut = 0;
var lastY = 0;
var sensibilite = 150; // pixels pour parcourir toute la course

if (jsarguments.length > 1) charger(jsarguments[1]);
if (jsarguments.length > 2) frames = Math.max(1, jsarguments[2]);
if (jsarguments.length > 3) mode = jsarguments[3];

function charger(nom) {
    img = new Image(nom);
    mgraphics.redraw();
}

function nbimages(n) {
    frames = Math.max(1, n);
    mgraphics.redraw();
}

function taille() {
    if (mgraphics.size) return mgraphics.size;
    return [box.rect[2] - box.rect[0], box.rect[3] - box.rect[1]];
}

function paint() {
    if (!img || !img.size || img.size[0] <= 0) return;
    var w = img.size[0];
    var fh = img.size[1] / frames;              // hauteur d'une image dans la bande
    var i = Math.round(val * (frames - 1));      // image à afficher
    var t = taille();
    mgraphics.save();
    mgraphics.scale(t[0] / w, t[1] / fh);        // adapte l'image à la taille de l'objet
    mgraphics.translate(0, -i * fh);             // remonte jusqu'à l'image i
    mgraphics.image_surface_draw(img, [0, i * fh, w, fh]);
    mgraphics.restore();
}
// NB : selon la version de Max, image_surface_draw peut dessiner la section à l'origine
// ou à sa position dans l'image. Si l'image affichée est vide ou décalée, supprime la ligne
// mgraphics.translate(...) ci-dessus.

function clamp(v) { return Math.max(0, Math.min(1, v)); }

function msg_float(v) { val = clamp(v); mgraphics.redraw(); outlet(0, val); }
function msg_int(v) { msg_float(v); }
function set(v) { val = clamp(v); mgraphics.redraw(); }
function bang() { outlet(0, val); }
function valeurdefaut(v) { defaut = clamp(v); }

function onclick(x, y, but, cmd, shift, capslock, option, ctrl) {
    if (mode == "toggle") {
        val = val > 0.5 ? 0 : 1;
        mgraphics.redraw();
        outlet(0, val);
        return;
    }
    lastY = y;
}

function ondrag(x, y, but, cmd, shift, capslock, option, ctrl) {
    if (mode == "toggle" || !but) return;
    var d = (lastY - y) / (shift ? sensibilite * 8 : sensibilite);
    lastY = y;
    val = clamp(val + d);
    mgraphics.redraw();
    outlet(0, val);
}

function ondblclick(x, y, but, cmd, shift, capslock, option, ctrl) {
    if (mode == "toggle") return;
    val = defaut;
    mgraphics.redraw();
    outlet(0, val);
}
