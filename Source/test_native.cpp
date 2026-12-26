// Verifie la ligne CONTROLLER avec le vrai code du jeu : charge un Truth.exe lisible (GOG) a 0x400000,
// puis execute ses propres fonctions de menu, branchees par la DLL. Rien n'est affiche ni lance.
#define DIRECTINPUT_VERSION 0x0800
#define INITGUID
#include <windows.h>
#include <dinput.h>
#include <stdio.h>
static bool Load(const char *p) {
    FILE *f = fopen(p, "rb"); if (!f) return false;
    static BYTE raw[5 << 20]; fread(raw, 1, sizeof raw, f); fclose(f);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(raw + ((IMAGE_DOS_HEADER *)raw)->e_lfanew);
    // Ce programme est lie avec son code a 0xA00000 : la place du jeu est reservee en dessous.
    BYTE *b = (BYTE *)0x400000; DWORD o; if (!VirtualProtect(b + 0x1000, nt->OptionalHeader.SizeOfImage - 0x1000, PAGE_EXECUTE_READWRITE, &o)) { printf("place non reservee %lu\n", GetLastError()); return false; }
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) memcpy(b + s[i].VirtualAddress, raw + s[i].PointerToRawData, s[i].SizeOfRawData < s[i].Misc.VirtualSize ? s[i].SizeOfRawData : s[i].Misc.VirtualSize);
    return true;
}
#define D(a) (*(DWORD *)(a))
static void Put(DWORD at, const char *hex, int n) { memcpy((void *)at, hex, n); }
struct Btn { DWORD w[64]; char text[128]; };
static Btn *Mk(DWORD id, Btn *next) { Btn *b = (Btn *)calloc(1, sizeof(Btn)); b->w[1] = (DWORD)next; b->w[0x5c / 4] = id; b->w[0x44 / 4] = (DWORD)b->text; b->w[0x48 / 4] = 128; return b; }
// ---- fenetres : une liste, un curseur et des boutons, animes par les fonctions souris du jeu
struct Wn { DWORD w[0x160 / 4]; };
static DWORD g_msgs[4]; static char __thiscall OnMsg(void *, DWORD *m) { if (m[2] != 0x3ee) { char id[5] = { (char)(m[1] >> 24), (char)(m[1] >> 16), (char)(m[1] >> 8), (char)m[1], 0 }; printf("      message %lx de %s (%ld, %ld)\n", m[2], id, (long)m[3], (long)m[4]); } return 0; }
static void *g_hvt[8] = { 0, 0, (void *)OnMsg }; static void **g_h = g_hvt;
static Wn *Ct(DWORD vt, DWORD id, int x, int y, int w, int h, Wn *par) {
    Wn *c = (Wn *)calloc(1, sizeof(Wn)); c->w[0] = vt; c->w[0x5c / 4] = id; c->w[0x1c / 4] = x; c->w[0x20 / 4] = y; c->w[0x18 / 4] = w | h << 16; c->w[0x68 / 4] = (DWORD)par; c->w[0x94 / 4] = (DWORD)&g_h;
    c->w[1] = par->w[0x60 / 4]; par->w[0x60 / 4] = (DWORD)c; return c; }
typedef int (*Frame_t)(int); typedef void(__thiscall *Ms_t)(void *, DWORD *, void *);
static DWORD g_mgr[0x200 / 4], g_in[0x200 / 4]; static BYTE g_keys[0x200]; static Wn *g_win;
static int Step(Frame_t f, int cmd) {
    static bool was; static DWORD lastDown; int k = f(cmd); bool b = k & 256; DWORD m[5] = { g_in[0x48 / 4], g_in[0x4c / 4], 0, 0, 0 };
    if (b && !was) { m[4] |= 1; if (GetTickCount() - lastDown < 400) m[4] |= 16; lastDown = GetTickCount(); }
    if (!b && was) m[4] |= 4;
    was = b; g_keys[0x101] = b;
    for (Wn *c = (Wn *)g_win->w[0x60 / 4]; c; c = (Wn *)c->w[1]) ((Ms_t)D(c->w[0] + 0x20))(c, m, g_mgr);
    Sleep(15); return k & 255; }
