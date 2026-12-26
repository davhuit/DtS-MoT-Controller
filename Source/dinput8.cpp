// Manette pour Death to Spies: Moment of Truth.
// dinput8.dll "proxy" : transmet tout au vrai DirectInput et ajoute la manette
// (SDL3) sous forme de touches et de mouvements de souris.
// Ne modifie aucun fichier du jeu. Journal : dtspad.log, a cote de la DLL.
#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800
#define INITGUID
#include <windows.h>
#include <shlobj.h>
#include <mmsystem.h>
#include <dinput.h>
#include <d3d9.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#define CURSOR_HASH 0x5e90181fu   // FNV-1a de UI\cursor.dds

static HINSTANCE g_self;
static CRITICAL_SECTION g_cs;      // etat manette
static CRITICAL_SECTION g_logcs;
static char g_dir[MAX_PATH];
static FILE *g_log;
static int g_logLines;

static void Log(const char *f, ...) {
    EnterCriticalSection(&g_logcs);
    if (g_log && g_logLines < 5000) {
        g_logLines++;
        fprintf(g_log, "[%8lu] ", GetTickCount());
        va_list a; va_start(a, f); vfprintf(g_log, f, a); va_end(a);
        fputc('\n', g_log); fflush(g_log);
    }
    LeaveCriticalSection(&g_logcs);
}

// ---------------------------------------------------------------- reglages
static float g_cursorSpeed = 700, g_runAt = 0.75f;
static float g_camSpeedY = 350, g_deadL = 0.20f;
static float g_camSpeed = 350, g_dead = 0.20f, g_curve = 1.6f;
static float g_invertY = 0, g_holdMs = 300;
static float g_scopeZoom = 0, g_scopeHold = 0;     // aides : trois zooms de lunette ; LT tenu pour rester dans la lunette

static float IniF(const char *k, float d, const char *ini) {
    char b[64], s[64]; snprintf(s, sizeof s, "%g", d);
    GetPrivateProfileStringA("dtspad", k, s, b, sizeof b, ini);
    float v = d; sscanf(b, "%f", &v); return v;
}

// ---------------------------------------------------------------- manette
struct Pad {
    bool key[256];
    bool mb[2];        // clic gauche, clic droit
    float rx, ry;      // camera, -1..1 apres zone morte
    int wheel;         // crans de molette en attente
    bool menu;         // curseur affiche
};
static Pad g_pad;
static HANDLE g_events[8];
static int g_nEvents;

// Actions du jeu, dans l'ordre de settings.scg (voir plus bas), puis les notres.
#define VERSION "0.0.14c"      // a changer a chaque version : journal et menu principal
enum Act { FORWARD, BACKWARD, LEFT, RIGHT, CROUCH, SNEAK, CRAWL, INVENTORY, BRIEFING, SNIPER, MINIMAP, MAP,
           LEAN_L, LEAN_R, WHISTLE, THROW, PLANT, BINOCULARS, CAMERA, UNK19, BREAK, HANDGUN, SMG, KNIFE, GARROTTE,
           GRENADES, MINES, RELOAD, HIDE, DROP, FIRE, AIM, RUNWALK, JUMP, ACTION, MEDKIT, QSAVE, QLOAD, N_BIND,
           A_ESC = N_BIND, A_SHIFT, A_WHEELUP, A_WHEELDN, A_CLICK, A_DBLCLICK,
           A_ENTER, A_UP, A_DOWN, A_LEFT, A_RIGHT, A_SPACE, N_ACT, NONE = -1 };
#include "theme.h"
#include "inv.h"
#include "wheel.h"
static volatile LONG g_nFrame;
static void FxPanel(IDirect3DDevice9 *d, float W, float H, float x, float y, float w, float h, float r);
#include "cheatlist.h"
#include "menu.h"
#include "fx.h"
#include "native.h"
#include "kb.h"

// ---------------------------------------------------------------- detection des menus
// Un menu est ouvert quand le jeu affiche son curseur (ui\\cursor.dds, 32x32). Le jeu le confie a
// DirectX comme curseur materiel (SetCursorProperties / ShowCursor / SetCursorPosition) ; on
// surveille aussi le cas ou il serait dessine comme une image ordinaire.
static volatile LONG g_cursorFrame = -1000; // numero de la derniere image du jeu ou le curseur est dessine
static volatile bool g_hwCursor;            // curseur materiel affiche
static void *volatile g_cursorTex[4];
static volatile LONG g_nTex, g_nTexCur, g_nProp, g_nPos, g_nShow, g_nWinPos, g_nWinGet, g_nWinShow;
typedef HRESULT(WINAPI *Prop_t)(IDirect3DDevice9 *, UINT, UINT, IDirect3DSurface9 *);
typedef void(WINAPI *Pos_t)(IDirect3DDevice9 *, int, int, DWORD);
typedef BOOL(WINAPI *Show_t)(IDirect3DDevice9 *, BOOL);
static Prop_t g_prop; static Pos_t g_pos; static Show_t g_show;
static volatile int g_curX, g_curY;
static HRESULT WINAPI My_Prop(IDirect3DDevice9 *d, UINT x, UINT y, IDirect3DSurface9 *f) {
    HRESULT h = g_prop(d, x, y, f); if (g_nProp++ < 5) Log("SetCursorProperties(%u, %u) -> %08lx", x, y, h); return h; }
static void WINAPI My_Pos(IDirect3DDevice9 *d, int x, int y, DWORD f) { g_nPos++; g_curX = x; g_curY = y; g_pos(d, x, y, f); }
static BOOL WINAPI My_Show(IDirect3DDevice9 *d, BOOL on) {
    if (g_nShow++ < 40 && !!on != g_hwCursor) Log("ShowCursor DirectX : %d", on);
    g_hwCursor = on != 0; return g_show(d, on); }
typedef BOOL(WINAPI *WinPos_t)(int, int); typedef BOOL(WINAPI *WinGet_t)(LPPOINT); typedef int(WINAPI *WinShow_t)(BOOL);
static WinPos_t g_winPos; static WinGet_t g_winGet; static WinShow_t g_winShow;
static BOOL WINAPI My_WinPos(int x, int y) { g_nWinPos++; return g_winPos(x, y); }
static BOOL WINAPI My_WinGet(LPPOINT p) { g_nWinGet++; return g_winGet(p); }
static int WINAPI My_WinShow(BOOL on) { int n = g_winShow(on); if (g_nWinShow++ < 40) Log("ShowCursor Windows(%d) -> %d", on, n); return n; }
typedef HRESULT(WINAPI *SetTex_t)(IDirect3DDevice9 *, DWORD, IDirect3DBaseTexture9 *);
typedef HRESULT(WINAPI *TexMem_t)(IDirect3DDevice9 *, LPCVOID, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                  DWORD, DWORD, D3DCOLOR, void *, PALETTEENTRY *, IDirect3DTexture9 **);
static SetTex_t g_setTex; static TexMem_t g_texMem;

