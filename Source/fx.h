// Filtre des menus du jeu (grain, poussieres, rayures), repasse sur nos panneaux : le jeu le dessine avant nous.
// Ses trois images sont copiees quand il les charge ; rien n'est ajoute si le jeu n'affiche pas son filtre.
enum { FX_NOISE, FX_NOISE_SM, FX_LINES, FX_DUST, N_FX };
static struct Fx { DWORD hash; const char *name; void *volatile tex; volatile LONG seen; DWORD *px; IDirect3DTexture9 *own; IDirect3DDevice9 *dev; } g_fx[N_FX] = {
    { 0x871067f8, "noise", 0, -1000, 0, 0, 0 }, { 0x3e9741a8, "noise_sm", 0, -1000, 0, 0, 0 }, { 0xae515504, "lines", 0, -1000, 0, 0, 0 }, { 0x55c9ae51, "oldnoise", 0, -1000, 0, 0, 0 } };
static DWORD Fnv(const BYTE *b, int n) { DWORD x = 0x811c9dc5; for (int i = 0; i < n; i++) x = (x ^ b[i]) * 0x01000193; return x; }
static void FxLoaded(const BYTE *b, UINT n, void *tex) {        // TGA 256x256 en 24 bits
    for (auto &f : g_fx) if (f.tex == tex) f.tex = nullptr;     // adresse reutilisee par une autre image
    if (!b || n < 18 + 196608 || n > 18 + 196608 + 256 || b[2] != 2 || b[12] || b[13] != 1 || b[14] || b[15] != 1 || b[16] != 24) return;
    const DWORD h = Fnv(b, 4224);
    for (auto &f : g_fx) if (f.hash == h) {
        if (!f.px && (f.px = (DWORD *)malloc(65536 * 4))) for (int i = 0; i < 65536; i++) { const BYTE *p = b + 18 + b[0] + ((255 - i / 256) * 256 + i % 256) * 3; f.px[i] = 0xFF000000 | p[2] << 16 | p[1] << 8 | p[0]; }
        f.tex = tex; Log("filtre des menus : image %s reconnue", f.name); }
}
static bool FxOn(int i) { return g_fx[i].px && (LONG)(g_nFrame - g_fx[i].seen) <= 2; }
static IDirect3DTexture9 *FxTex(int i, IDirect3DDevice9 *d) {
    Fx &f = g_fx[i]; if (f.dev != d) { f.own = nullptr; f.dev = d; }
    if (!f.own) f.own = Upload(d, nullptr, f.px, 256, 256);
    return f.own; }
// Repasse le filtre sur un rectangle de l'ecran W x H. Memes reglages que Truth.exe : image multipliee, 25 changements par seconde.
static void FxDraw(IDirect3DDevice9 *d, float W, float H, float x, float y, float w, float h) {
    const int n = FxOn(FX_NOISE) ? FX_NOISE : FxOn(FX_NOISE_SM) ? FX_NOISE_SM : -1; const bool old = FxOn(FX_LINES) || FxOn(FX_DUST); if (n < 0 && !old) return;
    const DWORD t = GetTickCount() / 40; auto Rnd = [&](DWORD k) { DWORD v = (t * 2654435761u) ^ (k * 374761393u); v = (v ^ (v >> 15)) * 2246822519u; return v ^ (v >> 13); };
    d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO); d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
    d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP); d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    // Pave (px, py, pw, ph) de l'ecran couvert par (u, v) .. (u + su, v + sv), limite a notre rectangle.
    auto Tile = [&](IDirect3DTexture9 *tex, float px, float py, float pw, float ph, float u, float v, float su, float sv) {
        const float l = px > x ? px : x, o = py > y ? py : y, r = px + pw < x + w ? px + pw : x + w, b = py + ph < y + h ? py + ph : y + h; if (!tex || r <= l || b <= o) return;
        const float u0 = u + (l - px) / pw * su, u1 = u + (r - px) / pw * su, v0 = v + (o - py) / ph * sv, v1 = v + (b - py) / ph * sv; d->SetTexture(0, tex);
        const struct { float x, y, z, w, u, v; } q[4] = { { l - .5f, o - .5f, 0, 1, u0, v0 }, { r - .5f, o - .5f, 0, 1, u1, v0 }, { l - .5f, b - .5f, 0, 1, u0, v1 }, { r - .5f, b - .5f, 0, 1, u1, v1 } };
        d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof q[0]); };
    if (n >= 0) { const float s = .25f + 6400 / W; const DWORD c = t & 15; Tile(FxTex(n, d), 0, 0, W, H, (c & 3) * .25f, (c >> 2) * .25f, s, s); }
    if (old && g_fx[FX_DUST].px) for (int i = 0; i < 25; i++) { const DWORD c = Rnd(i) & 15; Tile(FxTex(FX_DUST, d), i % 5 * W / 5, i / 5 * H / 5, W / 5, H / 5, (c & 3) * .25f, (c >> 2) * .25f, .25f, .25f); }
    if (old && g_fx[FX_LINES].px) for (int i = 0; i < 3; i++) Tile(FxTex(FX_LINES, d), 0, 0, W, H, (Rnd(100 + i) & 255) / 256.f, 0, 4, 4);
    d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA); d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
}
// Panneau aux coins arrondis (rayon r) : bandes de plus en plus larges, pour ne pas assombrir le decor aux coins.
static void FxPanel(IDirect3DDevice9 *d, float W, float H, float x, float y, float w, float h, float r) {
    static const float c[5][2] = { { 0, .70f }, { .06f, .46f }, { .18f, .29f }, { .36f, .13f }, { .62f, .02f } };      // hauteur, retrait
    for (int i = 0; i < 5; i++) { const float a = floorf(c[i][0] * r), b = i < 4 ? floorf(c[i + 1][0] * r) : r, k = ceilf(c[i][1] * r); FxDraw(d, W, H, x + k, y + a, w - 2 * k, b - a); FxDraw(d, W, H, x + k, y + h - b, w - 2 * k, b - a); }
    FxDraw(d, W, H, x, y + r, w, h - 2 * r);
}
