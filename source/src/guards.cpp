// Missing checks: places where the engine asks something that is not there, writes one byte too far, or lets two threads at one thing. Most are known
// from players' crash logs and from the notes of others who looked into them (see the readme); each was looked up in the game's own code first. Every
// one changes a single call or a jump, and only where the code is the one that was looked at.
#include "common.h"
#include <unordered_set>
#include <vector>
#include <algorithm>
#include <vector>
#include "at.h"

extern bool g_dbgOldFixes;
#define CALLER(type, off) (*(type*)(*(uint8_t**)__builtin_frame_address(0) + (off)))
enum { G_MENUTEXT, G_FONT, G_THIEF, G_NOMOVES, G_NOSEAT, G_NOBASE, G_NOPICTURE, G_NOTAMMO, G_PATROL, G_MARKERS, G_MARKERWAIT, G_SKIN, G_DECAL, G_FASTTRAP, G_SLOWTRAP, G_DRESSING, G_NOWHERE, G_WAITING, G_BEHIND, G_FULL, G_COUNT };
static const char* const kNames[G_COUNT] = {"menu files", "fonts", "stolen from nobody", "no movements", "no seat", "no base", "saved without a picture", "not ammunition", "patrol's owner", "editor's markers", "two at the markers", "no material", "no decal", "traps asked quickly", "traps asked in full", "dressing while dressing", "asked where the player is while he is nowhere", "models that left while they were waiting for the graphics card", "caught up with what waits to be deleted", "too much waits to be deleted"};
static volatile LONG s_n[G_COUNT]; static inline void Did(int k) { InterlockedIncrement(&s_n[k]); }
void GuardsTell(FILE* f) { for (int i = 0; i < G_COUNT; ++i) fprintf(f, "%s %ld; ", kNames[i], s_n[i]); extern LONG g_trapWhy[4]; extern uint32_t g_mostToDelete; uint32_t ToDelete(); fprintf(f, "wait to be deleted %u, at most %u; ", ToDelete(), g_mostToDelete); fprintf(f, "(in full: hit %ld, too many %ld, none %ld, new %ld)\n", g_trapWhy[0], g_trapWhy[1], g_trapWhy[2], g_trapWhy[3]); }

static bool Bytes(uint32_t at, const char* was, const char* now, size_t n, const char* what) {
    if (!memcmp((const void*)(uintptr_t)at, now, n)) return true;
    if (memcmp((const void*)(uintptr_t)at, was, n)) { Log("%s: unexpected code at %06X", what, at); return false; }
    return WriteMem((void*)(uintptr_t)at, now, n);
}
static void* Alloc(void* heap, uint32_t n) { return ((void* (__fastcall*)(void*, void*, uint32_t))0xaa3e40)(heap, nullptr, n); }

