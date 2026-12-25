// Vraie ligne CONTROLLER dans le menu Controls du jeu (menu principal et pause).
// Les adresses sont celles de Truth.exe du 24 janvier 2009 (Steam et GOG : meme compilation). Tout est
// verifie en memoire avant d'ecrire ; si un seul octet differe, on ne touche a rien. Rien n'est ecrit sur le disque.
struct MenuItem { int label, action; const MenuItem *sub; int count; };   // table des menus du jeu
#define ACT_CTRL 0x4C525443
static MenuItem g_ctlMenu[5] = { { 58, 10, 0, 0 }, { 59, 11, 0, 0 }, { 0, ACT_CTRL, 0, 0 }, { 0, 0x53455052, 0, 0 }, { 12, 0x4241434b, 0, 0 } };
static volatile bool g_cfgReq; static bool g_native;
static BYTE g_labelBuf[96];                 // un libelle du jeu : pointeur, 32 caracteres, longueur (40 octets)

typedef void *(__thiscall *Find_t)(void *win, DWORD id);        // bouton d'une fenetre par identifiant
typedef void(__thiscall *SetText_t)(void *btn, const char *t);
typedef const char *(__fastcall *Label_t)(int i);
typedef void(__fastcall *Click_t)(int snd);
static const Find_t FindBtn = (Find_t)0x46ea20; static const SetText_t SetText = (SetText_t)0x46de90;
static const Label_t GetLabel = (Label_t)0x568ae0; static const Click_t ClickSound = (Click_t)0x5699d0;
enum : DWORD { ID_LOAD = 0x4c4f4144, PAGE_CTRL = 0x4354524c };

typedef void(__fastcall *Fn0_t)(void *self, void *); typedef BOOL(__fastcall *Fn1_t)(void *self, void *, int *msg);
static Fn0_t o_Select, o_PageCtrl, o_PageOpt; static Fn1_t o_Pause;

static void __fastcall My_Select(void *self, void *) {          // menu principal : validation d'une ligne
    const int *s = (const int *)self; const int i = s[0x4c / 4], n = s[0x44 / 4]; const MenuItem *m = (const MenuItem *)s[0x48 / 4];
    if (m == g_ctlMenu && i >= 0 && i < n && m[i].action == ACT_CTRL) { ClickSound(3); g_cfgReq = true; return; }
    o_Select(self, nullptr);
}
static void __fastcall My_PageCtrl(void *self, void *) {        // pause, page Controls : reaffiche un bouton cache
    o_PageCtrl(self, nullptr);
    BYTE *b = (BYTE *)FindBtn(((void **)self)[1], ID_LOAD); if (b) { *(DWORD *)(b + 0x28) &= ~2u; SetText(b, "CONTROLLER"); }
}
static void __fastcall My_PageOpt(void *self, void *) {         // retour aux options : ce bouton redevient CONTROLS
    void *b = FindBtn(((void **)self)[1], ID_LOAD); if (b) SetText(b, GetLabel(56));
    o_PageOpt(self, nullptr);
}
static BOOL __fastcall My_Pause(void *self, void *, int *msg) {
    if (((DWORD *)self)[4] == PAGE_CTRL && msg[2] == 0x3e9 && (DWORD)msg[1] == ID_LOAD) { g_cfgReq = true; return FALSE; }
    return o_Pause(self, nullptr, msg);
}

struct Patch { DWORD at; int len; BYTE sig[16]; void *mine; void **orig; };
static bool Same(DWORD at, const void *want, SIZE_T n) {
    BYTE b[32]; SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), (void *)at, b, n, &got) && got == n && !memcmp(b, want, n); }
