// Aide contextuelle de la gamme Rand : rôle de chaque réglage (indexé par le nom du paramètre, tel qu'il apparaît
// dans l'hôte) et texte du bouton « ? » de chaque plugin. La barre d'aide ajoute d'elle-même la plage, la valeur par
// défaut et la valeur actuelle : ici, seulement ce que fait le réglage.
// Syntaxe du texte général : une ligne qui commence par « # » est un intertitre.
#pragma once

#include <juce_core/juce_core.h>
#include <map>

namespace randhelp
{
using Map = std::map<juce::String, juce::String>;

inline Map make (std::initializer_list<std::pair<const char*, const char*>> l)
{
    Map m;
    for (auto& p : l) m[juce::String::fromUTF8 (p.first)] = juce::String::fromUTF8 (p.second);
    return m;
}

// ---------------------------------------------------------------- moteur d'événements (commun)
inline void addEngine (Map& m, const char* pre)
{
    const juce::String P = juce::String::fromUTF8 (pre);
    auto a = [&] (const char* k, const char* v) { m[P + juce::String::fromUTF8 (k)] = juce::String::fromUTF8 (v); };
    a ("Distribution", "Loi des durées tirées : Log (toutes les échelles également probables) ou Expo (plutôt courtes, quelques longues)");
    a ("Lissage", "Fondu entre deux événements : l'ancien continue de tourner pendant le fondu");
    a ("Amp min", "Amplitude minimale tirée pour chaque événement");
    a ("Amp max", "Amplitude maximale tirée pour chaque événement");
    a ("Départ", "Décal. : phase de départ aléatoire, Rappel ramène vers 0. Phase : chaque événement repart exactement de la valeur courante");
    a ("Rappel", "Probabilité qu'un événement reparte vers 0 plutôt que de s'en éloigner (mode Décal.)");
    a ("Sinus", "Poids de la forme sinus dans le tirage");
    a ("Triangle", "Poids de la forme triangle dans le tirage");
    a ("Rampe montante", "Poids de la rampe montante dans le tirage");
    a ("Rampe descendante", "Poids de la rampe descendante dans le tirage");
    a ("Carré", "Poids de la forme carrée dans le tirage");
    a ("Silence", "Poids du silence : des événements muets, des trous dans le flux");
    a ("Graine", "Point de départ du hasard : même graine, même suite d'événements");
    a ("Graine fixe", "Rejoue la même suite à chaque Reset et au lancement du transport");
}

// ---------------------------------------------------------------- RandSynth / RandSynth FX
inline Map synth()
{
    auto m = make ({
        { "Pér. min", "Durée minimale d'un événement, en périodes de la note jouée" },
        { "Pér. max", "Durée maximale d'un événement, en périodes de la note jouée" },
        { "Entières", "Arrondit les durées à un nombre entier de périodes : son plus stable, plus harmonique" },
        { "Dispersion", "Écart de hauteur tiré autour de la note, en demi-tons (0 = la note juste)" },
        { "Harmoniques", "Arrondit les hauteurs tirées aux harmoniques et sous-harmoniques de la note" },
        { "Attaque", "Montée de l'enveloppe à chaque note" },
        { "Release", "Extinction de l'enveloppe au relâchement" },
        { "Drone", "Les premières voix jouent seules, sans MIDI, à la hauteur du drone" },
        { "Hauteur drone", "Note du drone (MIDI)" },
        { "Désaccord", "Écart entre les voix du drone, en centièmes de demi-ton" },
        { "Voix drone", "Nombre de voix réservées au drone (les autres restent au MIDI)" },
        { "Dirty/Clean", "Repliement autorisé (Dirty, son numérique brut) ou filtré (Clean)" },
        { "Suréchantillonnage", "Calcul à double fréquence : moins de repliement, plus de CPU" },
        { "Largeur", "Ouverture stéréo des 4 voix" },
        { "Volume", "Niveau de sortie du synthé" },
        { "Coupe-bas", "Filtre passe-haut de sortie" },
        { "LFO Durée min", "Durée minimale d'un événement du LFO" },
        { "LFO Durée max", "Durée maximale d'un événement du LFO" },
        { "LFO Sync", "Durées calées sur la grille du tempo de l'hôte" },
        { "LFO Grille", "Pas de la grille en mode Sync" },
        { "LFO Mode fréq.", "Fréquence tirée en Hz, ou en nombre de cycles par événement" },
        { "LFO Fréq min", "Fréquence minimale tirée (mode Hz)" },
        { "LFO Fréq max", "Fréquence maximale tirée (mode Hz)" },
        { "LFO Cycles min", "Nombre minimal de cycles par événement (mode Cycles)" },
        { "LFO Cycles max", "Nombre maximal de cycles par événement (mode Cycles)" },
        { "LFO Reset", "Relance le LFO depuis sa graine" },
        { "LFO Mode", "Un LFO commun, ou un LFO par voix (chaque voix dérive à sa façon)" },
        { "LFO On", "Marche / arrêt du LFO : coupé, les 3 slots n'agissent plus, leurs réglages sont gardés" },
        { "Vocodeur", "Active le vocodeur : le synthé est la porteuse, la source choisie la parole" },
        { "Voc. Bandes", "Nombre de bandes : plus il y en a, plus la parole est intelligible" },
        { "Voc. Fréq min", "Fréquence de la bande la plus grave" },
        { "Voc. Fréq max", "Fréquence de la bande la plus aiguë" },
        { "Voc. Largeur", "Largeur des bandes (recouvrement)" },
        { "Voc. Attaque", "Vitesse de réaction des bandes à la montée" },
        { "Voc. Release", "Vitesse de réaction des bandes à la descente" },
        { "Voc. Formants", "Décale les formants : voix plus grave ou plus aiguë sans changer la note" },
        { "Voc. Aplatissement", "Égalise le spectre de la porteuse avant le vocodeur" },
        { "Voc. Niveau auto", "Compense le niveau du modulateur" },
        { "Voc. Source", "Ce qui parle : l'entrée, des voyelles pilotées par LFO, ou un bruit aléatoire" },
        { "Voc. Voyelle", "Voyelle de départ (source Voyelles)" },
        { "Voc. Vitesse voyelles", "Vitesse du passage d'une voyelle à l'autre" },
        { "Voc. Prof. voyelles", "Étendue du parcours entre les voyelles" },
        { "Voc. Forme voyelles", "Forme du parcours : triangle ou aléatoire" },
        { "Voc. Vitesse bruit", "Vitesse des changements de la source Bruit" },
        { "Voc. Densité bruit", "Densité des événements de la source Bruit" },
        { "Voc. Sibilances", "Ajoute les consonnes sifflantes (s, ch) du modulateur" },
        { "Voc. Mix", "Part du signal vocodé dans le son du synthé" },
        { "Voc. Gain", "Gain du vocodeur" },
        { "Guitare (dry)", "Niveau de la guitare non traitée dans la sortie" },
        { "Sidechain (dry)", "Niveau du sidechain non traité dans la sortie" },
        { "Suivi", "La guitare joue le synthé : la hauteur détectée remplace le MIDI" },
        { "Suivi Sensibilité", "Seuil d'entrée : en dessous, la note s'arrête" },
        { "Suivi Confiance", "Fiabilité exigée avant de changer de note" },
        { "Suivi Legato", "Change de hauteur sans relancer l'enveloppe" },
        { "Suivi Glisse", "Lissage de la hauteur suivie (portamento)" },
        { "Suivi Quantif.", "Arrondit la hauteur au demi-ton, ou la laisse libre (bends, vibrato)" },
        { "Suivi Octave", "Décalage d'octave de la hauteur envoyée au synthé (modulable par le LFO : cible « Suivi Octave »)" },
        { "Suivi Transpo", "Transposition en demi-tons" },
    });
    addEngine (m, "");
    addEngine (m, "LFO ");
    for (int i = 1; i <= 3; ++i)
    {
        const juce::String s = "Mod " + juce::String (i);
        m[s + " Cible"] = juce::String::fromUTF8 ("Réglage modulé par le LFO dans ce slot : le potard visé bouge avec le LFO");
        m[s + " Prof."] = juce::String::fromUTF8 ("Profondeur de modulation (négative = sens inverse) ; 100 % balaie ± la moitié de la plage");
        m[s + " Offset"] = juce::String::fromUTF8 ("Décalage de la modulation : 50 % = centrée sur la valeur du potard");
    }
    return m;
}

inline juce::String synthGeneral (bool fx)
{
    juce::String t = juce::String::fromUTF8 (fx ? "# RANDSYNTH FX\nSynthé stochastique à poser sur la piste guitare : l'entrée pilote le vocodeur et le suivi de hauteur, et passe aussi en direct.\n"
                                                 : "# RANDSYNTH\nSynthé stochastique à 4 voix, joué au MIDI, en drone ou par la guitare (suivi).\n");
    t << juce::String::fromUTF8 (
        "Le son est une suite d'événements : à chaque fin d'événement, le moteur tire une durée, une hauteur, une forme et une amplitude. Les poids des formes règlent le caractère, Lissage adoucit les jonctions.\n"
        "# PAGES\nSYNTHÉ : le moteur, les voix et le drone. LFO : le LFO aléatoire et ses 3 slots ; un potard ciblé bouge avec le LFO, le petit triangle montre sa valeur réglée ; ON coupe le LFO. Sous les poids des formes, une LED s'allume quand le hasard tire cette forme. VOCODEUR : la parole sur le synthé.\n"
        "# GRAINE\nMême graine, même suite d'événements. FIXE rejoue la même suite à chaque note ; RESET tire une nouvelle graine et redessine le fond.\n"
        "# ASTUCES\nDouble-clic : valeur par défaut. Maj + glisser : réglage fin. Molette : pas à pas.");
    return t;
}

// ---------------------------------------------------------------- RandGuitar
inline Map guitar()
{
    auto m = make ({
        { "Ordre", "Distorsion puis granulaire, ou l'inverse" },
        { "Sortie", "Niveau de sortie général" },
        { "Seuil attaques", "Niveau minimal pour compter une attaque (mode Attaque)" },
        { "Sens. attaques", "Sensibilité du détecteur : haute pour attraper les notes douces jouées après des fortes" },
        { "Reset", "Relance les événements des deux modules" },
        { "Dist. On", "Allume ou coupe la distorsion" },
        { "Dist. Saturation", "Poids de la saturation douce (tanh), chaude. Sa LED s'allume quand elle est tirée" },
        { "Dist. Écrêtage", "Poids de l'écrêtage dur. Sa LED s'allume quand il est tiré" },
        { "Dist. Repli", "Poids du wavefolder, métallique. Sa LED s'allume quand il est tiré" },
        { "Dist. Asymétrique", "Poids de la courbe dissymétrique (harmoniques paires, type ampli à lampes poussé)" },
        { "Dist. Redresseur", "Poids du redresseur : octave au-dessus, fuzz « octavia »" },
        { "Dist. Bits/Fréq.", "Poids de la réduction de bits et de fréquence d'échantillonnage" },
        { "Dist. Silence", "Poids du son clair : alterne propre et saturé" },
        { "Dist. Drive min", "Gain d'entrée minimal tiré à chaque événement" },
        { "Dist. Drive max", "Gain d'entrée maximal tiré à chaque événement" },
        { "Dist. Biais", "Dissymétrie maximale tirée" },
        { "Dist. Ton min", "Coupure minimale du passe-bas tiré après la courbe" },
        { "Dist. Ton max", "Coupure maximale du passe-bas tiré après la courbe" },
        { "Dist. Compensation", "Garde un niveau proche d'une courbe à l'autre" },
        { "Dist. Qualité", "Suréchantillonnage : Dirty x1 (repliement audible), Clean x2, Clean x4" },
        { "Dist. Mix", "Part du signal distordu" },
        { "Dist. Niveau", "Niveau de sortie de la distorsion" },
        { "Gran. On", "Allume ou coupe le découpeur granulaire" },
        { "Gran. Recul min", "Distance minimale dans le passé où un grain va chercher (zone teintée de l'écran)" },
        { "Gran. Recul max", "Distance maximale dans le passé où un grain va chercher (zone teintée de l'écran)" },
        { "Gran. Vitesse min", "Transposition minimale d'un grain, en demi-tons" },
        { "Gran. Vitesse max", "Transposition maximale d'un grain, en demi-tons" },
        { "Gran. Harm.", "Vitesses limitées aux intervalles consonants (octaves, quintes)" },
        { "Gran. Envers", "Probabilité qu'un grain soit lu à l'envers" },
        { "Gran. Enveloppe", "Forme de chaque grain : aléatoire, plate, Hann, percussive, inverse" },
        { "Gran. Gain min", "Gain minimal tiré pour un grain" },
        { "Gran. Gain max", "Gain maximal tiré pour un grain" },
        { "Gran. Silence", "Probabilité qu'un grain soit muet : des trous rythmiques" },
        { "Gran. Couches", "Grains superposés, chacun avec ses tirages (un trait par couche sur l'écran)" },
        { "Gran. Gel", "Fige le tampon : les grains rejouent ce qu'il contient" },
        { "Gran. Mix", "Part du signal granulaire" },
        { "Gran. Niveau", "Niveau de sortie du granulaire" },
    });
    for (const char* pre : { "Dist. ", "Gran. " })
    {
        const juce::String P = juce::String::fromUTF8 (pre);
        const bool g = P.startsWith ("Gran");
        m[P + "Mode"] = juce::String::fromUTF8 ("Libre : durées tirées entre min et max. Tempo : sur la grille de l'hôte. Attaque : un événement par note jouée");
        m[P + juce::String::fromUTF8 ("Durée min")] = g ? juce::String::fromUTF8 ("Longueur minimale d'un grain") : juce::String::fromUTF8 ("Durée minimale d'un événement de distorsion");
        m[P + juce::String::fromUTF8 ("Durée max")] = g ? juce::String::fromUTF8 ("Longueur maximale d'un grain") : juce::String::fromUTF8 ("Durée maximale d'un événement de distorsion");
        m[P + "Distribution"] = juce::String::fromUTF8 ("Loi des durées : Log (toutes les échelles) ou Expo (plutôt courtes)");
        m[P + "Grille"] = juce::String::fromUTF8 ("Pas de la grille (mode Tempo)");
        m[P + "Lissage"] = juce::String::fromUTF8 ("Fondu entre deux événements (au moins 2 ms)");
        m[P + "Graine"] = juce::String::fromUTF8 ("Graine du module : même graine, même suite");
        m[P + "Graine fixe"] = juce::String::fromUTF8 ("Même suite à chaque Reset et au lancement du transport");
    }
    return m;
}

inline juce::String guitarGeneral()
{
    return juce::String::fromUTF8 (
        "# RANDGUITAR\nDeux effets à événements aléatoires pour la guitare : une distorsion dont la courbe change à chaque événement, et un découpeur granulaire qui relit le passé.\n"
        "# DISTORSION\nÀ chaque événement, une famille de courbe est tirée selon les faders, puis un drive, un biais et un ton. La LED sous chaque fader s'allume quand sa famille est en cours.\n"
        "# GRANULAIRE\nUn tampon de 8 s enregistre la guitare. Chaque grain va chercher un moment du passé (zone teintée de l'écran TAMPON), à une vitesse et dans un sens tirés au sort. Un trait par couche montre le grain en lecture. GEL fige le tampon.\n"
        "# DÉCLENCHEMENT\nChaque module a son horloge : DIST / GRAN choisit celle qu'on règle. LIBRE, TEMPO (grille de l'hôte) ou ATTAQUE (une note jouée = un événement).\n"
        "# ASTUCES\nDouble-clic : valeur par défaut. Maj + glisser : réglage fin. RESET : nouvelles graines pour les deux modules.");
}

// ---------------------------------------------------------------- RandSpark
inline Map spark()
{
    return make ({
        { "Mix", "Part du son traité" },
        { "Sortie", "Niveau de sortie" },
        { "Largeur", "Ouverture stéréo" },
        { "Graine", "Même graine, même suite d'événements" },
        { "Graine fixe", "Rejoue la même suite au lancement du transport" },
        { "Reset", "Nouvelle graine, relance des générateurs" },
        { "Déclenchement", "Libre (au hasard, avec rafales), Tempo (sur la grille) ou Attaque (sur les attaques de l'entrée)" },
        { "Grille", "Pas de la grille en mode Tempo" },
        { "Seuil attaques", "Niveau minimal d'une attaque (mode Attaque)" },
        { "Étincelles", "Fragments très courts du passé de l'entrée, transposés, à l'envers, bégayés" },
        { "Ét. Densité", "Nombre moyen d'étincelles par seconde" },
        { "Ét. Rafale", "Tendance à partir en rafales répétées" },
        { "Ét. Longueur min", "Durée minimale d'une étincelle" },
        { "Ét. Longueur max", "Durée maximale d'une étincelle" },
        { "Ét. Profondeur", "Jusqu'où une étincelle va chercher dans le passé" },
        { "Ét. Envers", "Probabilité d'une lecture à l'envers" },
        { "Ét. Hauteur min", "Transposition minimale, en demi-tons" },
        { "Ét. Hauteur max", "Transposition maximale, en demi-tons" },
        { "Ét. Harmoniques", "Transpositions limitées aux intervalles consonants" },
        { "Ét. Bégaiement", "Nombre de répétitions d'une étincelle" },
        { "Ét. Craquement", "Probabilité d'écraser une étincelle (bits, fréquence)" },
        { "Ét. Éclat", "Brillance des étincelles" },
        { "Ét. Niveau", "Niveau des étincelles" },
        { "Cris", "Petites créatures synthétiques qui glissent d'une voyelle à l'autre" },
        { "Cris Fréquence", "Nombre moyen de cris par seconde" },
        { "Cris Durée min", "Durée minimale d'un cri" },
        { "Cris Durée max", "Durée maximale d'un cri" },
        { "Cris Hauteur min", "Hauteur minimale d'un cri" },
        { "Cris Hauteur max", "Hauteur maximale d'un cri" },
        { "Cris Étendue", "Amplitude du contour de hauteur" },
        { "Cris Descente", "Poids du contour descendant" },
        { "Cris Arche", "Poids du contour en arche" },
        { "Cris Trille", "Poids du contour en trille" },
        { "Cris Marches", "Poids du contour en marches" },
        { "Cris Raucité", "Souffle et rugosité de la voix" },
        { "Cris Taille", "Taille de la créature : formants plus graves ou plus aigus" },
        { "Cris Niveau", "Niveau des cris" },
        { "Voix", "Vocodeur : le glitch prend la forme d'une parole" },
        { "Voix Source", "Ce qui parle : babil synthétique, l'entrée, des voyelles ou du bruit" },
        { "Voix Débit", "Vitesse du babil" },
        { "Voix Bandes", "Nombre de bandes du vocodeur" },
        { "Voix Formants", "Décale les formants de la voix" },
        { "Voix Release", "Retombée des bandes" },
        { "Voix Mix", "Part de la voix" },
        { "Voix Sibilances", "Consonnes sifflantes" },
        { "Dérive", "Dérives aléatoires lentes de la densité, de la hauteur et des formants" },
        { "Dérive Vitesse", "Vitesse des dérives" },
    });
}

inline juce::String sparkGeneral()
{
    return juce::String::fromUTF8 (
        "# RANDSPARK\nÉtincelles sonores et glitch humanoïde, en quatre étages.\n"
        "# ÉTINCELLES\nDes fragments très courts du passé de l'entrée, à l'envers ou à l'endroit, transposés, bégayés en rafales.\n"
        "# CRIS\nDe petites créatures synthétiques dont la voix glisse d'une voyelle à l'autre ; une fois sur quatre, une autre répond.\n"
        "# VOIX HUMANOÏDE\nUn vocodeur dont la parole vient d'un babil synthétique, de l'entrée, de voyelles ou de bruit.\n"
        "# MOUVEMENT\nDes dérives lentes animent l'ensemble. L'écran CONSTELLATION montre les 4 dernières secondes d'événements.\n"
        "# ASTUCES\nDouble-clic : valeur par défaut. Maj + glisser : réglage fin. RESET : nouvelle graine.");
}

// ---------------------------------------------------------------- RandTaraf
inline Map taraf()
{
    return make ({
        { "Cordes", "Nombre de cordes sympathiques" },
        { "Gamme", "Notes sur lesquelles les cordes sont accordées" },
        { "Tonique", "Note de départ de la gamme" },
        { "Registre", "Octave des cordes : grave, médium, aigu" },
        { "Sympathie", "Sensibilité des cordes : une corde ne s'éveille que si la guitare joue près de sa hauteur" },
        { "Résonance", "Durée de vibration des cordes" },
        { "Brillance", "Timbre des cordes : sombre à brillant" },
        { "Chœur", "Cordes doublées et légèrement désaccordées" },
        { "Jawari", "Grésillement du chevalet du sitar" },
        { "Dérive", "Chaque corde respire autour de sa hauteur" },
        { "Dérive Vitesse", "Vitesse de la respiration" },
        { "Pluie", "Cordes effleurées seules, au hasard (par seconde)" },
        { "Pluie Niveau", "Niveau de la pluie" },
        { "Mix", "Part des cordes dans la sortie" },
        { "Largeur", "Ouverture stéréo des cordes" },
        { "Sortie", "Niveau de sortie" },
        { "Graine", "Même graine, même pluie" },
        { "Graine fixe", "Rejoue la même suite au lancement du transport" },
        { "Reset", "Nouvelle graine" },
    });
}

inline juce::String tarafGeneral()
{
    return juce::String::fromUTF8 (
        "# RANDTARAF\nCordes sympathiques pour guitare : 6 à 16 cordes accordées sur une gamme, qui vibrent quand la guitare joue près de leur hauteur.\n"
        "# JEU\nChoisis la gamme et la tonique du morceau, puis le registre. SYMPATHIE règle la facilité d'éveil, RÉSONANCE la durée.\n"
        "# COULEURS\nCHŒUR double les cordes, JAWARI ajoute le grésillement du sitar, DÉRIVE les fait respirer, PLUIE les effleure seules.\n"
        "# ÉCRAN\nCORDES : une ligne par corde, avec le nom de la note et une onde qui vibre selon le niveau.\n"
        "# ASTUCES\nDouble-clic : valeur par défaut. Maj + glisser : réglage fin.");
}

// ---------------------------------------------------------------- RandFlamenco
inline Map flamenco()
{
    return make ({
        { "Palo", "Forme rythmique : nombre de temps, accents, tempo de départ, motifs de percussion" },
        { "Compás", "SEGUIR : tempo et premier temps déduits de tes attaques. LIVE : tempo de l'hôte. FIJO : métronome flamenco" },
        { "Tempo", "Tempo du mode FIJO (métronome)" },
        { "Sensibilité", "Sensibilité aux attaques de la guitare (golpes, rasgueados)" },
        { "Attendre le compás", "En SEGUIR, rien ne joue tant que le compás n'est pas trouvé" },
        { "Uno", "Le temps en cours devient le premier compté du palo" },
        { "Graine", "Même graine, mêmes variations et jaleos" },
        { "Graine fixe", "Rejoue les mêmes variations au lancement du transport" },
        { "Reset", "Nouvelle graine" },
        { "Percussion", "Allume ou coupe la percussion" },
        { "Son", "Conjunto (palmas + cajón, ou batucada), palmas seules, cajón seul, ou clic de métronome" },
        { "Palmeros", "Nombre de palmeros (palmas décalées, du plus serré au plus large)" },
        { "Variation", "Coups ajoutés (cases « ? » des motifs) ou retirés au hasard" },
        { "Remate", "Chance d'un remate (fin de compás doublée)" },
        { "Humain", "Petits décalages et nuances, comme un vrai palmero" },
        { "Percussion Niveau", "Niveau de la percussion" },
        { "Jaleo", "Part des compases terminés par un « ¡olé! », « ¡eso! » ou « ¡agua! »" },
        { "Jaleo Niveau", "Niveau des jaleos" },
        { "Abanico", "Chaque doigt d'un rasgueado est déployé en éventail de copies" },
        { "Abanico Mode", "Sur les rasgueados seulement, ou sur toutes les attaques" },
        { "Abanico Copies", "Nombre de copies (0 à 12)" },
        { "Abanico Ouverture", "Écart entre les copies" },
        { "Abanico Longueur", "Durée de chaque copie" },
        { "Abanico Désaccord", "Désaccord maximal des copies" },
        { "Abanico Largeur", "Ouverture stéréo de l'éventail" },
        { "Abanico Niveau", "Niveau de l'éventail" },
        { "Segunda", "Une deuxième guitare répond à tes falsetas, un compás plus tard" },
        { "Segunda Gamme", "Gamme dans laquelle la réponse est décalée" },
        { "Segunda Tonique", "Tonique de la gamme" },
        { "Segunda Tercera", "Poids de la réponse à la tierce (en dessous)" },
        { "Segunda Sexta", "Poids de la réponse à la sixte (en dessous)" },
        { "Segunda Octava", "Poids de la réponse à l'octave" },
        { "Segunda Espejo", "Poids de la réponse en miroir (intervalles inversés)" },
        { "Segunda Eco", "Poids de l'écho (même phrase)" },
        { "Segunda Réponse", "Délai de la réponse" },
        { "Segunda Probabilité", "Part des falsetas qui reçoivent une réponse" },
        { "Segunda Timbre", "Brillance de la réponse" },
        { "Segunda Niveau", "Niveau de la segunda" },
        { "Direct", "Niveau de la guitare non traitée" },
    });
}

inline juce::String flamencoGeneral()
{
    return juce::String::fromUTF8 (
        "# RANDFLAMENCO\nUn compás vivant autour de ta guitare : percussion, jaleos, éventail de rasgueado et deuxième guitare.\n"
        "# COMPÁS\nSEGUIR : le plugin écoute tes golpes et rasgueados pour trouver le tempo et le premier temps. LIVE : il suit Live. FIJO : métronome. UNO recale le premier temps à la main.\n"
        "# MOTIFS (ONGLET)\nChaque palo a son motif d'origine. Passe en PERSO pour écrire le tien : la ligne ACCENTS règle les temps forts (horloge, métronome et suivi), les autres lignes les coups de chaque instrument. Clic : . → x (faible) → X (fort) → ? (au hasard, selon VARIATION). Clic droit : en arrière. Le motif perso est enregistré avec la session et les presets.\n"
        "# ASTUCES\nDouble-clic : valeur par défaut. Maj + glisser : réglage fin.");
}
} // namespace randhelp