typedef HRESULT(WINAPI *Present_t)(IDirect3DDevice9 *, const RECT *, const RECT *, HWND, const RGNDATA *);
static Present_t g_present;
static bool InMenu(DWORD now);
// Captures d'ecran (F12 de Steam ne marche pas dans ce jeu) : F12, dans Screenshots\\.
static volatile bool g_shot; static DWORD g_toastAt; static char g_toast[64];
static void Say(const char *t) { snprintf(g_toast, sizeof g_toast, "%s", t); g_toastAt = GetTickCount() | 1; }
// Declic d'appareil photo, fabrique ici : le son par defaut de Windows peut etre coupe dans ses reglages.
static void ShotSound() {
    enum { N = 22050 * 16 / 100 }; static BYTE w[44 + N * 2]; static bool made;
    if (!made) {
        made = true; const DWORD hd[11] = { 0x46464952, 36 + N * 2, 0x45564157, 0x20746d66, 16, 0x00010001, 22050, 44100, 0x00100002, 0x61746164, N * 2 }; memcpy(w, hd, 44);
        short *s = (short *)(w + 44); DWORD r = 1; for (int i = 0; i < N; i++) {      // deux clics de bruit, a 90 ms l'un de l'autre
            r = r * 1664525u + 1013904223u; const float n = (short)(r >> 16) / 32768.f, t = i / 22050.f, t2 = t - .09f;
            s[i] = (short)(15000 * n * (expf(-t * 130) + (t2 > 0 ? .8f * expf(-t2 * 110) : 0))); }
    }
    PlaySoundA((LPCSTR)w, nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
static void Shot(IDirect3DDevice9 *d) {
    typedef HRESULT(WINAPI *Save_t)(LPCSTR, DWORD, IDirect3DSurface9 *, const PALETTEENTRY *, const RECT *);
    static Save_t save; if (!save) { HMODULE m = GetModuleHandleA("d3dx9_32.dll"); if (m) save = (Save_t)GetProcAddress(m, "D3DXSaveSurfaceToFileA"); }
    IDirect3DSurface9 *bb = nullptr, *rt = nullptr, *mem = nullptr; D3DSURFACE_DESC ds; HRESULT h = E_FAIL; char p[MAX_PATH + 80] = "";
    if (save && SUCCEEDED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
        bb->GetDesc(&ds);
        // Passage par une surface simple : indispensable si l'anticrenelage est actif.
        if (SUCCEEDED(h = d->CreateRenderTarget(ds.Width, ds.Height, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &rt, nullptr)) &&
            SUCCEEDED(h = d->StretchRect(bb, nullptr, rt, nullptr, D3DTEXF_NONE)) &&
            SUCCEEDED(h = d->CreateOffscreenPlainSurface(ds.Width, ds.Height, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &mem, nullptr)) &&
            SUCCEEDED(h = d->GetRenderTargetData(rt, mem))) {
            SYSTEMTIME t; GetLocalTime(&t); snprintf(p, sizeof p, "%s\\Screenshots", g_dir); CreateDirectoryA(p, nullptr);
            snprintf(p, sizeof p, "%s\\Screenshots\\MoT_%04d-%02d-%02d_%02d-%02d-%02d_%03d.png", g_dir, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
            h = save(p, 3 /* PNG */, mem, nullptr, nullptr);
        }
    }
    if (mem) mem->Release();
    if (rt) rt->Release();
    if (bb) bb->Release();
    Log("capture %s -> %08lx", p, h); Say(SUCCEEDED(h) ? "Screenshot saved" : "Screenshot failed"); if (SUCCEEDED(h)) ShotSound();
}
// Message court en haut de l'ecran pendant 1,8 s, dessine apres la capture : il n'est donc jamais dessus.
static void ToastDraw(IDirect3DDevice9 *d) {
    static IDirect3DTexture9 *tex; static IDirect3DDevice9 *dev; static int w, h, sh; static char shown[64];
    if (!g_toastAt) return;
    if ((LONG)(GetTickCount() - g_toastAt) > 1800) { g_toastAt = 0; return; }
    D3DSURFACE_DESC ds; { IDirect3DSurface9 *bb = nullptr; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return; bb->GetDesc(&ds); bb->Release(); }
    if (dev != d || sh != (int)ds.Height) { if (tex && dev == d) tex->Release(); tex = nullptr; dev = d; sh = ds.Height; w = 400 * sh / 1080; h = 46 * sh / 1080; }
    if (!tex || strcmp(shown, g_toast)) if (DWORD *p = (DWORD *)calloc(w * h, 4)) {
        const float b = h / 15.f; Box(p, w, h, 0, 0, (float)w, (float)h, 90, 45, 28, 1); Box(p, w, h, b, b, w - 2 * b, h - 2 * b, 196, 178, 150, 1);
        Text(p, w, strcpy(shown, g_toast), w / 2.f, h / 2.f, h * 21 / 46 < 10 ? 10 : h * 21 / 46, 20, 16, 12, 0, h); tex = Upload(d, tex, p, w, h); free(p); }
    Overlay o(d); if (o.ok && tex) o.Quad(tex, (float)(((int)ds.Width - w) / 2), ds.Height * .03f, (float)w, (float)h);
}
// Nom et version, en bas a droite du menu principal.
static volatile bool g_mainMenu;       // pose par Nav() : ecrans du niveau "gamemenu"
static void VersionDraw(IDirect3DDevice9 *d) {
    static IDirect3DTexture9 *tex; static IDirect3DDevice9 *dev; static int w, h, sh;
    D3DSURFACE_DESC ds; { IDirect3DSurface9 *bb = nullptr; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return; bb->GetDesc(&ds); bb->Release(); }
    if (dev != d || sh != (int)ds.Height) {
        if (tex && dev == d) tex->Release();
        tex = nullptr; dev = d; sh = ds.Height; w = 460 * sh / 1080; h = 36 * sh / 1080; const int px = 20 * sh / 1080 < 11 ? 11 : 20 * sh / 1080, o = sh > 900 ? 2 : 1;
        if (DWORD *p = (DWORD *)calloc(w * h, 4)) { Text(p, w, "DtS-MoT-Controller v" VERSION, w - 4.f + o, h / 2.f + o, px, 0, 0, 0, 1, h); Text(p, w, "DtS-MoT-Controller v" VERSION, w - 4.f, h / 2.f, px, 226, 216, 190, 1, h); tex = Upload(d, nullptr, p, w, h); free(p); } }
    Overlay o(d); if (o.ok && tex) o.Quad(tex, ds.Width - w - 20.f * sh / 1080, ds.Height - h - 14.f * sh / 1080, (float)w, (float)h);
}
// Rappel des boutons de l'inventaire, en bas de l'ecran : rien dans le jeu ne dit que X deplace un objet.
static volatile bool g_invWin;         // pose par Nav() : fenetre d'inventaire ouverte, manette utilisee
static void InvHint(IDirect3DDevice9 *d) {
    static IDirect3DTexture9 *tex; static IDirect3DDevice9 *dev; static int w, h, sh;
    D3DSURFACE_DESC ds; { IDirect3DSurface9 *bb = nullptr; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) || !bb) return; bb->GetDesc(&ds); bb->Release(); }
    if (dev != d || sh != (int)ds.Height) {
        if (tex && dev == d) tex->Release();
        tex = nullptr; dev = d; sh = ds.Height; w = 680 * sh / 1080; h = 48 * sh / 1080;
        if (DWORD *p = (DWORD *)calloc(w * h, 4)) { const float b = h / 15.f; Box(p, w, h, 0, 0, (float)w, (float)h, 90, 45, 28, 1); Box(p, w, h, b, b, w - 2 * b, h - 2 * b, 196, 178, 150, 1);
            Text(p, w, "X: move item     RT held: drag     B: close", w / 2.f, h / 2.f, h * 22 / 48 < 10 ? 10 : h * 22 / 48, 20, 16, 12, 0, h); tex = Upload(d, nullptr, p, w, h); free(p); } }
    Overlay o(d); if (o.ok && tex) o.Quad(tex, (float)(((int)ds.Width - w) / 2), ds.Height - h - 40.f * sh / 1080, (float)w, (float)h);
}
static HRESULT WINAPI My_Present(IDirect3DDevice9 *d, const RECT *a, const RECT *b, HWND w, const RGNDATA *r) {
    g_nFrame++;
    // Prepare la roue des le premier menu, pour ne pas ralentir sa premiere ouverture.
    if (g_wheelOpen || (g_w.dev != d && InMenu(GetTickCount()))) WheelDraw(d);
    const bool inMenu = InMenu(GetTickCount());
    if (g_cfgOpen || (inMenu && !g_native)) MenuDraw(d, inMenu);   // rappel seulement sans la ligne CONTROLLER
    if (inMenu && g_mainMenu && g_native) VersionDraw(d);
    if (inMenu && g_invWin && !g_cfgOpen) InvHint(d);
    KbDraw(d);
    if (g_shot) { g_shot = false; Shot(d); }
    ToastDraw(d);
    return g_present(d, a, b, w, r);
}
static HRESULT WINAPI My_SetTexture(IDirect3DDevice9 *d, DWORD st, IDirect3DBaseTexture9 *t) {
    g_nTex++;
    if (t && (t == g_cursorTex[0] || t == g_cursorTex[1] || t == g_cursorTex[2] || t == g_cursorTex[3])) {
        g_nTexCur++; g_cursorFrame = g_nFrame; }
    if (t) for (auto &f : g_fx) if (t == f.tex) f.seen = g_nFrame;
    return g_setTex(d, st, t);
}
static bool Poke(void **slot, void *v) {
    DWORD o; if (!VirtualProtect(slot, sizeof v, PAGE_EXECUTE_READWRITE, &o)) return false;
    *slot = v; VirtualProtect(slot, sizeof v, o, &o); return true;
}
// DirectX remet ses propres fonctions en place (changement de mode, blocs d'etats...) : on verifie
// a chaque lecture des entrees, sur le fil du jeu, et on se rebranche si besoin.
#include "zoom.h"
#include "cheats.h"
#include "nav.h"
static IDirect3DDevice9 *g_dev; static void **g_devVt; static volatile LONG g_nRehook;
static void Rehook() {
    NativeMenu(); Nav();
    if (!g_dev) return;
    void **vt = nullptr; SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), g_dev, &vt, sizeof vt, &got) || got != sizeof vt) { g_dev = nullptr; return; }
    if (vt != g_devVt) {    // autre table : accepter seulement si elle ressemble a la notre
        void *x = nullptr; if (!vt || !ReadProcessMemory(GetCurrentProcess(), vt + 65, &x, sizeof x, &got) || !x) { g_dev = nullptr; return; }
        MEMORY_BASIC_INFORMATION mi; if (!VirtualQuery(x, &mi, sizeof mi) || !(mi.Protect & 0xf0)) { g_dev = nullptr; return; }
        g_devVt = vt;
    }
    static const struct { int i; void *mine; void **orig; } h[] = {
        { 65, (void *)My_SetTexture, (void **)&g_setTex }, { 10, (void *)My_Prop, (void **)&g_prop },
        { 11, (void *)My_Pos, (void **)&g_pos }, { 12, (void *)My_Show, (void **)&g_show },
        { 17, (void *)My_Present, (void **)&g_present } };
    bool any = false;
    for (auto &e : h) if (vt[e.i] != e.mine) { *e.orig = vt[e.i]; any = Poke(&vt[e.i], e.mine); }
    if (any && g_nRehook++ < 10) Log("surveillance DirectX branchee (%ld)", g_nRehook);
}
static HRESULT WINAPI My_TexMem(IDirect3DDevice9 *d, LPCVOID src, UINT n, UINT w, UINT h, UINT m, DWORD u, D3DFORMAT f,
        D3DPOOL p, DWORD fl, DWORD mf, D3DCOLOR ck, void *ii, PALETTEENTRY *pal, IDirect3DTexture9 **o) {
    HRESULT hr = g_texMem(d, src, n, w, h, m, u, f, p, fl, mf, ck, ii, pal, o);
    if (FAILED(hr) || !o || !*o) return hr;
    bool cur = false;
    if (src && n >= 4224 && n < 4300 && !memcmp(src, "DDS ", 4)) {
        DWORD x = 0x811c9dc5; for (UINT i = 0; i < 4224; i++) x = (x ^ ((const BYTE *)src)[i]) * 0x01000193;
        cur = x == CURSOR_HASH;
    }
    for (auto &t : g_cursorTex) if (t == *o) t = nullptr;   // adresse reutilisee par une autre image
    FxLoaded((const BYTE *)src, n, *o);
    g_dev = d; g_devVt = *(void ***)d;
    if (cur) { static int next; g_cursorTex[next++ & 3] = *o; Log("curseur du jeu reconnu"); }
    Rehook();
    return hr;
}
// Branche une fonction dans la table d'imports de l'exe (en memoire seulement).
static bool HookImport(const char *dll, const char *name, void *mine, void **orig) {
    BYTE *b = (BYTE *)GetModuleHandleA(nullptr);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    DWORD rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress; if (!rva) return false;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + rva); d->Name; d++) {
        if (_strnicmp((char *)b + d->Name, dll, strlen(dll)) || !d->OriginalFirstThunk) continue;
        IMAGE_THUNK_DATA *n = (IMAGE_THUNK_DATA *)(b + d->OriginalFirstThunk), *a = (IMAGE_THUNK_DATA *)(b + d->FirstThunk);
        for (; n->u1.AddressOfData; n++, a++) {
            if (IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal)) continue;
            if (strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + n->u1.AddressOfData))->Name, name)) continue;
            void **slot = (void **)&a->u1.Function;
            if (*slot == mine) return true;
            *orig = *slot; return Poke(slot, mine);
        }
    }
    return false;
}
static bool HookImports() {
    HookImport("user32", "SetCursorPos", (void *)My_WinPos, (void **)&g_winPos);
    HookImport("user32", "GetCursorPos", (void *)My_WinGet, (void **)&g_winGet);
    HookImport("user32", "ShowCursor", (void *)My_WinShow, (void **)&g_winShow);
    return HookImport("d3dx9_", "D3DXCreateTextureFromFileInMemoryEx", (void *)My_TexMem, (void **)&g_texMem);
}
// Releve pour le journal, seulement quand quelque chose change de rythme.
static void Census() {
    static LONG last[8]; static unsigned lastMask = ~0u; static int lines;
    volatile LONG *v[8] = { &g_nTex, &g_nTexCur, &g_nProp, &g_nPos, &g_nShow, &g_nWinPos, &g_nWinGet, &g_nWinShow };
    LONG d[8]; unsigned mask = g_hwCursor ? 256 : 0;
    for (int i = 0; i < 8; i++) { LONG c = *v[i]; d[i] = c - last[i]; last[i] = c; if (d[i]) mask |= 1u << i; }
    if (mask == lastMask || lines >= 200) return;
    lastMask = mask; lines++;
    Log("releve 1 s : trames %ld, rebranche %ld | images %ld, curseur dessine %ld | DirectX prop %ld pos %ld show %ld | Windows pos %ld lu %ld show %ld | affiche %d en %d,%d",
        g_nFrame, g_nRehook, d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], g_hwCursor, g_curX, g_curY);
}

