// More of the engine's own mistakes, found through players' reports and then looked up in the game's code. Each stands at the one
// place where it happens; where the code there is not the one that was looked at, nothing is changed.
// Many of them hand a function of the engine a variable of its caller: the engine is built with frame pointers throughout, so the
// caller's variables stand at fixed places from its ebp, which is what our own ebp points to.
#include "common.h"
#include <math.h>
#include <algorithm>
#include "at.h"

bool WriteCall(uint32_t at, uint32_t expect, void* to, const char* what); extern bool g_dbgOldFixes;
#define CALLER(type, off) (*(type*)(*(uint8_t**)__builtin_frame_address(0) + (off)))
enum { B_LIMB, B_ROULETTE, B_REGION, B_MARKER, B_SPEAK, B_NOON, B_MOD, B_CHALLENGE, B_DOWN, B_ASH, B_SPEED, B_HARM, B_FOOD, B_BODY, B_CASING, B_FLASH, B_BAR, B_FIGHTMUSIC, B_TALKER, B_SHADOW, B_AWAY, B_TARGET, B_AIM, B_GIVER, B_LASTWORDS, B_BACKAGAIN, B_LISTED, B_VATSHIT, B_RELOAD, B_COUNT };
static const char* const kNames[B_COUNT] = {"limb healed", "roulette's zero", "region's music", "silent markers", "companion spoke", "-", "weapon with parts", "others' items", "knocked out", "ash seen again", "reload speed", "harm not raised", "food not lengthened", "bodies kept", "casings", "flash put out", "health bar left alone", "fight music started", "talker gone", "shadow kept", "sent away while talking", "player's target gone", "shadow follows", "origin gone", "last words", "hit though destroyed", "weapons listed for perks", "VATS hit counted whole", "reload ended in the right pose"};
static volatile LONG s_n[B_COUNT]; static inline void Did(int k) { InterlockedIncrement(&s_n[k]); }
static void HandsTell(FILE* f);
void BugsCommand(FILE* f) { for (int i = 0; i < B_COUNT; ++i) if (kNames[i][0] != '-') fprintf(f, "%s %ld; ", kNames[i], s_n[i]); HandsTell(f); fprintf(f, "\n"); }
static uint8_t* Player() { return At<uint8_t*>(0x11dea3c); }

static void Mend(uint32_t at, const void* was, const void* now, size_t n, const char* what) {
    if (!memcmp((const void*)at, now, n)) return; if (memcmp((const void*)at, was, n)) { Log("%s: unexpected code at %06X", what, at); return; } WriteMem((void*)at, now, n);
}
static void JumpTo(uint32_t at, uint32_t to, const void* was, size_t n, const char* what) {       // n bytes from <at> on become a jump
    uint8_t now[16]; memset(now, 0x90, sizeof(now)); now[0] = 0xe9; const uint32_t rel = to - at - 5; memcpy(now + 1, &rel, 4); Mend(at, was, now, n, what);
}

// ------------------------------------------------------------------ crashes and freezes
// A limb healed on the Pip-Boy's status page: the engine puts the stimpak to use and then asks the inventory's entry what it was. With the
// last stimpak the entry is gone by then (0x7DB525). It is asked once, before.
static void* s_healWith = nullptr;
static void* __fastcall LimbFirst(void* entry) { return s_healWith = ((void* (__fastcall*)(void*))0x44ddc0)(entry); }
static void* __fastcall LimbAgain(void*) { Did(B_LIMB); return s_healWith; }
// Repairing or fitting parts on the Pip-Boy's page of weapons with nothing chosen: what kind of thing is nothing (0x780634)?
static uint32_t __fastcall KindOf(const uint8_t* form) { return form ? form[4] : 0; }
static void* __fastcall ThingIn(void* entry) { return entry ? ((void* (__fastcall*)(void*))0x44ddc0)(entry) : nullptr; }
// The roulette table cleans up its list of bets, gives the list back, and then cleans it up once more (0x7B93CE).
// And its lists of numbers can not hold a zero (to them that is "nothing"): 0-00, 0-1, 0-1-2, 0-00-1-2-3 never won when the ball
// fell on 0. The zero is a 38 in them now, which the wheel does not have.
static void __fastcall BetNumber(void* list, void*, const int* n) { const int zero = 38; ((void (__fastcall*)(void*, void*, const int*))0x5ae3d0)(list, nullptr, *n ? n : &zero); }
static const int* __fastcall BetNumberIs(void* node) { static const int zero = 0; const int* n = ((const int* (__fastcall*)(void*))0x6815c0)(node); if (*n != 38 || g_dbgOldFixes) return n; Did(B_ROULETTE); return &zero; }
// Red, black, even, odd and the three columns are worked out from the number alone: 0 was even, red and in the third column, 00 (37) odd, black and in
// the first (0x7BDD5F). On 0 and 00 they all lose, that is what these two pockets are there for.
__attribute__((naked)) static void OutsideBet() {
    asm volatile("movl -0x424(%ebp), %ecx\n movl 0x4004(%ecx), %ecx\n testl %ecx, %ecx\n jz 1f\n cmpl $37, %ecx\n je 1f\n"
        "2: movl -0x464(%ebp), %ecx\n pushl $0x7bdd65\n ret\n 1: cmpb $0, _g_dbgOldFixes\n jne 2b\n pushl $0x7bdfcb\n ret");
}

// Two people talk, and one of them is taken out of the world without having been asked to end the conversation (he had left the players' surroundings
// before): the other one still has him down as his partner, in memory that is somebody else's by then, and asks him things when he
// ends the talk himself or is taken away (0x8B1070). Partners who are none any more are struck out first.
static bool Somebody(const uint8_t* a) { uint32_t vt = 0; return ReadMem((uint32_t)(uintptr_t)a, &vt, 4) && (vt == 0x1086a6c || vt == 0x10870ac || vt == 0x108aa3c); }
static void Partners(uint8_t* pack) {
    if (!pack || (int8_t)pack[0x20] != 28) return;
    for (int off : {0xb0, 0xb4}) { uint8_t*& a = *(uint8_t**)(pack + off); if (a && !Somebody(a)) { if (!s_n[B_TALKER]) Log("A conversation with somebody who is gone: ended without him"); Did(B_TALKER); a = nullptr; } }
}
static void (__fastcall* o_EndTalk)(uint8_t*);
static void __fastcall Hk_EndTalk(uint8_t* a) {
    if (uint8_t* p = *(uint8_t**)(a + 0x68)) if (!g_dbgOldFixes) { for (int at : {0x20c, 0x22c}) Partners(((uint8_t* (__fastcall*)(void*))(*(void***)p)[at / 4])(p)); }
    o_EndTalk(a);
}

