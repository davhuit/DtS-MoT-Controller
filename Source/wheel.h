// Roue d'armes et d'objets, dessinee par-dessus le jeu juste avant l'affichage de chaque image.
// L'image est calculee une fois par taille d'ecran (GDI pour les textes), puis recopiee.
static const struct { int act; const char *l1, *l2, *full; } g_sec[N_SEC] = {   // depuis le haut, sens horaire
    { HANDGUN, "Handgun", "", "Handgun" }, { SMG, "SMG", "", "SMG" },
    { GRENADES, "Grenades", "", "Grenades" }, { MINES, "Mines", "Dynamite", "Mines/Dynamite" },
    { THROW, "Throw", "object", "Throw object" }, { MEDKIT, "First Aid", "Kit", "First Aid Kit" },
    { BINOCULARS, "Binoculars", "", "Binoculars" }, { DROP, "Drop", "weapon", "Drop Weapon" },
    { GARROTTE, "Garrotte", "Chloroform", "Garrotte/Chloroform" }, { KNIFE, "Knife", "", "Knife" } };

struct Wheel {
    int size = 0, sel = -2; LONG rev = -1; DWORD *bn = nullptr, *bh = nullptr, *norm = nullptr, *hi = nullptr; BYTE *id = nullptr;   // bn, bh : fonds sans texte
    IDirect3DTexture9 *tex = nullptr; IDirect3DDevice9 *dev = nullptr;
};
static Wheel g_w;

static DWORD Mix(DWORD under, float r, float g, float b, float a) {     // couleur sur couleur, alpha droit
    float ua = (under >> 24) / 255.f, oa = a + ua * (1 - a); if (oa <= 0) return 0;
    auto c = [&](float n, int sh) { float u = (under >> sh) & 255; return (DWORD)((n * a + u * ua * (1 - a)) / oa + 0.5f); };
    return (DWORD)(oa * 255 + 0.5f) << 24 | c(r, 16) << 16 | c(g, 8) << 8 | c(b, 0);
}
static const char *g_font = TH.font; static int g_weight = FW_BOLD;
// Texte centre en (cx, cy), lisse, dans une image BGRA.
static void Text(DWORD *img, int S, const char *t, float cx, float cy, int px, float r, float g, float b, int align = 0, int H = 0) {
    if (!H) H = S;      // align : 0 centre, -1 a gauche, 1 a droite
    if (!*t) return;
    HDC dc = CreateCompatibleDC(nullptr); if (!dc) return;
    HFONT f = CreateFontA(-px, 0, 0, 0, g_weight, 0, 0, 0, ANSI_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, g_font);
    HGDIOBJ of = SelectObject(dc, f); SIZE sz = {}; GetTextExtentPoint32A(dc, t, (int)strlen(t), &sz);
    BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = sz.cx + 4; bi.bmiHeader.biHeight = -(sz.cy + 2);
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; DWORD *px32 = nullptr;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&px32, nullptr, 0);
    if (bm && px32) {
        HGDIOBJ ob = SelectObject(dc, bm); SetBkColor(dc, 0); SetTextColor(dc, 0xffffff); TextOutA(dc, 2, 1, t, (int)strlen(t)); GdiFlush();
        int x0 = (int)(cx - (align < 0 ? 2 : align > 0 ? sz.cx + 2 : (sz.cx + 4) / 2.f) + .5f), y0 = (int)(cy - (sz.cy + 2) / 2.f + .5f);
        for (int y = 0; y < sz.cy + 2; y++) for (int x = 0; x < sz.cx + 4; x++) {
            int X = x0 + x, Y = y0 + y; float a = ((px32[y * (sz.cx + 4) + x] >> 8) & 255) / 255.f;
            if (a > 0 && X >= 0 && Y >= 0 && X < S && Y < H) img[Y * S + X] = Mix(img[Y * S + X], r, g, b, a);
        }
        SelectObject(dc, ob);
    }
    if (bm) DeleteObject(bm);
    SelectObject(dc, of); DeleteObject(f); DeleteDC(dc);
}
static float Clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// Grain et taches du papier : facteur de luminosite autour de 1, toujours le meme au meme endroit.
static float Hash(int x, int y) { DWORD h = (DWORD)x * 374761393u + (DWORD)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.f; }
static float Soft(float x, float y) { const int i = (int)floorf(x), j = (int)floorf(y); float u = x - i, v = y - j; u *= u * (3 - 2 * u); v *= v * (3 - 2 * v);
    return (Hash(i, j) * (1 - u) + Hash(i + 1, j) * u) * (1 - v) + (Hash(i, j + 1) * (1 - u) + Hash(i + 1, j + 1) * u) * v; }