// A menu's file is read into room of exactly its length, and then its end is marked one byte further on (0xA1CFB1).
static void* __fastcall OneMore(void* heap, void*, uint32_t n) { Did(G_MENUTEXT); return Alloc(heap, n + 1); }
// A font's file is read whole into room for 14,632 bytes, however long it is (0xA154B6): a larger one from a mod wrote over what lay behind.
static void* __fastcall FontRoom(void* heap, void*, uint32_t n) {
    uint8_t* file = CALLER(uint8_t*, -0x18); const uint32_t size = file ? ((uint32_t (__fastcall*)(void*))(*(void***)file)[0x28 / 4])(file) : 0;
    if (size > n) Did(G_FONT); return Alloc(heap, std::max(n, size < 0x1000000 ? size : n));
}
// Something is stolen that belongs to nobody: "what kind is its owner?" (0x8BFBC1).
static uint32_t __fastcall OwnersKind(const uint8_t* form) { if (form) return form[4]; Did(G_THIEF); return 0; }
// Movements: a set of them that has no body (any more) is asked for a part of the body, or told to let go of one of them (0x490BC2, 0xA2EC64).
static void* __fastcall PartOf(void* body, void*, void* name) { if (body) return ((void* (__fastcall*)(void*, void*, void*))(*(void***)body)[0x9c / 4])(body, nullptr, name); Did(G_NOMOVES); return nullptr; }
static void __fastcall LetGo(void* manager, void*, void* sequence, void** out) { if (manager) ((void (__fastcall*)(void*, void*, void*, void**))0xa2e7d0)(manager, nullptr, sequence, out); else Did(G_NOMOVES); }
// "Is this the chair he sits in?", asked about somebody who is not near and has no mind (0x59DF88).
static void* __fastcall SeatOf(void* mind) { if (mind) return ((void* (__fastcall*)(void*))(*(void***)mind)[0x4c8 / 4])(mind); Did(G_NOSEAT); return (void*)-1; }
// A thing without a description (its mod is gone): what is its number (0x849DE8)? is it a tree (0x8680B3)?
static uint32_t __fastcall NumberOf(const uint8_t* form) { if (form) return *(const uint32_t*)(form + 0xc); Did(G_NOBASE); return 0; }
static bool __fastcall TreeInTheDistance(void* form) { if (form) return ((bool (__fastcall*)(void*))0x549580)(form); Did(G_NOBASE); return false; }
// The picture for a saved game could not be made (little memory, or the window has just lost the screen): the engine reports that, and then takes the
// points out of nothing (0x84D823). With none it writes an empty picture, as it does in menus.
static void* __fastcall PointsOf(void* picture, void*, uint32_t a, uint32_t b) { if (picture) return ((void* (__fastcall*)(void*, void*, uint32_t, uint32_t))0x64dac0)(picture, nullptr, a, b); Did(G_NOPICTURE); static bool said = false; if (!said) { said = true; Log("A saved game gets no picture: it could not be made"); } return nullptr; }
// What a weapon is loaded with is asked for its effects as ammunition. It can be something else (bottles, tin cans in a mod's or a quest's weapon).
static void* __fastcall EffectsOfAmmo(uint8_t* a) { if (a && a[4] == 0x29) return ((void* (__fastcall*)(void*))0x923000)(a); Did(G_NOTAMMO); return nullptr; }
// Who stands guard at a mark is remembered by his number. When he is gone, the number is given to the next thing that is made, which may be no person at
// all: a fight's plans were asked whether they are dead (0x437ADD).
static uint8_t* __cdecl GuardWithNumber(uint32_t id) { uint8_t* f = ((uint8_t* (__cdecl*)(uint32_t))0x4839c0)(id); if (!f || f[4] == 0x3b || f[4] == 0x3c || f[4] == 0x3a) return f; Did(G_PATROL); return nullptr; }
// The marks that only the game's editor shows are taken out of each model that is loaded. Which model that is stands in one place in memory for the main
// thread and the loading ones alike (0x11C6328): one took it away while the other was about to use it.
static CRITICAL_SECTION s_markers;
static uint32_t __cdecl TakeMarkersOut(void* node) {
    Did(G_MARKERS); if (!TryEnterCriticalSection(&s_markers)) { Did(G_MARKERWAIT); EnterCriticalSection(&s_markers); }
    const uint32_t r = ((uint32_t (__cdecl*)(void*))0x4b5d10)(node); LeaveCriticalSection(&s_markers); return r;
}
// "Is this part of him skin?": asked by the name of its material, also of parts without one (0x507BDD). Nothing is not skin.
// A thread that builds things in the background asks for some of them whether the player is in their region (0x4F2640). Three things go wrong there:
// while the player is on his way to another square of land he is in none, and it works on with nothing (a crash); when the square has no list of its
// regions yet, it makes one, in the middle of the main thread's work with the same square; and it walks along the player's own list of regions
// while the main thread empties and fills that (0x94D24B, 0x94D3F6), piece by piece given back to the memory.
static CRITICAL_SECTION s_regions; struct InRegions { InRegions() { EnterCriticalSection(&s_regions); } ~InRegions() { LeaveCriticalSection(&s_regions); } };
static bool (__cdecl* o_InMyRegion)(void*); static bool __cdecl Hk_InMyRegion(void* thing) { InRegions one; return o_InMyRegion(thing); }
static void* __fastcall RegionsHere(void* square, void*, int) { if (square) return ((void* (__fastcall*)(void*, void*, int))0x547110)(square, nullptr, 0); Did(G_NOWHERE); return nullptr; }
static void __fastcall RegionsLeft(void* list) { InRegions one; ((void (__fastcall*)(void*))0x470470)(list); }
static bool __fastcall RegionEntered(void* list, void*, void* region) { InRegions one; return ((bool (__fastcall*)(void*, void*, void*))0x4f6600)(list, nullptr, region); }
// Models wait in a list of the renderer until their points are written into the graphics card's memory (0xE73F60, 0xE74120). A model that goes is taken
// out of it by way of its own buffers (0xE71CF0) - but bodies, faces and clothes have none of their own, theirs belong to the parts of their skin, which
// others may share: they stayed in the list, and the renderer read their points from memory that had long been given back. The same with the skin itself.
// Only for what is really in the list anybody waits for the renderer here, and not for long: who holds it may be waiting for this very thread. Then it is
// taken out right before the list is worked off.
struct Waiting { uint8_t* data; void* skin; void* part; void* how; uint32_t a, b; void* buffer; uint32_t stream; Waiting* next; };
static CRITICAL_SECTION s_waitCs; static std::unordered_set<void*> s_waiting; static std::vector<void*> s_gone;
static void TakeOut(uint8_t* r, void* const* gone, size_t many) {      // the renderer's two locks are held
    struct Item { Item* next; uint32_t key; Waiting* first; }; struct Map { void* vt; uint32_t size; Item** at; uint32_t count; }* m = (Map*)(r + 0x610);
    if (m->count && m->at) for (uint32_t i = 0; i < m->size; ++i) for (Item *t = m->at[i], *n; t; t = n) {
        n = t->next; for (Waiting** w = &t->first; *w;) { Waiting* x = *w; bool is = false; for (size_t k = 0; k < many; ++k) is |= x->skin == gone[k] || (void*)x->data == gone[k]; if (!is) { w = &x->next; continue; } *w = x->next; Did(G_WAITING); ((void (__cdecl*)(void*, uint32_t))0xaa1460)(x, 0x24); }
        if (!t->first) ((bool (__fastcall*)(void*, void*, uint32_t))0xe91fd0)(m, nullptr, t->key);
    }
}
static void NoLongerWaiting(void* gone) {
    uint8_t* r = At<uint8_t*>(0x11f4748); if (!r || !gone || !g_cfg.fixCrashes) return; EnterCriticalSection(&s_waitCs); const bool is = s_waiting.count(gone) != 0; LeaveCriticalSection(&s_waitCs); if (!is) return;
    CRITICAL_SECTION *a = (CRITICAL_SECTION*)(r + 0x80), *b = (CRITICAL_SECTION*)(r + 0x100); const DWORD t0 = GetTickCount();
    for (int turn = 0;; ++turn) { if (TryEnterCriticalSection(a)) { if (TryEnterCriticalSection(b)) break; LeaveCriticalSection(a); } if (GetTickCount() - t0 > 60) { EnterCriticalSection(&s_waitCs); s_gone.push_back(gone); LeaveCriticalSection(&s_waitCs); return; } Sleep(turn < 20 ? 0 : 1); }
    TakeOut(r, &gone, 1); LeaveCriticalSection(b); LeaveCriticalSection(a);
}
static bool (__fastcall* o_BodyWaits)(uint8_t*, void*, void*, void*, void*, void*, void*, void*); static bool __fastcall Hk_BodyWaits(uint8_t* r, void* e, void* model, void* data, void* skin, void* how, void* a, void* b) {      // called with both locks held
    EnterCriticalSection(&s_waitCs); s_waiting.insert(data); s_waiting.insert(skin); LeaveCriticalSection(&s_waitCs); return o_BodyWaits(r, e, model, data, skin, how, a, b);
}
static void (__fastcall* o_WorkOff)(uint8_t*); static void __fastcall Hk_WorkOff(uint8_t* r) {
    EnterCriticalSection((CRITICAL_SECTION*)(r + 0x80)); EnterCriticalSection((CRITICAL_SECTION*)(r + 0x100)); EnterCriticalSection(&s_waitCs); std::vector<void*> gone; gone.swap(s_gone); LeaveCriticalSection(&s_waitCs);
    if (!gone.empty()) TakeOut(r, gone.data(), gone.size()); o_WorkOff(r); EnterCriticalSection(&s_waitCs); s_waiting.clear(); LeaveCriticalSection(&s_waitCs);
    LeaveCriticalSection((CRITICAL_SECTION*)(r + 0x100)); LeaveCriticalSection((CRITICAL_SECTION*)(r + 0x80));
}
static void (__fastcall* o_DataGoes)(void*, void*, uint8_t*); static void __fastcall Hk_DataGoes(void* r, void* e, uint8_t* data) { NoLongerWaiting(data); o_DataGoes(r, e, data); }
static void (__fastcall* o_SkinGoes)(void*, void*, void*); static void __fastcall Hk_SkinGoes(void* r, void* e, void* skin) { NoLongerWaiting(skin); o_SkinGoes(r, e, skin); }
// What the world lets go of waits in lists until the main thread deletes it (0x868850): 20 things a picture, and only when no model and nothing else waits,
// of those 10 a picture. Whoever crosses the land fast lets go of more than that, picture after picture. The lists count to 65535: with one more they start
// again with a small piece of memory (0x8696E0) and copy all 65535 into it - a quarter of a megabyte over whatever lies behind. So the longer they are, the
// more is deleted at a time; and nothing is put into a list that is full.
static const uint32_t kLists[] = {0x11de874, 0x11de8bc, 0x11de888, 0x11de848, 0x11de808, 0x11de910, 0x11de838}; uint32_t g_mostToDelete = 0;
uint32_t ToDelete() { uint32_t n = 0; for (uint32_t a : kLists) n += At<uint16_t>(a + 10); return n; }
static void (__cdecl* o_CleanUp)(); static void __cdecl Hk_CleanUp() {
    o_CleanUp(); uint32_t n = ToDelete(); if (n > g_mostToDelete) g_mostToDelete = n; if (n < 3000 || !g_cfg.fixCrashes) return;
    static double tick = 0; if (!tick) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); tick = 1000.0 / f.QuadPart; } LARGE_INTEGER a, b; QueryPerformanceCounter(&a); Did(G_BEHIND);
    for (int idle = 0; idle < 8;) { o_CleanUp(); const uint32_t now = ToDelete(); if (now < n) idle = 0; else ++idle; n = now; QueryPerformanceCounter(&b); const double ms = (b.QuadPart - a.QuadPart) * tick; if (n < 2500 || (n < 40000 && ms > (n < 8000 ? 0.7 : n < 20000 ? 2.0 : 6.0))) break; }
}
static bool Full(void* list) { const uint16_t* l = (const uint16_t*)((uint8_t*)list + 8); if (l[1] < l[0] || l[1] + (l[3] ? l[3] : 1u) <= 65535u) return false; if (!s_n[G_FULL]) Log("%u things wait to be deleted, one more than their list can count", l[1] + 1u); Did(G_FULL); return true; }     // how many fit, how many are in, -, how many more at a time
static uint32_t (__fastcall* o_LetGo)(void*, void*, void**); static uint32_t __fastcall Hk_LetGo(void* list, void* e, void** what) { return Full(list) && g_cfg.fixCrashes ? 0 : o_LetGo(list, e, what); }
static uint32_t __fastcall LetModelGo(void* list, void*, void* what) { return Full(list) && g_cfg.fixCrashes ? 0 : ((uint32_t (__fastcall*)(void*, void*, void*))0x4afc50)(list, nullptr, what); }
// What somebody is to put on waits in a list until it is loaded, and leaves the list only after he has it on (0x9154B0). When it is the Pip-Boy,
// putting it on makes the player's things ready anew, and that goes through the same list: the Pip-Boy is put on again, and again, until the
// stack is used up and the program is gone without a word. While the list is being worked on, nobody else works on it now.
static void (__fastcall* o_PutOn)(void*, void*, void*);
static void __fastcall Hk_PutOn(void* process, void* e, void* who) {
    static thread_local void* busy = nullptr; if (process && busy == process) { Did(G_DRESSING); return; }
    void* const was = busy; busy = process; o_PutOn(process, e, who); busy = was;
}
static void* __fastcall MaterialName(void* material) { static const char* const none = nullptr; if (material) return ((void* (__fastcall*)(void*))0x413f40)(material); Did(G_SKIN); return (void*)&none; }
// A blood stain or a bullet hole on a mesh without strips (0x68D2E6): there is nothing to go through then.
static void* __fastcall Strips(void* data) { void* s = ((void* (__fastcall*)(void*))0xa75f10)(data); if (!s) { CALLER(uint32_t, -0x14) = 0; Did(G_DECAL); } return s; }
// The list of the credits outside of the main menu (the game's end): the main menu is told, which is not there.
static bool __fastcall MainMenuHas(void* menu, void*, uint32_t flag) { return menu && ((bool (__fastcall*)(void*, void*, uint32_t))0x4a4080)(menu, nullptr, flag); }
static void __fastcall MainMenuSet(void* menu, void*, uint32_t flag, uint32_t on) { if (menu) ((void (__fastcall*)(void*, void*, uint32_t, uint32_t))0x75f6f0)(menu, nullptr, flag, on); }

