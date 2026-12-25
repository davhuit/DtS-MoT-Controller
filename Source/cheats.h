// Application des triches de cheatlist.h.
static bool ChReady() {     // les octets attendus, sinon la page ne fait rien
    if (g_chSt) return g_chSt > 0;
    static const struct { DWORD at; int n; BYTE s[12]; } sg[] = {
        { 0x69d56c, 12, { 0x85,0x05,0x8c,0x69,0x85,0x00,0x74,0x14,0xf7,0xd0,0x21,0x05 } },     // drapeaux des triches
        { 0x5a1b75, 5, { 0x84,0x25,0x85,0x00,0x00 } },                                         // cl_superman
        { 0x4f79b0, 8, { 0x51,0xd9,0x44,0x24,0x08,0x56,0xd9,0xc0 } },                          // balancement de la visee
        { 0x5164b0, 12, { 0x8b,0x44,0x24,0x08,0x83,0xec,0x10,0x85,0xc0,0x56,0x8b,0xf1 } },     // deplacer un personnage
        { 0x55a1f8, 12, { 0x8b,0x89,0xbc,0x04,0x00,0x00,0x8d,0x44,0x24,0x0c,0x50,0xe8 } },     // console "$" : Lua
        { 0x69c240, 12, { 0x83,0xec,0x08,0x8b,0x54,0x24,0x0c,0x56,0x8b,0xc2,0x57,0x8b } },
        { 0x558bc3, 12, { 0x8b,0x86,0x9c,0x01,0x00,0x00,0x85,0xc0,0x0f,0x84,0xd1,0x00 } },     // mission reussie
        { 0x55a10a, 4, { 0x6a,0x01,0xb2,0x01 } }, { 0x59d900, 10, { 0x83,0xec,0x18,0x53,0x8b,0x1d,0xd0,0x04,0x85,0x00 } },
        { 0x5b58c1, 6, { 0x8b,0x87,0xb8,0x00,0x00,0x00 } }, { 0x54b5b7, 10, { 0x81,0xa1,0x30,0x03,0x00,0x00,0xff,0xfd,0xff,0xff } },    // vehicules
        { 0x54fb02, 6, { 0xd9,0x9e,0xac,0x00,0x00,0x00 } }, { 0x5da380, 6, { 0x8b,0x81,0xfc,0x42,0x00,0x00 } },     // point de descente
        { 0x569920, 12, { 0x88,0x0d,0xc0,0x20,0x85,0x00,0x88,0x0d,0x69,0x27,0x84,0x00 } },     // r_hud
        { 0x559335, 6, { 0x8b,0x8e,0x78,0x05,0x00,0x00 } }, { 0x559356, 6, { 0x66,0xc7,0x44,0x03,0x50,0x01 } },     // OpenLevels
        { 0x505617, 7, { 0xc6,0x82,0x88,0x07,0x00,0x00,0xff } }, { 0x50561e, 5, { 0xe8,0x4d,0x31,0x06,0x00 } },     // vie pleine : 255, puis barre redessinee (0x568770)
        { 0x539685, 6, { 0x8b,0x90,0xc0,0x03,0x00,0x00 } },                                    // taille du chargeur
        { 0x4fa2b7, 6, { 0xd9,0x86,0x0c,0x03,0x00,0x00 } }, { 0x58a5b3, 6, { 0xd9,0x87,0x28,0x0c,0x00,0x00 } } };   // souffle, poids
    BYTE b[12]; int bad = 0; for (auto &e : sg) if (!RdMem(e.at, b, e.n) || memcmp(b, e.s, e.n)) { bad++; Log("triches : octets differents en %lx", e.at); }
    g_chSt = bad ? -1 : 1; Log(bad ? "triches : version non reconnue" : "triches : code reconnu"); return !bad;
}
// Le balancement ajoute a la visee la difference entre deux positions : on les rend egales.
typedef void(__fastcall *Sway_t)(BYTE *self, void *, float dt); static Sway_t o_Sway;
static void __fastcall My_Sway(BYTE *p, void *, float dt) {
    if (!g_chOn[CH_STEADY]) { o_Sway(p, nullptr, dt); return; }
    *(DWORD *)(p + 0x368) = *(DWORD *)(p + 0x350); *(DWORD *)(p + 0x36c) = *(DWORD *)(p + 0x354);
}
static void SwayHook() {
    static bool done; if (done) return;
    done = true; BYTE *t = (BYTE *)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE), *d = (BYTE *)0x4f79b0; DWORD o;
    if (!t || !VirtualProtect(d, 8, PAGE_EXECUTE_READWRITE, &o)) return;
    memcpy(t, d, 6); t[6] = 0xE9; *(int *)(t + 7) = (int)(d + 6) - (int)(t + 11); o_Sway = (Sway_t)t;       // 6 octets : trois instructions entieres
    d[5] = 0x90; *(int *)(d + 1) = (int)My_Sway - (int)(d + 5); d[0] = 0xE9; VirtualProtect(d, 8, o, &o); FlushInstructionCache(GetCurrentProcess(), d, 8);
}
static bool ChPos(DWORD ent, float *v) {        // position dans le monde d'un personnage ou d'un vehicule
    const DWORD m = Rd(Rd(ent + 0x34) + 0xf8); return m && RdMem(m + 0x30, v, 12) && fabsf(v[0]) < 1e6f && fabsf(v[1]) < 1e6f && fabsf(v[2]) < 1e6f; }