// Somebody is sent away (disabled) while he talks: his part of the conversation goes on for a moment, but what he was doing is gone with
// him, and is asked first of all (0x8A5580, 0x8A5D10).
static void (__fastcall *o_Talks)(uint8_t*, void*, uint32_t, uint32_t, uint32_t), (__fastcall *o_TalksToo)(uint8_t*, void*, float);
static void __fastcall Hk_Talks(uint8_t* a, void* e, uint32_t x, uint32_t y, uint32_t z) { if (a && *(void**)(a + 0x68)) o_Talks(a, e, x, y, z); else Did(B_AWAY); }
static void __fastcall Hk_TalksToo(uint8_t* a, void* e, float dt) { if (a && *(void**)(a + 0x68)) o_TalksToo(a, e, dt); else Did(B_AWAY); }
// The one who spoke last (0x11DF680) puts his face at rest when his voice ends. By then he can be gone altogether.
static void (__cdecl* o_LastWord)(void*, uint32_t);
static void __cdecl Hk_LastWord(void* a, uint32_t ok) { uint8_t*& who = At<uint8_t*>(0x11df680); if (who && !Somebody(who)) { Did(B_AWAY); who = nullptr; } o_LastWord(a, ok); }
// Whom the player has in front of his weapon is noted down (0xD44, looked up anew when he moves, at 0x96432E), and the others ask for it:
// whom does he fight? When that one goes out of the world, everybody is told to forget him, but this note stays (0x976680).
// Right after a door or a journey another thread asked somebody who was gone, or his number was written into a saved game: a crash.
// And a poison or a chem remembers who gave it: only people near by are told to forget him, not those further away (0x976A52), nor the player if he is not
// on that list.
// The window of a conversation keeps who speaks in it. Taken out of the game altogether by a script, he was asked again with the next picture whether he
// still stands there, in memory that was somebody else's by then (0x7629B2). The window closes now as it does at the end of a talk, with the player in his
// place for that one picture: the camera goes back to him.
static uint8_t* s_talkOver = nullptr;
static void SpeakerGone(uint8_t* who) {
    uint8_t* m = At<uint8_t*>(0x11d9510); if (!m || *(uint8_t**)(m + 0x80) != who || !Player() || who == Player()) return;
    *(uint8_t**)(m + 0x80) = Player(); s_talkOver = m; Did(B_AWAY); static bool said = false; if (!said) { said = true; Log("Who was talking to the player is gone: the conversation ends"); }
}
static void (__fastcall* o_TalkWindow)(uint8_t*);
static void __fastcall Hk_TalkWindow(uint8_t* m) {
    if (s_talkOver) {
        uint8_t* p = Player(); const bool mine = s_talkOver == m; s_talkOver = nullptr;
        if (mine && p && *(int*)(m + 0x28) != 4) {
            ((void (__fastcall*)(void*, void*, uint32_t))(*(void***)p)[0x278 / 4])(p, nullptr, 0); At<uint8_t>(0x11d9514) = 0; ((void (__fastcall*)(void*))0x953ce0)(p);
            if (uint8_t* w = *(uint8_t**)(p + 0x68)) ((void (__fastcall*)(void*, void*, uint32_t))(*(void***)w)[0x650 / 4])(w, nullptr, 1);
            if (void* a = ((void* (__cdecl*)())0x453a70)()) ((void (__fastcall*)(void*))0xad8650)(a);
            *(float*)(m + 0x108) = 1000.f; *(int*)(m + 0x28) = 4;
        }
    }
    o_TalkWindow(m);
}
static void (__fastcall* o_Forget)(void*, void*, uint8_t*);
static void NoOrigin(uint8_t* x, void* giver) {
    uint8_t* t = x + 0x94; struct Node { uint8_t* it; Node* next; }; Node* n = ((Node* (__fastcall*)(void*))(*(void***)t)[2])(t);
    for (int i = 0; n && i < 2000; ++i, n = n->next) if (uint8_t* fx = n->it) if (*(void**)(fx + 0x28) == giver) { ((bool (__fastcall*)(void*, void*, void*))(*(void***)fx)[0x38 / 4])(fx, nullptr, giver); Did(B_GIVER); }
}
static void __fastcall Hk_Forget(void* lists, void* e, uint8_t* who) {
    if (g_cfg.dbgRemote && who && who == Player()) { char t[300]; int n = snprintf(t, sizeof t, "The player is taken apart:"); uint32_t* b = (uint32_t*)__builtin_frame_address(0); for (int i = 0; i < 14 && b; ++i) { uint32_t v[2]; if (!ReadMem((uint32_t)(uintptr_t)b, v, 8)) break; n += snprintf(t + n, sizeof t - n, " %X", v[1]); b = (uint32_t*)(uintptr_t)v[0]; } Log("%s", t); }
    o_Forget(lists, e, who); if (!who || g_dbgOldFixes) return;
    SpeakerGone(who);
    if (uint8_t* p = At<uint8_t*>(0x11dea3c)) for (int off : {0xd2c, 0xd44}) if (*(uint8_t**)(p + off) == who) { *(uint8_t**)(p + off) = nullptr; Did(B_TARGET); }
    if ((who[4] != 0x3b && who[4] != 0x3c) || (*(const uint32_t*)(At<uint8_t*>(0x11ddf38) + 0x244) & 2)) return;      // while a saved game is read, everything goes at once
    void* giver = ((void* (__fastcall*)(void*))(*(void***)who)[0x198 / 4])(who); if (!giver) return; if (uint8_t* p = Player()) if (p != who) NoOrigin(p, giver);
    uint8_t* const* a = At<uint8_t* const*>(0x11e0e88); const uint32_t n = At<uint32_t>(0x11e0ea4);
    for (uint32_t i = 0; a && i < n; ++i) if (uint8_t* x = a[i]) if (x != who && (x[4] == 0x3b || x[4] == 0x3c)) NoOrigin(x, giver);
}
// Somebody's last words: whoever is dying speaks for as long as the game's data gives everybody, and is cut off in the middle of a longer line
// (0x8EC5C6). He may finish it now, for twelve seconds at the most.
static float __fastcall DyingTime(uint8_t* mind, const uint8_t* who) {
    const float left = ((float (__fastcall*)(void*))(*(void***)mind)[0x4b0 / 4])(mind); static uint32_t id = 0; static DWORD since = 0;
    if (left > 0 || !who || who[0x7f] || g_dbgOldFixes) return left;
    if (id != *(const uint32_t*)(who + 0xc)) { id = *(const uint32_t*)(who + 0xc); since = GetTickCount(); Did(B_LASTWORDS); }
    return GetTickCount() - since < 12000 ? 0.1f : left;
}
// Whatever has been destroyed is left out by explosions (0x9B012A). That mark can stay on a creature that has come back to life: grenades, mines and
// missiles did nothing to it any more.
static bool __fastcall DestroyedFor(uint8_t* x) {
    if (!((bool (__fastcall*)(void*))0x477ba0)(x)) return false;
    if ((x[4] != 0x3b && x[4] != 0x3c) || *(const int*)(x + 0x108) != 0 || g_dbgOldFixes) return true;
    Did(B_BACKAGAIN); return false;
}
// The console's "does he offer services", for a thing that is nobody, wants his name (0x5A2AF0).
static const char* __fastcall NameOf(void* ref) { return ref ? ((const char* (__fastcall*)(void*))0x55d520)(ref) : "Nobody"; }

