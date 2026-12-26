// Navigation sans souris dans les fenetres du jeu (missions, sauvegardes, options, briefing...).
// Le jeu n'y accepte que la souris : on lit la liste de ses controles et on place son pointeur sur le
// bon. Meme principe que native.h : adresses verifiees en memoire, abandon si quelque chose differe.
// Tout se passe sur le fil du jeu, une fois par image ; le fil manette ne depose que des ordres.
enum { C_TEXT = 1, C_IMAGE, C_EDIT, C_LISTBOX, C_SCROLL, C_PROGRESS, C_BUTTON, C_RICH, C_LIST, C_SMF, C_COMBO };
enum { NAV_UP = 1, NAV_DOWN, NAV_LEFT, NAV_RIGHT, NAV_OK, NAV_START, NAV_REPEAT = 16 };
static volatile LONG g_navCmd;              // ordre du fil manette
static volatile int g_uiKind;               // 0 : fleches du clavier ; 1 : pointeur ; 2 : pointeur sur une liste ; 3 : sur un curseur ; 4 : sur un champ de saisie
static volatile bool g_navPad;              // la croix est utilisee (et pas le stick droit)
static volatile DWORD g_padAt, g_mouseAt;   // derniere action a la manette, a la vraie souris
static volatile bool g_nextPage;            // avant une mission : difficulte, briefing ou equipement, Start passe a la suite
static volatile bool g_newg;                // fenetre Select Mission ouverte
static volatile bool g_credits;             // generique du menu principal : le jeu ne le ferme qu'avec Espace
static int g_go, g_goRow; static LONG g_goAt; // Select Mission : aller sur START (1), et cliquer (2), une fois la ligne choisie
static LONG g_clickAt; static int g_clickN; // clics demandes, comptes en images du jeu

#define I32(p, o) (*(int *)((BYTE *)(p) + (o)))
#define U16(p, o) (*(WORD *)((BYTE *)(p) + (o)))
#define PTR(p, o) (*(BYTE **)((BYTE *)(p) + (o)))
typedef void(__thiscall *Ctl0_t)(void *); typedef const char *(__thiscall *Cell_t)(void *, int row, int col);
static const Ctl0_t BarPlace = (Ctl0_t)0x464ff0, BarNotify = (Ctl0_t)0x465100, ListApply = (Ctl0_t)0x45ee40; static const Cell_t ListCell = (Cell_t)0x45f060;

struct Ctl { BYTE *p; int type, l, t, r, b; int cx() const { return (l + r) / 2; } int cy() const { return (t + b) / 2; } };
static Ctl g_ctl[128]; static int g_nCtl; static DWORD g_uiSig;

