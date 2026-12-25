// Mini "jeu" : lit clavier et souris comme Truth.exe pourrait le faire (etat + tampon).
#define DIRECTINPUT_VERSION 0x0800
#define INITGUID
#include <windows.h>
#include <dinput.h>
#include <stdio.h>
int main() {
    IDirectInput8A *di = 0;
    HRESULT h = DirectInput8Create(GetModuleHandle(0), 0x800, IID_IDirectInput8A, (void **)&di, 0);
    printf("create %08lx\n", h); if (FAILED(h)) return 1;
    HWND w = CreateWindowA("STATIC", "t", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 200, 0, 0, 0, 0);
    SetForegroundWindow(w);
    IDirectInputDevice8A *k = 0, *m = 0;
    di->CreateDevice(GUID_SysKeyboard, &k, 0); di->CreateDevice(GUID_SysMouse, &m, 0);
    k->SetDataFormat(&c_dfDIKeyboard); m->SetDataFormat(&c_dfDIMouse);
    DIPROPDWORD p = { { sizeof p, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, 64 };
    k->SetProperty(DIPROP_BUFFERSIZE, &p.diph); m->SetProperty(DIPROP_BUFFERSIZE, &p.diph);
    k->SetCooperativeLevel(w, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE); m->SetCooperativeLevel(w, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE);
    HANDLE ev = CreateEvent(0, 0, 0, 0); m->SetEventNotification(ev);
    printf("acquire %08lx %08lx\n", k->Acquire(), m->Acquire());
    long sx = 0, bx = 0, bz = 0; int wDown = 0, evK = 0, evB = 0, woke = 0;
    DWORD t = GetTickCount();
    for (int i = 0; GetTickCount() - t < 4000; i++) {
        MSG q; while (PeekMessage(&q, 0, 0, 0, PM_REMOVE)) DispatchMessage(&q);
        if (i & 1) {
            BYTE s[256]; if (SUCCEEDED(k->GetDeviceState(256, s)) && (s[DIK_W] & 0x80) && (s[DIK_SPACE] & 0x80)) wDown++;
            DIMOUSESTATE ms; if (SUCCEEDED(m->GetDeviceState(sizeof ms, &ms))) sx += ms.lX;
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