// ------------------------------------------------------------------ music and voices
// The music a region plays now and then is named by a number whose first two digits say which file it is from. Everywhere else the engine turns
// the file's own count into the one of the list of files, not here (0x4F49AB, 0x4F49D2): the regions of Honest Hearts and
// Old World Blues asked another add-on for their music and got none.
static bool __fastcall RegionSet(void* file, void*, uint32_t* id) {
    const bool r = ((bool (__fastcall*)(void*, void*, uint32_t*))0x4727f0)(file, nullptr, id); const uint32_t was = *id;
    if (was) { ((void (__cdecl*)(uint32_t*, void*))0x485d50)(id, file); if (*id != was) { Did(B_REGION); Log("A region's music: %08X is %08X", was, *id); } }
    return r;
}
// A music marker that a quest has switched off went on playing its music (0x9699B9: the nearest one is looked for among all).
extern "C" void MarkerSeen(uint32_t flags) { if (flags & 0x800) Did(B_MARKER); }
__attribute__((naked)) static void MarkerOn() {
    asm volatile("movl -0x18(%ebp), %ecx\n movl (%ecx), %eax\n testl %eax, %eax\n jz 1f\n testl $0x800, 8(%eax)\n jnz 2f\n pushl $0x9699c5\n ret\n"
        "2: pushl 8(%eax)\n call _MarkerSeen\n addl $4, %esp\n 1: pushl $0x969a94\n ret");
}
// The music of vaults and caves turns to its loud part in a fight. The engine starts it, sees with the next picture that it is not playing yet, and
// starts it again: at more than some 60 pictures a second it never got to play, and each picture cost a new thread, a file and a DirectShow
// player (0x598060). It is given a second to begin.
static bool (__fastcall* o_CaveMusic)(void*, void*, uint32_t, uint32_t, void*);
static bool __fastcall Hk_CaveMusic(void* set, void* e, uint32_t time, uint32_t fight, void* ctrl) {
    const bool r = o_CaveMusic(set, e, time, fight, ctrl); uint32_t& next = At<uint32_t>(0x11dd37c);
    if ((uint8_t)fight && next == time && !g_dbgOldFixes) { next = time + 1000; Did(B_FIGHTMUSIC); }
    return r;
}
// After trading with a companion the talk went on without a voice and stayed where it was: the engine waits for the end of the line before
// the trade, which was cut off. The window says that it is over when it closes.
extern LONG s_tradesOver;
static void __fastcall TradeOver(uint8_t* menu) {
    ++s_tradesOver; uint8_t* r = *(uint8_t**)(menu + 0x74);
    if (r && Somebody(r)) { if (!r[0x7f]) Did(B_SPEAK); r[0x7f] = 1; }
    ((void (__fastcall*)(void*))0xa1c520)(menu);
}