// ---------------------------------------------------------------- actions du jeu
// Ordre des 38 touches dans Profiles\<profil>\settings.scg, verifie avec l'ecran
// "Keyboard Configuration". Les valeurs sont celles par defaut (codes DIK, souris = 0x101...).
static WORD g_bind[N_BIND] = { 0x11, 0x1f, 0x1e, 0x20, 0x2e, 0x2f, 0x21, 0x17, 0x18, 0xcf, 0x32, 0x0f,
    0x2c, 0x2d, 0x14, 0x22, 0x25, 0x30, 0x19, 0x05, 0x10, 0x04, 0x05, 0x02, 0x03,
    0x06, 0x07, 0x13, 0x0b, 0x0e, 0x101, 0x102, 0x3a, 0x39, 0x12, 0x26, 0x3f, 0x42 };

// Relit les touches du profil le plus recent (elles peuvent changer en cours de partie).
static void LoadBinds() {
    static FILETIME last; static char lastPath[MAX_PATH];
    char doc[MAX_PATH], pat[MAX_PATH + 64], best[MAX_PATH + 300] = "";
    if (FAILED(SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, 0, doc))) return;
    snprintf(pat, sizeof pat, "%s\\My Games\\Smersh_MT\\Profiles\\*", doc);
    WIN32_FIND_DATAA f; FILETIME bt = {0, 0};
    HANDLE h = FindFirstFileA(pat, &f); if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || f.cFileName[0] == '.') continue;
        char p[MAX_PATH + 300]; WIN32_FILE_ATTRIBUTE_DATA a;
        snprintf(p, sizeof p, "%s\\My Games\\Smersh_MT\\Profiles\\%s\\settings.scg", doc, f.cFileName);
        if (GetFileAttributesExA(p, GetFileExInfoStandard, &a) && CompareFileTime(&a.ftLastWriteTime, &bt) > 0) {
            bt = a.ftLastWriteTime; strcpy(best, p); }
    } while (FindNextFileA(h, &f));
    FindClose(h);
    if (!best[0] || (!CompareFileTime(&bt, &last) && !strncmp(best, lastPath, MAX_PATH - 1))) return;
    BYTE b[17 + N_BIND * 2]; FILE *fp = fopen(best, "rb"); if (!fp) return;
    size_t n = fread(b, 1, sizeof b, fp); fclose(fp);
    last = bt; strncpy(lastPath, best, MAX_PATH - 1);
    DWORD ver, len; memcpy(&ver, b + 4, 4); memcpy(&len, b + 13, 4);
    if (n != sizeof b || memcmp(b, "GFCS", 4) || ver != 0x111 || len != N_BIND * 2) { Log("profil non reconnu, touches inchangees"); return; }
    memcpy(g_bind, b + 17, sizeof g_bind);
    char t[N_BIND * 4 + 1]; for (int i = 0; i < N_BIND; i++) snprintf(t + i * 4, 5, "%03x ", g_bind[i]);
    Log("touches lues dans le profil : %s", t);
}

struct Raw { bool b[SDL_GAMEPAD_BUTTON_COUNT]; float lx, ly, rx, ry, lt, rt; bool ok; };

static bool Focused() {
#ifdef FAKE_PAD
    return true;
#else
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
#endif
}

static void Radial(float &x, float &y, float curve, float dead) {
    float m = sqrtf(x * x + y * y);
    if (m <= dead) { x = y = 0; return; }
    float n = (m - dead) / (1 - dead); if (n > 1) n = 1;
    n = powf(n, curve); x = x / m * n; y = y / m * n;
}

// Un bouton choisit son action au moment de l'appui et la garde jusqu'au relachement.
struct Btn { bool down, menu, held; int tap, hold; DWORD at; };
static Btn g_btn[SDL_GAMEPAD_BUTTON_COUNT];
static DWORD g_pulse[N_ACT];      // fin de l'impulsion d'un appui court

// Compte en images du jeu, pas en temps : un ralentissement ou une capture ne ferme pas le menu.
static bool InMenu(DWORD) { return g_hwCursor || (LONG)(g_nFrame - g_cursorFrame) <= 2; }

// Appui dans un menu.
static int MenuAct(int i, bool nav) {
    switch (i) {
        case SDL_GAMEPAD_BUTTON_SOUTH:
            if (nav && (g_uiKind == 2 || g_uiKind == 4)) { InterlockedExchange(&g_navCmd, NAV_OK); return NONE; }
            return nav && !g_uiKind ? A_ENTER : A_CLICK;
        case SDL_GAMEPAD_BUTTON_EAST: return g_invWin ? (int)INVENTORY : (int)A_ESC;     // B referme l'inventaire
        case SDL_GAMEPAD_BUTTON_WEST: return A_DBLCLICK;      // transferer un objet de l'inventaire
        case SDL_GAMEPAD_BUTTON_NORTH: return INVENTORY;      // refermer l'inventaire
        case SDL_GAMEPAD_BUTTON_START: if (g_newg || g_nextPage) { InterlockedExchange(&g_navCmd, NAV_START); return NONE; } return g_mainMenu ? NONE : (int)A_ESC;   // Select Mission : lance ; avant une mission, Start avance, B seul revient en arriere
        case SDL_GAMEPAD_BUTTON_BACK: return g_editWin ? NONE : (int)MAP;     // sinon sa touche s'ecrit dans le nom
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return A_WHEELUP;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return A_WHEELDN;
    }
    return NONE;
}
// Raccourcis en jeu avec LB maintenu, sans passer par la roue.
static int LbAct(int i) {
    switch (i) {
        case SDL_GAMEPAD_BUTTON_SOUTH: return MEDKIT;
        case SDL_GAMEPAD_BUTTON_EAST: return BINOCULARS;
        case SDL_GAMEPAD_BUTTON_WEST: return GRENADES;
        case SDL_GAMEPAD_BUTTON_NORTH: return MINES;
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return THROW;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return DROP;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return PLANT;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return INVENTORY;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return BREAK;
        case SDL_GAMEPAD_BUTTON_START: return A_ESC;
    }
    return NONE;
}

// Menu Controller : tant qu'il est ouvert, le jeu ne recoit rien de la manette. Vrai = appui absorbe.
static volatile DWORD g_cfgUntil;          // juste apres la fermeture, le jeu ne doit pas voir la touche qui l'a fermee
static bool Blocked() { DWORD u = g_cfgUntil; return g_cfgOpen || (u && (LONG)(u - GetTickCount()) > 0); }
static void Absorb(const Raw &r, DWORD now) {       // les boutons deja enfonces ne comptent plus jusqu'a leur relachement
    for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) { Btn b = {}; b.down = r.b[i]; b.menu = true; b.tap = b.hold = NONE; b.at = now - 10000; g_btn[i] = b; } }
// Clavier virtuel. Vrai = appui absorbe.
static bool KbInput(const Raw &r, DWORD now) {
    static bool prev[SDL_GAMEPAD_BUTTON_COUNT]; static int dir; static DWORD at; bool hit[SDL_GAMEPAD_BUTTON_COUNT];
    for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) { hit[i] = r.b[i] && !prev[i]; prev[i] = r.b[i]; }
    if (!g_kbOpen) { if (!g_editWin || !hit[SDL_GAMEPAD_BUTTON_NORTH]) return false; KbOpen(); return true; }
    if (hit[SDL_GAMEPAD_BUTTON_EAST]) { g_kbOpen = false; Absorb(r, now); return true; }
    if (hit[SDL_GAMEPAD_BUTTON_START]) { InterlockedExchange(&g_kbCmd, KB_DONE); Absorb(r, now); return true; }
    if (hit[SDL_GAMEPAD_BUTTON_SOUTH]) KbPress();
    if (hit[SDL_GAMEPAD_BUTTON_NORTH]) { g_kbLower = !g_kbLower; InterlockedIncrement(&g_kbRev); }
    int d = r.b[SDL_GAMEPAD_BUTTON_DPAD_UP] ? 1 : r.b[SDL_GAMEPAD_BUTTON_DPAD_DOWN] ? 2 : r.b[SDL_GAMEPAD_BUTTON_DPAD_LEFT] ? 3 : r.b[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] ? 4 : 0;
    if (!d && sqrtf(r.lx * r.lx + r.ly * r.ly) > (dir ? .45f : .6f)) d = fabsf(r.ly) >= fabsf(r.lx) ? (r.ly < 0 ? 1 : 2) : (r.lx < 0 ? 3 : 4);
    if (!d && r.b[SDL_GAMEPAD_BUTTON_WEST]) d = 5;      // effacer, en repetition si maintenu
    if (d && (d != dir || (LONG)(now - at) >= 0)) {
        at = now + (d != dir ? 400 : 110);
        if (d == 5) InterlockedExchange(&g_kbCmd, KB_BACK); else KbMove(d == 3 ? -1 : d == 4 ? 1 : 0, d == 1 ? -1 : d == 2 ? 1 : 0);
    }
    dir = d; return true;
}
static bool CfgInput(Raw r, bool menu, DWORD now) {
    if (g_cfgOpen || g_cfgReq) {           // au clavier : fleches, Entree, Echap, Suppr, Page haut / bas
        static const struct { int vk, b; } kb[] = { { VK_UP, SDL_GAMEPAD_BUTTON_DPAD_UP }, { VK_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN }, { VK_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT },
            { VK_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT }, { VK_RETURN, SDL_GAMEPAD_BUTTON_SOUTH }, { VK_ESCAPE, SDL_GAMEPAD_BUTTON_EAST }, { VK_DELETE, SDL_GAMEPAD_BUTTON_WEST },
            { VK_PRIOR, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER }, { VK_NEXT, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER } };
        for (auto &k : kb) if (GetAsyncKeyState(k.vk) & 0x8000) r.b[k.b] = true;
    }
    static bool prev[SDL_GAMEPAD_BUTTON_COUNT]; static int dir; static DWORD at; bool hit[SDL_GAMEPAD_BUTTON_COUNT];
    for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) { hit[i] = r.b[i] && !prev[i]; prev[i] = r.b[i]; }
    g_liveL = sqrtf(r.lx * r.lx + r.ly * r.ly); g_liveR = sqrtf(r.rx * r.rx + r.ry * r.ry);
    if (!g_cfgOpen) {
        const bool req = g_cfgReq; g_cfgReq = false;
        if (!menu || (!req && (g_native || !hit[SDL_GAMEPAD_BUTTON_RIGHT_STICK]))) return false;   // clic du stick : secours sans la ligne CONTROLLER
        g_cfgRow = g_cfgPage = 0; InterlockedIncrement(&g_cfgRev); g_cfgOpen = true; dir = 0; Log("menu Controller ouvert"); return true;
    }
    if (menu && g_cfgPage && hit[SDL_GAMEPAD_BUTTON_EAST]) { g_cfgRow = N_MAIN + g_cfgPage - 1; g_cfgPage = 0; g_chSure = -1; InterlockedIncrement(&g_cfgRev); return true; }    // retour a la page Controller
    if (!menu || hit[SDL_GAMEPAD_BUTTON_EAST] || hit[SDL_GAMEPAD_BUTTON_START] || (!g_native && hit[SDL_GAMEPAD_BUTTON_RIGHT_STICK])) {
        g_cfgUntil = now + 250; g_cfgOpen = false; OptSave(); Absorb(r, now);
        return true;
    }
    int d = r.b[SDL_GAMEPAD_BUTTON_DPAD_UP] ? 1 : r.b[SDL_GAMEPAD_BUTTON_DPAD_DOWN] ? 2 : r.b[SDL_GAMEPAD_BUTTON_DPAD_LEFT] ? 3 : r.b[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] ? 4
          : r.b[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] ? 5 : r.b[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] ? 6 : 0;
    if (g_cfgPage == 2) {                  // triches : deux colonnes, A agit
        const int row = g_cfgRow;
        if (d && (d != dir || ((LONG)(now - at) >= 0 && d < 3))) {
            at = now + (d != dir ? 350 : 120); const bool rt = row >= N_TOG; const int b = rt ? N_TOG : 0, n = rt ? N_CH - N_TOG : N_TOG, k = row - b;
            if (d < 3) g_cfgRow = b + (k + (d == 1 ? n - 1 : 1)) % n;
            else if (d < 5) g_cfgRow = rt ? k : N_TOG + (k < N_CH - N_TOG ? k : N_CH - N_TOG - 1);
            else if (row == CH_GIVE) g_chGift = (g_chGift + (d == 5 ? N_GIFT - 1 : 1)) % N_GIFT;
            if (g_cfgRow != row) g_chSure = -1;
            InterlockedIncrement(&g_cfgRev);
        }
        dir = d;
        if (hit[SDL_GAMEPAD_BUTTON_SOUTH]) {
            if (row < N_TOG) g_chOn[row] = !g_chOn[row];
            else if ((row == CH_DONE || row == CH_LEVELS) && g_chSure != row) g_chSure = row;
            else { g_chSure = -1; if (row == CH_GIVE) InterlockedIncrement(&g_chGive[g_chGift]); InterlockedOr(&g_chDo, 1L << row); }
            InterlockedIncrement(&g_cfgRev);
        }
        return true;
    }
    const int cur = CfgOpt(g_cfgRow); const bool toggle = cur < 0 || g_opt[cur].kind == 2;
    if (d && (d != dir || ((LONG)(now - at) >= 0 && !(toggle && d > 2)))) {
        at = now + (d != dir ? 350 : d < 3 ? 120 : 60);
        if (d < 3) { g_cfgRow = (g_cfgRow + (d == 1 ? CfgRows() - 1 : 1)) % CfgRows(); InterlockedIncrement(&g_cfgRev); }
        else if (cur >= 0) OptStep(cur, d == 3 ? -1 : d == 4 ? 1 : d == 5 ? -10 : 10);
    }
    dir = d;
    if (hit[SDL_GAMEPAD_BUTTON_SOUTH] && cur < 0) { g_cfgPage = g_cfgRow - N_MAIN + 1; g_cfgRow = 0; InterlockedIncrement(&g_cfgRev); return true; }
    if (hit[SDL_GAMEPAD_BUTTON_SOUTH] && toggle) OptStep(cur, 1);
    if (hit[SDL_GAMEPAD_BUTTON_WEST] && cur >= 0) { *g_opt[cur].v = g_opt[cur].def; InterlockedIncrement(&g_cfgRev); }
    return true;
}