static void NativeMenu() {      // appele sur le fil du jeu
    static bool tried; static BYTE *base; static Patch pt[] = {
        { 0x595b10, 6, { 0x83,0xec,0x14,0x56,0x8b,0xf1,0x8b,0x46,0x4c,0x85,0xc0,0x0f,0x8c,0x0f,0x02,0x00 }, (void *)My_Select, (void **)&o_Select },
        { 0x589650, 8, { 0x56,0x57,0x8b,0x3d,0xd0,0x04,0x85,0x00,0x8b,0xf1,0x8b,0x4e,0x04,0x68,0x44,0x41 }, (void *)My_PageCtrl, (void **)&o_PageCtrl },
        { 0x5897b0, 6, { 0x56,0x8b,0xf1,0x8b,0x4e,0x04,0x68,0x44,0x41,0x4f,0x4c,0xe8,0x60,0x52,0xee,0xff }, (void *)My_PageOpt, (void **)&o_PageOpt },
        { 0x589f80, 7, { 0x56,0x8b,0xf1,0x8b,0x4c,0x24,0x08,0x8b,0x41,0x08,0x3d,0x43,0x53,0x53,0x46,0x0f }, (void *)My_Pause, (void **)&o_Pause } };
    if (!tried) {
        tried = true;
        static const DWORD parent[4] = { 56, 0x4d454e55, 0x842b68, 4 }, items[16] = { 58, 10, 0, 0, 59, 11, 0, 0, 0, 0x53455052, 0, 0, 12, 0x4241434b, 0, 0 };
        static const BYTE find[8] = { 0x8b,0x41,0x60,0x85,0xc0,0x74,0x15,0x8b }, text[8] = { 0x53,0x8b,0x5c,0x24,0x08,0x85,0xdb,0x56 }, lab[8] = { 0x8d,0x04,0x89,0x8b,0x0d,0x00,0x1f,0x85 };
        bool ok = Same(0x842c08, parent, 16) && Same(0x842b68, items, 32) && Same(0x842b88, items + 8, 32) && Same(0x46ea20, find, 8) && Same(0x46de90, text, 8) && Same(0x568ae0, lab, 8);
        for (auto &p : pt) ok = ok && Same(p.at, p.sig, 16);
        BYTE *t = ok ? (BYTE *)VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE) : nullptr;
        if (!t) { Log("menu Controls : version du jeu non reconnue, clic du stick droit seulement"); return; }
        for (auto &p : pt) {
            memcpy(t, (void *)p.at, p.len); t[p.len] = 0xE9; *(int *)(t + p.len + 1) = (int)(p.at + p.len) - (int)(t + p.len + 5); *p.orig = t; t += 32;
            DWORD o; if (!VirtualProtect((void *)p.at, p.len, PAGE_EXECUTE_READWRITE, &o)) { Log("menu Controls : protection %08lx", p.at); return; }
            BYTE *d = (BYTE *)p.at; memset(d, 0x90, p.len); d[0] = 0xE9; *(int *)(d + 1) = (int)p.mine - (int)(p.at + 5);
            VirtualProtect((void *)p.at, p.len, o, &o); FlushInstructionCache(GetCurrentProcess(), (void *)p.at, p.len);
        }
        g_native = true; Log("menu Controls : code reconnu");
    }
    if (!g_native) return;
    BYTE *b = *(BYTE *volatile *)0x851f00;                      // table des libelles, creee par le jeu
    if (!b || b == base) return;
    base = b;
    // Le jeu cherche ses libelles par numero : on place le notre a un multiple de 40 octets de sa table.
    BYTE *l = g_labelBuf; while ((int)(l - b) % 40) l++;
    memset(l, 0, 40); strcpy((char *)l + 4, "CONTROLLER"); *(WORD *)(l + 0x24) = 10;
    g_ctlMenu[2].label = (int)(l - b) / 40;
    const DWORD v[2] = { (DWORD)g_ctlMenu, 5 }; DWORD o;
    if (VirtualProtect((void *)0x842c10, 8, PAGE_READWRITE, &o)) { memcpy((void *)0x842c10, v, 8); VirtualProtect((void *)0x842c10, 8, o, &o); Log("ligne CONTROLLER ajoutee"); }
}
