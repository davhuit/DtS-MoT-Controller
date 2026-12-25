// Ce que le joueur porte, lu dans la memoire du jeu (jamais modifie) pour la roue : noms, munitions, quantites.
// Tout passe par ReadProcessMemory : une adresse fausse donne "inconnu", pas un plantage.
#define N_SEC 10
static volatile bool g_wheelOpen; static volatile int g_wheelSel = -1;
struct InvSlot { bool has; int count, clip, res; char name[40]; };      // count, clip : -1 = sans objet
struct Inv { bool ok; InvSlot s[N_SEC]; };
static Inv g_inv; static volatile LONG g_invRev;
enum { S_HANDGUN, S_SMG, S_GRENADES, S_MINES, S_THROW, S_MEDKIT, S_BINOC, S_DROP, S_GARROTTE, S_KNIFE };
enum : DWORD { T_WEAPON = 0x5750, T_MAG = 0x4d47, T_MEDKIT = 0x4d544551, T_BINOC = 0x424e4551, T_THROW = 0x54454551, T_ACTOR = 0x4143 };

static bool RdMem(DWORD at, void *o, SIZE_T n) { SIZE_T g = 0; return at >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), (void *)at, o, n, &g) && g == n; }
static DWORD Rd(DWORD at) { DWORD v = 0; return RdMem(at, &v, 4) ? v : 0; }
static void RdStr(DWORD at, char *o, size_t n) {       // chaine du jeu : pointeur, ou texte sur place s'il est court
    char b[41] = ""; const DWORD p = Rd(at); if (p) for (int i = 0; i < 40 && RdMem(p + i, b + i, 1) && b[i]; i++) {}
    if (!b[0]) RdMem(at + 4, b, 32);
    b[40] = 0; for (char *q = b; *q; q++) if ((BYTE)*q < 32) *q = ' ';
    snprintf(o, n, "%s", b); }
static bool InvReady() {
    static int st; if (st) return st > 0;
    static const struct { DWORD at; int n; BYTE sig[12]; } s[] = {
        { 0x553020, 11, { 0xa1,0xdc,0x1c,0x85,0x00,0x8b,0x80,0x9c,0x01,0x00,0x00 } },
        { 0x5532fe, 6, { 0x8b,0x81,0xd0,0x00,0x00,0x00 } },
        { 0x52b333, 6, { 0x8d,0x95,0x8c,0x08,0x00,0x00 } },
        { 0x529da2, 7, { 0x8b,0x94,0x9f,0x78,0x08,0x00,0x00 } },
        { 0x53bcd2, 6, { 0x8d,0x86,0xcc,0x01,0x00,0x00 } },
        { 0x53bcfa, 6, { 0x8d,0x96,0xf4,0x01,0x00,0x00 } },
        { 0x4ff526, 7, { 0x81,0x7a,0x0c,0x51,0x45,0x54,0x4d } },
        { 0x4ff6fa, 8, { 0xc7,0x44,0x24,0x08,0x51,0x45,0x4e,0x42 } },
        { 0x52d8a3, 12, { 0x8b,0x91,0x40,0x07,0x00,0x00,0x39,0xaa,0xcc,0x00,0x00,0x00 } },
        { 0x52d942, 6, { 0x8b,0x82,0x7c,0x02,0x00,0x00 } },
        { 0x58a477, 12, { 0x8b,0x8f,0x48,0x07,0x00,0x00,0x3b,0x88,0xd0,0x00,0x00,0x00 } },
        { 0x5a4564, 7, { 0x81,0x7f,0x0c,0x43,0x41,0x01,0x00 } },
    };
    bool ok = true; for (auto &e : s) { BYTE b[12]; ok = ok && RdMem(e.at, b, e.n) && !memcmp(b, e.sig, e.n); }
    st = ok ? 1 : -1; Log(ok ? "inventaire : code reconnu" : "inventaire : version non reconnue, roue sans details"); return ok;
}
// Une arme : +0x73c classe, +0x740 modele, +0x748 balles dans le chargeur.
static void InvName(DWORD w, InvSlot &o) {
    const DWORD t = Rd(w + 0x740); o.has = true;
    RdStr(t + 0x1f4, o.name, sizeof o.name); if (!o.name[0]) RdStr(t + 0x1cc, o.name, sizeof o.name); }