static void Translate(Raw r) {
    static bool lt0, rt0, rtMenu, wasMenu, lbUsed, pick, walk, wheelOn; bool wheelPick = false;
    static DWORD wheelAt, navAt; static int wheelDir, navDir; static bool nav = true;   // nav : croix, sinon souris
    static DWORD healAt, fullAt;       // soin lance par la roue
    const DWORD now = GetTickCount();
    bool on[N_ACT] = {}; Pad p; memset(&p, 0, sizeof p);
    const bool live = r.ok && Focused(), menu = InMenu(now), car = g_car && !menu;
    if (menu != wasMenu) { wasMenu = menu; pick = false; navDir = 0; nav = true; Log(menu ? "menu ouvert" : "menu ferme"); }
    p.menu = menu; g_navPad = nav;
    if (live) { bool any = fabsf(r.lx) > .5f || fabsf(r.ly) > .5f || fabsf(r.rx) > .5f || fabsf(r.ry) > .5f || r.lt > .5f || r.rt > .5f; for (bool b : r.b) any |= b; if (any) g_padAt = now | 1; }
    static bool f12; bool k12 = Focused() && (GetAsyncKeyState(VK_F12) & 0x8000); if (k12 && !f12) g_shot = true;
    f12 = k12;
    if (Focused() && (KbInput(r, now) || CfgInput(r, menu, now))) { lt0 = rt0 = pick = wheelOn = false; wheelDir = 0; g_wheelOpen = false; healAt = 0; memset(g_pulse, 0, sizeof g_pulse); }
    else if (!live) { memset(g_btn, 0, sizeof g_btn); memset(g_pulse, 0, sizeof g_pulse); lt0 = rt0 = pick = wheelOn = false; wheelDir = 0; g_wheelOpen = false; healAt = 0; }
    else {
        float x = r.lx, y = r.ly, mag = sqrtf(x * x + y * y);
        p.rx = r.rx; p.ry = r.ry; Radial(p.rx, p.ry, g_curve, g_dead);
        if (menu) {     // stick droit : souris ; croix et stick gauche : fleches du clavier
            int dir = r.b[SDL_GAMEPAD_BUTTON_DPAD_UP] ? A_UP : r.b[SDL_GAMEPAD_BUTTON_DPAD_DOWN] ? A_DOWN
                    : r.b[SDL_GAMEPAD_BUTTON_DPAD_LEFT] ? A_LEFT : r.b[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] ? A_RIGHT : 0;
            if (!dir && mag > (navDir ? 0.45f : 0.60f)) {     // stick : garde son axe tant que l'autre ne domine pas nettement
                const float kx = navDir == A_LEFT || navDir == A_RIGHT ? 1.5f : 1, ky = navDir == A_UP || navDir == A_DOWN ? 1.5f : 1;
                dir = fabsf(y) * ky >= fabsf(x) * kx ? (y < 0 ? A_UP : A_DOWN) : (x < 0 ? A_LEFT : A_RIGHT);
            }
            static DWORD step; if (dir != navDir) { navDir = dir; navAt = now; step = 0; }
            if (dir) {          // un cran tout de suite, puis repetition
                DWORD t = now - navAt; nav = true;
                if (g_uiKind) {     // fenetre du jeu : ordre pour nav.h
                    const DWORD k = t < 450 ? 1 : 2 + (t - 450) / (g_uiKind == 3 ? 90 : 180);
                    if (k > step) { step = k; InterlockedExchange(&g_navCmd, (dir - A_UP + NAV_UP) | (k > 1 ? NAV_REPEAT : 0)); }
                } else if (t < 70 || (t >= 400 && (t - 400) % 140 < 70)) on[dir] = true;
            } else if (p.rx || p.ry) nav = false;
            walk = false;
        } else {
            if (g_invertY) p.ry = -p.ry;
            Radial(x, y, 1, g_deadL);
            if (car) { on[LEFT] = x < -0.3f; on[RIGHT] = x > 0.3f; walk = true; }     // le stick ne fait que tourner
            else if (x || y) {   // 8 directions ; le jeu court par defaut, Maj fait marcher
                float m = sqrtf(x * x + y * y);
                on[FORWARD] = y / m < -0.38f; on[BACKWARD] = y / m > 0.38f;
                on[LEFT] = x / m < -0.38f;    on[RIGHT] = x / m > 0.38f;
                walk = mag < (walk ? g_runAt + 0.04f : g_runAt - 0.04f);
                on[A_SHIFT] = walk;
            } else walk = true;
        }
        bool rt1 = rt0;
        lt0 = r.lt > (lt0 ? 0.25f : 0.40f); rt0 = r.rt > (rt0 ? 0.25f : 0.40f);
        if (rt0 && !rt1) rtMenu = menu;
        if (rt0 && (menu || !rtMenu)) on[menu ? (int)A_CLICK : car ? (int)FORWARD : (int)FIRE] = true;   // un clic de menu ne tire pas ensuite
        // Au volant, RT accelere ; LT freine tant qu'on avance, puis recule. On n'y tire pas, et le clic droit ferait sortir.
        static int lts; const int l2 = !car || !lt0 ? 0 : g_carV > (lts == 1 ? 2.f : 4.f) ? 1 : 2;
        if (l2 != lts) { lts = l2; if (l2) Log(l2 == 1 ? "LT : freine a %.1f km/h" : "LT : recule a %.1f km/h", g_carV); }
        if (l2) on[l2 == 1 ? (int)BREAK : (int)BACKWARD] = true;
        else {
            // Lunette : dans le jeu, un appui y entre et un autre en sort. Option ScopeHold : LT relache = sortie (faite par zoom.h).
            // Des que la lunette est ouverte, on lache le clic droit : il sert alors au souffle, sur RB.
            static bool latch, br, rb0; static DWORD brAt; const bool hold = g_scopeHold > .5f, rb = r.b[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER];
            if (lt0 && !menu && hold && g_scope) latch = true;
            if (!lt0 && latch) { latch = false; if (hold) InterlockedExchange(&g_scopeExit, 1); }
            if (lt0 && !menu && !latch) on[AIM] = true;
            if (!g_scope || menu || car) br = false; else if (rb && !rb0) { br = true; brAt = now; }
            if (br) { if (rb || now - brAt < 450) on[AIM] = true; else br = false; }       // moins de 0,3 s ferait sortir de la lunette
            rb0 = rb;
        }
        if ((rt1 && !rt0) || lt0) pick = false;

        const bool lb = r.b[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] && !menu;
        {   // Roue : LB tenu l'ouvre, le stick droit choisit, relacher LB selectionne.
            const Btn &b = g_btn[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER]; const float m = sqrtf(r.rx * r.rx + r.ry * r.ry);
            if (!wheelOn && lb && b.down && !b.menu && !lbUsed && (now - b.at >= 200 || m > 0.6f)) { wheelOn = lbUsed = true; g_wheelSel = -1; g_wheelOpen = true; }
            if (wheelOn) {
                if (m > 0.55f) {
                    float an = atan2f(r.rx, -r.ry); if (an < 0) an += 6.2831853f;
                    g_wheelSel = (int)floorf(an / (6.2831853f / N_SEC) + .5f) % N_SEC;
                }
                p.rx = p.ry = 0;        // la camera ne bouge pas pendant le choix
                bool combo = false; for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) if (r.b[i] && !g_btn[i].down) combo = true;
                if (!lb || combo) {
                    int k = g_wheelSel; g_wheelOpen = wheelOn = false;
                    if (!lb && !menu && k >= 0) { int a = g_sec[k].act; if (a != MEDKIT) g_pulse[a] = now + 80; else if (g_hp == 255) Say("Health is already full"); else if (g_hp) { healAt = now | 1; fullAt = 0; } wheelPick = a == THROW || a == GRENADES; }
                }
            }
        }
        for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) {
            Btn &b = g_btn[i];
            if (r.b[i] && !b.down) {
                int t = NONE, h = NONE;      // t seul : maintenu tel quel ; t + h : court / long
                const bool ud = i == SDL_GAMEPAD_BUTTON_DPAD_UP || i == SDL_GAMEPAD_BUTTON_DPAD_DOWN;
                // Molette : choix dans le menu Actions, la liste d'objets a lancer ou de grenades, zoom.
                const bool wheel = lt0 || pick || r.b[SDL_GAMEPAD_BUTTON_NORTH] || (lb && r.b[SDL_GAMEPAD_BUTTON_WEST]);
                if (menu) t = MenuAct(i, nav);
                else if (g_credits) t = i == SDL_GAMEPAD_BUTTON_SOUTH || i == SDL_GAMEPAD_BUTTON_EAST || i == SDL_GAMEPAD_BUTTON_START ? (int)A_SPACE : (int)NONE;
                else if (ud && g_scope && g_scopeZoom > .5f) { InterlockedExchange(&g_zoomCmd, i == SDL_GAMEPAD_BUTTON_DPAD_UP ? 1 : -1); t = NONE; }     // lunette : zoom
                else if (ud && wheel) t = i == SDL_GAMEPAD_BUTTON_DPAD_UP ? A_WHEELUP : A_WHEELDN;
                else if (i == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) lbUsed = false;
                else {
                    pick = false;
                    if (lb) { t = LbAct(i); pick = t == THROW || t == GRENADES; }
                    else switch (i) {
                        case SDL_GAMEPAD_BUTTON_SOUTH: t = JUMP; break;
                        case SDL_GAMEPAD_BUTTON_EAST: t = car ? NONE : (int)SNEAK; h = car ? NONE : (int)CRAWL; break;
                        case SDL_GAMEPAD_BUTTON_WEST: t = HIDE; h = RELOAD; break;
                        case SDL_GAMEPAD_BUTTON_NORTH: t = ACTION; break;
                        case SDL_GAMEPAD_BUTTON_LEFT_STICK: t = CROUCH; break;
                        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: t = car ? MINIMAP : WHISTLE; break;       // au volant, "siffler" klaxonne
                        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: t = car ? (int)WHISTLE : g_scope ? NONE : (int)MINIMAP; break;
                        case SDL_GAMEPAD_BUTTON_BACK: t = MAP; h = BRIEFING; break;
                        case SDL_GAMEPAD_BUTTON_START: t = A_ESC; break;
                        case SDL_GAMEPAD_BUTTON_DPAD_UP: t = HANDGUN; break;
                        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: t = SMG; break;
                        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: t = lt0 ? LEAN_L : GARROTTE; break;
                        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: t = lt0 ? LEAN_R : KNIFE; break;
                    }
                }
                if (lb && i != SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) lbUsed = true;
                b.down = true; b.menu = menu; b.tap = t; b.hold = h; b.held = false; b.at = now;
                if (t == A_DBLCLICK) { g_pulse[A_DBLCLICK] = now + 240; b.tap = NONE; }
            }
            if (!b.down) continue;
            if (r.b[i]) {
                if (b.hold != NONE && !b.held && now - b.at >= (DWORD)g_holdMs) b.held = true;
                if (b.hold == NONE) { if (b.tap != NONE && ((b.tap != A_CLICK && b.tap != A_ENTER) || menu)) on[b.tap] = true; }
                else if (b.held) on[b.hold] = true;
            } else {
                if (b.hold != NONE && !b.held) g_pulse[b.tap] = now + 80;
                if (i == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER && !b.menu && !menu && !lbUsed && now - b.at < (DWORD)g_holdMs)
                    g_pulse[INVENTORY] = now + 80;      // LB court : inventaire
                b.down = false;
            }
        }
        if (wheelPick) pick = true;
        if (healAt) {       // le jeu veut la touche tenue jusqu'au bout du soin : on la garde. N'importe quel bouton annule.
            bool any = lt0 || rt0 || menu; for (bool b : r.b) any |= b;
            if (g_hp != 255) fullAt = 0; else if (!fullAt) fullAt = now | 1;
            if (any || (LONG)(now - healAt) > 30000 || (fullAt && (LONG)(now - fullAt) > 300)) { Log("soin : %s apres %lu ms", any ? "annule" : fullAt ? "fini" : "abandonne", now - healAt); healAt = 0; }
            else on[MEDKIT] = true; }
        static bool med; if (on[MEDKIT] != med) { med = on[MEDKIT]; Log(med ? "touche de soin, vie %d / 255" : "touche de soin lachee, vie %d / 255", g_hp); }
        for (int a = 0; a < N_ACT; a++) if (g_pulse[a]) { if ((LONG)(g_pulse[a] - now) > 0) on[a] = true; else g_pulse[a] = 0; }
        if (on[A_DBLCLICK]) { DWORD left = g_pulse[A_DBLCLICK] - now; if (menu && (left > 160 || left <= 80)) on[A_CLICK] = true; }

        int dir = on[A_WHEELUP] ? 1 : on[A_WHEELDN] ? -1 : 0;
        if (dir && (dir != wheelDir || (LONG)(now - wheelAt) >= 0)) { p.wheel = dir; wheelAt = now + (dir != wheelDir ? 350 : 150); }
        wheelDir = dir;
        for (int a = 0; a < N_BIND; a++) if (on[a]) {
            WORD k = g_bind[a];
            if (k > 0 && k < 256) p.key[k] = true; else if (k == 0x101 || k == 0x102) p.mb[k - 0x101] = true;
        }
        if (on[A_CLICK]) p.mb[0] = true;
        if (on[A_ESC]) p.key[DIK_ESCAPE] = true;
        if (on[A_ENTER]) p.key[DIK_RETURN] = true;
        if (on[A_SPACE]) p.key[DIK_SPACE] = true;
        if (on[A_UP]) p.key[DIK_UP] = true;
        if (on[A_DOWN]) p.key[DIK_DOWN] = true;
        if (on[A_LEFT]) p.key[DIK_LEFT] = true;
        if (on[A_RIGHT]) p.key[DIK_RIGHT] = true;
        if (on[A_SHIFT]) p.key[DIK_LSHIFT] = true;
    }

    EnterCriticalSection(&g_cs);
    int w = g_pad.wheel + p.wheel; if (w > 3) w = 3; if (w < -3) w = -3;
    bool ping = p.rx || p.ry || w || memcmp(p.key, g_pad.key, sizeof p.key) || memcmp(p.mb, g_pad.mb, sizeof p.mb);
    g_pad = p; g_pad.wheel = live ? w : 0;
    if (ping) for (int i = 0; i < g_nEvents; i++) SetEvent(g_events[i]);
    LeaveCriticalSection(&g_cs);
}