// Gas that a shot can light (and all else with "OnHitWith" and a list of weapons) asked with every picture, for each of the 200 weapons on the list, whether it
// was hit by that one, and went through all that was noted down so far for each: 40,000 steps for every cloud of gas. In Vault 22 that was most of the
// frame. The answer is the same in one step: as long as every weapon is noted down and none has hit, it is no.
LONG g_trapWhy[4];
static void* __fastcall WeaponsThatCount(uint8_t* list) {
    void* head = ((void* (__fastcall*)(void*))0x500940)(list); uint8_t* locals = CALLER(uint8_t*, 0x1c); double* answer = CALLER(double*, 0x20);
    if (!head || !locals || !answer || g_dbgOldFixes) return head;
    struct Node { uint32_t* it; Node* next; };
    enum { SIZE = 4096 }; extern LONG g_trapWhy[4]; static const void* s_seen[SIZE]; static uint32_t s_when[SIZE], s_now = 0; ++s_now;
    bool noNull = true; int n = 0;
    for (Node* r = *(Node**)(locals + 8); r && r->it; r = r->next) {
        if ((r->it[1] & 0x100) || ++n > SIZE / 2) { ++g_trapWhy[n > SIZE / 2]; Did(G_SLOWTRAP); return head; }
        const void* f = (const void*)(uintptr_t)r->it[0]; if (!f) { noNull = false; continue; }
        uint32_t h = ((uint32_t)(uintptr_t)f * 2654435761u) >> 20; while (s_when[h] == s_now && s_seen[h] != f) h = (h + 1) & (SIZE - 1);
        s_when[h] = s_now; s_seen[h] = f;
    }
    for (Node* w = (Node*)head; w && w->it; w = w->next) {
        const void* f = w->it; if (!((bool (__fastcall*)(const void*))(*(void***)f)[0xe4 / 4])(f)) { if (noNull) { ++g_trapWhy[2]; Did(G_SLOWTRAP); return head; } continue; }
        uint32_t h = ((uint32_t)(uintptr_t)f * 2654435761u) >> 20; while (s_when[h] == s_now && s_seen[h] != f) h = (h + 1) & (SIZE - 1);
        if (s_when[h] != s_now) { ++g_trapWhy[3]; Did(G_SLOWTRAP); return head; }
    }
    *answer = 0; Did(G_FASTTRAP); return nullptr;
}

