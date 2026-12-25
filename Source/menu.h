// Menu Controller, dessine par la DLL  : ligne CONTROLLER du menu Controls (clic du stick droit en secours).
// Les changements s'appliquent tout de suite et sont ecrits dans dtspad.ini a la fermeture.
struct Opt { const char *name, *key; float *v, lo, hi, step, def; int kind; const char *h1, *h2; };   // kind : 0 decimal, 1 entier, 2 oui/non, 3 ms
static Opt g_opt[] = {
    { "Left stick dead zone", "DeadZoneLeft", &g_deadL, 0, .6f, .01f, .20f, 0, "Below this tilt, the left stick does nothing.", "Raise it if the character moves by itself." },
    { "Run threshold", "RunAt", &g_runAt, .25f, 1.05f, .01f, .75f, 0, "Tilt from which the character runs instead of walking.", "Above 1, he always walks." },
    { "Right stick dead zone", "DeadZoneRight", &g_dead, 0, .6f, .01f, .20f, 0, "Below this tilt, the right stick does nothing.", "Raise it if the camera drifts by itself." },
    { "Right stick curve", "CameraCurve", &g_curve, 1, 4, .1f, 1.6f, 0, "1 = even response. Higher = finer aim near the center,", "same speed at full tilt." },
    { "Camera sensitivity X", "CameraSpeed", &g_camSpeed, 50, 3000, 10, 350, 1, "Horizontal camera speed.", "" },
    { "Camera sensitivity Y", "CameraSpeedY", &g_camSpeedY, 50, 3000, 10, 350, 1, "Vertical camera speed.", "" },
    { "Invert Y axis", "InvertY", &g_invertY, 0, 1, 1, 0, 2, "Push the stick up to look down. Menus are not affected.", "" },
    { "Menu cursor speed", "CursorSpeed", &g_cursorSpeed, 100, 3000, 10, 700, 1, "Speed of the cursor on the right stick, in menus.", "" },
    { "Long press", "HoldTime", &g_holdMs, 150, 1000, 10, 300, 3, "How long to hold B, X or Back for their second action.", "" },
    // page "Gameplay assists"
    { "Sniper zoom levels", "ScopeZoom", &g_scopeZoom, 0, 1, 1, 0, 2, "Yes: x3, x4.5 and x9, with D-pad up / down. The scope opens at x3.", "No: x9 only, as in the original game." },
    { "Hold LT to use the scope", "ScopeHold", &g_scopeHold, 0, 1, 1, 0, 2, "Yes: releasing LT leaves the scope.", "No: press LT to enter or leave the scope, as in the original game." } };
#define N_OPT ((int)(sizeof g_opt / sizeof g_opt[0]))
enum { N_MAIN = 9 };                           // le reste est dans la page "Gameplay assists"
static volatile int g_cfgPage;                 // 0 : Controller, 1 : Gameplay assists, 2 : Cheats
static int CfgRows() { return g_cfgPage ? N_OPT - N_MAIN : N_MAIN + 2; }      // page 0 : deux lignes de plus pour ouvrir les autres
static int CfgOpt(int row) { return g_cfgPage ? N_MAIN + row : row < N_MAIN ? row : -1; }
static volatile bool g_cfgOpen; static volatile int g_cfgRow; static volatile LONG g_cfgRev;
static volatile float g_liveL, g_liveR;        // inclinaison des sticks, 0..1

static void OptText(const Opt &o, char *b, size_t n) {
    if (o.kind == 2) snprintf(b, n, "%s", *o.v ? "Yes" : "No");
    else snprintf(b, n, o.kind == 0 ? "%.2f" : o.kind == 3 ? "%.0f ms" : "%.0f", *o.v);
}
static void OptStep(int i, int n) {
    Opt &o = g_opt[i]; float v = o.kind == 2 ? (float)!*o.v : roundf((*o.v + n * o.step) / o.step) * o.step;
    *o.v = v < o.lo ? o.lo : v > o.hi ? o.hi : v; InterlockedIncrement(&g_cfgRev);
}
static void OptSave() {
    char p[MAX_PATH + 16], b[32]; snprintf(p, sizeof p, "%s\\dtspad.ini", g_dir); BOOL ok = TRUE;
    for (auto &o : g_opt) { snprintf(b, sizeof b, "%g", *o.v); ok &= WritePrivateProfileStringA("dtspad", o.key, b, p); }
    Log("reglages enregistres : %s", ok ? "ok" : "ECHEC");
}