static float Paper(int x, int y, int S) { const float f = 1000.f / S; return .90f + .12f * Soft(x * f / 95, y * f / 95) + .06f * Soft(x * f / 22, y * f / 22) + .05f * Hash(x, y); }

static bool WheelBuild(int S) {
    for (DWORD **p : { &g_w.bn, &g_w.bh, &g_w.norm, &g_w.hi }) { free(*p); *p = (DWORD *)calloc(S * S, 4); }
    free(g_w.id); g_w.id = (BYTE *)malloc(S * S);
    g_w.size = 0; if (!g_w.bn || !g_w.bh || !g_w.norm || !g_w.hi || !g_w.id) return false;
    const float R = S / 2.f - 2, Ri = R * 0.44f, C = S / 2.f, PI = 3.14159265f, step = 2 * PI / N_SEC, gap = S * 0.004f;
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
        float dx = x + .5f - C, dy = y + .5f - C, d = sqrtf(dx * dx + dy * dy);
        float an = atan2f(dx, -dy); if (an < 0) an += 2 * PI;             // 0 en haut, sens horaire
        int k = (int)floorf(an / step + .5f) % N_SEC; float off = an - k * step; if (off > PI) off -= 2 * PI;
        DWORD &n = g_w.bn[y * S + x], &h = g_w.bh[y * S + x]; g_w.id[y * S + x] = 255;
        float ring = Clamp01(R - d + .5f) * Clamp01(d - Ri + .5f);
        ring *= Clamp01((step / 2 - fabsf(off)) * d - gap + .5f);         // separation entre secteurs
        if (ring > 0) {
            g_w.id[y * S + x] = (BYTE)k; float edge = Clamp01(1.5f - fabsf(d - R + 1.5f)) * .5f;
            if (TH.paper) {     // papier, bordure de cuir au bord exterieur
                const float v = Paper(x, y, S), rim = Clamp01(d - R + S * .016f + .5f);
                n = Mix(0, TH.back.r * v, TH.back.g * v, TH.back.b * v, .93f * ring); h = Mix(n, TH.sel.r, TH.sel.g, TH.sel.b, .45f * ring);
                if (rim > 0) { n = Mix(n, 90 * v, 45 * v, 28 * v, rim * ring); h = Mix(h, 90 * v, 45 * v, 28 * v, rim * ring); }
            } else { n = Mix(0, 26, 30, 26, .80f * ring); n = Mix(n, 150, 146, 120, edge * ring); h = Mix(0, 214, 204, 170, .96f * ring); }
        }
        float disc = Clamp01(Ri - S * .015f - d + .5f); if (disc > 0) { const float v = TH.paper ? Paper(x, y, S) : 1; n = TH.paper ? Mix(n, TH.back.r * v, TH.back.g * v, TH.back.b * v, .93f * disc) : Mix(n, 16, 18, 16, .72f * disc); }
    }
    g_w.size = S; g_w.sel = -2; g_w.rev = -1; return true;
}
// Coupe un nom en deux lignes, a l'espace le plus proche du milieu.
static void Split(const char *t, char *a, char *b, size_t n) {
    const int L = (int)strlen(t); int at = -1; if (L > 11) for (int i = 1; i < L - 1; i++) if (t[i] == ' ' && (at < 0 || abs(i - L / 2) < abs(at - L / 2))) at = i;
    if (at < 0) { snprintf(a, n, "%s", t); *b = 0; } else { snprintf(a, n, "%.*s", at, t); snprintf(b, n, "%s", t + at + 1); }
}
static void Ammo(const InvSlot &v, char *b, size_t n) {
    if (v.clip >= 0) snprintf(b, n, "%d / %d", v.clip, v.res); else if (v.has && v.count > 0) snprintf(b, n, "x%d", v.count); else *b = 0; }