#ifdef FAKE_PAD
static volatile bool g_testNav;
#endif
static DWORD WINAPI PadThread(void *) {
#ifdef FAKE_PAD
    // { debut ms, fin ms, bouton } ; -1 = LT, -2 = stick gauche en haut a droite
    static const struct { int t0, t1, b; const char *what; } sc[] = {
        { 300, 400, SDL_GAMEPAD_BUTTON_SOUTH, "A" }, { 500, 700, -3, "stick peu incline" }, { 800, 1000, -2, "stick a fond" },
        { 1100, 1200, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, "LB court" }, { 1400, 2000, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, "LB tenu" },
        { 1700, 1800, -6, "ROUE vers Throw" }, { 2100, 2200, SDL_GAMEPAD_BUTTON_DPAD_DOWN, "bas (liste)" },
        { 2300, 2450, -4, "RT (lance)" }, { 2600, 2700, SDL_GAMEPAD_BUTTON_DPAD_DOWN, "bas (mitraillette)" },
        { 3300, 3350, SDL_GAMEPAD_BUTTON_DPAD_DOWN, "MENU croix bas" }, { 3420, 3480, SDL_GAMEPAD_BUTTON_SOUTH, "MENU A apres croix" },
        { 3550, 3650, -3, "MENU stick gauche haut" }, { 3700, 3750, -5, "MENU stick droit" }, { 3800, 3860, SDL_GAMEPAD_BUTTON_SOUTH, "MENU A apres souris" },
        { 3900, 4000, SDL_GAMEPAD_BUTTON_EAST, "MENU B" }, { 4100, 4140, SDL_GAMEPAD_BUTTON_RIGHT_STICK, "MENU R3 : Controller" },
        { 4180, 4200, SDL_GAMEPAD_BUTTON_DPAD_DOWN, "croix bas" }, { 4230, 4250, SDL_GAMEPAD_BUTTON_DPAD_DOWN, "croix bas" }, { 4280, 4300, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, "croix droite" },
        { 4300, 4420, -7, "sticks a moitie" }, { 4460, 4600, SDL_GAMEPAD_BUTTON_EAST, "B ferme" },
        { 4700, 4760, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, "MENU RB" }, { 4780, 4895, -8, "clavier virtuel" }, { 4900, 5500, SDL_GAMEPAD_BUTTON_SOUTH, "MENU A garde pendant la fermeture" },
        { 5700, 5800, SDL_GAMEPAD_BUTTON_SOUTH, "A" },
        { 4940, 5100, -9, "date" }, { 5900, 6400, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, "LB tenu 2" }, { 6250, 6300, SDL_GAMEPAD_BUTTON_EAST, "LB + B, roue annulee" } };
    Sleep(300); LoadBinds(); DWORD t0 = GetTickCount(); bool said[32] = {};
    for (;;) {
        if (g_testNav) { Sleep(10); continue; }
        Raw r; memset(&r, 0, sizeof r); r.ok = true; int t = GetTickCount() - t0, n = 0;
        for (auto &e : sc) { if (t >= e.t0 && t < e.t1) {
            if (!said[n]) { said[n] = true; Log("SCENARIO %s", e.what); }
            if (e.b == -9) { g_kbOpen = false; g_editWin = true; g_dateX = 640; g_dateY = 657; g_dateH = 19; static bool s; if (!s && t > 5000) s = g_shot = true; } else if (e.b == -8) { static bool k; if (!k) { k = true; strcpy(g_kbTitle, "Profile name"); strcpy(g_kbText, "ALEXIS"); KbOpen(); } if (t > 4860) { static bool s; if (!s) s = g_shot = true; } } else if (e.b == -1) r.lt = 1; else if (e.b == -2) { r.lx = 0.7f; r.ly = -0.7f; } else if (e.b == -3) r.ly = t > 3000 ? -0.8f : -0.5f; else if (e.b == -5) r.rx = 1; else if (e.b == -7) { r.lx = 0.55f; r.rx = 0.7f; if (t > 4380) { static bool one; if (!one) one = g_shot = true; } } else if (e.b == -6) { r.rx = 0.59f; r.ry = 0.81f; if (t > 1770) { static bool two; if (!two) two = g_shot = true; } } else if (e.b == -4) r.rt = 1; else r.b[e.b] = true; } n++; }
        Translate(r); Sleep(4); if (t / 1000 != (t - 4) / 1000) Census();
    }
#endif
    // DirectInput/RawInput/WGI coupes : inutiles ici, et evite de repasser par nous-memes.
    SDL_SetHint(SDL_HINT_JOYSTICK_DIRECTINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_WGI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_GAMEINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    SDL_SetMainReady();
    if (!SDL_Init(SDL_INIT_GAMEPAD)) { Log("SDL_Init ECHEC : %s", SDL_GetError()); return 0; }
    Log("SDL3 pret (version %d)", SDL_GetVersion());
    SDL_Gamepad *gp = nullptr; DWORD scan = 0, prof = 0, cens = 0; int seen = -1;
    for (;;) {
        if ((LONG)(GetTickCount() - prof) >= 0) { LoadBinds(); prof = GetTickCount() + 2000; }
        if ((LONG)(GetTickCount() - cens) >= 0) { Census(); cens = GetTickCount() + 1000; }
        SDL_UpdateGamepads();
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        if (gp && !SDL_GamepadConnected(gp)) { Log("manette debranchee"); SDL_CloseGamepad(gp); gp = nullptr; }
        if (!gp && (LONG)(GetTickCount() - scan) >= 0) {
            scan = GetTickCount() + 1000;
            int nj = 0, n = 0;
            SDL_free(SDL_GetJoysticks(&nj));
            SDL_JoystickID *ids = SDL_GetGamepads(&n);
            if (nj != seen) { Log("peripheriques de jeu : %d, dont manettes reconnues : %d", nj, n); seen = nj; }
            for (int i = 0; i < n && !gp; i++) gp = SDL_OpenGamepad(ids[i]);
            SDL_free(ids);
            if (gp) Log("manette ouverte : %s", SDL_GetGamepadName(gp));
        }
        Raw r; memset(&r, 0, sizeof r);
        if (gp) {
            r.ok = true;
            for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) r.b[i] = SDL_GetGamepadButton(gp, (SDL_GamepadButton)i);
            auto ax = [&](SDL_GamepadAxis a) { return SDL_GetGamepadAxis(gp, a) / 32767.0f; };
            r.lx = ax(SDL_GAMEPAD_AXIS_LEFTX); r.ly = ax(SDL_GAMEPAD_AXIS_LEFTY);
            r.rx = ax(SDL_GAMEPAD_AXIS_RIGHTX); r.ry = ax(SDL_GAMEPAD_AXIS_RIGHTY);
            r.lt = ax(SDL_GAMEPAD_AXIS_LEFT_TRIGGER); r.rt = ax(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
            static bool first[SDL_GAMEPAD_BUTTON_COUNT];
            for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) if (r.b[i] && !first[i]) {
                first[i] = true; Log("1er appui bouton %s", SDL_GetGamepadStringForButton((SDL_GamepadButton)i)); }
        }
        Translate(r);
        Sleep(4);
    }
}