// ------------------------------------------------------------------ what is seen
// People carried weapons with parts (scope, silencer...) as if they had none: when somebody is put into the world, the weapon's model
// is chosen with "no parts" (0x6061DF). The parts are looked up in his things.
static __thread uint8_t* s_dressed = nullptr;
static bool (__fastcall* o_Dress)(void*, void*, uint8_t*, void*, void*);
static bool __fastcall Hk_Dress(void* npc, void* e, uint8_t* ref, void* biped, void* item) { uint8_t* was = s_dressed; s_dressed = ref; const bool r = o_Dress(npc, e, ref, biped, item); s_dressed = was; return r; }
static uint32_t PartsOf(uint8_t* a, void* weapon) {       // the parts fitted to the weapon somebody (not the player) wears
    if (!a || a == Player() || (a[4] != 0x3b && a[4] != 0x3c)) return 0;
    if (uint8_t* p = *(uint8_t**)(a + 0x68)) {
        uint8_t* in = ((uint8_t* (__fastcall*)(void*))(*(void***)p)[0x148 / 4])(p);         // the weapon in his hands, as an entry of his things
        if (in && *(void**)(in + 8) == weapon) return ((uint8_t (__fastcall*)(void*))0x4bd820)(in);
    }
    uint8_t* all = ((uint8_t* (__cdecl*)(void*))0x4bf220)(a); if (!all) return 0;           // while he is loaded he holds nothing yet: what he wears tells it
    uint8_t* in = ((uint8_t* (__fastcall*)(void*, void*, int, int))0x4c8c10)(all, nullptr, 5, 0); if (!in) return 0;
    const uint32_t parts = *(void**)(in + 8) == weapon ? ((uint8_t (__fastcall*)(void*))0x4bd820)(in) : 0;
    ((void* (__fastcall*)(void*, void*, uint32_t))0x4459e0)(in, nullptr, 1); return parts;
}
static void __fastcall WornWeapon(void* biped, void*, void* weapon, uint32_t parts) {
    if (!(uint8_t)parts && s_dressed && !g_dbgOldFixes) parts = PartsOf(s_dressed, weapon);
    ((void (__fastcall*)(void*, void*, void*, uint32_t))0x4ab400)(biped, nullptr, weapon, (uint8_t)parts);
}
// ... and when his weapon is put into the scene it was taken without parts once more (0x571760: only the player's are looked up).
static void __fastcall HeldWeapon(void* biped, void*, void* weapon, uint32_t parts) {
    uint8_t* a = CALLER(uint8_t*, -0x30);
    if (!(uint8_t)parts && !g_dbgOldFixes) { parts = PartsOf(a, weapon); if (parts) Did(B_MOD); }
    ((void (__fastcall*)(void*, void*, void*, uint32_t))0x4ab750)(biped, nullptr, weapon, (uint8_t)parts);
}
// Somebody who has died: the save is told that he is dead, not where his limbs lie (0x8A1800). Loaded again far from the last visit he stood
// there with his arms spread.
static void (__fastcall* o_LifeState)(uint8_t*, void*, int);
static void __fastcall Hk_LifeState(uint8_t* a, void* e, int state) {
    const int was = *(int*)(a + 0x108); o_LifeState(a, e, state);
    if (((was == 0 && state == 1) || (was == 1 && state == 2)) && a != Player()) { ((void (__fastcall*)(void*, void*, uint32_t))(*(void***)a)[0x48 / 4])(a, nullptr, 4); Did(B_BODY); }
}
// The hands and the weapon are drawn with the player at (0, 0, 0), but their camera still came from the place on the map, 70,000 units
// away from its middle in Goodsprings, where numbers go in steps of 0.008: in the sights, some 8 units before the eye, the weapon trembled by up to 3
// points of a 4K picture with every movement. The camera's place is taken from the same skeleton once it has been put at zero (0x874F55).
float g_handsOff[3] = {};       // how far it was off: the last time, the most, the sum of all (for tests)
static LONG s_handsN = 0;
static void __fastcall HandsPlaced(void* root, void*, void* data) {
    uint8_t* main = CALLER(uint8_t*, -0xa0); ((void (__fastcall*)(void*, void*, void*))0xa59c60)(root, nullptr, data);
    uint8_t* cam = main ? *(uint8_t**)(main + 0xa0) : nullptr; uint8_t* p = Player(); if (!cam || !p || g_dbgOldFixes) return;
    float* c = (float*)(cam + 0x8c); const uint8_t* from[2] = {((uint8_t* (__fastcall*)(void*))0x7721a0)(p), At<uint8_t*>(0x11e07d0)}; float best = 0.05f; const float* is = nullptr;
    for (const uint8_t* n : from) if (n) { const float* w = (const float*)(n + 0x8c); const float d = std::max({fabsf(w[0] - c[0]), fabsf(w[1] - c[1]), fabsf(w[2] - c[2])}); if (d < best) { best = d; is = w; } }
    if (!is) return; memcpy(c, is, 12); g_handsOff[0] = best; g_handsOff[1] = std::max(g_handsOff[1], best); g_handsOff[2] += best; ++s_handsN;
}
// A muzzle flash that is over leaves its light in the scene, turned down to nothing, until the weapon is put away: it takes the place of a real one,
// since only a few lights count for each thing. (fixes.cpp calls this when a flash has been switched on or off.)
void FlashOver(uint8_t* m) {
    uint8_t* l = *(uint8_t**)(m + 0x10); if (m[0] || !l || g_dbgOldFixes || !g_cfg.fixLight) return;
    void* scene = ((void* (__cdecl*)(int))0x450b80)(0); if (!scene || !((void* (__fastcall*)(void*, void*, void*))0xb5b4a0)(scene, nullptr, l)) return;
    ((void (__fastcall*)(void*, void*, void*))0xb5eed0)(scene, nullptr, l); Did(B_FLASH);
}
// The health bar of somebody you aim at was drawn anew with every picture, name and all, though nothing had changed: up to some milliseconds each.
static LONG s_barAsked = 0; LONG s_tradesOver = 0;
static void __fastcall BarRedraw(void* tile, void*, int flags) {
    ++s_barAsked;
    static uint8_t* last = nullptr; static float had = -1; static DWORD at = 0; uint8_t* a = CALLER(uint8_t*, -8);
    if (a && !g_dbgOldFixes) {
        const float has = ((float (__fastcall*)(void*, void*, int))(*(void***)(a + 0xa4))[3])(a + 0xa4, nullptr, 0x10); const DWORD now = GetTickCount();
        const float base = (float)((int (__fastcall*)(void*, void*, int))(*(void***)(a + 0xa4))[0])(a + 0xa4, nullptr, 0x10);      // (health grows by a trace with every picture: the bar shows no less than a 500th)
        if (a != last || fabsf(has - had) > base * 0.002f || now - at > 500) { last = a; had = has; at = now; }
        if (now - at > 60) { Did(B_BAR); return; }       // drawn anew for some pictures after a change
    }
    ((void (__fastcall*)(void*, void*, int))0xa07530)(tile, nullptr, flags);
}
// Somebody whose outline is more than three times as large as his kind's measure says got no shadow (0x871601; meant for bodies whose limbs have
// flown apart). For small animals a jump is enough: the outline reaches from the ground to where they are, a radroach's shadow went out each time it
// leapt at you. There is room for a leap now, whatever the size.
static float __fastcall Outline(const float* bound) {
    const float r = ((float (__fastcall*)(const void*))0x84d030)(bound), most = (float)CALLER(double, -0x9c); if (r < most || r >= most + 300.f) return r;
    Did(B_SHADOW); return g_dbgOldFixes ? r : 0.f;
}
// The picture a person's shadow is made from looks at the place he stands on, and is as wide as he is. Whoever leaps, flies or is thrown is somewhere
// else than his place says: he was cut off at the picture's edge, and of his shadow a corner was left or nothing. The picture follows him now,
// as far as is needed to have him in it (0xB9D16C the light, 0xB9E244 and 0xB9E4EC the picture).
static float s_aimOff = 0;
static void* __fastcall ShadowAim(uint8_t* node, void*, const void* name) {
    static uint8_t copy[0x24]; uint8_t* x = ((uint8_t* (__fastcall*)(void*, void*, const void*))0xa5bdd0)(node, nullptr, name);
    const float* b = *(const float* const*)(node + 0x20); if (!x || !b || g_dbgOldFixes) return x;
    const float *at = (const float*)(node + 0x8c), scale = at[3], *mid = (const float*)(x + 0xc), *half = (const float*)(x + 0x18); if (!(scale > 0.01f)) return x;
    float v[3], l = 0; for (int i = 0; i < 3; ++i) { v[i] = b[i] - at[i] - mid[i] * scale; l += v[i] * v[i]; } l = sqrtf(l);
    const float wide = std::min(256.f, std::max(b[3], 1.5f * scale * std::max(half[0], std::max(half[1], half[2])))), off = std::min(l, l + 0.85f * b[3] - wide);
    if (!(off > 1.f) || !(l < 2000.f)) return x;
    memcpy(copy, x, sizeof copy); for (int i = 0; i < 3; ++i) ((float*)(copy + 0xc))[i] += v[i] / l * off / scale; Did(B_AIM); s_aimOff = off; return copy;
}
// And a shadow fades with the distance from the light that is made for it, which stands close above the person and reaches eight times as far as
// he is large: 512 units for people, 160 for a radroach. A leap of 100 units, and the ground was out of its reach. It reaches as far as people's now,
// at least, and further for who is away from his place (0x87183E).
static void __fastcall ShadowLight(uint8_t* light, void*, void* lights, float x, float y, float z) {
    s_aimOff = 0; ((void (__fastcall*)(void*, void*, void*, float, float, float))0xb9d150)(light, nullptr, lights, x, y, z); uint8_t* l = *(uint8_t**)(light + 0xf8);
    if (!l || g_dbgOldFixes) return; float& reach = *(float*)(l + 0xe0); const float want = std::max(reach, 640.f) + 12.f * s_aimOff; if (want > reach) { reach = want; ++*(uint32_t*)(l + 0xa8); }
}
// Spent casings lie for as long as the game's data says, not 2 seconds when they were fired in the first person.
static float __cdecl CasingTime(float set, float) { Did(B_CASING); return set; }