static void Nav(Frame_t f, const char *what, int cmd, Wn *list, Wn *bar) {
    printf("  %s\n", what); int k = Step(f, cmd); for (int i = 0; i < 10; i++) k = Step(f, 0);
    printf("    -> pointeur %ld,%ld  type %d  ligne %ld  defilement %ld  curseur %ld\n", (long)g_in[0x48 / 4], (long)g_in[0x4c / 4], k, (long)list->w[0x128 / 4], (long)list->w[0x100 / 4], (long)bar->w[0xc0 / 4]); }
// Un personnage avec armes, chargeurs, objets et sac a dos, comme le jeu les range.
static DWORD *Obj(DWORD tag, DWORD k, DWORD tpl) { DWORD *o = (DWORD *)calloc(1, 0x900); o[0xc / 4] = tag; o[0x73c / 4] = k; o[0x740 / 4] = tpl; return o; }
static DWORD Tpl(const char *name, DWORD mag) { BYTE *t = (BYTE *)calloc(1, 0x500); strcpy((char *)t + 0x1f8, name); *(DWORD *)(t + 0x27c) = mag; *(DWORD *)(t + 0xcc) = mag; return (DWORD)t; }
static void Hero(BYTE *game) {
    BYTE *cl = (BYTE *)calloc(1, 0xf00), *a = (BYTE *)calloc(1, 0x1000); *(BYTE **)(game + 0x19c) = cl; *(BYTE **)(cl + 0xd0) = a; *(DWORD *)(a + 0xc) = 0x14143;
    DWORD *slot = (DWORD *)(a + 0x878), *it = (DWORD *)(a + 0x88c);
    DWORD *mp = Obj(0x5750, 6, Tpl("Silenced Mosin M1891/30", 0x4e534f4d)), *tt = Obj(0x5750, 1, Tpl("TT-33", 0x5454)), *kn = Obj(0x5750, 4, Tpl("NR-43 Knife", 0)); mp[0x748 / 4] = 3; tt[0x748 / 4] = 8;
    slot[0] = (DWORD)mp; slot[1] = (DWORD)tt; slot[2] = (DWORD)kn; *(DWORD *)(a + 0x830) = (DWORD)mp;
    it[0] = (DWORD)Obj(0x4d47, 5, Tpl("", 0x4e534f4d)); it[3] = (DWORD)Obj(0x4d47, 5, Tpl("", 0x4e534f4d)); it[4] = (DWORD)Obj(0x4d47, 7, Tpl("", 0x5454));
    it[5] = (DWORD)Obj(0x5750, 7, Tpl("F-1 Grenade", 0)); it[6] = (DWORD)Obj(0x5750, 7, Tpl("F-1 Grenade", 0)); it[7] = (DWORD)Obj(0x4d544551, 0, 0);
    BYTE *bag = (BYTE *)calloc(1, 0x800); *(BYTE **)(a + 0x738) = bag; static DWORD in[2]; in[0] = (DWORD)Obj(0x4d544551, 0, 0); in[1] = (DWORD)Obj(0x5750, 8, Tpl("Dynamite", 0)); *(DWORD **)(bag + 0x744) = in; *(DWORD **)(bag + 0x748) = in + 2;
}
static void Windows() {
    Frame_t f = (Frame_t)GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestFrame"); if (!f) { puts("TestFrame absent"); return; }
    g_win = (Wn *)calloc(1, sizeof(Wn)); g_win->w[0] = 0x7fd188; g_win->w[0x5c / 4] = 0x4e455747; g_win->w[0x18 / 4] = 1280 | 720 << 16;
    D(0x8504d0) = (DWORD)g_mgr; D(0x84bd68) = (DWORD)g_in; g_mgr[0x50 / 4] = (DWORD)g_win; g_mgr[0x7c / 4] = (DWORD)g_in; g_in[0x14 / 4] = (DWORD)g_keys; g_in[0x34 / 4] = 1280; g_in[0x38 / 4] = 720;
    g_in[0x48 / 4] = 5; g_in[0x4c / 4] = 5; static DWORD scr[0x200 / 4]; scr[0x1b0 / 4] = 720; g_mgr[0x78 / 4] = (DWORD)scr;
    Wn *back = Ct(0x7fc718, 0x4241434b, 700, 600, 200, 40, g_win), *start = Ct(0x7fc718, 0x53545254, 400, 600, 200, 40, g_win), *hard = Ct(0x7fc718, 0x48415244, 700, 500, 200, 40, g_win), *easy = Ct(0x7fc718, 0x45415359, 400, 500, 200, 40, g_win);
    Wn *hid = Ct(0x7fc718, 0x48494444, 550, 560, 100, 30, g_win); hid->w[0x28 / 4] = 2; (void)back; (void)start; (void)hard; (void)easy;
    Wn *bar = Ct(0x7fcda0, 0x534e4431, 400, 450, 300, 20, g_win); bar->w[0xa4 / 4] = 1; bar->w[0xbc / 4] = 100; bar->w[0xc0 / 4] = 50; bar->w[0xcc / 4] = 20; bar->w[0xd0 / 4] = 20; bar->w[0xc4 / 4] = 1; ((void(__thiscall *)(void *))0x464ff0)(bar);
    Wn *ls = Ct(0x7fcbd0, 0x534c5052, 400, 100, 400, 100, g_win); const int n = 12; static DWORD col[4] = { 300 }; static char cell[12][0x38];
    for (int i = 0; i < n; i++) sprintf(cell[i] + 0x10, i == 2 ? "$sep" : "mission %d", i);
    ls->w[0xf0 / 4] = (DWORD)col; ls->w[0xf4 / 4] = 1; ls->w[0xf8 / 4] = 20; ls->w[0xfc / 4] = n * 20 - 100; ls->w[0x120 / 4] = n; ls->w[0x124 / 4] = (DWORD)cell; ls->w[0x128 / 4] = 0; ((void(__thiscall *)(void *))0x45ee40)(ls);
    enum { U = 1, B, L, R, OK, REP = 16 };
    f(0); Sleep(350); puts("ouverture"); Nav(f, "rien", 0, ls, bar);
    Nav(f, "bas (saute le separateur ensuite)", B, ls, bar); Nav(f, "bas", B, ls, bar); Nav(f, "bas", B, ls, bar); Nav(f, "bas", B, ls, bar); Nav(f, "bas : defile", B, ls, bar);
    Nav(f, "haut", U, ls, bar); Nav(f, "A : missions, va sur START", OK, ls, bar); Nav(f, "A sur START", OK, ls, bar);
    g_in[0x48 / 4] = 450; g_in[0x4c / 4] = 150; Nav(f, "A sur une mission non choisie", OK, ls, bar); g_in[0x4c / 4] = 170; Sleep(450); Nav(f, "START de la manette sur une autre mission", 6, ls, bar);
    start->w[0x28 / 4] = 2; g_in[0x48 / 4] = 450; g_in[0x4c / 4] = 130; Nav(f, "START, bouton indisponible", 6, ls, bar); for (int i = 0; i < 70; i++) Step(f, 0); start->w[0x28 / 4] = 0; g_in[0x48 / 4] = 500; g_in[0x4c / 4] = 620;
    Nav(f, "droite", R, ls, bar); Nav(f, "haut", U, ls, bar); Nav(f, "gauche", L, ls, bar); Nav(f, "haut : curseur", U, ls, bar); Nav(f, "droite : valeur", R, ls, bar); Nav(f, "gauche", L, ls, bar); Nav(f, "gauche", L, ls, bar); Nav(f, "haut : liste", U, ls, bar);
    for (int i = 0; i < 9; i++) { Step(f, B | REP); for (int k = 0; k < 7; k++) Step(f, 0); }
    Nav(f, "bas tenu : reste au bout", B | REP, ls, bar); Nav(f, "bas : sort de la liste", B, ls, bar);
    start->w[0x5c / 4] = 0x4c4f4144; Nav(f, "haut : liste", U, ls, bar); Sleep(450); Nav(f, "A sans START : double-clic", OK, ls, bar);
    ls->w[0x148 / 4] = 0x40; Sleep(450); Nav(f, "A, touches du clavier", OK, ls, bar);
    // page des difficultes : meme fenetre, liste cachee
    ls->w[0x148 / 4] = 0; Wn *norm = Ct(0x7fc718, 0x4e4f524d, 550, 300, 200, 40, g_win), *expr = Ct(0x7fc718, 0x45585052, 550, 400, 200, 40, g_win); easy->w[0x1c / 4] = 550; easy->w[0x20 / 4] = 250; hard->w[0x1c / 4] = 550; hard->w[0x20 / 4] = 350;
    g_in[0x48 / 4] = 500; g_in[0x4c / 4] = 620; const DWORD lid = start->w[0x5c / 4]; start->w[0x5c / 4] = 0x53545254;
    Nav(f, "difficulte : NORMAL attendu en 650,320", (ls->w[0x28 / 4] = bar->w[0x28 / 4] = start->w[0x28 / 4] = 0x12, 0), ls, bar); Nav(f, "difficulte, haut : EASY 650,270", U, ls, bar); Nav(f, "difficulte, START : clic sur EASY", 6, ls, bar); g_in[0x48 / 4] = 800; g_in[0x4c / 4] = 620; Nav(f, "difficulte, START sur BACK : NORMAL, sans clic", 6, ls, bar);
    Wn *cb = Ct(0x7fc718, 0x43425554, 900, 650, 200, 40, g_win); easy->w[0x28 / 4] = hard->w[0x28 / 4] = norm->w[0x28 / 4] = expr->w[0x28 / 4] = 2; Nav(f, "briefing", 0, ls, bar); Nav(f, "briefing, START : CONTINUE en 1000,670", 6, ls, bar);
    Wn *cb2 = Ct(0x7fc718, 0x43425554, 900, 550, 200, 40, g_win); g_in[0x48 / 4] = 5; g_in[0x4c / 4] = 5; Nav(f, "deux CONTINUE : rien", 6, ls, bar); cb->w[0x28 / 4] = cb2->w[0x28 / 4] = 2; easy->w[0x28 / 4] = hard->w[0x28 / 4] = 0;
    Nav(f, "retour a la liste", (ls->w[0x28 / 4] = bar->w[0x28 / 4] = start->w[0x28 / 4] = 0, norm->w[0x28 / 4] = expr->w[0x28 / 4] = 2, 0), ls, bar); start->w[0x5c / 4] = lid; ls->w[0x148 / 4] = 0x40;
    // saisie d'un nom : profil, puis sauvegarde
    typedef int (*Kb_t)(int); Kb_t kb = (Kb_t)GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestKb");
    for (int pass = 0; pass < 2; pass++) {
        g_win = (Wn *)calloc(1, sizeof(Wn)); g_win->w[0] = 0x7fd188; g_win->w[0x5c / 4] = 0x43505246; g_win->w[0x18 / 4] = 1280 | 720 << 16; g_mgr[0x50 / 4] = (DWORD)g_win;
        Ct(0x7fc718, 0x42544f4b, 400, 400, 100, 40, g_win); Ct(0x7fc718, 0x4254434c, 600, 400, 100, 40, g_win); Wn *ed = Ct(0x7fc938, 0x45444954, 400, 300, 300, 32, g_win); ed->w[0xa4 / 4] = 64;
        ed->w[0x44 / 4] = (DWORD)calloc(1, 65); ed->w[0x48 / 4] = 65; D(0x842cf8) = pass ? 0x53415645 : 0;
        if (pass) {     // partie en cours dans "uboat", deja deux sauvegardes de cette mission
            static BYTE g[0x600]; static BYTE lv[2][0x5c]; strcpy((char *)lv[0] + 4, "airbase"); strcpy((char *)lv[0] + 0x2c, "Lightning"); strcpy((char *)lv[1] + 4, "uboat"); static char title[] = "King's Riddle"; *(char **)(lv[1] + 0x28) = title;
            strcpy((char *)g + 0x174, "uboat"); *(int *)(g + 0x578) = 2; *(BYTE **)(g + 0x57c) = lv[0]; D(0x851cdc) = (DWORD)g;
            Wn *lw = (Wn *)calloc(1, sizeof(Wn)); lw->w[0] = 0x7fd188; lw->w[0x5c / 4] = 0x4c4f4144; lw->w[0x28 / 4] = 2; Wn *l2 = Ct(0x7fcbd0, 0x52504c53, 0, 0, 100, 100, lw); static char cc[2][0x38]; strcpy(cc[0] + 0x10, " King's Riddle"); strcpy(cc[1] + 0x10, " King's Riddle 2");
            l2->w[0xf4 / 4] = 1; l2->w[0xf8 / 4] = 20; l2->w[0x120 / 4] = 2; l2->w[0x124 / 4] = (DWORD)cc; g_win->w[1] = (DWORD)lw; }
        printf("%s\n", pass ? "sauvegarde" : "profil");
        for (int i = 0; i < 8; i++) Step(f, 0);
        printf("  ouvert : clavier %d, texte '%s', pointeur %ld,%ld\n", kb(0), (char *)ed->w[0x44 / 4], (long)g_in[0x48 / 4], (long)g_in[0x4c / 4]);
        if (!pass) for (const char *q = " Hiei-\bX"; *q; q++) { kb(*q); Step(f, 0); printf("  touche %d -> '%s'\n", *q, (char *)ed->w[0x44 / 4]); }
        if (!pass) kb(13); else Step(f, OK);
        for (int i = 0; i < 6; i++) Step(f, 0);
        printf("  valide : clavier %d\n", kb(0)); if (pass) { Nav(f, "haut : champ", U, ls, bar); Step(f, OK); printf("  A sur le champ : clavier %d\n", kb(0)); }
    }
}
int main() {
    if (!Load("Truth.exe")) return 1;
    static char labels[100][40]; for (int i = 0; i < 100; i++) sprintf(labels[i] + 4, "libelle%d", i);
    strcpy(labels[56] + 4, "CONTROLS"); strcpy(labels[58] + 4, "MOUSE CONFIG"); strcpy(labels[59] + 4, "KEYBOARD CONFIG");
    D(0x851f00) = (DWORD)labels;
    static char vide[] = "titre"; char ret[8] = { (char)0xB8, 0, 0, 0, 0, (char)0xC2, 4, 0 }; *(DWORD *)(ret + 1) = (DWORD)vide;
    Put(0x46adc0, ret, 8); Put(0x5699d0, "\xC3", 1);     // textes traduits et son : hors sujet ici
    IDirectInput8A *di = 0; DirectInput8Create(GetModuleHandle(0), 0x800, IID_IDirectInput8A, (void **)&di, 0);
    IDirectInputDevice8A *k = 0; di->CreateDevice(GUID_SysKeyboard, &k, 0); BYTE st[256]; k->GetDeviceState(256, st);
    typedef void(__thiscall *Set_t)(void *, DWORD, DWORD); typedef void(__thiscall *Sel_t)(void *, DWORD); typedef void(__thiscall *F0_t)(void *); typedef char(__thiscall *F1_t)(void *, int *);
    // menu principal
    DWORD o[64] = {}; printf("table Controls : %lu lignes\n", D(0x842c14));
    ((Set_t)0x593d10)(o, D(0x842c10), D(0x842c14));
    for (DWORD i = 0; i < D(0x842c14); i++) { DWORD act = D(D(0x842c10) + i * 16 + 4); if (act == 0x53455052) { puts("  ------"); continue; } ((Sel_t)0x593c90)(o, act); printf("  %lu : %s\n", o[0x4c / 4], (char *)o[0x2c / 4]); }
    ((Sel_t)0x593c90)(o, 0x4C525443); ((F0_t)0x595b10)(o); puts("choix de la ligne : retour normal");
    // pause
    Btn *q = Mk(0x51554954, 0), *op = Mk(0x4f505453, q), *sv = Mk(0x53415645, op), *ld = Mk(0x4c4f4144, sv), *rs = Mk(0x52535452, ld), *bk = Mk(0x4241434b, rs), *ti = Mk(0, 0);
    DWORD win[64] = {}; win[0x60 / 4] = (DWORD)bk; DWORD p[16] = {}; p[1] = (DWORD)win; p[2] = (DWORD)ti; p[4] = 0x4f505453;
    ((F0_t)0x589650)(p); printf("pause Controls : %s | %s | %s (cache %lu)\n", bk->text, rs->text, ld->text, (ld->w[10] >> 1) & 1);
    int msg[4] = { 0, 0x4c4f4144, 0x3e9, 0 }; printf("clic : %d\n", ((F1_t)0x589f80)(p, msg));
    ((F0_t)0x5897b0)(p); printf("retour options : %s | %s | %s (cache %lu)\n", bk->text, rs->text, ld->text, (ld->w[10] >> 1) & 1);
    static BYTE game[0x1000]; strcpy((char *)game + 0x174, "gamemenu"); Hero(game); D(0x851cdc) = (DWORD)game;
    typedef void (*Dump_t)(int); if (Dump_t dump = (Dump_t)GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestDump")) for (int i = 0; i < 6; i++) dump(i);
    {   // voiture : la vraie table du jeu pour le type, 8 m/s vers l'avant et 6 de cote
        BYTE *cl = *(BYTE **)(game + 0x19c), *cam = (BYTE *)calloc(1, 0x400), *car = (BYTE *)calloc(1, 0x5000); *(DWORD *)cam = 0x80eb48; *(BYTE **)(cam + 0x1f0) = car; ((float *)(car + 0x334 + 0x2eac))[0] = 60; ((float *)(car + 0x334 + 0x2eac))[2] = -80; *(float *)(car + 0x334 + 0x2e4c) = 1; *(float *)(car + 0x334 + 0xfc) = 1;
        typedef int (*Car_t)(); Car_t tc = (Car_t)GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestCar"); if (tc) { printf("conduite : %d", tc()); *(BYTE **)(cl + 0x274) = cam; printf(" puis %d km/h\n", tc()); *(BYTE **)(cl + 0x274) = 0; tc(); }
        // lunette : modele a 5 degres, sensibilite 0,1
        typedef int (*Zo_t)(void *, void *, int); if (Zo_t zo = (Zo_t)GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestZoom")) {
            if (void (*as)(int) = (void (*)(int))GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestAssists")) as(1);
            static BYTE ct[0x900]; *(BYTE **)(ct + 0x1a4) = cl; *(DWORD *)(ct + 0x1a8) = *(DWORD *)(cl + 0xd0); DWORD *w = Obj(0x5750, 6, Tpl("SVT-40", 0)); *(float *)(w[0x740 / 4] + 0x3dc) = 5; *(float *)(w[0x740 / 4] + 0x3e0) = .1f;
            auto say = [&](const char *s, int r) { printf("  lunette %-8s : %d, %.2f degres, vitesse %.2f\n", s, r, *(float *)(ct + 0x2c) * 57.29578f, *(float *)(ct + 0x340)); };
            say("ouverte", zo(ct, w, 0)); say("bas", zo(ct, w, -1)); say("haut", zo(ct, w, 1)); say("haut", zo(ct, w, 1)); say("haut", zo(ct, w, 1)); say("bas", zo(ct, w, -1)); say("fermee", zo(ct, 0, 0)); say("haut", zo(ct, 0, 1)); say("rouverte", zo(ct, w, 0)); printf("  branchement : %02x\n", *(BYTE *)0x4feb30);
            typedef void (*Se_t)(void *, void *); if (Se_t se = (Se_t)GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestScope")) se(ct, w); }
        if (void (*he)() = (void (*)())GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestHeal")) he();
        typedef void (*Dr_t)(); if (Dr_t dr = (Dr_t)GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestDrive")) dr(); }
    typedef void (*Ch_t)(DWORD, DWORD, int); if (Ch_t ch = (Ch_t)GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestCheat")) {
        void (*pg)(int, const char *) = (void (*)(int, const char *))GetProcAddress(GetModuleHandleA("dinput8.dll"), "TestPage");
        puts("page Cheats"); pg(0, "uAB"); pg(0, "uuAB"); pg(2, "AdAuuA"); pg(2, "rdRRAALA"); pg(2, "ruAAuAdA");
        BYTE *cl = *(BYTE **)(game + 0x19c), *a = *(BYTE **)(cl + 0xd0); auto place = [](BYTE *e, float x, float y, float z) { BYTE *t = (BYTE *)calloc(1, 0x200); float *m = (float *)calloc(1, 64); m[0] = m[5] = m[10] = m[15] = 1; m[12] = x; m[13] = y; m[14] = z; *(BYTE **)(e + 0x34) = t; *(float **)(t + 0xf8) = m; };
        place(a, 100, 5, 100); BYTE *v[3]; for (int i = 0; i < 3; i++) { v[i] = (BYTE *)calloc(1, 0x5000); place(v[i], 100 + 50.f * (i + 1), 5, 100); BYTE *mt = (BYTE *)calloc(1, 0x300); *(BYTE **)(v[i] + 0x42fc) = mt; if (i) { float *lp = (float *)(mt + 0xac); lp[0] = 15.87f; lp[1] = -2.6f; lp[2] = -6.16f; } if (i == 2) { float *m = *(float **)(*(BYTE **)(v[i] + 0x34) + 0xf8); m[0] = 0; m[2] = 1; m[8] = -1; m[10] = 0; } } *(DWORD *)(v[1] + 0x330) = 0x204;
        *(BYTE **)(cl + 0xb8) = v[2] + 4; *(BYTE **)(v[2] + 4) = v[0] + 4; *(BYTE **)(v[0] + 4) = v[1] + 4;
        BYTE *mo = (BYTE *)calloc(1, 0x1000); *(float *)(mo + 0xc28) = 45; *(BYTE **)(a + 0x314) = mo; a[0x788] = 40; BYTE *w = *(BYTE **)(a + 0x878); *(int *)(*(BYTE **)(w + 0x740) + 0x3c0) = 5; *(int *)(w + 0x748) = 2; D(0x856990 - 4) = 0; D(0x85698c) = 0; *(BYTE *)0x8520c0 = 1; *(DWORD *)(game + 0x4bc) = 1;
        static BYTE lv[3][0x5c]; *(int *)(game + 0x578) = 3; *(BYTE **)(game + 0x57c) = lv[0]; *(WORD *)(lv[0] + 0x50) = 1;
        auto st = [&](const char *s) { printf("  %s : drapeaux %lx dieu %d balles %d poids %.0f vie %d hud %d bloque %lx balancement %02x missions %d%d%d\n", s, D(0x85698c), *(BYTE *)0x852584, *(int *)(w + 0x748), *(float *)(mo + 0xc28), a[0x788], *(BYTE *)0x8520c0, D(v[1] + 0x330), *(BYTE *)0x4f79b0, lv[0][0x50], lv[1][0x50], lv[2][0x50]); };
        st("avant"); ch(0, 1 << 14, -1); ch(0, 1 << 14, -1); ch(0, 1 << 14, -1); ch(0, 1 << 14, -1);
        ch(0xfff, 0, -1); st("tout oui"); *(int *)(w + 0x748) = 1; ch(0xfff, 1 << 12 | 1 << 17, -1); st("soins + missions"); ch(0, 0, -1); st("tout non");
        ch(0, 1 << 16, -1); ch(0, 1 << 15, -1); ch(0, 1 << 14, -1); ch(0, 1 << 16, -1); for (int i = 0; i < 12; i++) ch(0, 1 << 13, i); ch(0, 1 << 18, -1);
        BYTE ct[0x400] = {}; float *f = (float *)(ct + 0x350); f[0] = 3; f[6] = 1; auto sw = (void(__thiscall *)(void *, float))0x4f79b0; ch(1 << 7, 0, -1); sw(ct, .1f); printf("  balancement coupe : ecart %.2f\n", f[0] - f[6]);
        ch(0, 0, -1); *(float *)(ct + 0x37c) = .5f; *(float *)(ct + 0x374) = 1; sw(ct, .1f); sw(ct, .1f); printf("  balancement normal : ecart %.4f\n", f[0] - f[6]); }
    Windows();
    Sleep(300); puts("fin propre");
}
