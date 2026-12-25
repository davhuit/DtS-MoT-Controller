// Manette pour Death to Spies: Moment of Truth - preuve de concept.
// dinput8.dll "proxy" : transmet tout au vrai DirectInput et ajoute la manette
// (SDL3) sous forme de touches et de mouvements de souris.
// Ne modifie aucun fichier du jeu. Journal : dtspad.log, a cote de la DLL.
#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800
#define INITGUID
#include <windows.h>
#include <dinput.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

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
static float g_camSpeed = 900, g_dead = 0.20f, g_curve = 1.6f;
static int g_invertY = 0;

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
};
static Pad g_pad;
static HANDLE g_events[8];
static int g_nEvents;

struct Raw { bool b[SDL_GAMEPAD_BUTTON_COUNT]; float lx, ly, rx, ry, lt, rt; bool ok; };

static bool Focused() {
#ifdef FAKE_PAD
    return true;
#else
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
#endif
}

static void Radial(float &x, float &y, float curve) {
    float m = sqrtf(x * x + y * y);
    if (m <= g_dead) { x = y = 0; return; }
    float n = (m - g_dead) / (1 - g_dead); if (n > 1) n = 1;
    n = powf(n, curve); x = x / m * n; y = y / m * n;
}

static void Translate(Raw r) {
    static bool up0, dn0; static DWORD wheelAt;
    Pad p; memset(&p, 0, sizeof p);
    if (r.ok && Focused()) {
        float x = r.lx, y = r.ly; Radial(x, y, 1);
        // 8 directions
        if (x || y) {
            float m = sqrtf(x * x + y * y);
            if (y / m < -0.38f) p.key[DIK_W] = 1;
            if (y / m >  0.38f) p.key[DIK_S] = 1;
            if (x / m < -0.38f) p.key[DIK_A] = 1;
            if (x / m >  0.38f) p.key[DIK_D] = 1;
        }
        p.rx = r.rx; p.ry = r.ry; Radial(p.rx, p.ry, g_curve);
        if (g_invertY) p.ry = -p.ry;
        p.mb[0] = r.rt > 0.35f; p.mb[1] = r.lt > 0.35f;
        static const struct { int b, k; } map[] = {
            { SDL_GAMEPAD_BUTTON_SOUTH, DIK_SPACE },          // sauter / grimper
            { SDL_GAMEPAD_BUTTON_EAST, DIK_C },               // s'accroupir
            { SDL_GAMEPAD_BUTTON_WEST, DIK_R },               // recharger
            { SDL_GAMEPAD_BUTTON_NORTH, DIK_E },              // menu Actions
            { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, DIK_F },
            { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, DIK_V },
            { SDL_GAMEPAD_BUTTON_LEFT_STICK, DIK_CAPITAL },   // courir / marcher
            { SDL_GAMEPAD_BUTTON_RIGHT_STICK, DIK_B },        // jumelles
            { SDL_GAMEPAD_BUTTON_START, DIK_ESCAPE },
            { SDL_GAMEPAD_BUTTON_BACK, DIK_M },               // carte
            { SDL_GAMEPAD_BUTTON_DPAD_LEFT, DIK_TAB },        // mini-carte
            { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, DIK_I },         // inventaire
        };
        for (auto &m : map) if (r.b[m.b]) p.key[m.k] = 1;
        bool up = r.b[SDL_GAMEPAD_BUTTON_DPAD_UP], dn = r.b[SDL_GAMEPAD_BUTTON_DPAD_DOWN];
        DWORD now = GetTickCount();
        if ((up && !up0) || (dn && !dn0)) { p.wheel = up ? 1 : -1; wheelAt = now + 350; }
        else if ((up || dn) && (LONG)(now - wheelAt) >= 0) { p.wheel = up ? 1 : -1; wheelAt = now + 150; }
        up0 = up; dn0 = dn;
    } else up0 = dn0 = false;

    EnterCriticalSection(&g_cs);
    int w = g_pad.wheel + p.wheel; if (w > 3) w = 3; if (w < -3) w = -3;
    bool ping = p.rx || p.ry || w || memcmp(p.key, g_pad.key, sizeof p.key) || memcmp(p.mb, g_pad.mb, sizeof p.mb);
    g_pad = p; g_pad.wheel = (r.ok && Focused()) ? w : 0;
    if (ping) for (int i = 0; i < g_nEvents; i++) SetEvent(g_events[i]);
    LeaveCriticalSection(&g_cs);
}