static int CtlType(const BYTE *p) {
    switch (*(const DWORD *)p) {
        case 0x7fc718: return C_BUTTON; case 0x7fcbd0: return C_LIST; case 0x7fcda0: return C_SCROLL; case 0x7fc7d8: return C_COMBO;
        case 0x7fc938: return C_EDIT; case 0x7fca68: return C_LISTBOX; case 0x7fc9f0: return C_IMAGE; case 0x7fcec0: return C_TEXT; case 0x7fcd48: return C_RICH; }
    return 0;
}
static bool Hidden(const BYTE *p) { return (I32(p, 0x28) & 0x12) != 0; }    // cache ou desactive
static Ctl Rect(BYTE *p, int type) {
    const int x = I32(p, 0x1c), y = I32(p, 0x20); Ctl c = { p, type, x, y, x + U16(p, 0x18), y + U16(p, 0x1a) };
    if (I32(p, 0x84) > 0 && PTR(p, 0x80)) { const int *z = (const int *)PTR(p, 0x80); c.l = x + z[0]; c.t = y + z[1]; c.r = x + z[2]; c.b = y + z[3]; }   // zone cliquable
    return c;
}
static void Collect(BYTE *p, const BYTE *in, int depth) {
    for (int n = 0; p && n < 400; p = PTR(p, 4), n++) {
        if (Hidden(p)) continue;
        const int k = CtlType(p); bool use = k == C_BUTTON || k == C_LIST || k == C_COMBO || k == C_EDIT || k == C_LISTBOX;
        if (k == C_SCROLL) use = (I32(p, 0xa4) & 1) && !PTR(p, 0xe4);        // curseur horizontal ; ceux des listes suivent la liste
        if (k == C_IMAGE) use = (I32(p, 0x28) & 8) != 0;                     // objet deplacable
        const Ctl c = Rect(p, k);
        if (use && g_nCtl < 128 && c.r - c.l >= 4 && c.b - c.t >= 4 && c.cx() > I32(in, 0x2c) && c.cy() > I32(in, 0x30) && c.cx() < I32(in, 0x34) && c.cy() < I32(in, 0x38)) g_ctl[g_nCtl++] = c;
        if (depth < 3) Collect(PTR(p, 0x60), in, depth + 1);
    }
}
static void Tag(DWORD id, char *s) { for (int i = 0; i < 4; i++) { char c = (char)(id >> (24 - 8 * i)); s[i] = c >= 32 && c < 127 ? c : '.'; } s[4] = 0; }
static void DumpUi(BYTE *w, int depth) {     // pour le journal : ce que contient chaque nouvelle fenetre
    static int lines; static const char *nm[] = { "fenetre", "texte", "image", "saisie", "listbox", "curseur", "jauge", "bouton", "texte riche", "liste", "smf", "combo" };
    for (int n = 0; w && n < 60 && lines < 1500; w = PTR(w, 4), n++) {
        if (I32(w, 0x28) & 2) continue;
        const int k = CtlType(w); char id[5]; Tag(I32(w, 0x5c), id); const Ctl c = Rect(w, k); lines++;
        if (k != C_TEXT) Log("  %*s%s %s [%d %d %d %d] drapeaux %x%s%s", depth * 2, "", nm[k], id, c.l, c.t, c.r, c.b, I32(w, 0x28), k == C_BUTTON && PTR(w, 0x44) ? " : " : "", k == C_BUTTON && PTR(w, 0x44) ? (char *)PTR(w, 0x44) : "");
        if (depth < 2) DumpUi(PTR(w, 0x60), depth + 1);
    }
}

static void SetPointer(BYTE *in, int x, int y) {
    I32(in, 0x48) = x; I32(in, 0x4c) = y;
    if (in[0x178]) { POINT p = { x, y }; if (ClientToScreen(*(HWND *)(in + 4), &p)) SetCursorPos(p.x, p.y); }   // mode ou le jeu relit le curseur de Windows
}
static void Click(int n) { g_clickAt = g_nFrame; g_clickN = n; }
static bool NavClick() {                    // 2 images enfonce, 2 images relache
    if (!g_clickN) return false;
    const LONG f = g_nFrame - g_clickAt; if (f >= 4 * g_clickN) { g_clickN = 0; return false; }
    return f % 4 < 2;
}