// ---------------------------------------------------------------- diagnostic
static unsigned RetOff(void *p) { return (unsigned)((char *)p - (char *)GetModuleHandleA(nullptr)); }

static const char *What(REFGUID g) {
    if (IsEqualGUID(g, GUID_SysMouse)) return "souris";
    if (IsEqualGUID(g, GUID_SysKeyboard)) return "clavier";
    return "autre";
}

// ---------------------------------------------------------------- peripherique
static bool Blocked();
struct Dev final : IDirectInputDevice8A {
    IDirectInputDevice8A *r; LONG ref; int kind; // 1 clavier, 2 souris
    HANDLE ev; bool prev[256]; bool prevMb[2];
    double fx, fy; LARGE_INTEGER last; bool saidState, saidData;
    DWORD seq;

    Dev(IDirectInputDevice8A *real, int k) : r(real), ref(1), kind(k), ev(0), fx(0), fy(0), saidState(0), saidData(0), seq(0) {
        memset(prev, 0, sizeof prev); memset(prevMb, 0, sizeof prevMb); QueryPerformanceCounter(&last);
    }
    // Mouvement de camera depuis la derniere lecture.
    void Move(LONG &dx, LONG &dy, LONG &dz) {
        LARGE_INTEGER n, f; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f);
        double dt = double(n.QuadPart - last.QuadPart) / f.QuadPart; last = n; if (dt > 0.05) dt = 0.05;
        EnterCriticalSection(&g_cs);
        float x = g_pad.rx, y = g_pad.ry; const float sp = g_pad.menu ? g_cursorSpeed : g_camSpeed, sy = g_pad.menu ? g_cursorSpeed : g_camSpeedY; dz = g_pad.wheel * 120; g_pad.wheel = 0;
        LeaveCriticalSection(&g_cs);
        if (!x) fx = 0;
        if (!y) fy = 0;
        fx += x * sp * dt; fy += y * sy * dt;
        dx = (LONG)fx; dy = (LONG)fy; fx -= dx; fy -= dy;
    }
    void SetEv(HANDLE h) {
        EnterCriticalSection(&g_cs);
        if (ev) for (int i = 0; i < g_nEvents; i++) if (g_events[i] == ev) { g_events[i] = g_events[--g_nEvents]; break; }
        ev = nullptr;
        if (h && g_nEvents < 8) { g_events[g_nEvents++] = h; ev = h; }
        LeaveCriticalSection(&g_cs);
    }

    STDMETHODIMP QueryInterface(REFIID i, void **o) override {
        if (IsEqualGUID(i, IID_IUnknown) || IsEqualGUID(i, IID_IDirectInputDevice8A)) { *o = this; AddRef(); return S_OK; }
        return r->QueryInterface(i, o);
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref); }
    STDMETHODIMP_(ULONG) Release() override {
        LONG n = InterlockedDecrement(&ref);
        if (!n) { SetEv(nullptr); r->Release(); delete this; }
        return n;
    }
    STDMETHODIMP GetCapabilities(LPDIDEVCAPS a) override { return r->GetCapabilities(a); }
    STDMETHODIMP EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA a, LPVOID b, DWORD c) override { return r->EnumObjects(a, b, c); }
    STDMETHODIMP GetProperty(REFGUID a, LPDIPROPHEADER b) override { return r->GetProperty(a, b); }
    STDMETHODIMP SetProperty(REFGUID a, LPCDIPROPHEADER b) override {
        HRESULT h = r->SetProperty(a, b);
        if (b && b->dwSize == sizeof(DIPROPDWORD))
            Log("%s SetProperty(%u) = %lu -> %08lx", kind == 1 ? "clavier" : "souris", (unsigned)(UINT_PTR)&a, ((const DIPROPDWORD *)b)->dwData, h);
        return h;
    }
    STDMETHODIMP Acquire() override { return r->Acquire(); }
    STDMETHODIMP Unacquire() override { return r->Unacquire(); }

    STDMETHODIMP GetDeviceState(DWORD cb, LPVOID d) override {
        Rehook();
        if (!saidState) { saidState = true; Log("%s lu par GetDeviceState(%lu), appel exe+%x", kind == 1 ? "clavier" : "souris", cb, RetOff(__builtin_return_address(0))); }
        HRESULT h = r->GetDeviceState(cb, d);
        if (FAILED(h) || !d) return h;
        if (kind == 1 && cb == 256) {
            EnterCriticalSection(&g_cs);
            for (int i = 0; i < 256; i++) if (g_pad.key[i]) ((BYTE *)d)[i] |= 0x80;
            LeaveCriticalSection(&g_cs);
        } else if (kind == 2 && cb >= sizeof(DIMOUSESTATE)) {
            DIMOUSESTATE *m = (DIMOUSESTATE *)d; LONG x, y, z; Move(x, y, z);
            m->lX += x; m->lY += y; m->lZ += z;
            EnterCriticalSection(&g_cs);
            for (int i = 0; i < 2; i++) if (g_pad.mb[i]) m->rgbButtons[i] |= 0x80;
            LeaveCriticalSection(&g_cs);
        }
        return h;
    }

    STDMETHODIMP GetDeviceData(DWORD cb, LPDIDEVICEOBJECTDATA d, LPDWORD n, DWORD fl) override {
        Rehook();
        if (!saidData) { saidData = true; Log("%s lu par GetDeviceData(%lu, max %lu, drapeaux %lu), appel exe+%x", kind == 1 ? "clavier" : "souris", cb, n ? *n : 0, fl, RetOff(__builtin_return_address(0))); }
        DWORD cap = n ? *n : 0;
        HRESULT h = r->GetDeviceData(cb, d, n, fl);
        if (FAILED(h) || !d || !n || (fl & DIGDD_PEEK) || cb < 16) return h;
        if (kind == 2 && *n) g_mouseAt = GetTickCount();     // vraie souris
        if (Blocked()) {    // on laisse passer les relachements, pour ne rien bloquer
            DWORD k = 0; for (DWORD i = 0; i < *n; i++) { DIDEVICEOBJECTDATA *e = (DIDEVICEOBJECTDATA *)((BYTE *)d + cb * i);
                if ((kind == 1 || e->dwOfs >= DIMOFS_BUTTON0) && !(e->dwData & 0x80)) { if (k != i) memmove((BYTE *)d + cb * k, e, cb); k++; } }
            *n = k;
        }
        auto put = [&](DWORD ofs, DWORD v) -> bool {
            if (*n >= cap) return false;
            DIDEVICEOBJECTDATA *e = (DIDEVICEOBJECTDATA *)((BYTE *)d + cb * *n);
#ifdef FAKE_PAD
            Log("  -> %s %02lx = %ld", kind == 1 ? "touche" : "souris", ofs, (long)v);
#endif
            memset(e, 0, cb); e->dwOfs = ofs; e->dwData = v; e->dwTimeStamp = GetTickCount(); e->dwSequence = ++seq;
            ++*n; return true;
        };
        if (kind == 1) {
            bool k[256]; EnterCriticalSection(&g_cs); memcpy(k, g_pad.key, sizeof k); LeaveCriticalSection(&g_cs);
            for (int i = 0; i < 256; i++) if (k[i] != prev[i]) { if (!put(i, k[i] ? 0x80 : 0)) break; prev[i] = k[i]; }
        } else if (kind == 2) {
            bool b[2]; EnterCriticalSection(&g_cs); memcpy(b, g_pad.mb, sizeof b); LeaveCriticalSection(&g_cs);
            if (NavClick()) b[0] = true;
            for (int i = 0; i < 2; i++) if (b[i] != prevMb[i]) { if (!put(DIMOFS_BUTTON0 + i, b[i] ? 0x80 : 0)) break; prevMb[i] = b[i]; }
            if (cap - *n >= 3) {
                LONG x, y, z; Move(x, y, z);
                if (x) put(DIMOFS_X, x);
                if (y) put(DIMOFS_Y, y);
                if (z) put(DIMOFS_Z, z);
            }
        }
        return h;
    }
    STDMETHODIMP SetDataFormat(LPCDIDATAFORMAT f) override {
        HRESULT h = r->SetDataFormat(f);
        Log("%s SetDataFormat taille %lu, %lu objets -> %08lx", kind == 1 ? "clavier" : "souris", f ? f->dwDataSize : 0, f ? f->dwNumObjs : 0, h);
        return h;
    }
    STDMETHODIMP SetEventNotification(HANDLE e) override {
        HRESULT h = r->SetEventNotification(e);
        Log("%s SetEventNotification(%p) -> %08lx", kind == 1 ? "clavier" : "souris", e, h);
        if (SUCCEEDED(h)) SetEv(e);
        return h;
    }
    STDMETHODIMP SetCooperativeLevel(HWND w, DWORD f) override {
        HRESULT h = r->SetCooperativeLevel(w, f);
        Log("%s SetCooperativeLevel drapeaux %lu -> %08lx", kind == 1 ? "clavier" : "souris", f, h);
        return h;
    }
    STDMETHODIMP GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA a, DWORD b, DWORD c) override { return r->GetObjectInfo(a, b, c); }
    STDMETHODIMP GetDeviceInfo(LPDIDEVICEINSTANCEA a) override { return r->GetDeviceInfo(a); }
    STDMETHODIMP RunControlPanel(HWND a, DWORD b) override { return r->RunControlPanel(a, b); }
    STDMETHODIMP Initialize(HINSTANCE a, DWORD b, REFGUID c) override { return r->Initialize(a, b, c); }
    STDMETHODIMP CreateEffect(REFGUID a, LPCDIEFFECT b, LPDIRECTINPUTEFFECT *c, LPUNKNOWN d) override { return r->CreateEffect(a, b, c, d); }
    STDMETHODIMP EnumEffects(LPDIENUMEFFECTSCALLBACKA a, LPVOID b, DWORD c) override { return r->EnumEffects(a, b, c); }
    STDMETHODIMP GetEffectInfo(LPDIEFFECTINFOA a, REFGUID b) override { return r->GetEffectInfo(a, b); }
    STDMETHODIMP GetForceFeedbackState(LPDWORD a) override { return r->GetForceFeedbackState(a); }
    STDMETHODIMP SendForceFeedbackCommand(DWORD a) override { return r->SendForceFeedbackCommand(a); }
    STDMETHODIMP EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK a, LPVOID b, DWORD c) override { return r->EnumCreatedEffectObjects(a, b, c); }
    STDMETHODIMP Escape(LPDIEFFESCAPE a) override { return r->Escape(a); }
    STDMETHODIMP Poll() override { return r->Poll(); }
    STDMETHODIMP SendDeviceData(DWORD a, LPCDIDEVICEOBJECTDATA b, LPDWORD c, DWORD d) override { return r->SendDeviceData(a, b, c, d); }
    STDMETHODIMP EnumEffectsInFile(LPCSTR a, LPDIENUMEFFECTSINFILECALLBACK b, LPVOID c, DWORD d) override { return r->EnumEffectsInFile(a, b, c, d); }
    STDMETHODIMP WriteEffectToFile(LPCSTR a, DWORD b, LPDIFILEEFFECT c, DWORD d) override { return r->WriteEffectToFile(a, b, c, d); }
    STDMETHODIMP BuildActionMap(LPDIACTIONFORMATA a, LPCSTR b, DWORD c) override { return r->BuildActionMap(a, b, c); }
    STDMETHODIMP SetActionMap(LPDIACTIONFORMATA a, LPCSTR b, DWORD c) override { return r->SetActionMap(a, b, c); }
    STDMETHODIMP GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA a) override { return r->GetImageInfo(a); }
};