// ------------------------------------------------------------------ what counts
// "Use this item so many times": what other people put on or ate counted for the player's challenges.
static bool __cdecl UsedCounts(int type, int count, void* a, void* b, uint32_t c, uint32_t d, uint32_t e) {
    if (CALLER(uint8_t*, -0x80) != Player()) { Did(B_CHALLENGE); return false; }
    return ((bool (__cdecl*)(int, int, void*, void*, uint32_t, uint32_t, uint32_t))0x5f5950)(type, count, a, b, c, d, e);
}
// "Kill so many": somebody who can only be knocked out counted as killed, as often as he was knocked out.
static bool __fastcall KillCounted(uint8_t* a) {
    if (((bool (__fastcall*)(void*))0x566950)(a)) return true;
    if (!((bool (__fastcall*)(void*))0x87f3d0)(a)) return false;
    Did(B_DOWN); return true;
}
// Disintegrations: a pile of ash counted again each time its place was loaded (0x8A1BC2). Those count that have just been made.
struct Killed { uint32_t id; DWORD at; }; static Killed s_killed[32]; static int s_killedAt = 0;
static void (__fastcall* o_Kill)(uint8_t*, void*, void*, float);
static void __fastcall Hk_Kill(uint8_t* a, void* e, void* by, float damage) { s_killed[s_killedAt++ & 31] = {*(uint32_t*)(a + 0xc), GetTickCount()}; o_Kill(a, e, by, damage); }
static void __cdecl AshCounts(int stat) {
    const uint32_t id = *(uint32_t*)(CALLER(uint8_t*, -8) + 0xc); const DWORD now = GetTickCount();
    for (Killed& k : s_killed) if (k.id == id && k.at && now - k.at < 60000) { k = {}; ((void (__cdecl*)(int))0x4d5c60)(stat); return; }
    Did(B_ASH);
}
// How fast the player reloads and draws goes by his perks and is worked out when he takes a weapon. A loaded game gives him the weapon before the
// perks: Rapid Reload did nothing until he put the weapon away. Worked out again when the game goes on.
// And later on it is worked out only when he takes a weapon or a perk comes or goes, the drawing not even then: Agility from a chem, clothes, an
// implant or a crippled arm did nothing until the next weapon.
// A hit in VATS is worked out in advance, with the part that is hit and whether it is a critical one. If the projectile has an explosion of its
// own, the hit is afterwards cut down to the bare damage of the projectile (0x89A1A7). For the Gauss Rifle, the Tesla Cannon, the Plasma Caster
// and the Arc Welder the "explosion" is only the flash and does no damage, so their hits in the head and their criticals counted for nothing.
static void* __fastcall BlastThatHurts(const uint8_t* projectile) {
    uint8_t* x = *(uint8_t* const*)(projectile + 0x84); if (!x || g_dbgOldFixes || *(const float*)(x + 0x78) > 0) return x;      // its data begin at 0x74: force, damage
    Did(B_VATSHIT); return nullptr;
}
// Weapons that are loaded round by round: after the last one (0x8BABCA), or when a shot breaks it off (0x948CEC), the arms are given the pose for
// walking or standing without a weapon, because the kind of weapon is never filled in: the weapon hangs in the air until something else moves it.
int g_reloadEnd = 1;
static uint16_t __fastcall ReloadEnds(uint8_t* anim, void*, int group, int again) {
    const auto plain = (uint16_t (__fastcall*)(void*, void*, int, int))0x495740; uint8_t* who = *(uint8_t**)(anim + 4);
    if (g_dbgOldFixes || !g_reloadEnd || !who) return plain(anim, nullptr, group, again);
    uint8_t* process = *(uint8_t**)(who + 0x68); void* weapon = process ? ((void* (__fastcall*)(void*))(*(void***)process)[0x148 / 4])(process) : nullptr; if (!weapon) return plain(anim, nullptr, group, again);
    if (g_reloadEnd == 2) return 0xff;
    const int kind = (group & 0xff) == 0xff ? 0 : group & 0xff; const uint16_t g = ((uint16_t (__fastcall*)(void*, void*, int, void*, int, void*))0x897910)(who, nullptr, kind, weapon, 0, anim);
    if (g == 0xff) return plain(anim, nullptr, group, again); Did(B_RELOAD); return g;
}
// Perks go by lists of weapons, and a list of the main game cannot name what an add-on brings. The add-ons put their weapons in with a script
// when they start, and forgot some that the perk's own text means. They go in the same way, through the game's own function (0x590010), which
// leaves alone what is there already.
struct Listed { uint8_t listFrom; uint32_t list; uint8_t from; uint32_t weapon; };
static const Listed kListed[] = {
    {0, 0x138561, 1, 0xbd09}, {0, 0x138561, 1, 0x10589}, {0, 0x138561, 1, 0x12209},       // Cowboy: the Cosmic Knife, three kinds
    {0, 0x138561, 5, 0x811},                                                               // and the Time Bomb, High Yield
    {0, 0x165aeb, 1, 0xbbc2}, {0, 0x165aeb, 4, 0x4c4e},                                         // The Professional: Police Pistol, Flare Gun
    {0, 0x16b00e, 1, 0x119e},                                                            // Loose Cannon: the Throwing Knife Spear
    {2, 0xf676, 4, 0x46c4}, {2, 0xf676, 4, 0x46c3}, {2, 0xf676, 5, 0x850}, {2, 0xf676, 5, 0x806},            // Grunt: both grenade rifles, Assault Carbine (GRA), Bozar
    {0, 0x7627f, 1, 0x1140b},                                                                  // what sets off gas: the Demolition Charge
};
static const char* const kGameFiles[] = {"FalloutNV.esm", "DeadMoney.esm", "HonestHearts.esm", "OldWorldBlues.esm", "LonesomeRoad.esm", "GunRunnersArsenal.esm"};
static int FileAt(int which) {          // the place of one of the game's files among those that are loaded
    if (!which) return 0;
    uint8_t* h = At<uint8_t*>(0x11c3f2c); const uint32_t n = h ? ((uint32_t (__fastcall*)(void*))0x51f550)(h) : 0;
    for (uint32_t i = 0; i < n && i < 255; ++i) { const uint8_t* f = ((const uint8_t* (__fastcall*)(void*, void*, int))0x465010)(h, nullptr, (int)i); if (f && !_stricmp((const char*)f + 0x20, kGameFiles[which])) return (int)i; }
    return -1;
}
int PluginPlace(int which) { return which < 6 ? FileAt(which) : -1; }
static void WeaponsForPerks() {
    int at[6]; for (int i = 0; i < 6; ++i) at[i] = FileAt(i);
    const auto form = (uint8_t* (__cdecl*)(uint32_t))0x4839c0;
    for (const Listed& x : kListed) {
        if (at[x.listFrom] < 0 || at[x.from] < 0) continue;
        uint8_t *l = form(x.list | (uint32_t)at[x.listFrom] << 24), *w = form(x.weapon | (uint32_t)at[x.from] << 24); if (!l || !w || l[4] != 0x55 || w[4] != 0x28) continue;
        uint32_t& n = *(uint32_t*)(l + 0x20); const uint32_t was = n; ((void (__fastcall*)(void*, void*, void*))0x590010)(l, nullptr, w); if (n != was) Did(B_LISTED);
    }
}
// The Damage Threshold in the Pip-Boy: perks that help against one kind of weapon, or against one kind of people, were asked as if the player
// were being hit by himself with the weapon in his own hand: Hit the Deck showed 25 more with a grenade in hand. Now an ordinary pistol asks.
static void __cdecl ThresholdShown(int what, void* who, void*, void* weapon, float* v) {
    uint8_t* pistol = g_dbgOldFixes ? nullptr : ((uint8_t* (__cdecl*)(uint32_t))0x4839c0)(0xe3778); if (pistol && pistol[4] == 0x28) weapon = pistol; ((void (__cdecl*)(int, void*, void*, void*, float*))0x5e58f0)(what, who, pistol && pistol[4] == 0x28 ? pistol : who, weapon, v);
}
void BugsFrame(bool inWorld) {
    static bool loaded = true; static float agility = 0; if (!inWorld) { loaded = true; return; }
    uint8_t* p = Player(); if (!p || g_dbgOldFixes) return;
    const float now = ((float (__fastcall*)(void*, void*, int))(*(void***)(p + 0xa4))[3])(p + 0xa4, nullptr, 10);
    if (!loaded && now == agility) return; if (loaded) WeaponsForPerks(); loaded = false; agility = now;
    ((void (__fastcall*)(void*))0x8c1940)(p); ((void (__fastcall*)(void*))0x8c17c0)(p); Did(B_SPEED);
}
static void __fastcall SpeedsToo(uint8_t* p) { ((void (__fastcall*)(void*))0x8c17c0)(p); if (p == Player() && !g_dbgOldFixes) { ((void (__fastcall*)(void*))0x8c1940)(p); Did(B_SPEED); } }
// The skills Medicine and Survival make chems and food stronger, and what they do harm with as well: the better the doctor, the worse his
// hangover. What harms stays as it is, in the effect and in what the Pip-Boy says about it.
static bool Harms(const uint8_t* effectItem) { const uint8_t* s = effectItem ? *(const uint8_t* const*)(effectItem + 0x14) : nullptr; return s && (*(const uint32_t*)(s + 0x58) & 4); }
static float __fastcall MedicineFor(void* a) { const uint8_t* e = CALLER(const uint8_t*, -0x74); if (e && Harms(*(const uint8_t* const*)(e + 0xc))) { Did(B_HARM); return 1.f; } return ((float (__fastcall*)(void*))0x8bebb0)(a); }
static float __fastcall SurvivalFor(void* a) { const uint8_t* e = CALLER(const uint8_t*, -0x74); if (e && Harms(*(const uint8_t* const*)(e + 0xc))) { Did(B_HARM); return 1.f; } return ((float (__fastcall*)(void*))0x8bec80)(a); }
// The Pip-Boy's text sums the effects up by what they change (0x7E0B20): five numbers for each, without the effect itself. What harms is below zero there.
static bool ToldHarms(const int* const* n) { return n && *n && **n < 0; }
static float __fastcall MedicineTold(void* a) { return ToldHarms(CALLER(const int* const*, -0xac)) ? 1.f : ((float (__fastcall*)(void*))0x8bebb0)(a); }
static float __fastcall SurvivalTold(void* a) { return ToldHarms(CALLER(const int* const*, -0xac)) ? 1.f : ((float (__fastcall*)(void*))0x8bec80)(a); }
// Perks that let chems last longer did the same for food and drink (0x823707; the question there is "does it harm?", and what does is left out).
static bool __fastcall ChemLasts(void* effectItem) {
    if (((bool (__fastcall*)(void*))0x404710)(effectItem)) return true;
    void* what = CALLER(void*, -0x3c); const auto is = (bool (__fastcall*)(void*, void*, int))0x4029d0;
    if (what && is(what, nullptr, 2) && !is(what, nullptr, 4)) { Did(B_FOOD); return true; }
    return false;
}

