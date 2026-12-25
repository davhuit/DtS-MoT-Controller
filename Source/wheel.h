// Roue d'armes et d'objets, dessinee par-dessus le jeu juste avant l'affichage de chaque image.
// L'image est calculee une fois par taille d'ecran (GDI pour les textes), puis recopiee.
#define N_SEC 10
static const struct { int act; const char *l1, *l2, *full; } g_sec[N_SEC] = {   // depuis le haut, sens horaire
    { HANDGUN, "Handgun", "", "Handgun" }, { SMG, "SMG", "", "SMG" },
    { GRENADES, "Grenades", "", "Grenades" }, { MINES, "Mines", "Dynamite", "Mines/Dynamite" },
    { THROW, "Throw", "object", "Throw object" }, { MEDKIT, "First Aid", "Kit", "First Aid Kit" },
    { BINOCULARS, "Binoculars", "", "Binoculars" }, { DROP, "Drop", "weapon", "Drop Weapon" },
    { GARROTTE, "Garrotte", "Chloroform", "Garrotte/Chloroform" }, { KNIFE, "Knife", "", "Knife" } };
static volatile bool g_wheelOpen; static volatile int g_wheelSel = -1;

struct Wheel {
    int size = 0, sel = -2; DWORD *norm = nullptr, *hi = nullptr; BYTE *id = nullptr;
    IDirect3DTexture9 *tex = nullptr; IDirect3DDevice9 *dev = nullptr;
};
static Wheel g_w;

static DWORD Mix(DWORD under, float r, float g, float b, float a) {     // couleur sur couleur, alpha droit
    float ua = (under >> 24) / 255.f, oa = a + ua * (1 - a); if (oa <= 0) return 0;
    auto c = [&](float n, int sh) { float u = (under >> sh) & 255; return (DWORD)((n * a + u * ua * (1 - a)) / oa + 0.5f); };
    return (DWORD)(oa * 255 + 0.5f) << 24 | c(r, 16) << 16 | c(g, 8) << 8 | c(b, 0);
}
static const char *g_font = "Arial"; static int g_weight = FW_BOLD;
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

static bool WheelBuild(int S) {
    free(g_w.norm); free(g_w.hi); free(g_w.id);
    g_w.norm = (DWORD *)calloc(S * S, 4); g_w.hi = (DWORD *)calloc(S * S, 4); g_w.id = (BYTE *)malloc(S * S);
    g_w.size = 0; if (!g_w.norm || !g_w.hi || !g_w.id) return false;
    const float R = S / 2.f - 2, Ri = R * 0.44f, C = S / 2.f, PI = 3.14159265f, step = 2 * PI / N_SEC, gap = S * 0.004f;
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
        float dx = x + .5f - C, dy = y + .5f - C, d = sqrtf(dx * dx + dy * dy);
        float an = atan2f(dx, -dy); if (an < 0) an += 2 * PI;             // 0 en haut, sens horaire
        int k = (int)floorf(an / step + .5f) % N_SEC; float off = an - k * step; if (off > PI) off -= 2 * PI;
        DWORD &n = g_w.norm[y * S + x], &h = g_w.hi[y * S + x]; g_w.id[y * S + x] = 255;
        float ring = Clamp01(R - d + .5f) * Clamp01(d - Ri + .5f);
        ring *= Clamp01((step / 2 - fabsf(off)) * d - gap + .5f);         // separation entre secteurs
        if (ring > 0) {
            g_w.id[y * S + x] = (BYTE)k; float edge = Clamp01(1.5f - fabsf(d - R + 1.5f)) * .5f;
            n = Mix(0, 26, 30, 26, .80f * ring); n = Mix(n, 150, 146, 120, edge * ring);
            h = Mix(0, 214, 204, 170, .96f * ring);
        }
        float disc = Clamp01(Ri - S * .015f - d + .5f); if (disc > 0) n = Mix(n, 16, 18, 16, .72f * disc);
    }
    const int px = S * 27 / 1000 < 10 ? 10 : S * 27 / 1000; const float Rt = R * .735f;
    for (int k = 0; k < N_SEC; k++) {
        float a = k * step, cx = C + sinf(a) * Rt, cy = C - cosf(a) * Rt, dy = g_sec[k].l2[0] ? px * .58f : 0;
        Text(g_w.norm, S, g_sec[k].l1, cx, cy - dy, px, 232, 226, 204); Text(g_w.norm, S, g_sec[k].l2, cx, cy + dy, px, 232, 226, 204);
        Text(g_w.hi, S, g_sec[k].l1, cx, cy - dy, px, 24, 24, 20);     Text(g_w.hi, S, g_sec[k].l2, cx, cy + dy, px, 24, 24, 20);
    }
    g_w.size = S; g_w.sel = -2; return true;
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
    const int sel = g_wheelSel;
    if (sel != g_w.sel) {
        D3DLOCKED_RECT lr;
        if (SUCCEEDED(g_w.tex->LockRect(0, &lr, nullptr, 0))) {
            for (int y = 0; y < S; y++) { DWORD *o = (DWORD *)((BYTE *)lr.pBits + y * lr.Pitch), *n = g_w.norm + y * S, *h = g_w.hi + y * S; BYTE *id = g_w.id + y * S;
                for (int x = 0; x < S; x++) o[x] = id[x] == sel ? h[x] : n[x]; }
            if (sel >= 0 && lr.Pitch == S * 4) Text((DWORD *)lr.pBits, S, g_sec[sel].full, S / 2.f, S / 2.f, S * 30 / 1000, 240, 234, 212);
            g_w.tex->UnlockRect(0); g_w.sel = sel;
        }
    }
    bb->Release();
    Overlay o(d); if (o.ok) o.Quad(g_w.tex, (ds.Width - S) / 2.f, (ds.Height - S) / 2.f, (float)S, (float)S);
}