static void InvRead() {         // sur le fil du jeu
    static DWORD at; const DWORD now = GetTickCount(); if (at && (LONG)(now - at) < (g_wheelOpen ? 100 : 400)) return;
    at = now | 1; Inv v; memset(&v, 0, sizeof v); for (auto &s : v.s) s.count = s.clip = -1;
    // partie -> joueur -> personnage : 4 armes en main ou au dos, 18 cases, et le sac a dos
    DWORD a = InvReady() ? Rd(Rd(Rd(0x851cdc) + 0x19c) + 0xd0) : 0;
    if (a && (Rd(a + 0xc) & 0xffff) == T_ACTOR) {
        v.ok = true; DWORD slot[4] = {}, it[18] = {}; RdMem(a + 0x878, slot, sizeof slot); RdMem(a + 0x88c, it, sizeof it);
        static const int to[4] = { S_SMG, S_HANDGUN, S_KNIFE, S_GARROTTE };
        for (int i = 0; i < 4; i++) if (slot[i]) {
            InvSlot &o = v.s[to[i]]; InvName(slot[i], o);
            if (i < 2) { o.clip = (int)Rd(slot[i] + 0x748); const DWORD id = Rd(Rd(slot[i] + 0x740) + 0x27c);
                for (DWORD m : it) if (m && (Rd(m + 0xc) & 0xffff) == T_MAG && Rd(Rd(m + 0x740) + 0xcc) == id) o.res += Rd(m + 0x73c) & 0xffff; }
        }
        int nGr = 0, nMi = 0, nTh = 0, nMed = 0, nBin = 0;
        auto See = [&](DWORD p, bool pack) {
            const DWORD t = Rd(p + 0xc), k = Rd(p + 0x73c);
            if (t == T_MEDKIT) nMed++; else if (t == T_BINOC) nBin++;
            else if (t == T_THROW) { if (!pack && !(Rd(k + 0x2c) & 4)) nTh++; }
            else if (t == T_WEAPON) {
                if ((k == 7 || k == 10) && !pack) nGr++;
                if ((k == 8 || k == 9) && pack) nMi++;              // la touche ne les cherche que dans le sac
                if ((k == 5 || k == 11) && !pack && !v.s[S_GARROTTE].has) InvName(p, v.s[S_GARROTTE]);
            } };
        for (DWORD p : it) if (p) See(p, false);
        if (const DWORD bag = Rd(a + 0x738)) {
            const DWORD b = Rd(bag + 0x744), e = Rd(bag + 0x748); if (b && e > b && e - b <= 400) for (DWORD q = b; q < e; q += 4) if (const DWORD p = Rd(q)) See(p, true); }
        auto Cnt = [&](int s, int n) { v.s[s].has = n > 0; v.s[s].count = n; };
        Cnt(S_GRENADES, nGr); Cnt(S_MINES, nMi); Cnt(S_THROW, nTh + nGr); Cnt(S_MEDKIT, nMed); v.s[S_BINOC].has = nBin > 0;
        if (const DWORD c = Rd(a + 0x830)) InvName(c, v.s[S_DROP]);
    }
    if (memcmp(&v, &g_inv, sizeof v)) { if (v.ok != g_inv.ok) Log(v.ok ? "inventaire lu" : "pas de personnage"); g_inv = v; InterlockedIncrement(&g_invRev); }
}
// Au volant : la camera du joueur est celle d'un vehicule ('VEHL'). +0x1f0 vehicule, dont +0x334 +0x2eac vitesse (m/s, 3 axes).
static volatile bool g_car; static volatile int g_hp; static volatile float g_carV;      // km/h ; negatif en marche arriere
static void CarRead() {         // sur le fil du jeu, a chaque image
    static int st; if (!st) { static const BYTE s1[6] = { 0xb8,0x4c,0x48,0x45,0x56,0xc3 }, s2[12] = { 0x83,0xec,0x34,0x56,0x8b,0xf1,0xf3,0x0f,0x10,0x86,0x40,0x2e }, s3[4] = { 0x0f,0xb7,0x4d,0x28 }; BYTE b[12];
        st = RdMem(0x5d7e00, b, 6) && !memcmp(b, s1, 6) && RdMem(0x6074a0, b, 12) && !memcmp(b, s2, 12) && RdMem(0x5da9b1, b, 4) && !memcmp(b, s3, 4) && InvReady() ? 1 : -1; Log(st > 0 ? "vehicules : code reconnu" : "vehicules : version non reconnue"); }
    bool car = false; float v = 0;
    if (st > 0) if (const DWORD c = Rd(Rd(Rd(0x851cdc) + 0x19c) + 0x274)) if (Rd(Rd(c) + 0x40) == 0x5d7e00) {
        car = true; const DWORD h = Rd(c + 0x1f0);      // la fonction du compteur du jeu : m/s vers l'avant de la voiture
        if (h) { v = 3.6f * ((float(__fastcall *)(DWORD))0x6074a0)(h + 0x334); if (!(fabsf(v) < 1000)) v = 0; } }
    if (car != g_car) { float p[3] = {}; const DWORD h = Rd(Rd(Rd(0x851cdc) + 0x19c) + 0xd0); RdMem(Rd(Rd(h + 0x34) + 0xf8) + 0x30, p, 12);
        if (car) Log("au volant en %.0f %.0f %.0f", p[0], p[1], p[2]); else Log("a pied en %.0f %.0f %.0f, dernier compteur %.0f km/h", p[0], p[1], p[2], g_carV); }
    g_carV = v; g_car = car;
    { BYTE b = 0; g_hp = RdMem(Rd(Rd(Rd(0x851cdc) + 0x19c) + 0xd0) + 0x788, &b, 1) ? b : 0; }      // vie : 255 = pleine
}