// Textes de la roue, refaits quand l'inventaire change. Ce qui n'est pas porte est grise.
static void WheelText() {
    const int S = g_w.size; const Inv v = g_inv; const float R = S / 2.f - 2, C = S / 2.f, step = 6.2831853f / N_SEC, Rt = R * .735f;
    memcpy(g_w.norm, g_w.bn, S * S * 4); memcpy(g_w.hi, g_w.bh, S * S * 4);
    if (v.ok) for (int i = 0; i < S * S; i++) { const int k = g_w.id[i]; if (k < N_SEC && !v.s[k].has) for (DWORD *p : { g_w.norm + i, g_w.hi + i }) *p = (*p & 0xffffff) | (DWORD)((*p >> 24) * .6f) << 24; }
    const int px = S * 27 / 1000 < 10 ? 10 : S * 27 / 1000, p2 = px * 9 / 10;
    for (int k = 0; k < N_SEC; k++) {
        const InvSlot &o = v.s[k]; const bool off = v.ok && !o.has, named = v.ok && o.has && o.name[0] && k != S_DROP;
        char l[3][48] = {}; int n = 0; if (named) Split(o.name, l[0], l[1], 48); else { strcpy(l[0], g_sec[k].l1); strcpy(l[1], g_sec[k].l2); }
        n = l[1][0] ? 2 : 1; if (v.ok && o.has) { Ammo(o, l[n], 48); if (l[n][0]) n++; }
        const float a = k * step, cx = C + sinf(a) * Rt, cy = C - cosf(a) * Rt; const Rgb &t = TH.text, &h = TH.onSel;
        const Rgb &g = TH.back; 
        auto X = [&](DWORD *im, const Rgb &c, const Rgb &b, const char *s, float y) { const float m = !off ? 1 : im == g_w.hi ? .75f : .45f;     // grise : entre le texte et le fond
            Text(im, S, s, cx, y, named ? p2 : px, c.r * m + b.r * (1 - m), c.g * m + b.g * (1 - m), c.b * m + b.b * (1 - m)); };
        for (int i = 0; i < n; i++) { const float y = cy + (i - (n - 1) / 2.f) * px * 1.16f; X(g_w.norm, t, g, l[i], y); X(g_w.hi, h, TH.paper ? g : TH.sel, l[i], y); }
    }
    g_w.sel = -2;
}
static void WheelCenter(DWORD *im, int S, int sel) {    // au centre : ce que l'on va prendre
    const InvSlot &o = g_inv.s[sel]; const int p = S * 30 / 1000; const float c = S / 2.f; char l[3][48] = {}, am[24] = ""; int n = 1;
    snprintf(l[0], 48, "%s", g_sec[sel].full);
    if (g_inv.ok && !o.has) snprintf(l[n++], 48, "not carried");
    else if (g_inv.ok) { if (o.name[0]) { if (sel == S_DROP) n = 1; else n = 0; char a[48], b[48]; Split(o.name, a, b, 48); strcpy(l[n++], a); if (*b) strcpy(l[n++], b); } Ammo(o, am, sizeof am); }
    const int rows = n + (am[0] != 0);
    for (int i = 0; i < rows; i++) { const bool sub = i == n || (g_inv.ok && !o.has && i); const Rgb &q = sub ? TH.dim : TH.text; Text(im, S, i == n ? am : l[i], c, c + (i - (rows - 1) / 2.f) * p * 1.25f, p, q.r, q.g, q.b); }
}
// Dessin par-dessus l'image du jeu : tous ses reglages DirectX sont remis ensuite.
struct Overlay {
    IDirect3DDevice9 *d; IDirect3DSurface9 *bb = nullptr, *rt = nullptr, *zs = nullptr; IDirect3DStateBlock9 *sb = nullptr; bool ok = false;
    Overlay(IDirect3DDevice9 *dev) : d(dev) {
        if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return;
        if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &sb)) || !sb) return;
        d->GetRenderTarget(0, &rt); d->GetDepthStencilSurface(&zs);
        if (FAILED(d->BeginScene())) return;
        ok = true; d->SetRenderTarget(0, bb); d->SetDepthStencilSurface(nullptr);
        d->SetVertexShader(nullptr); d->SetPixelShader(nullptr); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
        static const DWORD rs[][2] = { { D3DRS_ZENABLE, 0 }, { D3DRS_ZWRITEENABLE, 0 }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_CULLMODE, D3DCULL_NONE },
            { D3DRS_FOGENABLE, 0 }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_SRGBWRITEENABLE, 0 }, { D3DRS_FILLMODE, D3DFILL_SOLID },
            { D3DRS_COLORWRITEENABLE, 15 }, { D3DRS_CLIPPLANEENABLE, 0 }, { D3DRS_LIGHTING, 0 }, { D3DRS_ALPHABLENDENABLE, 1 }, { D3DRS_SEPARATEALPHABLENDENABLE, 0 },
            { D3DRS_BLENDOP, D3DBLENDOP_ADD }, { D3DRS_SRCBLEND, D3DBLEND_SRCALPHA }, { D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA } };
        for (auto &e : rs) d->SetRenderState((D3DRENDERSTATETYPE)e[0], e[1]);
        d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1); d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1); d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        d->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0); d->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, 0);
        d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE); d->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE); d->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, 0);
    }
    void Quad(IDirect3DTexture9 *t, float x, float y, float w, float h) {
        x = floorf(x) - .5f; y = floorf(y) - .5f; d->SetTexture(0, t);
        const struct { float x, y, z, w, u, v; } q[4] = { { x, y, 0, 1, 0, 0 }, { x + w, y, 0, 1, 1, 0 }, { x, y + h, 0, 1, 0, 1 }, { x + w, y + h, 0, 1, 1, 1 } };
        d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof q[0]);
    }
    ~Overlay() {
        if (ok) d->EndScene();
        if (rt) { d->SetRenderTarget(0, rt); rt->Release(); d->SetDepthStencilSurface(zs); }
        if (zs) zs->Release();
        if (sb) { sb->Apply(); sb->Release(); }
        if (bb) bb->Release();
    }
};
static void WheelDraw(IDirect3DDevice9 *d) {
    IDirect3DSurface9 *bb = nullptr, *rt = nullptr, *zs = nullptr; D3DSURFACE_DESC ds;
    if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return;
    bb->GetDesc(&ds); const int S = ((int)ds.Height * 64 / 100) & ~1;
    if (g_w.dev != d || g_w.size != S) {                                  // autre ecran : tout refaire
        if (g_w.tex && g_w.dev == d) g_w.tex->Release();
        g_w.tex = nullptr; g_w.dev = d;
        if (S < 64 || !WheelBuild(S) || FAILED(d->CreateTexture(S, S, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_w.tex, nullptr))) {
            Log("roue : creation impossible (%d)", S); g_w.tex = nullptr; bb->Release(); return; }
        Log("roue prete : %d pixels", S);
    }
    if (!g_w.tex || !g_wheelOpen) { bb->Release(); return; }
    if (g_w.rev != g_invRev) { g_w.rev = g_invRev; WheelText(); }
    const int sel = g_wheelSel;
    if (sel != g_w.sel) {
        D3DLOCKED_RECT lr;
        if (SUCCEEDED(g_w.tex->LockRect(0, &lr, nullptr, 0))) {
            for (int y = 0; y < S; y++) { DWORD *o = (DWORD *)((BYTE *)lr.pBits + y * lr.Pitch), *n = g_w.norm + y * S, *h = g_w.hi + y * S; BYTE *id = g_w.id + y * S;
                for (int x = 0; x < S; x++) o[x] = id[x] == sel ? h[x] : n[x]; }
            if (sel >= 0 && lr.Pitch == S * 4) WheelCenter((DWORD *)lr.pBits, S, sel);
            g_w.tex->UnlockRect(0); g_w.sel = sel;
        }
    }
    bb->Release();
    Overlay o(d); if (o.ok) o.Quad(g_w.tex, (ds.Width - S) / 2.f, (ds.Height - S) / 2.f, (float)S, (float)S);
}