struct DI final : IDirectInput8A {
    IDirectInput8A *r; LONG ref;
    DI(IDirectInput8A *x) : r(x), ref(1) {}
    STDMETHODIMP QueryInterface(REFIID i, void **o) override {
        if (IsEqualGUID(i, IID_IUnknown) || IsEqualGUID(i, IID_IDirectInput8A)) { *o = this; AddRef(); return S_OK; }
        return r->QueryInterface(i, o);
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref); }
    STDMETHODIMP_(ULONG) Release() override { LONG n = InterlockedDecrement(&ref); if (!n) { r->Release(); delete this; } return n; }
    STDMETHODIMP CreateDevice(REFGUID g, LPDIRECTINPUTDEVICE8A *o, LPUNKNOWN u) override {
        HRESULT h = r->CreateDevice(g, o, u);
        Log("CreateDevice(%s) -> %08lx", What(g), h);
        int k = IsEqualGUID(g, GUID_SysKeyboard) ? 1 : IsEqualGUID(g, GUID_SysMouse) ? 2 : 0;
        if (SUCCEEDED(h) && k) *o = new Dev(*o, k);
        return h;
    }
    STDMETHODIMP EnumDevices(DWORD a, LPDIENUMDEVICESCALLBACKA b, LPVOID c, DWORD d) override { return r->EnumDevices(a, b, c, d); }
    STDMETHODIMP GetDeviceStatus(REFGUID a) override { return r->GetDeviceStatus(a); }
    STDMETHODIMP RunControlPanel(HWND a, DWORD b) override { return r->RunControlPanel(a, b); }
    STDMETHODIMP Initialize(HINSTANCE a, DWORD b) override { return r->Initialize(a, b); }
    STDMETHODIMP FindDevice(REFGUID a, LPCSTR b, LPGUID c) override { return r->FindDevice(a, b, c); }
    STDMETHODIMP EnumDevicesBySemantics(LPCSTR a, LPDIACTIONFORMATA b, LPDIENUMDEVICESBYSEMANTICSCBA c, LPVOID d, DWORD e) override { return r->EnumDevicesBySemantics(a, b, c, d, e); }
    STDMETHODIMP ConfigureDevices(LPDICONFIGUREDEVICESCALLBACK a, LPDICONFIGUREDEVICESPARAMSA b, DWORD c, LPVOID d) override { return r->ConfigureDevices(a, b, c, d); }
};

// ---------------------------------------------------------------- exports
typedef HRESULT(WINAPI *Create_t)(HINSTANCE, DWORD, REFIID, LPVOID *, LPUNKNOWN);

static FARPROC Real(const char *n) {
    static HMODULE m;
    if (!m) { char p[MAX_PATH]; GetSystemDirectoryA(p, sizeof p); strcat(p, "\\dinput8.dll"); m = LoadLibraryA(p); }
    return m ? GetProcAddress(m, n) : nullptr;
}

static void Start() {
    static LONG once; if (InterlockedExchange(&once, 1)) return;
    char p[MAX_PATH];
    snprintf(p, sizeof p, "%s\\dtspad.log", g_dir); g_log = fopen(p, "w");
    if (!g_log) { char t[MAX_PATH]; GetTempPathA(sizeof t, t); snprintf(p, sizeof p, "%s\\dtspad.log", t); g_log = fopen(p, "w"); }
    snprintf(p, sizeof p, "%s\\dtspad.ini", g_dir);
    g_dead = g_deadL = IniF("DeadZone", g_dead, p);             // ancien reglage commun aux deux sticks
    g_camSpeedY = IniF("CameraSpeed", g_camSpeedY, p);
    for (auto &o : g_opt) { *o.v = IniF(o.key, *o.v, p); if (*o.v < o.lo) *o.v = o.lo; if (*o.v > o.hi) *o.v = o.hi; }
    Log("dtspad " VERSION " - camera %g / %g, zones mortes %g / %g, inverser Y %g", g_camSpeed, g_camSpeedY, g_deadL, g_dead, g_invertY);
    CloseHandle(CreateThread(nullptr, 0, PadThread, nullptr, 0, nullptr));
}