// More than 512 files at once: the engine keeps each archive and each plugin open through the C library it was built with, whose list of files gets 512
// places when the game starts, unless this number says otherwise (0xECDF4A). With many add-ons the next file could not be opened: things were missing,
// or the game ended while it loaded. 2,048 is the most that library can count to. (Called before the game's own start.)
void MoreFiles() { if (g_cfg.fixCrashes && !At<int>(0x1271a80) && !memcmp((const void*)0xecdf4a, "\xa1\x80\x1a\x27\x01", 5)) At<int>(0x1271a80) = 2048; }
// for tests: opens one file so many times and closes it again
void FilesTest(FILE* f, int n) {
    typedef int (__cdecl* Open)(void**, const char*, const char*); typedef int (__cdecl* Close)(void*); std::vector<void*> all; 
    for (int i = 0; i < n; ++i) { void* x = nullptr; ((Open)0xec9a5e)(&x, "Data\\FalloutNV.esm", "rb"); if (!x) break; all.push_back(x); }
    fprintf(f, "files: places %d, opened %u of %d at once\n", At<int>(0x1271a80), (unsigned)all.size(), n); for (void* x : all) ((Close)0xec9907)(x);
}

void GuardsInstall() {
    if (!g_cfg.fixCrashes) return;
    InitializeCriticalSection(&s_markers);
    WriteCall(0xa1cfb1, 0xaa3e40, (void*)&OneMore, "Menu files");
    WriteCall(0xa154b6, 0xaa3e40, (void*)&FontRoom, "Font files");
    WriteCall(0x8bfbc1, 0x401170, (void*)&OwnersKind, "Stolen from nobody");
    Bytes(0xa2f0ca, "\x74\x06", "\x74\x3a", 2, "Movements without a body");         // "there is none" led to the line that uses it
    Bytes(0x490b10, "\xe8\x3b\x89\x0c\x00", "\xe9\x2c\x00\x00\x00", 5, "Movements without a body");      // a report about it that asked for its name
    {   uint8_t now[22]; memset(now, 0x90, sizeof now); const uint8_t a[] = {0x8b, 0x8d, 0x5c, 0xff, 0xff, 0xff, 0xe8}; memcpy(now, a, 7); const uint32_t rel = (uint32_t)(uintptr_t)&PartOf - (0x490bc2 + 11); memcpy(now + 7, &rel, 4);
        Bytes(0x490bc2, "\x8b\x85\x5c\xff\xff\xff\x8b\x10\x8b\x8d\x5c\xff\xff\xff\x8b\x82\x9c\x00\x00\x00\xff\xd0", (const char*)now, 22, "Movements without a body"); }
    WriteCall(0xa2ec64, 0xa2e7d0, (void*)&LetGo, "Movements without a body");
    Bytes(0x4f064d, "\x74\x2e", "\x74\x7a", 2, "Movements of nothing");
    {   uint8_t now[16]; memset(now, 0x90, sizeof now); const uint8_t a[] = {0x8b, 0x4d, 0xf8, 0xe8}; memcpy(now, a, 4); const uint32_t rel = (uint32_t)(uintptr_t)&SeatOf - (0x59df88 + 8); memcpy(now + 4, &rel, 4);
        Bytes(0x59df88, "\x8b\x45\xf8\x8b\x10\x8b\x4d\xf8\x8b\x82\xc8\x04\x00\x00\xff\xd0", (const char*)now, 16, "Who sits where"); }
    WriteCall(0x849de8, 0x84e3a0, (void*)&NumberOf, "Things without a description"); WriteCall(0x8680b3, 0x549580, (void*)&TreeInTheDistance, "Things without a description");
    WriteCall(0x84d823, 0x64dac0, (void*)&PointsOf, "A saved game's picture");
    for (uint32_t at : {0x523ad8u, 0x64529du, 0x64553bu, 0x6462c5u, 0x9b5afau, 0x9b5bdau, 0x9b5d2bu, 0x9b6267u}) WriteCall(at, 0x923000, (void*)&EffectsOfAmmo, "What is not ammunition");
    InitializeCriticalSection(&s_waitCs); GameCodeHook((void*)0xe72aa0, (void*)&Hk_BodyWaits, (void**)&o_BodyWaits, "Waiting bodies"); GameCodeHook((void*)0xe74120, (void*)&Hk_WorkOff, (void**)&o_WorkOff, "Waiting models worked off");
    GameCodeHook((void*)0x868850, (void*)&Hk_CleanUp, (void**)&o_CleanUp, "Clean-up"); GameCodeHook((void*)0x8693c0, (void*)&Hk_LetGo, (void**)&o_LetGo, "Clean-up list"); for (uint32_t at : {0x8686dcu, 0x868708u}) WriteCall(at, 0x4afc50, (void*)&LetModelGo, "Clean-up models");
    GameCodeHook((void*)0xe71cf0, (void*)&Hk_DataGoes, (void**)&o_DataGoes, "Waiting models"); GameCodeHook((void*)0xe6d740, (void*)&Hk_SkinGoes, (void**)&o_SkinGoes, "Waiting skins");
    InitializeCriticalSection(&s_regions); GameCodeHook((void*)0x4f2640, (void*)&Hk_InMyRegion, (void**)&o_InMyRegion, "Regions"); WriteCall(0x4f269f, 0x547110, (void*)&RegionsHere, "Regions"); WriteCall(0x94d24b, 0x470470, (void*)&RegionsLeft, "Regions"); WriteCall(0x94d3f6, 0x4f6600, (void*)&RegionEntered, "Regions");
    GameCodeHook((void*)0x9154b0, (void*)&Hk_PutOn, (void**)&o_PutOn, "What people put on");
    WriteCall(0x437add, 0x4839c0, (void*)&GuardWithNumber, "Who stands guard");
    WriteCall(0x43afac, 0x4b5d10, (void*)&TakeMarkersOut, "The editor's markers");
    WriteCall(0x507be8, 0x413f40, (void*)&MaterialName, "Skin");
    WriteCall(0x68d2e6, 0xa75f10, (void*)&Strips, "Stains");
    Bytes(0x5248ee, "\x74\x10", "\x74\x77", 2, "Thrown weapons");       // who has no hands (any more) was asked how many he has left
    WriteCall(0x75f770, 0x4a4080, (void*)&MainMenuHas, "The credits"); WriteCall(0x75f8ae, 0x75f6f0, (void*)&MainMenuSet, "The credits"); WriteCall(0x75f6da, 0x75f6f0, (void*)&MainMenuSet, "The credits");
    WriteCall(0x5ca747, 0x500940, (void*)&WeaponsThatCount, "Weapons that light gas");
}