static DWORD WINAPI PadThread(void *) {
#ifdef FAKE_PAD
    for (;;) {
        Raw r; memset(&r, 0, sizeof r); r.ok = true;
        r.ly = -1; r.rx = 1; r.rt = 1; r.b[SDL_GAMEPAD_BUTTON_SOUTH] = true; r.b[SDL_GAMEPAD_BUTTON_DPAD_UP] = true;
        if ((GetTickCount() / 1000) & 1) { memset(&r, 0, sizeof r); r.ok = true; }
        Translate(r); Sleep(4);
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
    SDL_Gamepad *gp = nullptr; DWORD scan = 0; int seen = -1;
    for (;;) {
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
        float x = g_pad.rx, y = g_pad.ry; dz = g_pad.wheel * 120; g_pad.wheel = 0;
        LeaveCriticalSection(&g_cs);
        if (!x) fx = 0;
        if (!y) fy = 0;
        fx += x * g_camSpeed * dt; fy += y * g_camSpeed * dt;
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
        if (!saidData) { saidData = true; Log("%s lu par GetDeviceData(%lu, max %lu, drapeaux %lu), appel exe+%x", kind == 1 ? "clavier" : "souris", cb, n ? *n : 0, fl, RetOff(__builtin_return_address(0))); }
        DWORD cap = n ? *n : 0;
        HRESULT h = r->GetDeviceData(cb, d, n, fl);
        if (FAILED(h) || !d || !n || (fl & DIGDD_PEEK) || cb < 16) return h;
        auto put = [&](DWORD ofs, DWORD v) -> bool {
            if (*n >= cap) return false;
            DIDEVICEOBJECTDATA *e = (DIDEVICEOBJECTDATA *)((BYTE *)d + cb * *n);
            memset(e, 0, cb); e->dwOfs = ofs; e->dwData = v; e->dwTimeStamp = GetTickCount(); e->dwSequence = ++seq;
            ++*n; return true;
        };
        if (kind == 1) {
            bool k[256]; EnterCriticalSection(&g_cs); memcpy(k, g_pad.key, sizeof k); LeaveCriticalSection(&g_cs);
            for (int i = 0; i < 256; i++) if (k[i] != prev[i]) { if (!put(i, k[i] ? 0x80 : 0)) break; prev[i] = k[i]; }
        } else if (kind == 2) {
            bool b[2]; EnterCriticalSection(&g_cs); memcpy(b, g_pad.mb, sizeof b); LeaveCriticalSection(&g_cs);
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
    g_camSpeed = IniF("CameraSpeed", g_camSpeed, p); g_dead = IniF("DeadZone", g_dead, p);
    g_curve = IniF("CameraCurve", g_curve, p); g_invertY = IniF("InvertY", 0, p) != 0;
    if (g_dead < 0) g_dead = 0;
    if (g_dead > 0.9f) g_dead = 0.9f;
    Log("dtspad 0.0.1 (preuve de concept) - camera %g, zone morte %g, inverser Y %d", g_camSpeed, g_dead, g_invertY);
    CloseHandle(CreateThread(nullptr, 0, PadThread, nullptr, 0, nullptr));
}

extern "C" HRESULT WINAPI My_DirectInput8Create(HINSTANCE i, DWORD v, REFIID id, LPVOID *o, LPUNKNOWN u) {
    Create_t f = (Create_t)Real("DirectInput8Create");
    if (!f) return DIERR_GENERIC;
    HRESULT h = f(i, v, id, o, u);
    if (SUCCEEDED(h) && IsEqualGUID(id, IID_IDirectInput8A)) {
        Start(); Log("DirectInput8Create version %lx -> %08lx", v, h);
        *o = new DI((IDirectInput8A *)*o);
    }
    return h;
}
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
    }
    return TRUE;
}
