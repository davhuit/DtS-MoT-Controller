// Couleurs de nos ecrans. Deux jeux : sombre (d'origine) et papier, comme les fenetres du jeu.
struct Rgb { float r, g, b; };
struct Theme { bool paper; const char *font; Rgb text, dim, line, back, key, sel, onSel, plot, walk, run; float keyA, selA, wellA; };
#ifndef PAPER
#define PAPER 1
#endif
#ifndef PAPER_FONT
#define PAPER_FONT "Courier New"
#endif
static const Theme TH = PAPER ?
    Theme{ true, PAPER_FONT, { 20, 16, 12 }, { 84, 68, 50 }, { 70, 52, 36 }, { 196, 178, 150 }, { 60, 46, 32 }, { 60, 52, 42 }, { 14, 11, 8 }, { 130, 38, 20 }, { 128, 124, 84 }, { 150, 82, 44 }, .10f, .38f, .10f } :
    Theme{ false, "Arial", { 232, 226, 204 }, { 200, 194, 172 }, { 150, 146, 120 }, { 26, 30, 26 }, { 48, 54, 46 }, { 214, 204, 170 }, { 24, 24, 20 }, { 224, 176, 96 }, { 96, 110, 84 }, { 176, 120, 60 }, 1, .96f, .55f };
