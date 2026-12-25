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
    { "Long press", "HoldTime", &g_holdMs, 150, 1000, 10, 300, 3, "How long to hold B, X or Back for their second action.", "" } };
#define N_OPT ((int)(sizeof g_opt / sizeof g_opt[0]))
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

struct Panel { IDirect3DDevice9 *dev = nullptr; IDirect3DTexture9 *tex = nullptr, *dot = nullptr, *hint = nullptr; int W = 0, H = 0, dotS = 0, hw = 0, hh = 0; LONG rev = -1; DWORD *px = nullptr; };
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
static float Resp(float x) { if (x <= g_dead) return 0; float n = (x - g_dead) / (1 - g_dead); return powf(n > 1 ? 1 : n, g_curve); }
// Positions dans un ecran de 1080 lignes.
enum { P_W = 1180, P_H = 700, G_X = 740, G_Y = 128, G_S = 300, B_X = 740, B_Y = 500, B_W = 380, B_H = 26 };

static LARGE_INTEGER Tick() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t; }
static void PanelBuild(float s) {
    const int W = g_p.W, H = g_p.H; DWORD *im = g_p.px; memset(im, 0, W * H * 4); const int row = g_cfgRow;
    auto B = [&](float x, float y, float w, float h, float r, float g, float b, float a) { Box(im, W, H, x * s, y * s, w * s, h * s, r, g, b, a); };
    auto T = [&](const char *t, float x, float y, int px, float r, float g, float b, int al) { int p = (int)(px * s + .5f); Text(im, W, t, x * s, y * s, p < 10 ? 10 : p, r, g, b, al, H); };
    const LARGE_INTEGER t0 = Tick();
    B(0, 0, P_W, P_H, 150, 146, 120, .75f);
    for (int y = (int)(2 * s); y < H - (int)(2 * s); y++) for (int x = (int)(2 * s); x < W - (int)(2 * s); x++) im[y * W + x] = 0xF41A1E1A;
    T("Controller", 40, 48, 34, 240, 234, 212, -1); B(40, 80, P_W - 80, 2, 150, 146, 120, .8f);
    for (int i = 0; i < N_OPT; i++) {
        const float y = 100 + i * 50; const bool on = i == row; char v[32]; OptText(g_opt[i], v, sizeof v);
        if (on) B(30, y, 650, 42, 214, 204, 170, .96f);
        T(g_opt[i].name, 46, y + 21, 23, on ? 24 : 232, on ? 24 : 226, on ? 20 : 204, -1);
        char l[48]; snprintf(l, sizeof l, on ? "<  %s  >" : "%s", v); T(l, 580, y + 21, 23, on ? 24 : 232, on ? 24 : 226, on ? 20 : 204, 0);
    }
    // courbe du stick droit
    T("Right stick response", G_X, G_Y - 18, 19, 200, 194, 172, -1);
    B(G_X, G_Y, G_S, G_S, 0, 0, 0, .55f); B(G_X + G_S * g_dead, G_Y, 2, G_S, 150, 146, 120, .7f);
    { const int gx = (int)(G_X * s), gy = (int)(G_Y * s), gs = (int)(G_S * s); int last = gy + gs - 1; const int th = s < 1 ? 1 : (int)(2 * s);
      for (int x = 0; x < gs; x++) { int y = gy + gs - 1 - (int)(Resp((float)x / (gs - 1)) * (gs - 1)); int a = y < last ? y : last, b = y < last ? last : y;
          for (int Y = a - th; Y <= b; Y++) for (int k = 0; k <= th; k++) if (Y >= gy && gx + x + k < gx + gs) im[Y * W + gx + x + k] = 0xFFE0B060; last = y; } }
    // stick gauche : rien / marche / course
    T("Left stick", B_X, B_Y - 18, 19, 200, 194, 172, -1);
    const float run = g_runAt > 1 ? 1 : g_runAt < g_deadL ? g_deadL : g_runAt;
    B(B_X, B_Y, B_W * g_deadL, B_H, 0, 0, 0, .6f); B(B_X + B_W * g_deadL, B_Y, B_W * (run - g_deadL), B_H, 96, 110, 84, 1); B(B_X + B_W * run, B_Y, B_W * (1 - run), B_H, 176, 120, 60, 1);
    if (run - g_deadL > .15f) T("Walk", B_X + B_W * (run + g_deadL) / 2, B_Y + B_H + 16, 17, 200, 194, 172, 0);
    if (1 - run > .1f) T("Run", B_X + B_W * (run + 1) / 2, B_Y + B_H + 16, 17, 200, 194, 172, 0);
    T(g_opt[row].h1, 46, 582, 20, 232, 226, 204, -1); T(g_opt[row].h2, 46, 608, 20, 232, 226, 204, -1);
    B(40, 636, P_W - 80, 2, 150, 146, 120, .5f);
    T("D-pad: select, change     LB / RB: faster     X: default     B: save and close", P_W / 2.f, 668, 20, 200, 194, 172, 0);
    static int n; if (n++ < 3) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); Log("menu Controller dessine en %.1f ms", (Tick().QuadPart - t0.QuadPart) * 1000.0 / f.QuadPart); }
}
static void MenuDraw(IDirect3DDevice9 *d, bool hint) {
    D3DSURFACE_DESC ds; { IDirect3DSurface9 *bb = nullptr; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return; bb->GetDesc(&ds); bb->Release(); }
    float s = ds.Height / 1080.f; if (P_W * s > ds.Width * .96f) s = ds.Width * .96f / P_W;
    const int W = (int)(P_W * s), H = (int)(P_H * s); if (W < 200) return;
    if (g_p.dev != d || g_p.W != W || g_p.H != H) {
        for (IDirect3DTexture9 **t : { &g_p.tex, &g_p.dot, &g_p.hint }) { if (*t && g_p.dev == d) (*t)->Release(); *t = nullptr; }
        free(g_p.px); g_p.px = (DWORD *)malloc(W * H * 4); g_p.dev = d; g_p.W = W; g_p.H = H; g_p.rev = -1; if (!g_p.px) { g_p.W = 0; return; }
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
        if (g_p.dot) { o.Quad(g_p.dot, x + (G_X + G_S * r) * s - h, y + (G_Y + G_S * (1 - Resp(r))) * s - h, h * 2, h * 2); o.Quad(g_p.dot, x + (B_X + B_W * l) * s - h, y + (B_Y + B_H / 2) * s - h, h * 2, h * 2); }
    } else if (hint && g_p.hint) o.Quad(g_p.hint, ds.Width - g_p.hw - 20 * s, ds.Height - g_p.hh - 20 * s, (float)g_p.hw, (float)g_p.hh);
}
