// Clavier virtuel pour les noms (profil, sauvegarde), sur le modele de celui de DXController-Revision :
// memes rangees, memes boutons. nav.h l'ouvre et ecrit dans le champ du jeu ; ici, l'etat et le dessin.
static volatile bool g_kbOpen, g_kbLower, g_editWin; static volatile int g_kbRow = 1, g_kbCol; static volatile LONG g_kbCmd, g_kbRev;
static char g_kbText[72], g_kbTitle[32];
static const char *const g_kbRows[4] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM._#" };
enum { KB_BACK = 8, KB_DONE = 13 };         // sinon : caractere a ajouter
static void KbOpen() { g_kbRow = 1; g_kbCol = 0; g_kbLower = false; g_kbCmd = 0; InterlockedIncrement(&g_kbRev); g_kbOpen = true; Log("clavier virtuel ouvert"); }
static char KbChar(int r, int c) { char k = g_kbRows[r][c]; return g_kbLower && k >= 'A' && k <= 'Z' ? k + 32 : k; }
static void KbMove(int dx, int dy) {        // 4 rangees de 10, puis Espace et Effacer
    int r = g_kbRow, c = g_kbCol;
    if (dy) { const bool was = r == 4; r = (r + dy + 5) % 5; if (r == 4) c = c < 5 ? 0 : 1; else if (was) c = c ? 7 : 2; }
    if (dx) { const int n = r == 4 ? 2 : 10; c = (c + dx + n) % n; }
    g_kbRow = r; g_kbCol = c; InterlockedIncrement(&g_kbRev);
}
static void KbPress() { InterlockedExchange(&g_kbCmd, g_kbRow == 4 ? (g_kbCol ? KB_BACK : ' ') : KbChar(g_kbRow, g_kbCol)); }

static Panel g_k;
enum { K_W = 1010, K_H = 640, K_KW = 84, K_KH = 62, K_G = 10, K_X = 40 };
static void KbBuild(float s) {
    const int W = g_k.W, H = g_k.H; DWORD *im = g_k.px; memset(im, 0, W * H * 4);
    auto B = [&](float x, float y, float w, float h, float r, float g, float b, float a) { Box(im, W, H, x * s, y * s, w * s, h * s, r, g, b, a); };
    auto T = [&](const char *t, float x, float y, int px, float r, float g, float b, int al) { int p = (int)(px * s + .5f); Text(im, W, t, x * s, y * s, p < 10 ? 10 : p, r, g, b, al, H); };
    B(0, 0, K_W, K_H, 150, 146, 120, .75f);
    for (int y = (int)(2 * s); y < H - (int)(2 * s); y++) for (int x = (int)(2 * s); x < W - (int)(2 * s); x++) im[y * W + x] = 0xF41A1E1A;
    T(g_kbTitle, K_X, 40, 26, 240, 234, 212, -1);
    B(K_X, 68, K_W - 2 * K_X, 58, 150, 146, 120, 1); B(K_X + 2, 70, K_W - 2 * K_X - 4, 54, 12, 14, 12, 1);
    char e[80]; snprintf(e, sizeof e, "%s_", g_kbText); T(e, K_X + 18, 97, 30, 240, 234, 212, -1);
    auto Key = [&](const char *t, float x, float y, float w, bool on) {
        if (on) B(x, y, w, K_KH, 214, 204, 170, 1); else B(x, y, w, K_KH, 48, 54, 46, 1);
        T(t, x + w / 2, y + K_KH / 2, 28, on ? 24 : 232, on ? 24 : 226, on ? 20 : 204, 0); };
    const float top = 148; const int row = g_kbRow, col = g_kbCol;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 10; c++) { char k[2] = { KbChar(r, c), 0 }; Key(k, K_X + c * (K_KW + K_G), top + r * (K_KH + K_G), K_KW, r == row && c == col); }
    const float half = (K_W - 2 * K_X - K_G) / 2.f; Key("Space", K_X, top + 4 * (K_KH + K_G), half, row == 4 && !col); Key("Backspace", K_X + half + K_G, top + 4 * (K_KH + K_G), half, row == 4 && col);
    T("A: type     X: backspace     Y: lower case     Start: confirm     B: close", K_W / 2.f, 578, 22, 200, 194, 172, 0);
}
static void KbDraw(IDirect3DDevice9 *d) {
    if (!g_kbOpen && !g_editWin) return;
    D3DSURFACE_DESC ds; { IDirect3DSurface9 *bb = nullptr; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return; bb->GetDesc(&ds); bb->Release(); }
    float s = ds.Height / 1080.f; if (K_W * s > ds.Width * .96f) s = ds.Width * .96f / K_W;
    const int W = (int)(K_W * s), H = (int)(K_H * s); if (W < 200) return;
    if (g_k.dev != d || g_k.W != W || g_k.H != H) {
        for (IDirect3DTexture9 **t : { &g_k.tex, &g_k.hint }) { if (*t && g_k.dev == d) (*t)->Release(); *t = nullptr; }
        free(g_k.px); g_k.px = (DWORD *)malloc(W * H * 4); g_k.dev = d; g_k.W = W; g_k.H = H; g_k.rev = -1; if (!g_k.px) { g_k.W = 0; return; }
        g_k.hw = (int)(260 * s); g_k.hh = (int)(44 * s); if (DWORD *p = (DWORD *)calloc(g_k.hw * g_k.hh, 4)) {
            Box(p, g_k.hw, g_k.hh, 0, 0, (float)g_k.hw, (float)g_k.hh, 26, 30, 26, .85f);
            Text(p, g_k.hw, "Y: change the name", g_k.hw / 2.f, g_k.hh / 2.f, (int)(22 * s) < 10 ? 10 : (int)(22 * s), 232, 226, 204, 0, g_k.hh); g_k.hint = Upload(d, nullptr, p, g_k.hw, g_k.hh); free(p); }
    }
    if (g_kbOpen && g_k.rev != g_kbRev) { g_k.rev = g_kbRev; KbBuild(s); g_k.tex = Upload(d, g_k.tex, g_k.px, W, H); }
    Overlay o(d); if (!o.ok) return;
    if (g_kbOpen) { if (g_k.tex) o.Quad(g_k.tex, (float)(((int)ds.Width - W) / 2), (float)(((int)ds.Height - H) / 2), (float)W, (float)H); }
    else if (g_k.hint) o.Quad(g_k.hint, (float)(((int)ds.Width - g_k.hw) / 2), ds.Height - g_k.hh - 40 * s, (float)g_k.hw, (float)g_k.hh);
}