typedef void(__fastcall *Move_t)(DWORD actor, void *, const float *pos, const float *yaw); static Move_t g_chMove = (Move_t)0x5164b0;
typedef void(__fastcall *Lua_t)(DWORD vm, void *, const char *code); static Lua_t g_chLua = (Lua_t)0x69c240;
static int Pockets(DWORD a) { int n = 0; for (int i = 0; i < 18; i++) n += Rd(a + 0x88c + i * 4) != 0; return n; }
static void Clip(DWORD w) {     // remet le chargeur a sa taille, sans jamais le baisser
    if (Rd(w + 0xc) != T_WEAPON) return;
    const int n = (int)Rd(w + 0x748), c = (int)Rd(Rd(w + 0x740) + 0x3c0); if (c > 1 && c <= 250 && n >= 0 && n < c) *(int *)(w + 0x748) = c; }
static void NextCar(DWORD c, DWORD a) {
    static DWORD lvl, seen[64]; static int ns; if (lvl != c) { lvl = c; ns = 0; }
    {   // une partie rechargee refait les vehicules : on oublie ceux qui n'existent plus
        int k = 0; for (int i = 0; i < ns; i++) { DWORD n = Rd(c + 0xb8); for (int j = 0; n && n - 4 != seen[i] && j < 64; j++) n = Rd(n);
            if (n && n - 4 == seen[i]) seen[k++] = seen[i]; }
        ns = k; }
    float p[3], v[3]; if (!ChPos(a, p)) { Say("Position unknown"); return; }
    for (int pass = 0; pass < 2; pass++) {
        DWORD best = 0; float bd = 0, bv[3] = {}; int total = 0; DWORD node = Rd(c + 0xb8);
        for (int i = 0; node && i < 64; i++, node = Rd(node)) {
            const DWORD e = node - 4; if (!ChPos(e, v)) continue;
            total++; bool old = false; for (int k = 0; k < ns; k++) old |= seen[k] == e;
            const float d = sqrtf((v[0] - p[0]) * (v[0] - p[0]) + (v[1] - p[1]) * (v[1] - p[1]) + (v[2] - p[2]) * (v[2] - p[2]));
            if (!old && (!best || d < bd)) { best = e; bd = d; memcpy(bv, v, 12); }
        }
        if (!total) { Say("No vehicle in this mission"); return; }
        if (!best) { ns = 0; continue; }        // tour complet : on recommence
        if (ns < 64) seen[ns++] = best;
        // Le point ou le jeu pose le joueur qui descend (LeavePoint du modele, repere du vehicule). Unite : environ 10 par metre.
        float m[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 }, l[3]; RdMem(Rd(Rd(best + 0x34) + 0xf8), m, 48);
        if (!RdMem(Rd(best + 0x42fc) + 0xac, l, 12) || !(fabsf(l[0]) + fabsf(l[2]) > 8 && fabsf(l[0]) < 80 && fabsf(l[1]) < 40 && fabsf(l[2]) < 80)) { l[0] = 20; l[1] = 0; l[2] = 0; Log("triches : point de descente inconnu"); }
        l[0] += l[0] < 0 ? -3.f : 3.f;      // un peu plus loin, et 30 cm au-dessus du sol
        float at[3]; for (int k = 0; k < 3; k++) at[k] = bv[k] + l[0] * m[k] + l[1] * m[4 + k] + l[2] * m[8 + k];
        at[1] += 3;
        const bool shut = (Rd(best + 0x330) & 0x200) != 0; g_chMove(a, nullptr, at, nullptr);
        Log("triches : vehicule %d/%d a %.0f m, %.1f %.1f %.1f, bloque %d", ns, total, bd / 10, bv[0], bv[1], bv[2], shut);
        char t[64]; snprintf(t, sizeof t, "Vehicle %d of %d%s", ns, total, shut ? " (locked)" : ""); Say(t); return;
    }
}
static void ChFrame(bool menu) {        // sur le fil du jeu, a chaque image
    static bool was[N_TOG]; static DWORD back, wModel; static float wMax; static DWORD markLvl; static float mark[3];
    bool any = g_chDo != 0; for (int i = 0; i < N_TOG; i++) any |= g_chOn[i] || was[i];
    if (!any) return;
    if (!ChReady()) { if (g_chDo) Say("Cheats: unknown game version"); g_chDo = 0; for (auto &x : g_chOn) x = false; return; }
    const DWORD now = GetTickCount(), g = Rd(0x851cdc), c = Rd(g + 0x19c), a = Rd(c + 0xd0); const bool hero = a && Rd(a + 0xc) == 0x14143, play = hero && !menu;
    if (!play) back = 0; else if (!back) back = now | 1;
    const bool ready = play && (LONG)(now - back) > 300;        // jeu repris depuis un instant
    // interrupteurs
    static const DWORD mask[N_TOG] = { 0, 1, 8, 4, 0x32 };       // deguisement : 2 (pris pour un uniforme) + 0x30 (jamais demasque), sans effet l'un sans l'autre
    for (int i = 0; i < N_TOG; i++) {
        const bool on = g_chOn[i], off = was[i] && !on; static bool said[N_TOG]; if (on != said[i]) { said[i] = on; Log("triche %s : %s", g_ch[i].name, on ? "oui" : "non"); }
        if (mask[i]) { DWORD &f = *(DWORD *)0x85698c; if (on) f |= mask[i]; else if (off) f &= ~mask[i]; }
        switch (i) {
        case CH_GOD: if (on) *(BYTE *)0x852584 = 1; else if (off) *(BYTE *)0x852584 = 0; break;
        case CH_AMMO: if (on && hero) { Clip(Rd(a + 0x878)); Clip(Rd(a + 0x87c)); const DWORD w = Rd(a + 0x830); if (w) Clip(w); } break;
        case CH_BREATH: if (on && Live(g_ctl0)) *(float *)(g_ctl0 + 0x30c) = 1; break;
        case CH_STEADY: if (on) SwayHook(); break;
        case CH_WEIGHT: { const DWORD m = hero ? Rd(a + 0x314) : 0; float v = 0;
            if (on && m && RdMem(m + 0xc28, &v, 4) && v > 0 && v < 900) { wModel = m; wMax = v; *(float *)(m + 0xc28) = 999; }
            if (off && m && m == wModel) *(float *)(m + 0xc28) = wMax; break; }
        case CH_CARS: { static DWORD told; if (!on) told = 0;     // un seul message par partie : la mission peut les rebloquer
            if (on && c && ready) { int k = 0, open = 0; for (DWORD n = Rd(c + 0xb8); n && k < 64; k++, n = Rd(n)) { const DWORD e = n - 4, f = Rd(e + 0x330); if (f & 0x200) { *(DWORD *)(e + 0x330) = f & ~0x200u; open++; } }
                if (open) Log("triches : %d vehicules debloques", open);
                if (told != a) { told = a; char t[64]; snprintf(t, sizeof t, !k ? "No vehicle in this mission" : open ? "Vehicles unlocked: %d" : "No locked vehicle", open); Say(t); } }
            break; }
        case CH_MINES: { static DWORD at; const DWORD vm = Rd(g + 0x4bc);       // la mission teste ce drapeau 5 fois par seconde, et le remet a faux a certains endroits
            if (vm && ((on && ready && (LONG)(now - at) > 150) || off)) { at = now; g_chLua(vm, nullptr, on ? "if Level then Level.DisableMineField=true end" : "if Level then Level.DisableMineField=false end"); } break; }
        case CH_HUD: if (on && ready) *(BYTE *)0x8520c0 = *(BYTE *)0x842769 = 0; if (off) { if (!ready && c) continue; *(BYTE *)0x8520c0 = *(BYTE *)0x842769 = 1; } break;     // la pause remet sa valeur en sortant : on attend
        }
        was[i] = on;
    }
    // actions
    auto Take = [&](int i) { const LONG b = 1L << i; if (!(g_chDo & b)) return false; InterlockedAnd(&g_chDo, ~b); return true; };
    if (Take(CH_LEVELS)) { const DWORD n = Rd(g + 0x578), t = Rd(g + 0x57c); if (t && n && n < 100) { for (DWORD i = 0; i < n; i++) *(WORD *)(t + i * 0x5c + 0x50) = 1; Log("triches : %lu missions ouvertes", n); Say("All missions unlocked"); } else Say("No mission list"); }
    if (!ready || !g_chDo) return;
    if (Rd(a + 0x6cc) >> 0x11 & 1) { g_chDo = 0; for (auto &x : g_chGive) x = 0; return; }       // mort
    if (Take(CH_HEAL)) { *(BYTE *)(a + 0x788) = 255; if (Rd(0x851f20)) ((void(__stdcall *)(float))0x568770)(1); Say("Health refilled"); }
    if (Take(CH_GIVE)) {
        int put = 0, asked = 0; const DWORD vm = Rd(g + 0x4bc); bool full = false, held = false;
        for (int i = 0; i < N_GIFT; i++) for (LONG n = InterlockedExchange(&g_chGive[i], 0); n > 0; n--) {
            asked++; const bool rifle = i == G_RIFLE; if (rifle ? Rd(a + 0x878) != 0 : Pockets(a) >= 18) { (rifle ? held : full) = true; continue; }
            const int b = Pockets(a); if (vm) g_chLua(vm, nullptr, g_gift[i].lua);
            if (rifle ? Rd(a + 0x878) != 0 : Pockets(a) > b) put++; else Log("triches : %s refuse par le jeu", g_gift[i].name); }
        Log("triches : objets %d/%d", put, asked); char t[64]; if (held && !put) snprintf(t, sizeof t, "Drop your long weapon first"); else if (full && !put) snprintf(t, sizeof t, "Your pockets are full"); else snprintf(t, sizeof t, "Items received: %d of %d", put, asked);
        Say(t); }
    const bool move = !g_car;
    if (Take(CH_MARK)) { if (ChPos(a, mark)) { markLvl = c; Log("triches : endroit %.1f %.1f %.1f", mark[0], mark[1], mark[2]); Say("Place remembered"); } }
    if (Take(CH_BACK)) { if (!move) Say("Leave the vehicle first"); else if (markLvl != c) Say("No place remembered"); else { const float at[3] = { mark[0], mark[1] + 1, mark[2] }; g_chMove(a, nullptr, at, nullptr); Say("Back to the place"); } }
    if (Take(CH_NEXTCAR)) { if (!move) Say("Leave the vehicle first"); else NextCar(c, a); }
    if (Take(CH_DONE)) { Log("triches : mission reussie");      // les deux appels de la commande "cheat complete"
#ifndef FAKE_PAD
        ((void(__fastcall *)(DWORD, void *, int))0x558bc0)(g, nullptr, 0); ((void(__fastcall *)(DWORD, int, int))0x59d900)(c, 1, 1);
#endif
    }
}
