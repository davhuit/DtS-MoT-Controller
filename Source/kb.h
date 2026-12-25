// Clavier virtuel pour les noms (profil, sauvegarde), sur le modele de celui de DXController-Revision :
// memes rangees, memes boutons. nav.h l'ouvre et ecrit dans le champ du jeu ; ici, l'etat et le dessin.
static volatile bool g_kbOpen, g_kbLower, g_editWin; static volatile int g_kbRow = 1, g_kbCol; static volatile LONG g_kbCmd, g_kbRev;
static char g_kbText[72], g_kbTitle[32];
static int g_dateX, g_dateY, g_dateH;        // sauvegarde : date et heure affichees sous le nom (centre, hauteur) ; 0 = rien
static int g_hintX, g_hintY, g_hintH;        // rappel de la touche Y, sous les boutons ; 0 = rien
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

#define C(q) (q).r, (q).g, (q).b
static Panel g_k;
enum { K_W = 1010, K_H = 640, K_KW = 84, K_KH = 62, K_G = 10, K_X = 40 };
static void KbBuild(float s) {
    const int W = g_k.W, H = g_k.H; DWORD *im = g_k.px; Back(g_k, s);
    auto B = [&](float x, float y, float w, float h, float r, float g, float b, float a) { Box(im, W, H, x * s, y * s, w * s, h * s, r, g, b, a); };
    auto T = [&](const char *t, float x, float y, int px, float r, float g, float b, int al) { int p = (int)(px * s + .5f); Text(im, W, t, x * s, y * s, p < 10 ? 10 : p, r, g, b, al, H); };
    T(g_kbTitle, K_X, TH.paper ? 45 : 40, 26, C(TH.text), -1);
    B(K_X, 68, K_W - 2 * K_X, 58, C(TH.line), 1);
    if (TH.paper) B(K_X + 2, 70, K_W - 2 * K_X - 4, 54, 222, 206, 178, 1); else B(K_X + 2, 70, K_W - 2 * K_X - 4, 54, 12, 14, 12, 1);
   
    char e[80]; snprintf(e, sizeof e, "%s_", g_kbText); T(e, K_X + 18, 97, 30, C(TH.text), -1);
    auto Key = [&](const char *t, float x, float y, float w, bool on) {
        if (on) B(x, y, w, K_KH, C(TH.sel), TH.paper ? .5f : 1); else B(x, y, w, K_KH, C(TH.key), TH.keyA);
        T(t, x + w / 2, y + K_KH / 2, 28, C(on ? TH.onSel : TH.text), 0); };
    const float top = 148; const int row = g_kbRow, col = g_kbCol;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 10; c++) { char k[2] = { KbChar(r, c), 0 }; Key(k, K_X + c * (K_KW + K_G), top + r * (K_KH + K_G), K_KW, r == row && c == col); }
    const float half = (K_W - 2 * K_X - K_G) / 2.f; Key("Space", K_X, top + 4 * (K_KH + K_G), half, row == 4 && !col); Key("Backspace", K_X + half + K_G, top + 4 * (K_KH + K_G), half, row == 4 && col);
    T("A: type     X: backspace     Y: lower case     Start: confirm     B: close", K_W / 2.f, 578, TH.paper ? 19 : 22, C(TH.dim), 0);
}
static void KbDraw(IDirect3DDevice9 *d) {
    if (!g_kbOpen && !g_editWin) return;
    D3DSURFACE_DESC ds; { IDirect3DSurface9 *bb = nullptr; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return; bb->GetDesc(&ds); bb->Release(); }
    float s = ds.Height / 1080.f; if (K_W * s > ds.Width * .96f) s = ds.Width * .96f / K_W;
    const int W = (int)(K_W * s), H = (int)(K_H * s); if (W < 200) return;
    if (g_k.dev != d || g_k.W != W || g_k.H != H) {
        for (IDirect3DTexture9 **t : { &g_k.tex, &g_k.hint }) { if (*t && g_k.dev == d) (*t)->Release(); *t = nullptr; }
        free(g_k.px); free(g_k.bg); g_k.bg = nullptr; g_k.px = (DWORD *)malloc(W * H * 4); g_k.dev = d; g_k.W = W; g_k.H = H; g_k.rev = -1; if (!g_k.px) { g_k.W = 0; return; }
    }
    if (g_kbOpen && g_k.rev != g_kbRev) { g_k.rev = g_kbRev; KbBuild(s); g_k.tex = Upload(d, g_k.tex, g_k.px, W, H); }
    // Date et heure, comme dans la liste du jeu : affichees seulement, elles ne font pas partie du nom.
    static IDirect3DTexture9 *date; static IDirect3DDevice9 *ddev; static int dw, dh; static char last[32];
    if (ddev != d) { date = nullptr; ddev = d; last[0] = 0; }
    if (g_dateH > 0) {
        SYSTEMTIME n; GetLocalTime(&n); char b[32]; snprintf(b, sizeof b, "%02d.%02d.%02d   %02d:%02d", n.wDay, n.wMonth, n.wYear % 100, n.wHour, n.wMinute);
        const int h = g_dateH, w = h * 14;
        if (strcmp(b, last) || w != dw || h != dh) {
            if (date) { date->Release(); date = nullptr; }
            strcpy(last, b); dw = w; dh = h;
            if (DWORD *p = (DWORD *)calloc(w * h, 4)) {
                g_font = "Courier New"; Text(p, w, b, w / 2.f, h / 2.f, h * 3 / 4, 20, 16, 12, 0, h); g_font = TH.font; date = Upload(d, nullptr, p, w, h); free(p); }
        }
    }
    // Rappel de la touche Y, dans la fenetre, sous OK et CANCEL ; ecrit comme la date.
    static IDirect3DTexture9 *hint; static IDirect3DDevice9 *hdev; static int hw, hh; if (hdev != d) { hint = nullptr; hdev = d; hh = 0; }
    if (g_hintH > 0 && g_hintH != hh) {
        if (hint) { hint->Release(); hint = nullptr; }
        hh = g_hintH; hw = hh * 14; if (DWORD *p = (DWORD *)calloc(hw * hh, 4)) { g_font = "Courier New"; Text(p, hw, "Y: change the name", hw / 2.f, hh / 2.f, hh * 3 / 4, 20, 16, 12, 0, hh); g_font = TH.font; hint = Upload(d, nullptr, p, hw, hh); free(p); }
    }
    Overlay o(d); if (!o.ok) return;
    if (g_dateH > 0 && date && !g_kbOpen) o.Quad(date, (float)(g_dateX - dw / 2), (float)(g_dateY - dh / 2), (float)dw, (float)dh);
    if (g_kbOpen) { if (g_k.tex) { const float x = (float)(((int)ds.Width - W) / 2), y = (float)(((int)ds.Height - H) / 2); o.Quad(g_k.tex, x, y, (float)W, (float)H); FxPanel(d, (float)ds.Width, (float)ds.Height, x, y, (float)W, (float)H, floorf(26 * s)); } }
    else if (hint && g_hintH > 0) o.Quad(hint, (float)(g_hintX - hw / 2), (float)(g_hintY - hh / 2), (float)hw, (float)hh);
}
#undef C
