#pragma once
// Presets : décalages en cents RELATIFS à la tonique (indice 0 = tonique, 1 = tonique + 1 demi-ton, ...).
// Seules les notes "microtonales" sont décalées : le guitariste joue les autres frettes normalement.
// Ex. Bayati sur Ré : on joue Mi (frette), le plugin le descend d'un quart de ton -> Mi demi-bémol.
#include <array>

namespace makam {

struct Preset
{
    const char* name;
    int defaultRoot;                    // 0 = Do ... 11 = Si
    std::array<float, 12> rel;          // cents, relatif à la tonique
};

inline const std::array<Preset, 10>& presets()
{
    static const std::array<Preset, 10> p {{
        // --- Maqam arabe (système en quarts de ton, -50 c) ---
        { "Rast (arabe)",           0, {   0, 0,   0, 0, -50, 0, 0, 0, 0, 0, 0, -50 } }, // Do Ré Mi𝄳 Fa Sol La Si𝄳
        { "Bayati (arabe)",         2, {   0, 0, -50, 0,   0, 0, 0, 0, 0, 0, 0,   0 } }, // Ré Mi𝄳 Fa Sol La Sib Do
        { "Saba (arabe)",           2, {   0, 0, -50, 0,   0, 0, 0, 0, 0, 0, 0,   0 } }, // Ré Mi𝄳 Fa Solb La Sib Do
        { "Sikah (arabe)",          4, { -50, 0,   0, 0,   0, 0, 0, -50, 0, 0, 0,  0 } }, // Mi𝄳 Fa Sol La Si𝄳 Do Ré
        { "Huzam (arabe)",          4, { -50, 0,   0, 0,   0, 0, 0, 0, 0, 0, 0,    0 } }, // Mi𝄳 Fa Sol Lab Si Do Ré
        { "Iraq (arabe)",          11, { -50, 0,   0, 0,   0, -50, 0, 0, 0, 0, 0,  0 } }, // Si𝄳 Do Ré Mi𝄳 Fa Sol La
        // --- Makam turc, théorie Arel-Ezgi-Uzdilek (komas de 53-TET), valeurs indicatives ---
        { "Rast (turc, AEU)",       7, {   0, 0,   4, 0, -15, -2, 0, 2, 0, 6, 0, -13 } }, // Sol La Si(segah) Do Ré Mi Fa#(eviç)
        { "Ussak (turc, AEU)",      9, {   0, 0, -19, -6,  0, -2, 0, 2, -8, 0, -4, 0 } }, // La Si(segah) Do Ré Mi Fa Sol
        { "Quart de ton partout",   0, { -50, -50, -50, -50, -50, -50, -50, -50, -50, -50, -50, -50 } },
        { "Tempéré (aucun)",        0, {   0, 0,   0, 0,   0, 0, 0, 0, 0, 0, 0,   0 } },
    }};
    return p;
}

inline const char* noteName (int pc)
{
    static const char* n[12] = { "Do", "Do#", "Re", "Mib", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "Sib", "Si" };
    return n[((pc % 12) + 12) % 12];
}

} // namespace makam