static volatile LONG s_fadeUses, s_fadeMet;
long OwnersMet();
static void HandsTell(FILE* f) { fprintf(f, "health bar asked for %ld times, trades over %ld; two threads at one owner %ld; ", s_barAsked, s_tradesOver, OwnersMet()); fprintf(f, "fades used %ld times, two threads at once %ld times; ", s_fadeUses, s_fadeMet); fprintf(f, "the hands' camera was off by %.5f, at most %.5f, %.5f on average of %ld; ", g_handsOff[0], g_handsOff[1], s_handsN ? g_handsOff[2] / s_handsN : 0.f, s_handsN); }
// For tests: the Fallout 3 mod found two threads in the list of the menus' fades at once. Does it happen here?
static CRITICAL_SECTION s_fadeCs;
struct FadeTurn { FadeTurn() { InterlockedIncrement(&s_fadeUses); if (!TryEnterCriticalSection(&s_fadeCs)) { InterlockedIncrement(&s_fadeMet); EnterCriticalSection(&s_fadeCs); } } ~FadeTurn() { LeaveCriticalSection(&s_fadeCs); } };
static void (__fastcall* o_FadeNew)(void*, void*, int, float, float, float, int); static void __fastcall Hk_FadeNew(void* t, void* e, int a, float b, float c, float d, int k) { FadeTurn x; o_FadeNew(t, e, a, b, c, d, k); }
static void (__fastcall* o_FadeAway)(void*, void*, int); static void __fastcall Hk_FadeAway(void* t, void* e, int a) { FadeTurn x; o_FadeAway(t, e, a); }
static void (__cdecl* o_FadeAll)(); static void __cdecl Hk_FadeAll() { FadeTurn x; o_FadeAll(); }
static void FadesTest() { InitializeCriticalSection(&s_fadeCs); GameCodeHook((void*)0xa07c60, (void*)&Hk_FadeNew, (void**)&o_FadeNew, "fades (test)"); GameCodeHook((void*)0xa07dc0, (void*)&Hk_FadeAway, (void**)&o_FadeAway, "fades (test)"); GameCodeHook((void*)0xa080d0, (void*)&Hk_FadeAll, (void**)&o_FadeAll, "fades (test)"); }
void BugsInstall() {
    if (g_cfg.dbgRemote) FadesTest();
    if (g_cfg.fixCrashes) {
        // A file that is looked for in all archives and is in none: the function goes home without giving back the lock (0xAF6A68), and from
        // then on every other thread that wants to read from an archive waits for ever.
        { const uint8_t was[] = {0xe9, 0x20, 0x01, 0, 0}; JumpTo(0xaf6a6a, 0xaf6b82, was, 5, "The archives' lock"); }
        // Out of doors, when the next squares of land are due while an earlier one is still being read, the main thread waits for that one's task
        // (0x5289B0): as long as it is running (3) "or done" (5). Meant was "being finished" (4), as everywhere else. Done tasks are put away by the main
        // thread itself, so it waited for ever: the picture stands still while walking, riding a fall or being thrown by an explosion.
        { const uint8_t was[] = {0x83, 0x79, 0x0c, 5}, now[] = {0x83, 0x79, 0x0c, 4}; Mend(0x5289c3, was, now, 4, "Waiting for the land"); }
        WriteCall(0x7db507, 0x44ddc0, (void*)&LimbFirst, "Healing a limb"); WriteCall(0x7db525, 0x44ddc0, (void*)&LimbAgain, "Healing a limb");
        WriteCall(0x78062d, 0x44ddc0, (void*)&ThingIn, "Choosing nothing"); WriteCall(0x780634, 0x401170, (void*)&KindOf, "Choosing nothing");
        { const uint8_t was[] = {0x8b, 0x8a, 0x78, 0x3e, 0, 0}, now[] = {0xeb, 0x21, 0x90, 0x90, 0x90, 0x90}; Mend(0x7b93c8, was, now, 6, "Leaving the roulette table"); }
    }
    if (g_cfg.fixCrashes) GameCodeHook((void*)0x8b1070, (void*)&Hk_EndTalk, (void**)&o_EndTalk, "the end of a talk");
    if (g_cfg.fixCrashes) {
        GameCodeHook((void*)0x8a5580, (void*)&Hk_Talks, (void**)&o_Talks, "conversations"); GameCodeHook((void*)0x8a5d10, (void*)&Hk_TalksToo, (void**)&o_TalksToo, "conversations");
        if (GameCodeHook((void*)0x762950, (void*)&Hk_TalkWindow, (void**)&o_TalkWindow, "the window of a talk")) GameCodeHook((void*)0x976680, (void*)&Hk_Forget, (void**)&o_Forget, "who is gone");
        GameCodeHook((void*)0x8bc590, (void*)&Hk_LastWord, (void**)&o_LastWord, "the last word");
        WriteCall(0x5a2b6c, 0x55d520, (void*)&NameOf, "names in the console"); WriteCall(0x5a2b84, 0x55d520, (void*)&NameOf, "names in the console");
    }
    if (g_cfg.fixAudio) {
        WriteCall(0x4f49ab, 0x4727f0, (void*)&RegionSet, "Regions' music"); WriteCall(0x4f49d2, 0x4727f0, (void*)&RegionSet, "Regions' music");
        GameCodeHook((void*)0x598060, (void*)&Hk_CaveMusic, (void**)&o_CaveMusic, "music in a fight");
        { const uint8_t was[] = {0x8b, 0x4d, 0xe8, 0x83, 0x39, 0}; JumpTo(0x9699b9, (uint32_t)(uintptr_t)&MarkerOn, was, 6, "Music markers"); }
    }
    if (g_cfg.fixLight) {
        { const uint8_t was[] = {0x6a, 0}, now[] = {0x6a, 1}; Mend(0x63e704, was, now, 2, "The sun's glare"); }       // it got the picture of the sun
        // From sunrise to noon the look of the day should turn into that of noon, and back until sunset. The two were the wrong way round: noon's
        // look came at one stroke when the sun was up, was gone at noon, and was there in full when the sunset began.
        const uint8_t day1[] = {0xc7, 0x45, 0xd4, 1, 0, 0, 0}, noon1[] = {0xc7, 0x45, 0xd4, 4, 0, 0, 0}, day2[] = {0xc7, 0x45, 0xec, 1, 0, 0, 0}, noon2[] = {0xc7, 0x45, 0xec, 4, 0, 0, 0};
        Mend(0x63f382, day1, noon1, 7, "The look of noon"); Mend(0x63f389, noon2, day2, 7, "The look of noon"); Mend(0x63f3f4, noon1, day1, 7, "The look of noon"); Mend(0x63f3fb, day2, noon2, 7, "The look of noon");
    }
    WriteCall(0x871601, 0x84d030, (void*)&Outline, "Shadows of who jumps");
    for (uint32_t at : {0xb9d16cu, 0xb9e244u, 0xb9e4ecu}) WriteCall(at, 0xa5bdd0, (void*)&ShadowAim, "Shadows of who jumps");
    WriteCall(0x87183e, 0xb9d150, (void*)&ShadowLight, "Shadows of who jumps");
    WriteCall(0x874f55, 0xa59c60, (void*)&HandsPlaced, "The hands' camera");
    for (uint32_t at : {0x772f53u, 0x772f66u, 0x772f79u, 0x772f8bu}) WriteCall(at, 0xa07530, (void*)&BarRedraw, "The health bar");
    if (!g_cfg.fixData) return;
    { const uint32_t from = 0x7b9c40, to = from + 8360; int n = 0;
      for (uint32_t a = from; a + 5 < to; ++a) if (*(const uint8_t*)a == 0xe8 && a + 5 + *(const int32_t*)(a + 1) == 0x5ae3d0) { WriteCall(a, 0x5ae3d0, (void*)&BetNumber, "The roulette's numbers"); ++n; }
      if (n) WriteCall(0x7bdcff, 0x6815c0, (void*)&BetNumberIs, "The roulette's numbers");
      const uint8_t was[] = {0x8b, 0x8d, 0x9c, 0xfb, 0xff, 0xff}; JumpTo(0x7bdd5f, (uint32_t)(uintptr_t)&OutsideBet, was, 6, "The roulette's red and black"); }
    { const uint8_t was[] = {0x8b, 0x90, 0xb0, 0x04, 0, 0, 0xff, 0xd2}; uint8_t now[8] = {0x8b, 0x55, 0x08, 0xe8}; const uint32_t rel = (uint32_t)(uintptr_t)&DyingTime - (0x8ec5c6 + 8); memcpy(now + 4, &rel, 4); Mend(0x8ec5c6, was, now, 8, "Last words"); }
    WriteCall(0x89a1a7, 0x4fd3c0, (void*)&BlastThatHurts, "Hits in VATS");
    WriteCall(0x8babca, 0x495740, (void*)&ReloadEnds, "The end of reloading"); WriteCall(0x948cec, 0x495740, (void*)&ReloadEnds, "The end of reloading");
    WriteCall(0x782c1d, 0x5e58f0, (void*)&ThresholdShown, "The Damage Threshold in the Pip-Boy");
    WriteCall(0x9b012a, 0x477ba0, (void*)&DestroyedFor, "Explosions"); WriteCall(0x9b03e5, 0x477ba0, (void*)&DestroyedFor, "Explosions");
    WriteCall(0x75b2fb, 0xa1c520, (void*)&TradeOver, "The end of a trade");
    if (GameCodeHook((void*)0x6061b0, (void*)&Hk_Dress, (void**)&o_Dress, "people's weapons")) { WriteCall(0x6061e8, 0x4ab400, (void*)&WornWeapon, "People's weapons"); WriteCall(0x5719ff, 0x4ab750, (void*)&HeldWeapon, "People's weapons"); }
    GameCodeHook((void*)0x8a1800, (void*)&Hk_LifeState, (void**)&o_LifeState, "who has died");
    WriteCall(0x52522a, 0x40ebd0, (void*)&CasingTime, "Spent casings");
    WriteCall(0x88d0e0, 0x5f5950, (void*)&UsedCounts, "Challenges"); WriteCall(0x88d0f8, 0x5f5950, (void*)&UsedCounts, "Challenges"); WriteCall(0x89dc0e, 0x566950, (void*)&KillCounted, "Challenges");
    if (GameCodeHook((void*)0x89d900, (void*)&Hk_Kill, (void**)&o_Kill, "kills")) WriteCall(0x8a1bc2, 0x4d5c60, (void*)&AshCounts, "Disintegrations");
    { const uint8_t was[] = {0xb9, 0x34, 0xe5, 0x1c, 0x01}, now[] = {0xb9, 0xc8, 0xea, 0x1c, 0x01}; Mend(0x647902, was, now, 5, "Too little skill for a weapon"); }     // the game's own number for skill is 0.01 a step; the one for strength, 0.025, was used for both
    { const uint8_t was[] = {0xeb, 0x16}, now[] = {0xeb, 0x23}; Mend(0x5eb79a, was, now, 2, "Companions' perks"); }     // a perk that works for the player through his companions was given to him once for each of them
    for (uint32_t at : {0x9638e7u, 0x9639c7u}) WriteCall(at, 0x8c17c0, (void*)&SpeedsToo, "How fast weapons are drawn");
    WriteCall(0x816533, 0x8bebb0, (void*)&MedicineFor, "Medicine"); WriteCall(0x4069f1, 0x8bebb0, (void*)&MedicineTold, "Medicine");
    WriteCall(0x8165c5, 0x8bec80, (void*)&SurvivalFor, "Survival"); WriteCall(0x406a5a, 0x8bec80, (void*)&SurvivalTold, "Survival");
    WriteCall(0x823707, 0x404710, (void*)&ChemLasts, "How long food lasts");
}