extern "C" HRESULT WINAPI My_DirectInput8Create(HINSTANCE i, DWORD v, REFIID id, LPVOID *o, LPUNKNOWN u) {
    Create_t f = (Create_t)Real("DirectInput8Create");
    if (!f) return DIERR_GENERIC;
    HRESULT h = f(i, v, id, o, u);
    if (SUCCEEDED(h) && IsEqualGUID(id, IID_IDirectInput8A)) {
        Start(); Log("surveillance des images : %s", HookImports() ? "ok" : "ECHEC, menus non detectes");
        Log("DirectInput8Create version %lx -> %08lx", v, h);
        *o = new DI((IDirectInput8A *)*o);
    }
    return h;
}
#ifdef FAKE_PAD     // pour test_native.cpp : une image du jeu, un ordre de navigation
static void Raw32(const char *n, const DWORD *p, int w, int h) { if (FILE *f = fopen(n, "wb")) { const int d[2] = { w, h }; fwrite(d, 4, 2, f); fwrite(p, 4, w * h, f); fclose(f); } }
extern "C" __declspec(dllexport) void TestDump(int what) {     // images de nos ecrans, sans DirectX
    g_testNav = true; g_nFrame += 100; Nav(); char n[32]; snprintf(n, sizeof n, "dump%d.raw", what);
    if (!what) { printf("credits : %d, inventaire : %d\n", g_credits, g_inv.ok); for (int i = 0; i < N_SEC; i++) { const InvSlot &o = g_inv.s[i]; printf("  %-20s %d x%d  %d/%d  %s\n", g_sec[i].full, o.has, o.count, o.clip, o.res, o.name); } }
    if (what < 2) { const int S = 690; if (!g_w.size) WheelBuild(S); WheelText(); DWORD *o = (DWORD *)malloc(S * S * 4); const int sel = what ? S_MINES + 5 : S_SMG;
        for (int i = 0; i < S * S; i++) o[i] = g_w.id[i] == sel ? g_w.hi[i] : g_w.norm[i];
        WheelCenter(o, S, sel); Raw32(n, o, S, S); free(o); }
    const bool cfg = what != 3; Panel &p = cfg ? g_p : g_k; g_cfgPage = what == 4 ? 1 : what == 5 ? 2 : 0; g_cfgRow = what == 2 ? (int)N_MAIN + 1 : what == 5 ? (int)CH_GIVE : 0; if (what == 5) g_chOn[CH_GOD] = g_chOn[CH_AMMO] = g_chOn[CH_CARS] = true;
    if (what >= 2) { p.W = cfg ? P_W : K_W; p.H = cfg ? P_H : K_H; p.px = (DWORD *)malloc(p.W * p.H * 4); if (cfg) PanelBuild(1); else { strcpy(g_kbTitle, "Save name"); strcpy(g_kbText, "Lightning 2"); KbBuild(1); } Raw32(n, p.px, p.W, p.H); p.W = 0; }
}
static void __fastcall FakeScope(void *s, void *, void *a, int) { BYTE *p = (BYTE *)s; *(void **)(p + 0x338) = a; p[0x33c] = a != nullptr; }
extern "C" __declspec(dllexport) int TestZoom(void *ctl, void *w, int cmd) { if (!cmd) { ZoomFrame(); o_Scope = FakeScope; My_Scope(ctl, nullptr, w, 0); } else { g_zoomCmd = cmd; ZoomFrame(); } return g_scope; }
// Regles du jeu rejouees : clic droit = entrer ; dans la lunette, clic < 0,3 s = sortir, > 0,3 s = souffle, relache = fin du souffle.
extern "C" __declspec(dllexport) void TestScope(void *ctl, void *w) {
    g_testNav = true; Sleep(50); g_hwCursor = g_credits = g_car = false; g_nFrame += 100; BYTE *p = (BYTE *)ctl;
    static const struct { int ms; bool lt, rb; const char *what; } a[] = { { 100, false, false, "debut" }, { 500, true, false, "LT tenu" }, { 100, true, true, "RB court (100 ms)" }, { 700, true, false, "RB relache" }, { 1000, true, true, "RB tenu 1 s" }, { 400, true, false, "RB relache" }, { 400, false, false, "LT relache" },
        { 100, true, false, "LT court" }, { 400, false, false, "relache" }, { 300, true, true, "LT + RB ensemble" }, { 600, false, false, "tout relache" } };
    for (int mode = 1; mode >= 0; mode--) { g_scopeHold = (float)mode; printf("  -- LT tenu : %s\n", mode ? "oui" : "non"); bool rmb = false, breath = false; DWORD dn = 0; My_Scope(ctl, nullptr, nullptr, 1);
        for (auto &e : a) { printf("  %-20s :", e.what); const DWORD t0 = GetTickCount();
            while (GetTickCount() - t0 < (DWORD)e.ms) { Raw r; memset(&r, 0, sizeof r); r.ok = true; r.lt = e.lt; r.b[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = e.rb; Translate(r); const bool now = g_pad.mb[1], in = p[0x33c] != 0; const DWORD t = GetTickCount();
                if (now && !rmb) { if (!in) { My_Scope(ctl, nullptr, w, 1); printf(" ENTRE"); dn = 0; } else dn = t; }
                if (now && in && dn && !breath && t - dn > 300) { breath = true; printf(" souffle"); }
                if (!now && rmb) { if (breath) { breath = false; printf(" fin-souffle"); } else if (in && dn && t - dn < 300) { My_Scope(ctl, nullptr, nullptr, 1); printf(" SORT(clic)"); } dn = 0; }
                rmb = now; const bool was = p[0x33c] != 0; ZoomFrame(); if (was && !p[0x33c]) { breath = false; printf(" SORT"); } Sleep(10); }
            if (g_pad.key[g_bind[MINIMAP]]) printf(" CARTE"); puts(""); } }
    g_scopeHold = 1;
}
extern "C" __declspec(dllexport) void TestAssists(int on) { g_scopeZoom = g_scopeHold = (float)on; }
extern "C" __declspec(dllexport) int TestCar() { CarRead(); return g_car ? (int)(g_carV + .5f) : -1; }
extern "C" __declspec(dllexport) void TestHeal() {       // roue : LB, stick droit sur les soins, relacher
    g_testNav = true; Sleep(50); g_hwCursor = g_credits = g_car = g_scope = false; g_nFrame += 100; const float an = S_MEDKIT * 6.2831853f / N_SEC;
    auto go = [&](int ms, bool lb, bool b, bool stick) { const DWORD t0 = GetTickCount(); while (GetTickCount() - t0 < (DWORD)ms) { Raw r; memset(&r, 0, sizeof r); r.ok = true; r.b[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = lb; r.b[SDL_GAMEPAD_BUTTON_EAST] = b; if (stick) { r.rx = sinf(an); r.ry = -cosf(an); } Translate(r); Sleep(5); } return g_pad.key[g_bind[MEDKIT]] ? "SOIN" : "-"; };
    for (int k = 0; k < 3; k++) { g_hp = k == 2 ? 255 : 100; *g_toast = 0; printf("  roue soins, vie %d : tenue %s", g_hp, go(400, true, false, true)); printf(", lachee %s", go(50, false, false, true)); printf(", 3 s apres %s", go(3000, false, false, false));
        if (k == 0) { g_hp = 255; printf(", vie pleine %s", go(100, false, false, false)); printf(", puis %s", go(500, false, false, false)); } if (k == 1) { printf(", bouton B %s", go(50, false, true, false)); go(400, false, false, false); } printf("  %s\n", g_toast); }
}
extern "C" __declspec(dllexport) void TestDrive() {   // conduite : touches envoyees selon les gachettes, le stick et la vitesse
    static const struct { const char *what; bool car; float v, lt, rt, lx, ly; bool b, y, rb = false, rs = false; } t[] = { { "a pied LT RT", false, 0, 1, 1, 0, 0, false, false }, { "RT", true, 0, 0, 1, 0, 0, false, false }, { "RT + stick a gauche et en haut", true, 30, 0, 1, -.7f, -.7f, false, false },
        { "LT a 40 km/h", true, 40, 1, 0, 0, 0, false, false }, { "LT a 1 km/h", true, 1, 1, 0, 0, 0, false, false }, { "LT tenu, recule a 10", true, -10, 1, 0, 0, 0, false, false }, { "rien", true, 10, 0, 0, 0, 0, false, false }, { "LT de nouveau, recule a 10", true, -10, 1, 0, 0, 0, false, false }, { "LT de nouveau a 10", true, 10, 1, 0, 0, 0, false, false },
        { "B", true, 30, 0, 0, 0, 0, true, false }, { "Y", true, 30, 0, 0, 0, 0, false, true }, { "RB", true, 30, 0, 0, 0, 0, false, false, true }, { "clic stick droit", true, 30, 0, 0, 0, 0, false, false, false, true }, { "a pied RB", false, 0, 0, 0, 0, 0, false, false, true }, { "a pied clic stick droit", false, 0, 0, 0, 0, 0, false, false, false, true },
        { "a pied, stick en haut", false, 0, 0, 0, 0, -1, false, false } };
    static const char *n[N_ACT] = { "AVANT", "ARRIERE", "GAUCHE", "DROITE" }; n[BREAK] = "FREIN"; n[ACTION] = "ACTION"; n[SNEAK] = "FURTIF"; n[WHISTLE] = "KLAXON"; n[MINIMAP] = "TAILLE_CARTE"; g_testNav = true; Sleep(50); g_hwCursor = g_credits = false; g_nFrame += 100;
    g_scope = false; for (auto &e : t) { Raw r; memset(&r, 0, sizeof r); r.ok = true; r.lt = e.lt; r.rt = e.rt; r.lx = e.lx; r.ly = e.ly; r.b[SDL_GAMEPAD_BUTTON_EAST] = e.b; r.b[SDL_GAMEPAD_BUTTON_NORTH] = e.y; r.b[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = e.rb; r.b[SDL_GAMEPAD_BUTTON_RIGHT_STICK] = e.rs; g_car = e.car; g_carV = e.v; Translate(r); Sleep(20); Translate(r);
        printf("  %-32s :", e.what); for (int i = 0; i < N_BIND; i++) if (n[i] && g_bind[i] < 256 && g_pad.key[g_bind[i]]) printf(" %s", n[i]); if (g_pad.mb[0]) printf(" CLIC_G"); if (g_pad.mb[1]) printf(" CLIC_D"); puts(""); }
    g_car = false;
}
static void __fastcall FakeMove(DWORD a, void *, const float *p, const float *) { printf("    deplace en %.1f %.1f %.1f\n", p[0], p[1], p[2]); float *m = (float *)Rd(Rd(a + 0x34) + 0xf8); memcpy(m + 12, p, 12); }
static void __fastcall FakeLua(DWORD, void *, const char *s) { printf("    lua (%u) : %s\n", (unsigned)strlen(s), s); const DWORD a = Rd(Rd(Rd(0x851cdc) + 0x19c) + 0xd0); for (int i = 0; i < 18; i++) if (!Rd(a + 0x88c + i * 4)) { *(DWORD *)(a + 0x88c + i * 4) = 1; break; } }
extern "C" __declspec(dllexport) void TestCheat(DWORD tog, DWORD act, int gift) {      // applique, menu puis jeu
    g_chMove = FakeMove; g_chLua = FakeLua; for (int i = 0; i < N_TOG; i++) g_chOn[i] = tog >> i & 1;
    if (gift >= 0) g_chGive[gift]++;
    g_chDo = act; ChFrame(true); ChFrame(false); Sleep(330); ChFrame(false); printf("    message : %s, reste %lx\n", g_toast, (long)g_chDo); *g_toast = 0; }
// Appuis dans la page : renvoie la ligne, les interrupteurs et les actions
extern "C" __declspec(dllexport) void TestPage(int page, const char *keys) {
    g_cfgOpen = true; g_cfgPage = page; g_cfgRow = 0; DWORD t = 1000; for (auto &x : g_chOn) x = false; g_chDo = 0; for (auto &x : g_chGive) x = 0;
    for (; *keys; keys++) { Raw r; memset(&r, 0, sizeof r); CfgInput(r, true, t += 50); const char k = *keys;
        r.b[k == 'u' ? SDL_GAMEPAD_BUTTON_DPAD_UP : k == 'd' ? SDL_GAMEPAD_BUTTON_DPAD_DOWN : k == 'l' ? SDL_GAMEPAD_BUTTON_DPAD_LEFT : k == 'r' ? SDL_GAMEPAD_BUTTON_DPAD_RIGHT : k == 'A' ? SDL_GAMEPAD_BUTTON_SOUTH : k == 'B' ? SDL_GAMEPAD_BUTTON_EAST : k == 'L' ? SDL_GAMEPAD_BUTTON_LEFT_SHOULDER : SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = true; CfgInput(r, true, t += 50);
        DWORD o = 0; for (int i = 0; i < N_TOG; i++) o |= (DWORD)g_chOn[i] << i; printf("  %c: page %d ligne %d oui %lx actions %lx objet %d sur %d |", k, g_cfgPage, g_cfgRow, o, (long)g_chDo, g_chGift, g_chSure); }
    puts(""); g_cfgOpen = false; for (auto &x : g_chOn) x = false; g_chDo = 0; for (auto &x : g_chGive) x = 0; }
extern "C" __declspec(dllexport) int TestKb(int cmd) { if (cmd) g_kbCmd = cmd; return (g_kbOpen ? 1 : 0) | (g_editWin ? 2 : 0); }
extern "C" __declspec(dllexport) int TestFrame(int cmd) { g_testNav = g_hwCursor = g_navPad = true; g_padAt = GetTickCount() | 1; g_nFrame++; if (cmd) g_navCmd = cmd; Rehook(); return g_uiKind | (NavClick() ? 256 : 0); }
#endif
extern "C" HRESULT WINAPI My_DllCanUnloadNow() { return S_FALSE; }
extern "C" HRESULT WINAPI My_DllGetClassObject(REFCLSID a, REFIID b, LPVOID *c) {
    typedef HRESULT(WINAPI *F)(REFCLSID, REFIID, LPVOID *); F f = (F)Real("DllGetClassObject");
    return f ? f(a, b, c) : CLASS_E_CLASSNOTAVAILABLE;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) {
        g_self = h; DisableThreadLibraryCalls(h);
        InitializeCriticalSection(&g_cs); InitializeCriticalSection(&g_logcs);
        GetModuleFileNameA(h, g_dir, sizeof g_dir); char *s = strrchr(g_dir, '\\'); if (s) *s = 0;
        HookImports();
    }
    return TRUE;
}
