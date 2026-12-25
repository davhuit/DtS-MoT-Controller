// Lunette des fusils : le jeu n'a qu'un grossissement (45 degres -> 5, soit x9). On ajoute x3 et x4,5, comme dans
// DXController-Revision ; elle s'ouvre sur x3. Le jeu ne regle son angle qu'en entrant dans la lunette (0x4feb30) : on passe
// juste apres, puis a chaque appui sur la croix. Seules des valeurs en memoire changent, et le jeu les remet en sortant.
typedef void(__fastcall *Scope_t)(void *self, void *, void *weapon, int fl);
static Scope_t o_Scope; static BYTE *g_ctl0;    // controleur du joueur, connu a la premiere visee
static volatile bool g_scope; static volatile LONG g_zoomCmd, g_scopeExit; static int g_zoom;
// Le controleur est refait a chaque niveau : on verifie qu'il est toujours celui du joueur avant d'y toucher.
static bool Live(BYTE *p) { const DWORD c = Rd(Rd(0x851cdc) + 0x19c), a = Rd(c + 0xd0); return p && c && a && Rd((DWORD)p + 0x1a4) == c && Rd((DWORD)p + 0x1a8) == a; }
static bool Scoped(BYTE *p) { return Live(p) && Rd((DWORD)p + 0x338) && (Rd((DWORD)p + 0x33c) & 0xff) == 1 && !(Rd((DWORD)p + 0x3bc) & 0xff); }     // et pas jumelles ou appareil photo
static void ZoomSet(BYTE *p) {
    static const float k[3] = { 3, 2, 1 }; const DWORD t = Rd(Rd((DWORD)p + 0x338) + 0x740); float fov = 0, sens = 0;
    if (!t || !RdMem(t + 0x3dc, &fov, 4) || !RdMem(t + 0x3e0, &sens, 4) || !(fov > .5f && fov < 14)) return;
    const float f = fov * k[g_zoom];
    *(float *)(p + 0x2c) = f * .0174532925f; p[0x98] = p[0x99] = 1;     // angle, et projection a refaire
    *(float *)(p + 0x340) = sens * k[g_zoom];                           // vitesse de visee, proportionnelle
    *(float *)0x85664c = 2 * f / 45;                                    // finesse du decor au loin, meme formule que le jeu
    Log("lunette : x%g", 45 / f);
}
static void __fastcall My_Scope(void *self, void *, void *weapon, int fl) {
    // +0x7fc : arme a remettre en joue. Le jeu ferme la lunette quand on marche et la rouvre a l'arret : on garde alors le zoom.
    const bool again = weapon && Rd((DWORD)self + 0x7fc) == (DWORD)weapon;
    o_Scope(self, nullptr, weapon, fl); g_ctl0 = (BYTE *)self; g_scope = weapon && Scoped(g_ctl0); g_zoomCmd = 0;
    if (g_scope && g_scopeZoom > .5f) { if (!again) g_zoom = 0; ZoomSet(g_ctl0); }
}
static void ZoomFrame() {       // sur le fil du jeu, a chaque image
    static int st; if (!st) {
        st = -1; BYTE b[16]; static const struct { DWORD at; int n; BYTE s[12]; } sg[] = { { 0x4feb30, 8, { 0x53,0x55,0x8b,0x2d,0xd0,0x04,0x85,0x00 } },
            { 0x4fee0b, 5, { 0xf3,0x0f,0x11,0x46,0x2c } },
            { 0x4fee10, 12, { 0x88,0x9e,0x98,0x00,0x00,0x00,0x88,0x9e,0x99,0x00,0x00,0x00 } },
            { 0x4fee4e, 6, { 0xd9,0x1d,0x4c,0x66,0x85,0x00 } },
            { 0x4fee8b, 6, { 0xd9,0x81,0xe0,0x03,0x00,0x00 } },
            { 0x4fee97, 6, { 0xd9,0x9e,0x40,0x03,0x00,0x00 } },
            { 0x4fede4, 6, { 0xd9,0x81,0xdc,0x03,0x00,0x00 } },
        };
        bool ok = true; for (auto &e : sg) ok = ok && RdMem(e.at, b, e.n) && !memcmp(b, e.s, e.n);
        BYTE *t = ok ? (BYTE *)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE) : nullptr; DWORD o; BYTE *d = (BYTE *)0x4feb30;
        if (t && VirtualProtect(d, 8, PAGE_EXECUTE_READWRITE, &o)) {
            memcpy(t, d, 8); t[8] = 0xE9; *(int *)(t + 9) = (int)(d + 8) - (int)(t + 13); o_Scope = (Scope_t)t;
            memset(d, 0x90, 8); d[0] = 0xE9; *(int *)(d + 1) = (int)My_Scope - (int)(d + 5); VirtualProtect(d, 8, o, &o); FlushInstructionCache(GetCurrentProcess(), d, 8); st = 1; }
        Log(st > 0 ? "lunette : code reconnu" : "lunette : version non reconnue, zoom d'origine");
    }
    const int c = InterlockedExchange(&g_zoomCmd, 0);
    if (InterlockedExchange(&g_scopeExit, 0) && st > 0 && Live(g_ctl0)) {     // LT relache : meme appel que le jeu pour sortir
        if (Scoped(g_ctl0)) My_Scope(g_ctl0, nullptr, nullptr, 1); else if (Rd((DWORD)g_ctl0 + 0x7fc)) *(DWORD *)(g_ctl0 + 0x7fc) = 0; }
    if (!g_scope) return;
    if (!Scoped(g_ctl0)) { g_scope = false; return; }
    const int z = g_zoom + c; if (c && z >= 0 && z < 3) { g_zoom = z; ZoomSet(g_ctl0); }
}