// Listes : lignes de meme hauteur, defilement en pixels.
static int Rows(const BYTE *p) { return I32(p, 0xf4) > 0 && I32(p, 0xf8) > 0 ? I32(p, 0x120) / I32(p, 0xf4) : 0; }
static bool Sep(BYTE *p, int row) { const char *t = ListCell(p, row, 0); return t && !strcmp(t, "$sep"); }
static int RowAt(const Ctl &c, int y) { const int r = (I32(c.p, 0x100) + y - c.t) / I32(c.p, 0xf8); return r >= 0 && r < Rows(c.p) ? r : -1; }
static void GoRow(BYTE *in, const Ctl &c, int row, bool click) {
    BYTE *p = c.p; const int h = I32(p, 0xf8), H = c.b - c.t, top = row * h; int s = I32(p, 0x100);
    if (top + h > s + H) s = top + h - H;
    if (top < s) s = top;
    if (s > I32(p, 0xfc)) s = I32(p, 0xfc);
    if (s < 0) s = 0;
    if (s != I32(p, 0x100)) {
        if (BYTE *bar = PTR(p, 0xa8)) { I32(bar, 0xc0) = s; BarPlace(bar); }
        I32(p, 0x100) = s; ListApply(p);
    }
    int w = c.r - c.l; if (PTR(p, 0xf0) && I32(PTR(p, 0xf0), 0) > 8 && I32(PTR(p, 0xf0), 0) < w) w = I32(PTR(p, 0xf0), 0);
    int y = c.t - s + top + h / 2; if (y <= c.t) y = c.t + 1;
    if (y >= c.b) y = c.b - 1;
    SetPointer(in, c.l + w / 2, y);
    if (click && row != I32(p, 0x128)) Click(1);
}
static void GoCtl(BYTE *in, const Ctl &c, bool click) {
    if (c.type == C_LIST && Rows(c.p) > 0) {
        int r = I32(c.p, 0x128); const int n = Rows(c.p); if (r < 0 || r >= n) for (r = 0; r < n - 1 && Sep(c.p, r); r++) {}
        GoRow(in, c, r, click); return;
    }
    if (c.type == C_SCROLL) { int x = I32(c.p, 0x1c) + I32(c.p, 0xd4) + 8; SetPointer(in, x <= c.l ? c.l + 1 : x >= c.r ? c.r - 1 : x, c.cy()); return; }
    SetPointer(in, c.cx(), c.cy());
}
static const Ctl *Under(int x, int y) {
    for (int i = g_nCtl - 1; i >= 0; i--) { const Ctl &c = g_ctl[i]; if (x > c.l && x <= c.r && y > c.t && y <= c.b) return &c; }
    return nullptr;
}
// Controle suivant dans une direction : le plus proche, en preferant l'alignement.
static const Ctl *Next(const Ctl &c, int dir) {
    const Ctl *best = nullptr; float bs = 1e9f;
    for (int pass = 0; pass < 2 && !best; pass++) for (int i = 0; i < g_nCtl; i++) {
        const Ctl &o = g_ctl[i]; if (o.p == c.p) continue;
        const bool v = dir <= NAV_DOWN; const int s = dir == NAV_DOWN || dir == NAV_RIGHT ? 1 : -1;
        // a : bord dans la direction ; b : etendue perpendiculaire
        const int ca = s > 0 ? (v ? c.b : c.r) : -(v ? c.t : c.l), oa = s > 0 ? (v ? o.t : o.l) : -(v ? o.b : o.r);
        const int cm = s * (v ? c.cy() : c.cx()), om = s * (v ? o.cy() : o.cx());
        int half = v ? (c.b - c.t < o.b - o.t ? c.b - c.t : o.b - o.t) : (c.r - c.l < o.r - o.l ? c.r - c.l : o.r - o.l); half /= 2;
        if (om <= cm + 2 || (!pass && oa < ca - half)) continue;
        const int c0 = v ? c.l : c.t, c1 = v ? c.r : c.b, o0 = v ? o.l : o.t, o1 = v ? o.r : o.b;
        const int gap = o0 > c1 ? o0 - c1 : c0 > o1 ? c0 - o1 : 0; const int along = oa > ca ? oa - ca : 0;
        const float sc = along + gap * 3.f + fabsf((o0 + o1 - c0 - c1) / 2.f) * .3f; if (sc < bs) { bs = sc; best = &o; }
    }
    return best;
}
// Page des difficultes : le jeu garde la fenetre Select Mission, cache sa liste et montre quatre boutons.
static const Ctl *DiffNormal() {
    const Ctl *n = nullptr; bool e = false; for (int i = 0; i < g_nCtl; i++) { const int id = I32(g_ctl[i].p, 0x5c); if (id == 0x4e4f524d /* NORM */) n = &g_ctl[i]; else if (id == 0x45415359 /* EASY */) e = true; else if (g_ctl[i].type == C_LIST) return nullptr; }
    return e ? n : nullptr;
}
// Briefing et equipement avant une mission : leur bouton CONTINUE, s'il n'y en a qu'un (pas pendant le passage de l'un a l'autre).
static const Ctl *Continue() {
    const Ctl *k = nullptr; if (!g_mainMenu) return nullptr;
    for (int i = 0; i < g_nCtl; i++) if (g_ctl[i].type == C_BUTTON && I32(g_ctl[i].p, 0x5c) == 0x43425554 /* CBUT */) { if (k) return nullptr; k = &g_ctl[i]; }
    return k;
}
static const Ctl *Default() {
    if (const Ctl *d = DiffNormal()) return d;
    for (int i = 0; i < g_nCtl; i++) if (g_ctl[i].type == C_LIST && Rows(g_ctl[i].p) > 0) return &g_ctl[i];
    for (int i = 0; i < g_nCtl; i++) if (g_ctl[i].type == C_BUTTON && I32(g_ctl[i].p, 0x5c) == 0x42544f4b /* BTOK */) return &g_ctl[i];
    const Ctl *b = nullptr; for (int i = 0; i < g_nCtl; i++) { const Ctl &c = g_ctl[i]; if (!b || c.t < b->t - 4 || (c.t <= b->t + 4 && c.l < b->l)) b = &c; }
    return b;
}
// Select Mission : choisit la mission sous le pointeur, puis va sur START ; launch : clique aussi.
static bool NavMission(BYTE *in, bool launch) {
    const Ctl *l = nullptr; for (int i = 0; i < g_nCtl && !l; i++) if (g_ctl[i].type == C_LIST && Rows(g_ctl[i].p) > 0) l = &g_ctl[i];
    if (!l) return false;
    const int x = I32(in, 0x48), y = I32(in, 0x4c), sel = I32(l->p, 0x128); const Ctl *u = Under(x, y);
    int r = u && u->p == l->p ? RowAt(*l, y) : sel; if (r < 0 || r >= Rows(l->p) || Sep(l->p, r)) return false;
    if (r != sel) GoRow(in, *l, r, true);
    g_go = launch ? 2 : 1; g_goRow = r; g_goAt = g_nFrame; return true;
}
static void NavGo(BYTE *in) {                // suite, une fois le clic sur la ligne pris en compte
    if (!g_go || g_clickN) return;
    if (g_nFrame - g_goAt > 60) { g_go = 0; Log("mission : ligne ou START indisponible"); return; }
    const Ctl *s = nullptr; bool ok = false;
    for (int i = 0; i < g_nCtl; i++) { if (I32(g_ctl[i].p, 0x5c) == 0x53545254 /* STRT */) s = &g_ctl[i]; if (g_ctl[i].type == C_LIST && I32(g_ctl[i].p, 0x128) == g_goRow) ok = true; }
    if (!s || !ok) return;                  // jamais une autre mission que celle visee
    const bool click = g_go == 2; g_go = 0; GoCtl(in, *s, false); if (click) { Click(1); Log("mission lancee avec Start"); }
}
static void NavMove(BYTE *mgr, BYTE *in, int cmd) {
    const bool rep = cmd & NAV_REPEAT; cmd &= 15; const int x = I32(in, 0x48), y = I32(in, 0x4c);
    BYTE *cap = PTR(mgr, 0x19c);
    if (cap && CtlType(cap) == C_COMBO && cap[0xf8]) {      // liste deroulante ouverte
        const int n = (I32(cap, 0xf0) - I32(cap, 0xec)) / 0x2c, H = I32(cap, 0xd8); if (n < 1 || H < n) return;
        const int top = I32(cap, 0x20) + U16(cap, 0x1a) + I32(cap, 0xe4), h = H / n; int i = y >= top && y < top + H ? (y - top) / h : -1;
        if (cmd == NAV_OK) { Click(1); return; }
        if (cmd > NAV_DOWN) return;
        i = i < 0 ? 0 : i + (cmd == NAV_DOWN ? 1 : -1); if (i < 0 || i >= n) return;
        SetPointer(in, I32(cap, 0x1c) + U16(cap, 0x18) / 2, top + i * h + h / 2); return;
    }
    if (cmd == NAV_START) {
        const Ctl *d = DiffNormal(); if (g_newg && !d) { NavMission(in, true); return; }
        if (!d) { if (const Ctl *k = Continue()) { GoCtl(in, *k, false); Click(1); Log("ecran suivant avec Start"); } return; }
        const Ctl *u = Under(x, y); if (u && u->type == C_BUTTON && I32(u->p, 0x5c) != 0x4241434b /* BACK */) Click(1); else GoCtl(in, *d, false);      // difficulte : valide, jamais retour
        return;
    }
    const Ctl *c = Under(x, y);
    if (!c) { if (cmd == NAV_OK) Click(1); else if ((c = Default())) GoCtl(in, *c, false); return; }
    if (c->type == C_EDIT && cmd == NAV_OK) { KbOpen(); return; }
    if (c->type == C_LIST && Rows(c->p) > 0) {
        const int n = Rows(c->p), sel = I32(c->p, 0x128); int r = sel >= 0 && sel < n ? sel : -1;
        if (cmd == NAV_OK) {
            const int at = RowAt(*c, y); if (at < 0) return;
            if (g_newg) { NavMission(in, false); return; }                                          // missions : choisit et va sur START
            if (at != sel || (I32(c->p, 0x148) & 0x40)) { Click(1); return; }                       // touches du clavier : le clic lance la saisie
            Click(2); return;                                                                      // sauvegardes : double-clic
        }
        if (cmd <= NAV_DOWN) {
            if (r < 0) { GoCtl(in, *c, true); return; }
            const int d = cmd == NAV_DOWN ? 1 : -1; for (r += d; r >= 0 && r < n && Sep(c->p, r); r += d) {}
            if (r >= 0 && r < n) { GoRow(in, *c, r, true); return; }
            if (rep) return;                // touche tenue : on s'arrete au bout de la liste
        }
    } else if (cmd == NAV_OK) { Click(1); return; }
    if (c->type == C_SCROLL && cmd >= NAV_LEFT) {
        BYTE *p = c->p; const int lo = I32(p, 0xb8), hi = I32(p, 0xbc); int st = (hi - lo) / 20; if (st < 1) st = 1;
        int v = I32(p, 0xc0) + (cmd == NAV_RIGHT ? st : -st); v = v < lo ? lo : v > hi ? hi : v;
        if (v != I32(p, 0xc0)) { I32(p, 0xc0) = v; BarPlace(p); BarNotify(p); GoCtl(in, *c, false); }
        return;
    }
    if (const Ctl *o = Next(*c, cmd)) GoCtl(in, *o, o->type == C_LIST);
}
// Champ de saisie (nom de profil ou de sauvegarde) : le texte est un simple tampon du controle.
static void EditSet(BYTE *p, const char *t) { SetText(p, t); }
// Chaine du jeu : pointeur, ou texte range sur place s'il est court.
static const char *Str(BYTE *p, int o) { const char *t = (const char *)PTR(p, o); return t && *t ? t : (const char *)p + o + 4; }
// Nom propose pour une sauvegarde : le titre de la mission, numerote s'il est deja pris (le jeu affiche deja date et heure).
static void SaveName(char *out, size_t n) {
    char t[40] = "Save"; BYTE *g = *(BYTE *volatile *)0x851cdc;
    static const BYTE s1[16] = { 0x8b,0x86,0x70,0x01,0,0,0x85,0xc0,0x75,0x06,0x8d,0x86,0x74,0x01,0,0 }, s2[6] = { 0x81,0xc6,0x70,0x05,0,0 }, s3[6] = { 0x6b,0xc9,0x5c,0x03,0x4e,0x0c };
    if (g && Same(0x558152, s1, 16) && Same(0x55f9ad, s2, 6) && Same(0x55f9d2, s3, 6)) {
        const char *lv = Str(g, 0x170); for (const char *q = lv; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') lv = q + 1;
        const int c = I32(g, 0x578); BYTE *e = PTR(g, 0x57c); if (*lv) snprintf(t, sizeof t, "%.32s", lv);
        for (int i = 0; e && i < c && i < 64; i++, e += 0x5c) if (!_stricmp(Str(e, 0), lv) && *Str(e, 0x28)) { snprintf(t, sizeof t, "%.32s", Str(e, 0x28)); break; }
        Log("mission en cours : %s -> %s", lv, t);
    }
    for (char *q = t; *q; q++) if (strchr("\\/:*?\"<>|", *q)) *q = '-';      // c'est aussi un nom de fichier
    BYTE *list = nullptr; for (BYTE *w = PTR(*(BYTE **)0x8504d0, 0x50); w; w = PTR(w, 4)) if (I32(w, 0x5c) == 0x4c4f4144 /* LOAD */) for (BYTE *c = PTR(w, 0x60); c; c = PTR(c, 4)) if (CtlType(c) == C_LIST) list = c;
    for (int k = 1; k < 1000; k++) {
        if (k == 1) snprintf(out, n, "%s", t); else snprintf(out, n, "%s %d", t, k);
        bool used = false; for (int r = 0; list && r < Rows(list) && !used; r++) { const char *x = ListCell(list, r, 0); used = x && *x && (!_stricmp(x + 1, out) || !_stricmp(x, out)); }
        if (!used) return;
    }
}
static void EditFrame(BYTE *in, bool fresh, bool pad) {     // fresh : la fenetre vient de s'ouvrir
    BYTE *p = nullptr; for (int i = 0; i < g_nCtl && !p; i++) if (g_ctl[i].type == C_EDIT) p = g_ctl[i].p;
    g_editWin = p && pad; g_dateH = g_hintH = 0; if (!p) { g_kbOpen = false; return; }
    const bool save = *(DWORD *)0x842cf8 == 0x53415645 /* SAVE */; const char *t = (char *)PTR(p, 0x44); if (!t) { EditSet(p, ""); t = (char *)PTR(p, 0x44); if (!t) return; }
    if (pad) for (int i = 0; i < g_nCtl; i++) if (I32(g_ctl[i].p, 0x5c) == 0x42544f4b) { const Ctl &k = g_ctl[i]; const int h = k.b - k.t; g_hintX = Rect(p, C_EDIT).cx(); g_hintY = k.b + h * 5 / 8; g_hintH = h * 5 / 8; }
    if (save && pad) {      // place libre entre le nom et les boutons
        const Ctl e = Rect(p, C_EDIT); int top = 0; for (int i = 0; i < g_nCtl; i++) if (I32(g_ctl[i].p, 0x5c) == 0x42544f4b) top = g_ctl[i].t;
        if (top - e.b > 10) { g_dateX = e.cx(); g_dateY = (e.b + top) / 2; g_dateH = (top - e.b) * 7 / 10; }
    }
    if (fresh && pad) {
        strcpy(g_kbTitle, save ? "Save name" : "Profile name");
        if (!save) KbOpen();
        else if (!*t) { char b[48]; SaveName(b, sizeof b); EditSet(p, b); Log("nom de sauvegarde propose : %s", b); }
    }
    if (const int k = InterlockedExchange(&g_kbCmd, 0)) {
        char b[72]; strncpy(b, (char *)PTR(p, 0x44), 71); b[71] = 0; int n = (int)strlen(b), max = I32(p, 0xa4); if (max < 1 || max > 40) max = 40;
        if (k == KB_BACK) { if (n) { b[n - 1] = 0; EditSet(p, b); } }
        else if (k == KB_DONE) { for (int i = 0; n && i < g_nCtl; i++) if (I32(g_ctl[i].p, 0x5c) == 0x42544f4b) { g_kbOpen = false; GoCtl(in, g_ctl[i], false); Click(1); break; } }
        else if (n < max && (k != ' ' || n)) { b[n] = (char)k; b[n + 1] = 0; EditSet(p, b); }      // pas d'espace au debut
    }
    t = (char *)PTR(p, 0x44); if (strncmp(t, g_kbText, 71)) { strncpy(g_kbText, t, 71); InterlockedIncrement(&g_kbRev); }
}
static bool NavReady() {
    static int st; if (st) return st > 0;
    static const struct { DWORD at; BYTE sig[16]; } s[] = {
        { 0x464ff0, { 0x51,0x56,0x8b,0xf1,0x8b,0x86,0xbc,0,0,0,0xdb,0x86,0xc0,0,0,0 } }, { 0x465100, { 0x83,0xec,0x14,0x56,0x8b,0xf1,0x83,0xbe,0xe4,0,0,0,0,0x74,0x28,0x8b } },
        { 0x45ee40, { 0x83,0xec,0x10,0x53,0x56,0x8b,0xf1,0x8b,0x9e,0xf4,0,0,0,0x33,0xc9,0x3b } }, { 0x45f060, { 0x8b,0x54,0x24,0x08,0x85,0xd2,0x7c,0x4b,0x8b,0x81,0xf4,0,0,0,0x3b,0xd0 } },
        { 0x46cf00, { 0x83,0xec,0x34,0x53,0x56,0x8b,0xf1,0x33,0xdb,0xf6,0x86,0xdc,0,0,0,0x02 } }, { 0x410a50, { 0x0f,0x57,0xc0,0x83,0xec,0x0c,0x55,0x56,0x8b,0xf1,0x33,0xed,0x39,0x6e,0x28,0xf3 } },
        { 0x46de90, { 0x53,0x8b,0x5c,0x24,0x08,0x85,0xdb,0x56,0x8b,0xf1,0x75,0x0e,0x8b,0x76,0x44,0x85 } } };
    static const BYTE dlg[12] = { 0xa3,0xf8,0x2c,0x84,0x00,0x88,0x1d,0xf0,0x2c,0x84,0x00,0xe8 };
    static const DWORD vt[][2] = { { 0x7fc718, 0x453bd0 }, { 0x7fcbd0, 0x460850 }, { 0x7fcda8, 0x464d50 }, { 0x7fc7d8, 0x4559b0 }, { 0x7fc938, 0x459d10 }, { 0x7fca68, 0x45c430 }, { 0x7fc9f0, 0x45aa50 }, { 0x80a658, 0x596ab0 } };
    bool ok = Same(0x5940bd, dlg, 12); for (auto &e : s) ok = ok && Same(e.at, e.sig, 16);
    for (auto &v : vt) ok = ok && Same(v[0], &v[1], 4);
    st = ok ? 1 : -1; Log(ok ? "fenetres du jeu : code reconnu" : "fenetres du jeu : version non reconnue, souris au stick droit"); return ok;
}
static void NavOff() {
    g_uiKind = 0; g_clickN = 0; g_newg = g_nextPage = false; g_go = 0; g_invWin = false;
#ifndef FAKE_PAD
    g_editWin = g_kbOpen = false; g_dateH = g_hintH = 0;
#endif
}
static void Nav() {
    static LONG frame; if (g_nFrame == frame) return;
    frame = g_nFrame; const int cmd = InterlockedExchange(&g_navCmd, 0);
    static DWORD sig, done; static int stable; static struct { DWORD sig; int x, y; } mem[8]; static int nm;
    InvRead(); CarRead(); ZoomFrame(); ChFrame(InMenu(GetTickCount())); g_credits = false;
    {   char n[48]; const DWORD g = Rd(0x851cdc); bool mm = false; if (g && NavReady()) { RdStr(g + 0x170, n, sizeof n); const char *b = n; for (const char *q = n; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') b = q + 1; mm = !_stricmp(b, "gamemenu"); }
        g_mainMenu = mm; if (!InMenu(GetTickCount())) g_credits = mm; }     // niveau "gamemenu" sans curseur : generique (ou chargement)
    static bool cr; if (cr != g_credits) { cr = g_credits; Log(cr ? "menu principal sans curseur (credits) : A et B ferment" : "fin des credits"); }
    BYTE *mgr, *in;
    if (!InMenu(GetTickCount()) || !NavReady() || !(mgr = *(BYTE *volatile *)0x8504d0) || !(in = PTR(mgr, 0x7c))) { NavOff(); sig = done = 0; return; }
    const BYTE *ov = *(BYTE *volatile *)0x851f94;           // menu principal : sa liste de gauche repond deja aux fleches
    const bool list = ov && *(const DWORD *)ov == 0x80a658 && ov[0x51];
    g_nCtl = 0; g_uiSig = 0; BYTE *modal = PTR(mgr, 0x184);
    if (!list) {
        if (modal && !Hidden(modal)) { Collect(PTR(modal, 0x60), in, 0); g_uiSig = (DWORD)modal; }
        else for (BYTE *w = PTR(mgr, 0x50); w; w = PTR(w, 4)) if (!Hidden(w)) { int n = g_nCtl; Collect(PTR(w, 0x60), in, 0); if (g_nCtl > n) g_uiSig = g_uiSig * 31 + (DWORD)w; }
    }
    if (!g_nCtl) { NavOff(); sig = done = 0; return; }
    if (DiffNormal()) g_uiSig ^= 0x4e4f524d;                // compte comme une autre fenetre : le pointeur va sur NORMAL
    if (g_uiSig != sig) { sig = g_uiSig; stable = 0; g_clickN = 0; g_go = 0; } else stable++;
    if (stable == 3) { static DWORD seen[64]; static int ns; bool old = false; DWORD key = 0; for (int i = 0; i < g_nCtl; i++) key = key * 31 + I32(g_ctl[i].p, 0x5c); for (DWORD s : seen) old |= s == key;
        if (!old && ns < 64) { seen[ns++] = key; Log("fenetre du jeu %08lx : %d controles utilisables", sig, g_nCtl); for (BYTE *w = PTR(mgr, 0x50); w; w = PTR(w, 4)) if (!Hidden(w) && (w == modal || !modal || Hidden(modal))) { char id[5]; Tag(I32(w, 0x5c), id); Log(" %s", id); DumpUi(PTR(w, 0x60), 1); } } }
    // Nouvelle fenetre ouverte a la manette : pointeur sur le dernier choix, sinon sur le choix par defaut.
    const bool pad = g_padAt && (LONG)(g_padAt - g_mouseAt) > 0, fresh = stable >= 3 && done != sig;
    if (fresh) {
        done = sig;
        if (g_navPad && pad) {
            const Ctl *c = nullptr; for (auto &m : mem) if (m.sig == sig && (c = Under(m.x, m.y))) break;
            if (c || (c = Default())) GoCtl(in, *c, false);
        }
    }
    EditFrame(in, fresh, pad);
    bool list1 = false, strt = false, inv = false; for (int i = 0; i < g_nCtl; i++) list1 |= g_ctl[i].type == C_LIST;
    for (BYTE *w = PTR(mgr, 0x50); w; w = PTR(w, 4)) if (!Hidden(w) && I32(w, 0x5c) == 0x4e455747 /* NEWG */ && (!modal || Hidden(modal) || modal == w)) strt = true;
    if (pad && (!modal || Hidden(modal))) for (BYTE *w = PTR(mgr, 0x50); w; w = PTR(w, 4)) inv |= !Hidden(w) && I32(w, 0x5c) == 0x50494e56 /* PINV */;
    g_invWin = inv; g_newg = list1 && strt; if (!g_newg) g_go = 0;
    g_nextPage = DiffNormal() || Continue();
    NavGo(in);
    if (cmd && !g_clickN && !g_kbOpen) {
        NavMove(mgr, in, cmd); int i = 0; while (i < 8 && mem[i].sig != sig) i++;
        if (i == 8) i = nm++ & 7;
        mem[i].sig = sig; mem[i].x = I32(in, 0x48); mem[i].y = I32(in, 0x4c);
    }
    const Ctl *c = Under(I32(in, 0x48), I32(in, 0x4c)); BYTE *cap = PTR(mgr, 0x19c);
    g_uiKind = !c || (cap && CtlType(cap) == C_COMBO) ? 1 : c->type == C_LIST ? 2 : c->type == C_SCROLL ? 3 : c->type == C_EDIT ? 4 : 1;
}
