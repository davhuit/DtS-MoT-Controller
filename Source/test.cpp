// Mini "jeu" : lit clavier et souris comme Truth.exe pourrait le faire (etat + tampon).
#define DIRECTINPUT_VERSION 0x0800
#define INITGUID
#include <windows.h>
#include <dinput.h>
#include <d3d9.h>
#include <d3dx9tex.h>
#include <stdio.h>
static void *vtSaved;
int main() {
    IDirectInput8A *di = 0;
    HRESULT h = DirectInput8Create(GetModuleHandle(0), 0x800, IID_IDirectInput8A, (void **)&di, 0);
    DWORD t0 = GetTickCount() + 300;   // depart du scenario de la fausse manette
    printf("create %08lx\n", h); if (FAILED(h)) return 1;
    HWND w = CreateWindowA("STATIC", "t", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 200, 0, 0, 0, 0);
    SetForegroundWindow(w);
    IDirectInputDevice8A *k = 0, *m = 0;
    di->CreateDevice(GUID_SysKeyboard, &k, 0); di->CreateDevice(GUID_SysMouse, &m, 0);
    k->SetDataFormat(&c_dfDIKeyboard); m->SetDataFormat(&c_dfDIMouse);
    DIPROPDWORD p = { { sizeof p, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, 64 };
    k->SetProperty(DIPROP_BUFFERSIZE, &p.diph); m->SetProperty(DIPROP_BUFFERSIZE, &p.diph);
    k->SetCooperativeLevel(w, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE); m->SetCooperativeLevel(w, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE);
    // Curseur du jeu : charge comme Truth.exe, "dessine" entre 3,2 s et 5,2 s.
    IDirect3DDevice9 *dev = 0; IDirect3DTexture9 *cur = 0;
    if (FILE *f = fopen("cursor.dds", "rb")) {
        static BYTE b[8192]; UINT n = fread(b, 1, sizeof b, f); fclose(f);
        D3DPRESENT_PARAMETERS pp = {}; pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.BackBufferWidth = 1280; pp.BackBufferHeight = 720; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.MultiSampleType = D3DMULTISAMPLE_4_SAMPLES;
        IDirect3D9 *d3 = Direct3DCreate9(D3D_SDK_VERSION);
        HRESULT a = d3 ? d3->CreateDevice(0, D3DDEVTYPE_HAL, w, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev) : E_FAIL;
        if (dev) vtSaved = (*(void ***)dev)[65];
        if (dev) { HRESULT c = D3DXCreateTextureFromFileInMemoryEx(dev, b, n, D3DX_DEFAULT, D3DX_DEFAULT, 1, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, 0, 0, &cur);
            printf("d3d %08lx image %08lx\n", a, c); } else printf("d3d %08lx\n", a);
    }
    IDirect3DTexture9 *fx[3] = {}; static const char *fn[3] = { "noise.tga", "lines.tga", "oldnoise.tga" };     // filtre des menus, si les images sont la
    for (int i = 0; dev && i < 3; i++) if (FILE *f = fopen(fn[i], "rb")) { static BYTE b[200000]; UINT n = fread(b, 1, sizeof b, f); fclose(f); D3DXCreateTextureFromFileInMemoryEx(dev, b, n, D3DX_DEFAULT, D3DX_DEFAULT, 1, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, 0, 0, &fx[i]); }
    HANDLE ev = CreateEvent(0, 0, 0, 0); m->SetEventNotification(ev);
    printf("acquire %08lx %08lx\n", k->Acquire(), m->Acquire());
    long sx = 0, bx = 0, bz = 0; int wDown = 0, evK = 0, evB = 0, woke = 0;
    DWORD t = GetTickCount();
    for (int i = 0; GetTickCount() - t < 7000; i++) {
        MSG q; while (PeekMessage(&q, 0, 0, 0, PM_REMOVE)) DispatchMessage(&q);
        { DWORD e = GetTickCount() - t0; bool want = dev && cur && e > 3200 && e < 5200 && e < 0x7fffffff;
          static void *orig65; void **vt = dev ? *(void ***)dev : 0; static bool wiped;
          if (dev && !orig65) orig65 = vtSaved;
          if (dev && e > 1500 && e < 5000 && !wiped) { wiped = true; DWORD o; VirtualProtect(&vt[65], 4, PAGE_EXECUTE_READWRITE, &o); vt[65] = orig65; puts("table remise a zero"); }
          if (dev && !want) { dev->Clear(0, 0, D3DCLEAR_TARGET, 0xff7a8a70, 1, 0); dev->Present(0, 0, 0, 0); }
          static bool froze; if (want && e > 4115 && !froze) { froze = true; Sleep(120); puts("jeu fige"); }
          if (want) { dev->BeginScene(); dev->SetTexture(0, cur); struct V { float x, y, z, w; } v[4] = { { 100, 50, 0, 1 }, { 132, 50, 0, 1 }, { 100, 82, 0, 1 }, { 132, 82, 0, 1 } };
              dev->SetFVF(D3DFVF_XYZRHW); dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof v[0]); for (auto *t : fx) if (t) dev->SetTexture(0, t);
              dev->SetTexture(0, 0); dev->EndScene(); dev->Present(0, 0, 0, 0); } }
        if (i & 1) {
            BYTE s[256]; if (SUCCEEDED(k->GetDeviceState(256, s)) && (s[DIK_W] & 0x80) && (s[DIK_SPACE] & 0x80)) wDown++;
            DIMOUSESTATE ms; if (SUCCEEDED(m->GetDeviceState(sizeof ms, &ms))) { sx += ms.lX; if (ms.lZ) printf("%lu molette %ld\n", GetTickCount(), ms.lZ); }
        } else {
            DIDEVICEOBJECTDATA d[32]; DWORD n = 32;
            if (SUCCEEDED(k->GetDeviceData(sizeof d[0], d, &n, 0))) for (DWORD j = 0; j < n; j++) { evK++; if (evK < 7) printf("touche %02lx %02lx\n", d[j].dwOfs, d[j].dwData); }
            n = 32;
            if (SUCCEEDED(m->GetDeviceData(sizeof d[0], d, &n, 0))) for (DWORD j = 0; j < n; j++) {
                if (d[j].dwOfs == DIMOFS_X) bx += (long)d[j].dwData;
                if (d[j].dwOfs == DIMOFS_Z) bz += (long)d[j].dwData;
                if (d[j].dwOfs == DIMOFS_BUTTON0) evB++;
            }
        }
        if (WaitForSingleObject(ev, 16) == WAIT_OBJECT_0) woke++;
    }
    printf("etat: W+Espace %d images, X %ld | tampon: %d ev. clavier, X %ld, Z %ld, clic %d | reveils %d\n", wDown, sx, evK, bx, bz, evB, woke);
    k->Unacquire(); k->Release(); m->Release(); di->Release(); puts("fin propre");
}