#define C(q) (q).r, (q).g, (q).b
struct Panel { IDirect3DDevice9 *dev = nullptr; IDirect3DTexture9 *tex = nullptr, *dot = nullptr, *hint = nullptr; int W = 0, H = 0, dotS = 0, hw = 0, hh = 0; LONG rev = -1; DWORD *px = nullptr, *bg = nullptr; };
static Panel g_p;
static void Box(DWORD *im, int W, int H, float x, float y, float w, float h, float r, float g, float b, float a) {
    int x0 = (int)(x + .5f), y0 = (int)(y + .5f), x1 = (int)(x + w + .5f), y1 = (int)(y + h + .5f);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    if (x0 >= x1) return;
    const DWORD solid = 0xFF000000 | (DWORD)r << 16 | (DWORD)g << 8 | (DWORD)b;
    for (int Y = y0; Y < y1; Y++) {
        DWORD *p = im + Y * W, under = p[x0], over = a >= 1 ? solid : Mix(under, r, g, b, a);   // les fonds sont unis : un calcul par couleur
        for (int X = x0; X < x1; X++) { if (p[X] != under) { under = p[X]; over = a >= 1 ? solid : Mix(under, r, g, b, a); } p[X] = over; }
    }
}
static IDirect3DTexture9 *Upload(IDirect3DDevice9 *d, IDirect3DTexture9 *t, const DWORD *px, int W, int H) {
    if (!t && FAILED(d->CreateTexture(W, H, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &t, nullptr))) return nullptr;
    D3DLOCKED_RECT lr; if (SUCCEEDED(t->LockRect(0, &lr, nullptr, 0))) { for (int y = 0; y < H; y++) memcpy((BYTE *)lr.pBits + y * lr.Pitch, px + y * W, W * 4); t->UnlockRect(0); }
    return t;
}
// Fond d'un panneau, calcule une fois par taille puis recopie.
static void Back(Panel &p, float s) {
    const int W = p.W, H = p.H; if (p.bg) { memcpy(p.px, p.bg, W * H * 4); return; }
    memset(p.px, 0, W * H * 4);
    if (!TH.paper) { Box(p.px, W, H, 0, 0, (float)W, (float)H, 150, 146, 120, .75f); const int m = (int)(2 * s); for (int y = m; y < H - m; y++) for (int x = m; x < W - m; x++) p.px[y * W + x] = 0xF41A1E1A; }
    else {      // cuir arrondi, couture, feuille de papier
        const float R = 26 * s, bd = 17 * s, st = 8 * s;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            const float hx = W / 2.f, hy = H / 2.f, qx = fabsf(x + .5f - hx) - hx + R, qy = fabsf(y + .5f - hy) - hy + R, ax = qx > 0 ? qx : 0, ay = qy > 0 ? qy : 0;
            const float d = R - sqrtf(ax * ax + ay * ay) - (qx > qy ? (qx < 0 ? qx : 0) : (qy < 0 ? qy : 0)), al = Clamp01(d + .5f); if (al <= 0) continue;     // d : distance au bord
            const float v = Paper(x, y, H), l = v * (d < 3 * s ? .62f : d > bd - 3 * s ? .55f : 1); DWORD c = Mix(0, 90 * l, 45 * l, 28 * l, al);
            const float run = qx > qy ? (float)y : (float)x; if (fabsf(d - st) < 1.1f * s && fmodf(run, 13 * s) < 8 * s) c = Mix(c, 196, 152, 84, .8f);
            const float in = d - bd, k = Clamp01(in + .5f); if (k > 0) { const float e = in < 14 * s ? .80f + .20f * in / (14 * s) : 1; c = Mix(c, TH.back.r * v * e, TH.back.g * v * e, TH.back.b * v * e, k); }
            p.px[y * W + x] = c;
        }
    }
    if ((p.bg = (DWORD *)malloc(W * H * 4))) memcpy(p.bg, p.px, W * H * 4);
}
static float Resp(float x) { if (x <= g_dead) return 0; float n = (x - g_dead) / (1 - g_dead); return powf(n > 1 ? 1 : n, g_curve); }
// Positions dans un ecran de 1080 lignes.
enum { P_W = 1180, P_H = 700, G_X = 740, G_Y = 128, G_S = 300, B_X = 740, B_Y = 500, B_W = 380, B_H = 26 };

static LARGE_INTEGER Tick() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t; }
static void PanelBuild(float s) {
    const int W = g_p.W, H = g_p.H; DWORD *im = g_p.px; const int row = g_cfgRow;
    auto B = [&](float x, float y, float w, float h, float r, float g, float b, float a) { Box(im, W, H, x * s, y * s, w * s, h * s, r, g, b, a); };
    auto T = [&](const char *t, float x, float y, int px, float r, float g, float b, int al) { int p = (int)(px * s + .5f); Text(im, W, t, x * s, y * s, p < 10 ? 10 : p, r, g, b, al, H); };
    const LARGE_INTEGER t0 = Tick();
    Back(g_p, s);
    T(g_cfgPage == 2 ? "Cheats" : g_cfgPage ? "Gameplay assists" : "Controller", 40, 48, 34, C(TH.text), -1); B(40, 80, P_W - 80, 2, C(TH.line), .8f);
    if (g_cfgPage == 2) {
        for (int i = 0; i < N_CH; i++) {
            const bool rt = i >= N_TOG, on = i == row; const float x = rt ? 610 : 30, y = 96 + (rt ? i - N_TOG : i) * 36; const Rgb &c = on ? TH.onSel : TH.text; char l[64];
            if (on) B(x, y, 540, 34, C(TH.sel), TH.selA);
            if (i == CH_GIVE) { const LONG n = g_chGive[g_chGift]; snprintf(l, sizeof l, on ? "Give:  <  %s  >" : "Give:  %s", g_gift[g_chGift].name); if (n) { char m[12]; snprintf(m, sizeof m, "+%ld", n); T(m, x + 500, y + 17, 21, C(c), 0); } }
            else snprintf(l, sizeof l, "%s", g_ch[i].name);
            T(l, x + 16, y + 17, 21, C(c), -1); if (!rt) T(g_chOn[i] ? "Yes" : "No", x + 490, y + 17, 21, C(c), 0);
            else if (i != CH_GIVE && (g_chDo >> i & 1)) T("ready", x + 490, y + 17, 19, C(c), 0);
        }
        T("Actions happen when you go back to the game.", 626, 400, 19, C(TH.dim), -1); T("All back to No when the game restarts.", 626, 426, 19, C(TH.dim), -1);
        const bool sure = g_chSure == row; T(sure ? "Sure? Press A again." : g_ch[row].h1, 46, 586, 20, C(TH.text), -1); T(sure ? "" : g_ch[row].h2, 46, 611, 20, C(TH.text), -1);
    } else for (int i = 0; i < CfgRows(); i++) {
        const float y = 96 + i * (g_cfgPage ? 47 : 43); const bool on = i == row; const int k = CfgOpt(i); char v[32] = ""; if (k >= 0) OptText(g_opt[k], v, sizeof v);
        if (on) B(30, y, 650, g_cfgPage ? 42 : 39, C(TH.sel), TH.selA);
        T(k >= 0 ? g_opt[k].name : i == N_MAIN ? "Gameplay assists  >" : "Cheats  >", 46, y + (g_cfgPage ? 21 : 19.5f), 23, C(on ? TH.onSel : TH.text), -1);
        if (k < 0) continue;
        char l[48]; snprintf(l, sizeof l, on ? "<  %s  >" : "%s", v); T(l, 580, y + (g_cfgPage ? 21 : 19.5f), 23, C(on ? TH.onSel : TH.text), 0);
    }
    if (!g_cfgPage) {
    // courbe du stick droit
    const DWORD plot = 0xFF000000 | (DWORD)TH.plot.r << 16 | (DWORD)TH.plot.g << 8 | (DWORD)TH.plot.b;
    T("Right stick response", G_X, G_Y - 18, 19, C(TH.dim), -1);
    B(G_X, G_Y, G_S, G_S, 0, 0, 0, TH.wellA); B(G_X + G_S * g_dead, G_Y, 2, G_S, C(TH.line), .7f);
    { const int gx = (int)(G_X * s), gy = (int)(G_Y * s), gs = (int)(G_S * s); int last = gy + gs - 1; const int th = s < 1 ? 1 : (int)(2 * s);
      for (int x = 0; x < gs; x++) { int y = gy + gs - 1 - (int)(Resp((float)x / (gs - 1)) * (gs - 1)); int a = y < last ? y : last, b = y < last ? last : y;
          for (int Y = a - th; Y <= b; Y++) for (int k = 0; k <= th; k++) if (Y >= gy && gx + x + k < gx + gs) im[Y * W + gx + x + k] = plot; last = y; } }
    // stick gauche : rien / marche / course
    T("Left stick", B_X, B_Y - 18, 19, C(TH.dim), -1);
    const float run = g_runAt > 1 ? 1 : g_runAt < g_deadL ? g_deadL : g_runAt;
    B(B_X, B_Y, B_W * g_deadL, B_H, 0, 0, 0, TH.paper ? .35f : .6f); B(B_X + B_W * g_deadL, B_Y, B_W * (run - g_deadL), B_H, C(TH.walk), 1); B(B_X + B_W * run, B_Y, B_W * (1 - run), B_H, C(TH.run), 1);
    if (run - g_deadL > .15f) T("Walk", B_X + B_W * (run + g_deadL) / 2, B_Y + B_H + 16, 17, C(TH.dim), 0);
    if (1 - run > .1f) T("Run", B_X + B_W * (run + 1) / 2, B_Y + B_H + 16, 17, C(TH.dim), 0);
    }
    const int cur = g_cfgPage == 2 ? -1 : CfgOpt(row); const char *const sub1 = row == N_MAIN ? "Optional changes to the game, such as the sniper scope." : "The game's own cheats and a few more, for testing or for fun.";
    if (g_cfgPage == 1) T("In the scope, hold RB to hold your breath and aim steadily.", 46, 540, 20, C(TH.dim), -1);
    if (g_cfgPage < 2) { T(cur < 0 ? sub1 : g_opt[cur].h1, 46, 582, 20, C(TH.text), -1); T(cur < 0 ? "Press A to open." : g_opt[cur].h2, 46, 608, 20, C(TH.text), -1); }
    B(40, 636, P_W - 80, 2, C(TH.line), .5f);
    T(g_cfgPage == 2 ? "D-pad: select     A: Yes / No, or do it     LB / RB: choose the item     B: back" : g_cfgPage ? "D-pad: select, change     X: default     B: back" : "D-pad: select, change     LB / RB: faster     X: default     B: save and close", P_W / 2.f, 663, 20, C(TH.dim), 0);
    static int n; if (n++ < 3) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); Log("menu Controller dessine en %.1f ms", (Tick().QuadPart - t0.QuadPart) * 1000.0 / f.QuadPart); }
}
static void MenuDraw(IDirect3DDevice9 *d, bool hint) {
    D3DSURFACE_DESC ds; { IDirect3DSurface9 *bb = nullptr; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return; bb->GetDesc(&ds); bb->Release(); }
    float s = ds.Height / 1080.f; if (P_W * s > ds.Width * .96f) s = ds.Width * .96f / P_W;
    const int W = (int)(P_W * s), H = (int)(P_H * s); if (W < 200) return;
    if (g_p.dev != d || g_p.W != W || g_p.H != H) {
        for (IDirect3DTexture9 **t : { &g_p.tex, &g_p.dot, &g_p.hint }) { if (*t && g_p.dev == d) (*t)->Release(); *t = nullptr; }
        free(g_p.px); free(g_p.bg); g_p.bg = nullptr; g_p.px = (DWORD *)malloc(W * H * 4); g_p.dev = d; g_p.W = W; g_p.H = H; g_p.rev = -1; if (!g_p.px) { g_p.W = 0; return; }
        const int n = g_p.dotS = (int)(16 * s) + 4; DWORD *p = (DWORD *)calloc(n * n, 4);
        if (p) { for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { float dx = x + .5f - n / 2.f, dy = y + .5f - n / 2.f, r = sqrtf(dx * dx + dy * dy);
                p[y * n + x] = Mix(Mix(0, 0, 0, 0, Clamp01(n / 2.f - r)), 255, 250, 235, Clamp01(n / 2.f - 2 - r)); }
            g_p.dot = Upload(d, nullptr, p, n, n); free(p); }
        g_p.hw = (int)(340 * s); g_p.hh = (int)(40 * s); p = (DWORD *)calloc(g_p.hw * g_p.hh, 4);
        if (p) { Box(p, g_p.hw, g_p.hh, 0, 0, (float)g_p.hw, (float)g_p.hh, 26, 30, 26, .8f);
            Text(p, g_p.hw, "R-stick click: Controller", g_p.hw / 2.f, g_p.hh / 2.f, (int)(20 * s) < 10 ? 10 : (int)(20 * s), 232, 226, 204, 0, g_p.hh); g_p.hint = Upload(d, nullptr, p, g_p.hw, g_p.hh); free(p); }
    }
    if (g_cfgOpen && g_p.rev != g_cfgRev) { g_p.rev = g_cfgRev; PanelBuild(s); g_p.tex = Upload(d, g_p.tex, g_p.px, W, H); }
    Overlay o(d); if (!o.ok) return;
    if (g_cfgOpen && g_p.tex) {
        const float x = (float)(((int)ds.Width - W) / 2), y = (float)(((int)ds.Height - H) / 2), h = g_p.dotS / 2.f; o.Quad(g_p.tex, x, y, (float)W, (float)H);
        const float l = Clamp01(g_liveL), r = Clamp01(g_liveR);
        if (g_p.dot && !g_cfgPage) { o.Quad(g_p.dot, x + (G_X + G_S * r) * s - h, y + (G_Y + G_S * (1 - Resp(r))) * s - h, h * 2, h * 2); o.Quad(g_p.dot, x + (B_X + B_W * l) * s - h, y + (B_Y + B_H / 2) * s - h, h * 2, h * 2); }
        FxPanel(d, (float)ds.Width, (float)ds.Height, x, y, (float)W, (float)H, floorf(26 * s));
    } else if (hint && g_p.hint) o.Quad(g_p.hint, ds.Width - g_p.hw - 20 * s, ds.Height - g_p.hh - 20 * s, (float)g_p.hw, (float)g_p.hh);
}
#undef C
