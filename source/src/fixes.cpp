// Bugs of the engine itself, put right where they are: the sunlight, the light on the first-person weapon, what saved games
// drag along, and the old decompressor. Each was traced in the game's own code.
#include "common.h"
#include <algorithm>
#include <vector>
#include <math.h>
#include <zlib-ng.h>
#include "at.h"

// ------------------------------------------------------------------ the sunlight
// The sun stands at (x, y, z) in the sky; its light should come from there, that is, travel along (-x, -y, -z). The engine
// (0x6422A9) turns x round but not y: the light comes from the north although the sun is in the south.
// (Sun::Update asks for the setting fSunYExtreme there, 0x642298, and gets it turned round now.)
static float __fastcall SunY(void* setting) { const float y = ((float (__fastcall*)(void*))0x450410)(setting); return g_cfg.fixLight ? -y : y; }

// ------------------------------------------------------------------ the first-person weapon
// The hands are drawn near the middle of the world (their real place would cost precision): their place is taken off
// everything. The engine does that to the lights, but not to the eye (0xB78EF0), so their shine is reckoned for an eye far
// away and never shows; and it leaves the lights that hang on the weapon itself (the muzzle's flash) moved twice.
struct Mat16 { float m[16]; };
static void (__stdcall* o_Eye)(uint32_t, const uint8_t*, Mat16);
static const float* HandsOffset() { const uint8_t* s = At<uint8_t*>(0x11f91c8); return s ? (const float*)(s + 0x1e4) : nullptr; }
int g_eyeSeen = 0;
static void __stdcall Hk_Eye(uint32_t pass, const uint8_t* x, Mat16 m) {
    const float* o = HandsOffset(); float* eye = &At<float>(0x11fa2a0);
    if (!o || (o[0] == 0.f && o[1] == 0.f && o[2] == 0.f)) { o_Eye(pass, x, m); return; }
    // the hands' camera (Main + 0xA0) tells where the eye is among the moved things; when it is there already, nothing is left to do
    const uint8_t* main = At<uint8_t*>(0x11dea0c); const uint8_t* cam = main ? *(uint8_t* const*)(main + 0xa0) : nullptr; const float* c = cam ? (const float*)(cam + 0x8c) : nullptr; float now = 0, then = 0;
    for (int k = 0; c && k < 3; ++k) { now += fabsf(eye[k] - c[k]); then += fabsf(eye[k] + o[k] - c[k]); }
    if (g_cfg.dbgRemote && g_eyeSeen++ == 0 && c) Log("Hands: eye %.1f %.1f %.1f offset %.1f %.1f %.1f camera %.1f %.1f %.1f pass %u", eye[0], eye[1], eye[2], o[0], o[1], o[2], c[0], c[1], c[2], pass);
    if (!g_cfg.fixLight || !c || then >= now) { o_Eye(pass, x, m); return; }
    const float was[3] = {eye[0], eye[1], eye[2]};
    for (int k = 0; k < 3; ++k) eye[k] += o[k];
    o_Eye(pass, x, m);
    memcpy(eye, was, 12);
}
static int LightsUnder(uint8_t* n, const float* o, int depth) {
    if (!n || depth > 40) return 0;
    const uint32_t vt = *(uint32_t*)n; int k = 0;
    if (vt == 0x109dd0c || vt == 0x10a01cc) {                       // NiPointLight, NiSpotLight
        const uint8_t* p = *(uint8_t**)(n + 0x18); if (!p) return 0;
        // where it hangs: its parent's turn, size and place on its own place. Already put right (the Pip-Boy's light): not there.
        const float *r = (const float*)(p + 0x68), *t = (const float*)(p + 0x8c), *l = (const float*)(n + 0x58), s = *(const float*)(p + 0x98); float* w = (float*)(n + 0x8c); float d = 0;
        for (int a = 0; a < 3; ++a) d += fabsf(w[a] - (t[a] + s * (r[a * 3] * l[0] + r[a * 3 + 1] * l[1] + r[a * 3 + 2] * l[2])));
        if (d > 1.f) return 0;
        for (int a = 0; a < 3; ++a) w[a] -= o[a];
        return 1;
    }
    typedef uint8_t* (__thiscall* IsNode_t)(uint8_t*);
    if (uint8_t* node = ((IsNode_t)(*(void***)n)[3])(n)) {        // the same test as the engine's: a node, or null
        uint8_t** c = *(uint8_t***)(node + 0xa0); const int m = *(uint16_t*)(node + 0xa6);
        for (int i = 0; c && i < m; ++i) k += LightsUnder(c[i], o, depth + 1);
    }
    return k;
}
int g_handLights = 0;
void FixHandLights() {                                            // the hands' camera is set: everything is in its place, nothing is drawn yet
    const float* o = HandsOffset(); uint8_t* player = At<uint8_t*>(0x11dea3c);
    if (!g_cfg.fixLight || !player || !o || (o[0] == 0.f && o[1] == 0.f && o[2] == 0.f)) return;
    const int n = LightsUnder(*(uint8_t**)(player + 0x694), o, 0); if (n) g_handLights += n;
}

// ------------------------------------------------------------------ the Pip-Boy's light on the land
// A piece of land takes three lights, the first three that ever reached it (0xBDF3E0). Near a camp or a street lamp the
// Pip-Boy's light came too late and lit everything but the ground. A light the player carries now always is among the three.
struct LightNode { LightNode *next, *prev; uint8_t* light; };
static void (__fastcall* o_Land)(uint8_t*, void*, uint32_t, uint32_t, short*, uint32_t, uint8_t*, uint32_t, uint32_t); int g_landLights = 0;
static void __fastcall Hk_Land(uint8_t* p, void* e, uint32_t a1, uint32_t a2, short* a3, uint32_t a4, uint8_t* a5, uint32_t a6, uint32_t a7) {
    const uint8_t* player = At<uint8_t*>(0x11dea3c);
    if (g_cfg.fixLight && player && p) {
        const float* at = (const float*)(player + 0x30); LightNode* third = nullptr; int k = 0;
        for (LightNode* n = *(LightNode**)(p + 0x60); n && k < 64; n = n->next) {
            const uint8_t* s = n->light; if (!s) break;
            const uint8_t* l = *(const uint8_t* const*)(s + 0xf8); const float* c = (const float*)(l + 0xd4);       // the same lights as the engine's search: on, not a shadow's, not black
            if (*(const short*)(s + 0x110) == 0xff || (l[0x30] & 1) || s[0xec] == 1 || (c[0] == 0.f && c[1] == 0.f && c[2] == 0.f)) continue;
            if (++k == 3) third = n;
            if (k <= 3) continue;
            const float *w = (const float*)(l + 0x8c), x = w[0] - at[0], y = w[1] - at[1], z = w[2] - at[2] - 70.f;
            if (x * x + y * y + z * z < 150.f * 150.f) { std::swap(n->light, third->light); ++g_landLights; break; }
        }
    }
    o_Land(p, e, a1, a2, a3, a4, a5, a6, a7);
}

// ------------------------------------------------------------------ the brightness of short lights
// Lights have a brightness of their own in the game's data (most explosions' is 2, the laser rifle's muzzle flash's 1.2, the
// Gauss rifle's 2.4). Where the engine makes a light it uses it; then the updates of explosions, muzzle flashes and flying
// shots write how far the light has faded (1 to 0) over it. Here the two are multiplied, as with every other light.
bool g_dbgOldFixes = false;                                       // for tests: the fixes of 1.07 off
static float Bright(const uint8_t* base, int at) { const uint8_t* l = base ? *(const uint8_t* const*)(base + at) : nullptr; if (!l || l[4] != 0x1e) return 1.f; const float f = *(const float*)(l + 0xb4); return f > 0.f && f < 20.f ? f : 1.f; }
float g_lightMax[3] = {};                                         // for tests: the brightest of explosions, muzzle flashes, shots
static void Seen(int k, float v) { if (v > g_lightMax[k]) g_lightMax[k] = v; }
static bool NewLight() { return g_cfg.fixLight && !g_dbgOldFixes; }
static void (__fastcall *o_BlastLight)(uint8_t*), (__fastcall *o_FlashLight)(uint8_t*), (__fastcall *o_ShotLight)(uint8_t*);
static void __fastcall Hk_BlastLight(uint8_t* e) { o_BlastLight(e); if (uint8_t* l = *(uint8_t**)(e + 0xc4)) if (NewLight()) *(float*)(l + 0xc4) *= Bright(*(uint8_t**)(e + 0x20), 0x80); if (uint8_t* l = *(uint8_t**)(e + 0xc4)) Seen(0, *(float*)(l + 0xc4)); }
void FlashOver(uint8_t* m);
static void __fastcall Hk_FlashLight(uint8_t* m) { o_FlashLight(m); FlashOver(m); if (uint8_t* l = *(uint8_t**)(m + 0x10)) if (NewLight()) *(float*)(l + 0xc4) *= Bright(*(uint8_t**)(m + 0x14), 0x74); if (uint8_t* l = *(uint8_t**)(m + 0x10)) Seen(1, *(float*)(l + 0xc4)); }
static void __fastcall Hk_ShotLight(uint8_t* p) { o_ShotLight(p); if (uint8_t* l = *(uint8_t**)(p + 0x114)) if (NewLight() && (*(uint32_t*)(p + 0xc8) >> 5 & 1)) *(float*)(l + 0xc4) *= Bright(*(uint8_t**)(p + 0x20), 0x70); if (uint8_t* l = *(uint8_t**)(p + 0x114)) Seen(2, *(float*)(l + 0xc4)); }

// ------------------------------------------------------------------ repairs
// How much the worn armor protects is worked out once and kept until something about it changes. A repair did not say so: after
// one by a trader the player was as badly protected as before, until he put something on or was hit.
static void (__fastcall *o_RepairPaid)(void*, void*, void*);
static void NewRating() { uint8_t* p = At<uint8_t*>(0x11dea3c); if (p && !g_dbgOldFixes) ((void (__thiscall*)(void*))(*(void***)p)[0x3c4 / 4])(p); }
static void __fastcall Hk_RepairPaid(void* menu, void* e, void* item) { if (!item) return; o_RepairPaid(menu, e, item); NewRating(); }

// A pile on the ground counts to 32,767. More caps or rounds dropped at once came out as a number below zero: whoever picked the
// pile up again had less than before. They fall in several piles now.
static void* (__fastcall* o_Drop)(uint8_t*, void*, void*, void*, int, void*, void*);
static void* __fastcall Hk_Drop(uint8_t* p, void* e, void* what, void* extra, int count, void* at, void* turn) {
    for (int k = 0; count > 32767 && !extra && !g_dbgOldFixes && k < 64; ++k) { o_Drop(p, e, what, extra, 32767, at, turn); count -= 32767; }
    return o_Drop(p, e, what, extra, count, at, turn);
}

// A place that has not been visited for days is made anew: who died there and comes back stands there again, but the pile of ash (or
// goo) he had become stayed on the floor for good, and opening it meant talking to him. Every death by energy weapons left one more.
static uint8_t (__fastcall* o_Expired)(uint8_t*); int g_ashGone = 0;
static uint8_t __fastcall Hk_Expired(uint8_t* cell) {
    const uint8_t r = o_Expired(cell); if (g_dbgOldFixes) return r;
    struct Node { uint8_t* ref; Node* next; }; uint8_t* found[64]; int n = 0; 
    for (Node* o = (Node*)(cell + 0xac); o && n < 64; o = o->next) if (uint8_t* p = o->ref) { const uint8_t* base = *(uint8_t**)(p + 0x20); if (base && base[4] == 0x15 && ((void* (__thiscall*)(void*))0x41e310)(p + 0x44) && !(*(uint32_t*)(p + 8) & 0x20)) found[n++] = p; }
    auto Link = [](uint8_t* p) { return ((uint8_t* (__thiscall*)(void*))0x41e310)(p + 0x44); };
    for (int i = 0; i < n; ++i) {
        uint8_t* who = Link(found[i]); if (!who) continue; void** vt = *(void***)who;
        if (!((char (__thiscall*)(void*))vt[0x100 / 4])(who) || ((char (__thiscall*)(void*, int))vt[0x22c / 4])(who, 0)) continue;      // not a person, or dead
        if (Link(who) == found[i]) ((void (__thiscall*)(void*, void*))0x41e340)(who + 0x44, nullptr);
        ((void (__thiscall*)(void*, void*))0x41e340)(found[i] + 0x44, nullptr); ((void (__thiscall*)(void*))0x572270)(found[i]); ++g_ashGone;
    }
    return r;
}

// ------------------------------------------------------------------ what went by frames instead of time
// People who bump into each other are turned aside, less with every frame (0.05 each, made for 60 a second).
static long double (__fastcall* o_Aside)(uint8_t*, void*, float, float);
static long double __fastcall Hk_Aside(uint8_t* c, void* e, float turn, float dt) {
    if (g_dbgOldFixes) return o_Aside(c, e, turn, dt);
    float &by = *(float*)(c + 0x528), &left = *(float*)(c + 0x52c);
    if (left <= 0.f) { by = 0.f; return turn; }
    const float now = by, t = std::min(left, dt); left -= dt; by -= 3.f * dt; return (long double)now * t + turn;
}

// ------------------------------------------------------------------ what is loaded first
// Places near the player are to be loaded first. Of the distances to the east and to the north the engine takes the larger one,
// but it compares them with their signs: what lies to the west or south could count as close by. (0x458BE0, the last answer kept at 0x11C3F04)
static int (__fastcall* o_Near)(uint8_t*, void*, uint8_t*, const float*);
static int __fastcall Hk_Near(uint8_t* tes, void* e, uint8_t* cell, const float* at) {
    if (g_dbgOldFixes || !cell || (cell[0x24] & 1)) return o_Near(tes, e, cell, at);
    const int x = ((int (__thiscall*)(void*))0x544c30)(cell), y = ((int (__thiscall*)(void*))0x544c60)(cell);
    const int cx = at ? (int)lrintf(at[0]) >> 12 : *(int*)(tes + 0x24), cy = at ? (int)lrintf(at[1]) >> 12 : *(int*)(tes + 0x28);
    return std::max(abs(x - cx), abs(y - cy)) <= 1 ? 1 : 3;
}

// ------------------------------------------------------------------ saved games
// Each shot and explosion remembers who caused it, and who saw him at that moment. For the player that list holds everyone
// he ever met, thousands in a long game. Nothing reads it, but it is written into every saved game. For the player it stays
// empty; a game saved before is cleaned when it is loaded.
struct Cause { uint8_t* actor; void* seen; float pos[3]; int id, refs; };
static Cause* (__fastcall* o_CauseNew)(Cause*, void*, uint8_t*); static void (__fastcall* o_CauseLoaded)(Cause*, void*, void*);
int g_causes[3] = {};                                             // debug: made for the player, entries kept out, entries cleaned away
static int Entries(const void* l) { int n = 0; for (auto p = (void* const*)l; p && n < 1000000; p = (void* const*)p[1]) if (p[0]) ++n; return n; }
static void EmptyCause(Cause* c) {
    uint8_t* a = c->actor; float p[3]; memcpy(p, c->pos, 12);
    ((void (__thiscall*)(Cause*))0x66e200)(c);                   // the engine's own: gives the list back and forgets the rest
    c->actor = a; memcpy(c->pos, p, 12);
}
static Cause* __fastcall Hk_CauseNew(Cause* c, void* e, uint8_t* actor) {
    if (!actor || actor != At<uint8_t*>(0x11dea3c)) return o_CauseNew(c, e, actor);
    if (g_cfg.dbgRemote && !g_cfg.fixSaves) { o_CauseNew(c, e, actor); ++g_causes[0]; g_causes[1] += Entries(c->seen); return c; }
    if (!g_cfg.fixSaves) return o_CauseNew(c, e, actor);
    o_CauseNew(c, e, nullptr); c->actor = actor; memcpy(c->pos, actor + 0x30, 12); ++g_causes[0]; return c;
}
static void __fastcall Hk_CauseLoaded(Cause* c, void* e, void* file) {
    o_CauseLoaded(c, e, file);
    if (g_cfg.fixSaves && c->seen && c->actor && c->actor == At<uint8_t*>(0x11dea3c)) { g_causes[2] += Entries(c->seen); EmptyCause(c); }
}

// ------------------------------------------------------------------ the room for grass
// The engine makes room for the grass of one spot once, as much as the density set at that moment needs (0x57CD10). A denser
// one chosen later (Grass Density, while playing) was written beyond it: a crash a few places later. Room for the densest, always.
static void* (__fastcall* o_GrassRoom)(void*);
static void* __fastcall Hk_GrassRoom(void* g) {
    int& size = At<int>(0x11ca528); const int was = size;
    if (size > 40) size = 40;
    void* r = o_GrassRoom(g); size = was; return r;
}

// The same with the shadows: places for as many as were set at the start (0xB57420), and nobody looks whether there is one
// left when the number is raised (or shadows are turned on) while playing. Places for 16, always; they are small.
static void (__cdecl* o_ShadowRoom)();
static void __cdecl Hk_ShadowRoom() { uint32_t& n = At<uint32_t>(0x11f916c); if (g_cfg.dbgRemote) Log("Room for shadows: %u", n); if (n < 16) n = 16; o_ShadowRoom(); }

// ------------------------------------------------------------------ a crash
// Looks for a part of a body or a thing by its name (0xC4B310). It asks the list of names that hangs on the thing; that of
// a body which is just being thrown away is empty, and the engine went on without looking (an actor changes his weapon
// while his place is left behind). Then the parts themselves are searched.
static uint8_t* (__cdecl* o_Part)(uint8_t*, const char*, char); int g_partSaved = 0;
static uint8_t* __cdecl Hk_Part(uint8_t* thing, const char* name, char deep) {
    if (thing && name) {
        const uint8_t* names = ((uint8_t* (__thiscall*)(uint8_t*, const void*))0xa5c570)(thing, (const void*)0x11f36ac);
        if (names && !*(void* const*)(names + 0x78)) {
            if (!g_partSaved++) Log("A part (%s) of a thing without its list of names: the game would have crashed here", name);
            if (!deep) return nullptr;
            const char* s = ((const char* (__cdecl*)(const char*))0xa5b690)(name);
            uint8_t* r = ((uint8_t* (__thiscall*)(uint8_t*, const char**))(*(void***)thing)[0x9c / 4])(thing, &s);
            if (s != At<const char*>(0x109b220)) InterlockedDecrement((volatile LONG*)(s - 8));
            return r;
        }
    }
    return o_Part(thing, name, deep);
}

// A place keeps a list of its things whose scripts run (and one of those that activate others). When a thing goes, it is only taken
// off when it still has a script, and somebody who had it from an item he carried has lost that by then: the game went on running
// the script of a thing whose memory belonged to others already (found by letting 1,800 people come and go).
static void (__fastcall* o_LeaveCell)(uint8_t*, void*, uint8_t*); int g_leftOn = 0;
static void __fastcall Hk_LeaveCell(uint8_t* cell, void* e, uint8_t* ref) {
    o_LeaveCell(cell, e, ref);
    uint8_t* loaded = cell && ref ? *(uint8_t**)(cell + 0xc4) : nullptr; if (!loaded || g_dbgOldFixes) return;
    struct Node { uint8_t* ref; Node* next; };
    for (int at : {0x4c, 0x54}) for (int guard = 0; guard < 8; ++guard) {
        bool there = false; for (const Node* n = (const Node*)(loaded + at); n; n = n->next) if (n->ref == ref) { there = true; break; }
        if (!there) break;
        ((void (__thiscall*)(void*, uint8_t**))0x905330)(loaded + at, &ref);
        if (!g_leftOn++) Log("A thing that is gone was still on its place's list of scripts: taken off");
    }
}
// Somebody whose model has no movements of its own is killed: the engine stops all of them without looking whether there are any.
static void (__fastcall* o_StopAll)(uint8_t*, void*, int);
static void __fastcall Hk_StopAll(uint8_t* m, void* e, int how) { if (m) o_StopAll(m, e, how); }

// People far from the player are kept with less about them than those near (Actor::ChangeProcessLevel, 0x8860D0), by whether the
// cell they stand in is loaded. That was asked about the player too: when he is moved several cells at once (player.setpos), his old
// cell goes while he still stands in it. He was kept like somebody far away then, and the rest of the game, which knows that he never
// is, took what lies behind his shortened data for lists, and gave back memory that belonged to others (a crash within a frame or two).
static uint32_t (__fastcall* o_Level)(uint8_t*); static int s_far = 0;
static uint32_t __fastcall Hk_Level(uint8_t* who) {
    if (who && who == At<uint8_t*>(0x11dea3c)) { if (const uint8_t* p = *(uint8_t**)(who + 0x68)) if (!*(int*)(p + 0x28)) { const int to = ((int (__thiscall*)(void*))0x9334b0)(who); if (to && s_far++ < (g_cfg.dbgRemote ? 12 : 1)) { char t[200]; int n = snprintf(t, sizeof t, "The player stays with the people near him (the engine wanted level %d)", to);
            if (g_cfg.dbgRemote) { uint32_t* b = (uint32_t*)__builtin_frame_address(0); for (int i = 0; i < 9 && b; ++i) { uint32_t v[2]; if (!ReadMem((uint32_t)(uintptr_t)b, v, 8)) break; n += snprintf(t + n, sizeof t - n, " %X", v[1]); b = (uint32_t*)(uintptr_t)v[0]; } }
            Log("%s", t); } return 1; } }
    return o_Level(who);
}

// ------------------------------------------------------------------ New Vegas' own mistakes
// Each place is changed only when the code there is the one that was looked at.
static void Mend(uint32_t at, const void* was, const void* now, size_t n, const char* what) {
    if (!memcmp((const void*)at, now, n)) return; if (memcmp((const void*)at, was, n)) { Log("%s: unexpected code at %06X", what, at); return; } WriteMem((void*)at, now, n);
}
// The sign of a broken weapon in the HUD goes on and off by a fixed step with every picture (UpdateWeaponStatus, 0x7721C0): at 240
// pictures a second it flickers four times as fast as at 60. The step goes by the time now.
static double s_blink = 10.0; extern float g_dt;
static void OwnFixes() {
    { static const uint32_t ten = 0x1020758; const double* p = &s_blink; Mend(0x772691, &ten, &p, 4, "The sign of a broken weapon"); Mend(0x7726ae, &ten, &p, 4, "The sign of a broken weapon"); }
    // What a creature's resistance and threshold are raised or lowered by (perks, poisons, armour-piercing) counted twice: the function
    // that stands for a person's armour (0x8D4CC0, 0x8D4DB0) gave the sum of everything, and the rest was added to it again.
    if (g_cfg.fixData) {
        { static const uint8_t was[5] = {0x8b, 0x55, 0xfc, 0x52, 0x8b}, now[5] = {0xd9, 0x45, 0xf8, 0xeb, 0x5b}; Mend(0x8d4d2c, was, now, 5, "Creatures' resistance"); }
        { static const uint8_t was[5] = {0x8b, 0x55, 0xfc, 0x52, 0x8b}, now[5] = {0xd9, 0x45, 0xf8, 0xeb, 0x3a}; Mend(0x8d4e1c, was, now, 5, "Creatures' threshold"); }
        // How long somebody in a fight waits between two stimpaks: the time for them was read and then replaced by the one for other
        // chems, as a "break" was forgotten (0x99A840).
        { static const uint8_t was[2] = {0xe8, 0x87}, now[2] = {0xeb, 0x0d}; Mend(0x99a894, was, now, 2, "Stimpaks in a fight"); }
    }
}
static void DataFixes() {}

// ------------------------------------------------------------------ the decompressor
// The game's archives, people and land are packed with zlib 1.2.1 of 2003. The same streams through zlib-ng of today.
static int (__cdecl* o_InfInit)(zng_stream*, const char*, int); static int (__cdecl* o_Inf)(zng_stream*, int); static int (__cdecl* o_InfEnd)(zng_stream*);
static const unsigned long kOurs = 0x5a4e4721; int g_oldZlib = 0; volatile LONG64 g_infTime = 0; volatile LONG g_infOut = 0, g_infCalls = 0;
static int __cdecl Hk_InfInit(zng_stream* s, const char* v, int n) {
    if (!s || n != (int)sizeof(zng_stream) || g_oldZlib) { if (s && n == (int)sizeof(zng_stream)) s->reserved = 0; return o_InfInit(s, v, n); }
    s->zalloc = nullptr; s->zfree = nullptr; s->opaque = nullptr; s->state = nullptr;      // (theirs hands out a fixed piece, made for the old version's size)
    const int r = zng_inflateInit(s); s->reserved = kOurs; return r;
}
static int __cdecl Hk_Inf(zng_stream* s, int flush) {
    const bool ours = s && s->reserved == kOurs; if (!g_cfg.dbgRemote) return ours ? zng_inflate(s, flush) : o_Inf(s, flush);
    LARGE_INTEGER a, b; QueryPerformanceCounter(&a); const uint32_t out = s->avail_out;
    const int r = ours ? zng_inflate(s, flush) : o_Inf(s, flush);
    QueryPerformanceCounter(&b); InterlockedExchangeAdd64(&g_infTime, b.QuadPart - a.QuadPart); InterlockedExchangeAdd(&g_infOut, (LONG)(out - s->avail_out)); InterlockedIncrement(&g_infCalls);
    return r;
}
static int __cdecl Hk_InfEnd(zng_stream* s) {
    if (!s || s->reserved != kOurs) return o_InfEnd(s);
    const int r = zng_inflateEnd(s); s->state = nullptr; return r;
}

void FixesReport(FILE* f) {
    LARGE_INTEGER q; QueryPerformanceFrequency(&q);
    fprintf(f, "decompression (%s): %ld calls, %.1f MB, %.1f ms; player's causes %d, %d entries, %d cleaned; lights on the hands %d; hands' eye %d; carried light on the land %d\n", g_oldZlib ? "old" : "new", g_infCalls, g_infOut / 1048576.0, g_infTime * 1000.0 / q.QuadPart,
        g_causes[0], g_causes[1], g_causes[2], g_handLights, g_eyeSeen, g_landLights);
    g_infTime = 0; g_infOut = g_infCalls = 0; memset(g_causes, 0, sizeof(g_causes)); g_handLights = g_eyeSeen = g_landLights = 0;
}
void RescueFrame();
void FixesFrame() { s_blink = 600.0 * std::min(g_dt, 0.1f); DataFixes(); RescueFrame(); }
// When things are put into the physics while a place is loaded, Havok (0xD0D3F0) looks at the first of them once more after it told
// the game of the pairs it found, only to hand its island to a function that does not use it (0xC91210). The game can have taken it
// out by then: a crash, seen after 6 minutes of jumping from place to place. The island is left out.
static void PairsFix() {
    static const uint8_t a[6] = {0x8b, 0x91, 0xcc, 0, 0, 0}, b[6] = {0x8b, 0x82, 0xcc, 0, 0, 0}, use[2] = {0x89, 0x44};      // mov edx, [ecx + 0xcc]; mov eax, [edx + 0xcc]
    static const uint8_t a0[6] = {0x31, 0xd2, 0x90, 0x90, 0x90, 0x90}, b0[6] = {0x31, 0xc0, 0x90, 0x90, 0x90, 0x90};
    if (memcmp((const void*)0xd0d781, a, 6) || memcmp((const void*)0xd0d7d8, b, 6) || memcmp((const void*)0xc9121a, use, 2)) { Log("Physics: unexpected code at D0D781"); return; }
    WriteMem((void*)0xd0d781, a0, 6); WriteMem((void*)0xd0d7d8, b0, 6);
}
// Where people set their feet is looked for with rays through the physics (0xC77460). For somebody who is in no world (his place is
// being left) the engine saw that there is none, and asked it all the same. The ray hits nothing now, which it is ready for.
static void FeetFix() {
    static const uint8_t was[10] = {0x33, 0xc0, 0x8b, 0xc8, 0xeb, 0x02, 0x33, 0xc9, 0x8b, 0x01}, now[8] = {0xe9, 0xcb, 0x01, 0, 0, 0x90, 0xeb, 0xf8};      // jmp C77836 ("nothing hit"); jmp to this
    if (memcmp((const void*)0xc77666, was, 10)) { Log("People's feet: unexpected code at C77666"); return; }
    WriteMem((void*)0xc77666, now, 8);
}
// The list of loaded textures (0x11F4468) is used by the loading threads and the main thread. Whoever adds, takes out or looks
// for a path locks it first; only the search by a file's place in its archive (0x43C4C0) does not, and read an entry that the
// other thread had just thrown away. It locks now, with the game's own lock.
static void (__cdecl* o_FindLoaded)(void*, void*);
static void __cdecl Hk_FindLoaded(void* entry, void* texture) { ((void (*)())0x452510)(); o_FindLoaded(entry, texture); ((void (*)())0x452530)(); }
// The same list by the file's place: when a texture file was loaded in two sizes, both stood there under one place (0xA61610 adds
// without looking). The first to go took the other one's line out of the list (0xA61670 takes the newest), and its own stayed,
// pointing at memory given back: a crash the next time somebody asked for that file. One line for each file now, the newest.
static void (__fastcall* o_EntrySet)(void*, void*, uint32_t, void*); int g_twice = 0;
static void __fastcall Hk_EntrySet(void* map, void* e, uint32_t place, void* item) {
    for (int k = 0; k < 64 && ((void* (__thiscall*)(void*, uint32_t))0xa61670)(map, place); ++k) if (!g_twice++) Log("A texture's file was in the list of textures twice: once now");
    o_EntrySet(map, e, place, item);
}
// A piece that is being loaded (a texture) knows whom it belongs to (a block of distant buildings, a model, a head). When it is there, a loading thread tells
// the owner and lets go of him (0xC3C930); when the owner is not wanted any more, the main thread lets go of him for the piece (0xC3CB70). Both looked whether
// there was an owner and then let go, and in the same moment both did: one hold too few, and the owner was taken apart while the block still had
// him, or by two threads at once. Memory that belonged to others was damaged from then on. Now only one of them gets him.
static CRITICAL_SECTION s_owners; static volatile LONG s_bothOwners = 0; int g_ownerWait = 0;
struct OwnerList { void** vt; uint8_t** it; uint32_t n; };
static void LetGo(uint8_t* t) { ((void (__fastcall*)(void*))0x44dd60)(t); }
static void EndList(OwnerList* l) { ((void* (__fastcall*)(void*, void*, uint32_t))l->vt[0])(l, nullptr, 1); }
static bool PartsThere(uint8_t* t) { const uint8_t* c = *(uint8_t**)(t + 0x20); return !c || *(uint32_t*)(c + 8) == *(uint32_t*)(c + 0x10); }
static void (__fastcall* o_TellOwners)(uint8_t*); static void (__fastcall* o_NotWanted)(uint8_t*, void*, int, uint8_t*);
static void __fastcall Hk_TellOwners(uint8_t* t) {
    if (g_dbgOldFixes) {
        if (g_ownerWait && *(uint8_t**)(t + 0x1c) && *(int*)(t + 0xc) >= 4 && PartsThere(t)) {      // (tests: the engine's own order, with a wait where the other thread may come in between)
            uint8_t* o = *(uint8_t**)(t + 0x1c); InterlockedIncrement((LONG*)(t + 8)); ((void (__fastcall*)(void*, void*, void*))(*(void***)o)[0x24 / 4])(o, nullptr, t); Sleep(g_ownerWait); if (!*(uint8_t**)(t + 0x1c)) InterlockedIncrement(&s_bothOwners); LetGo(o); *(uint8_t**)(t + 0x1c) = nullptr; LetGo(t); return;
        }
        o_TellOwners(t); return;
    }
    if ((!*(void**)(t + 0x1c) && !*(void**)(t + 0x24)) || *(int*)(t + 0xc) < 4 || !PartsThere(t)) return;
    InterlockedIncrement((LONG*)(t + 8));
    EnterCriticalSection(&s_owners); uint8_t* one = *(uint8_t**)(t + 0x1c); OwnerList* more = *(OwnerList**)(t + 0x24); *(void**)(t + 0x1c) = nullptr; *(void**)(t + 0x24) = nullptr; LeaveCriticalSection(&s_owners);
    if (!one && !more) InterlockedIncrement(&s_bothOwners);
    if (g_ownerWait) Sleep(g_ownerWait);
    auto Tell = [t](uint8_t* o) { ((void (__fastcall*)(void*, void*, void*))(*(void***)o)[0x24 / 4])(o, nullptr, t); };
    if (one) { Tell(one); LetGo(one); }
    if (more) { for (uint32_t i = 0; i < more->n; ++i) if (more->it[i]) Tell(more->it[i]); EndList(more); }
    LetGo(t);
}
static void __fastcall Hk_NotWanted(uint8_t* t, void* e, int state, uint8_t* owner) {
    if (g_dbgOldFixes) { o_NotWanted(t, e, state, owner); return; }
    InterlockedIncrement((LONG*)(t + 8)); uint8_t* one = nullptr; OwnerList* all = nullptr; if (owner) InterlockedIncrement((LONG*)(owner + 8));
    EnterCriticalSection(&s_owners);
    uint8_t*& first = *(uint8_t**)(t + 0x1c); OwnerList*& more = *(OwnerList**)(t + 0x24);
    if (!owner) { one = first; first = nullptr; all = more; more = nullptr; }
    else if (first == owner) { one = first; first = nullptr; }
    else if (more) {
        for (uint32_t i = 0; i < more->n; ++i) if (more->it[i] == owner) { ((void (__fastcall*)(void*, void*, uint32_t, uint32_t))0xc3d5e0)(more, nullptr, i, 1); break; }
        if (!more->n) { all = more; more = nullptr; }
    }
    const bool others = first || more; LeaveCriticalSection(&s_owners);
    if (one) LetGo(one); if (all) EndList(all); if (owner) LetGo(owner);
    void* m = At<void*>(0x1202d98);
    if (others) { if (state == 1) ((void (__fastcall*)(void*, void*, void*))(*(void***)m)[0x48 / 4])(m, nullptr, t); else { const LONG now = *(LONG*)(t + 0xc); InterlockedCompareExchange((LONG*)(t + 0xc), state, now); } }
    else if (const uint8_t* c = *(uint8_t**)(t + 0x20)) { const uint32_t n = *(uint32_t*)(c + 8); for (uint32_t i = 0; i < n; ++i) if (void* part = (*(void***)(*(uint8_t**)(t + 0x20) + 4))[i]) ((void (__fastcall*)(void*, void*, void*, void*))0x44ac40)(m, nullptr, part, t); }
    LetGo(t);
}
long OwnersMet() { return s_bothOwners; }
// The camera behind the player, shots and the crosshair ask what is in the way by moving a small body through the physics (0xC9EBA0).
// While a place is loaded that body is in no world, and Havok took one for granted. Its other question (0x623150) looks first; this
// one does now, too: nothing is in the way then.
static void (__fastcall* o_CastBody)(uint8_t*, void*, int, int, int, int); static int s_noWorld = 0;
static void __fastcall Hk_CastBody(uint8_t* w, void* e, int a, int b, int c, int d) {
    const uint8_t* body = w ? *(uint8_t* const*)(w + 8) : nullptr;
    if (body && !*(void* const*)(body + 8)) { if (!s_noWorld++) Log("Something was looked for in the physics while there was no world: nothing found"); return; }
    o_CastBody(w, e, a, b, c, d);
}
// ------------------------------------------------------------------ the game's memory
// Everything above 1 KB comes from one piece of 200 MB, and that fills up after enough places. From then on the game asks Windows for
// each new block, but before each one it goes through all textures and trees and throws away what nobody uses at that moment
// (0x866A90): places took minutes to load, the game stood still, and the textures had to be loaded again. The piece has 255 MB now (one
// block's length has 28 bits: more would not do), and as long as Windows has plenty left, the clearing up is done once in 3 seconds.
extern volatile LONG g_roomLargest; volatile LONG g_roomLargest = 0;             // MB, the largest free piece of the address space (main.cpp)
static int (__fastcall* o_Full)(void*, void*, void*, uint32_t, bool*); static volatile LONG s_fullAsked = 0, s_fullCleared = 0; static volatile DWORD s_fullLast = 0;
static int __fastcall Hk_Full(void* m, void* e, void* heap, uint32_t pass, bool* allow) {
    if (pass == 0) {
        InterlockedIncrement(&s_fullAsked); const DWORD now = GetTickCount();
        if (s_fullLast && now - s_fullLast < 3000 && g_roomLargest > 300) { *allow = true; return 1; }
        s_fullLast = now ? now : 1; InterlockedIncrement(&s_fullCleared);
    }
    return o_Full(m, e, heap, pass, allow);
}
void HeapEarly() {
    if (!g_cfg.fixCrashes) return;
    static const uint8_t is[5] = {0x68, 0, 0, 0x80, 0x0c}; const uint32_t size = 0x0ff00000;      // push 200 MB
    if (!memcmp((const void*)0x866e9f, is, 5)) WriteMem((void*)0x866ea0, &size, 4); else Log("The game's memory: unexpected code at 866E9F");
}
void HeapState(char* t, size_t n) {
    const uint8_t* h = At<const uint8_t*>(0x11f6238 + 0x110); uint32_t used = 0, all = 0; if (!h || !ReadMem((uint32_t)(uintptr_t)h + 0x2c, &used, 4) || !ReadMem((uint32_t)(uintptr_t)h + 0x14, &all, 4)) { *t = 0; return; }
    snprintf(t, n, "; the game's own %u MB: %u in use, full %ld times, cleared up %ld times", all >> 20, used >> 20, s_fullAsked, s_fullCleared);
}
// The player is one thing for as long as the program runs; it goes only at the very end (0x45F097). In long tests, right after he had died
// and the last saved game had been read, his data was once found without its beginning, as memory is that was given back. Nobody may
// do that before the end now, and if his beginning alone is missing it is put back (rescue.cpp asks PlayerWhole).
void LogStackHere(int max); static volatile LONG s_kept = 0;
static void Kept(const char* what) { if (InterlockedIncrement(&s_kept) <= 4) { Log("The player's data was to be given back (%s): kept", what); LogStackHere(24); } }
static void* (__fastcall* o_PlayerGone)(void*, void*, uint32_t);
static void* __fastcall Hk_PlayerGone(void* who, void* e, uint32_t how) {
    if (who == At<void*>(0x11dea3c) && (uint32_t)(uintptr_t)__builtin_return_address(0) != 0x45f099) { Kept("deleted"); return who; }
    return o_PlayerGone(who, e, how);
}
static void __fastcall Hk_GiveBack(void* m, void*, void* p) {
    if (p && p == At<void*>(0x11dea3c) && *(uint32_t*)p == 0x108aa3c) { Kept("its memory"); return; }
    ((void (__thiscall*)(void*, void*))0xaa4060)(m, p);
}
// Who lands outdoors makes the sound of the ground there; that there may be no ground yet was asked two lines before, and here not (0x83930F).
static bool __fastcall NoGround(uint8_t* cell) { return !cell || ((bool (__fastcall*)(void*))0x425fd0)(cell); }
bool PlayerWhole() {                                             // true: his beginning was missing and is there again
    uint8_t* p = At<uint8_t*>(0x11dea3c); if (!p || *(uint32_t*)p >= 0x10000) return false;
    uint32_t d[32]; if (!ReadMem((uint32_t)(uintptr_t)p, d, sizeof d)) return false;
    if (InterlockedIncrement(&s_kept) <= 4) { char t[400]; int n = snprintf(t, sizeof t, "The player's data without its beginning:"); for (uint32_t v : d) n += snprintf(t + n, sizeof t - n, " %X", v); Log("%s", t); LogStackHere(24); }
    if (p[4] != 0x3b || d[3] != 0x14) return false;               // more than that is gone: somebody else's memory now
    *(uint32_t*)p = 0x108aa3c; return true;
}
void BugsInstall(); void GuardsInstall();
void FixesInstall() {
    OwnFixes(); BugsInstall(); GuardsInstall(); if (g_cfg.fixCrashes) { PairsFix(); FeetFix(); }
    if (g_cfg.fixCrashes) GameCodeHook((void*)0x866a90, (void*)&Hk_Full, (void**)&o_Full, "full memory");
    if (g_cfg.fixCrashes) {
        InitializeCriticalSection(&s_owners);
        GameCodeHook((void*)0xc3c930, (void*)&Hk_TellOwners, (void**)&o_TellOwners, "a loaded piece's owners"); GameCodeHook((void*)0xc3cb70, (void*)&Hk_NotWanted, (void**)&o_NotWanted, "a piece that is not wanted");
    }
    if (g_cfg.fixCrashes) GameCodeHook((void*)0xc9eba0, (void*)&Hk_CastBody, (void**)&o_CastBody, "what is in the way");
    if (g_cfg.fixCrashes) GameCodeHook((void*)0xa61610, (void*)&Hk_EntrySet, (void**)&o_EntrySet, "the list of textures");
    if (g_cfg.fixCrashes) GameCodeHook((void*)0x43c4c0, (void*)&Hk_FindLoaded, (void**)&o_FindLoaded, "the search for loaded textures");
    WriteCall(0x642298, 0x450410, (void*)&SunY, "The sunlight");
    GameCodeHook((void*)0x57cd10, (void*)&Hk_GrassRoom, (void**)&o_GrassRoom, "the room for grass"); GameCodeHook((void*)0xb57420, (void*)&Hk_ShadowRoom, (void**)&o_ShadowRoom, "the room for shadows");
    GameCodeHook((void*)0xb78ef0, (void*)&Hk_Eye, (void**)&o_Eye, "the eye of the lighting");
    GameCodeHook((void*)0xbdf3e0, (void*)&Hk_Land, (void**)&o_Land, "the lights on the land");
    GameCodeHook((void*)0x9b1320, (void*)&Hk_BlastLight, (void**)&o_BlastLight, "explosions' light"); GameCodeHook((void*)0x9bb8a0, (void*)&Hk_FlashLight, (void**)&o_FlashLight, "muzzle flashes' light"); GameCodeHook((void*)0x9c3e60, (void*)&Hk_ShotLight, (void**)&o_ShotLight, "shots' light");
    if (g_cfg.fixData) { GameCodeHook((void*)0x7b7f70, (void*)&Hk_RepairPaid, (void**)&o_RepairPaid, "repairs by a trader"); }
    GameCodeHook((void*)0x954610, (void*)&Hk_Drop, (void**)&o_Drop, "dropping");
     GameCodeHook((void*)0xc6cc10, (void*)&Hk_Aside, (void**)&o_Aside, "people turning aside");
    GameCodeHook((void*)0x458be0, (void*)&Hk_Near, (void**)&o_Near, "what is loaded first");
    GameCodeHook((void*)0x66e010, (void*)&Hk_CauseNew, (void**)&o_CauseNew, "who caused a shot"); GameCodeHook((void*)0x66e640, (void*)&Hk_CauseLoaded, (void**)&o_CauseLoaded, "who caused a shot (loading)");
    if (g_cfg.fixData) GameCodeHook((void*)0x54df30, (void*)&Hk_Expired, (void**)&o_Expired, "places made anew");
    if (g_cfg.fixCrashes) GameCodeHook((void*)0xc4b310, (void*)&Hk_Part, (void**)&o_Part, "the search for parts");
    if (g_cfg.fixCrashes) { GameCodeHook((void*)0x54ca90, (void*)&Hk_LeaveCell, (void**)&o_LeaveCell, "things that leave a place"); GameCodeHook((void*)0x48fef0, (void*)&Hk_StopAll, (void**)&o_StopAll, "stopping movements"); }
    if (g_cfg.fixCrashes) GameCodeHook((void*)0x8860d0, (void*)&Hk_Level, (void**)&o_Level, "who is near");
    if (g_cfg.fixCrashes) {
        uint32_t* v = (uint32_t*)(0x108aa3c + 0x10);
        if (*v == 0x9398a0) { o_PlayerGone = (void* (__fastcall*)(void*, void*, uint32_t))0x9398a0; const uint32_t to = (uint32_t)(uintptr_t)&Hk_PlayerGone; WriteMem(v, &to, 4); } else Log("The player's end: unexpected data at 108AA4C");
        WriteCall(0x40103e, 0xaa4060, (void*)&Hk_GiveBack, "The player's memory");
        WriteCall(0x83930f, 0x425fd0, (void*)&NoGround, "The sound of landing");
    }
    if (g_cfg.fixZip && GameCodeHook((void*)0xb43fe0, (void*)&Hk_InfInit, (void**)&o_InfInit, "decompression") && GameCodeHook((void*)0xb45db0, (void*)&Hk_InfEnd, (void**)&o_InfEnd, "decompression"))
        GameCodeHook((void*)0xb44000, (void*)&Hk_Inf, (void**)&o_Inf, "decompression");
}

// ------------------------------------------------------------------ the Pip-Boy's and the terminals' screens
// Their pages are drawn into a picture first that is always 1280 pixels wide (LookupTextureParameters 0xb6c2c0), but the menus' lines
// are made thinner the higher the resolution is: two pixels of the screen. At 3840x2160 that is two thirds of a pixel of the picture,
// and every third line fell between its pixels: outlines around the buttons had no right side. The picture is as wide as the screen now.
extern bool g_dbgSmallPip; bool g_dbgSmallPip = false;
void MenuPictureSize(int w) {
    const uint32_t v = g_dbgSmallPip ? 1280u : (uint32_t)std::min(std::max(w, 1280), 4096);
    static const uint8_t is[3] = {0xc7, 0x45, 0x00};           // mov dword ptr [ebp], 1280
    for (uint32_t at : {0xb6cd2cu, 0xb6cec3u}) { const uint32_t now = *(const uint32_t*)(at + 3); if (memcmp((const void*)at, is, 3) || (now != 1280 && (now < 1280 || now > 4096))) { Log("The Pip-Boy's picture: unexpected code at %06X", at); return; } if (now != v) WriteMem((void*)(at + 3), &v, 4); }
    // Lists, notes and maps are cut off at their windows' edges, reckoned in the page's pixels: 1280 wide in the engine (0x706E80).
    static float wide; wide = (float)v; const float* pw = &wide; static const uint8_t a[5] = {0x55, 0x8b, 0xec, 0xd9, 0x05};
    if (!memcmp((const void*)0x706e80, a, 5) && *(const uint8_t*)0x706e8a == 0xc3) WriteMem((void*)0x706e85, &pw, 4); else Log("The Pip-Boy's windows: unexpected code");
    Log("The Pip-Boy's and the terminals' pages are drawn %u pixels wide", v);
}
// The local map is made of pictures of the land from above, 128 pixels square for a cell, which a page 3840 pixels wide shows fourteen
// times as large (LookupTextureParameters, cases 0x1b to 0x1d). At 512, the size the engine itself uses for pictures of the maps, walls are lines; at
// 1024 the lines get too thin and faint.
int g_dbgMap = 0;
void LocalMapSize() {
    const uint32_t v = g_dbgMap ? (uint32_t)g_dbgMap : 512u;
    for (uint32_t at : {0xb6cfe3u, 0xb6d014u}) {                  // and eax, 0x180; sub eax, -0x80
        static const uint8_t was[8] = {0x25, 0x80, 0x01, 0, 0, 0x83, 0xe8, 0x80}; uint8_t now[8] = {0xb8, 0, 0, 0, 0, 0x0f, 0x1f, 0x00}; const uint8_t* c = (const uint8_t*)at;
        if (memcmp(c, was, 8) && (c[0] != 0xb8 || c[5] != 0x0f)) { Log("The local map: unexpected code at %06X", at); return; }
        memcpy(now + 1, &v, 4); if (memcmp(c, now, 8)) WriteMem((void*)at, now, 8);
    }
}
// The lines themselves: two pixels of the screen at any resolution, which at 3840x2160 is half as wide as the menus were drawn for.
// Not thinner than they are at 2560x1440 (globals.xml, _line_thickness; the menus' lines are reckoned from it).
void MenuLines() {
    static uint32_t n = 0; if (n++ % 30 || g_dbgSmallPip) return;
    uint8_t *im = *(uint8_t**)0x11d8a80, *g = im ? *(uint8_t**)(im + 0xa0) : nullptr; if (!g) return;
    static uint32_t trait = 0; if (!trait) trait = ((uint32_t (__cdecl*)(const char*))0xa01860)("_line_thickness");
    if (trait == 0x80000000u || !trait) return;
    const float now = ((float (__thiscall*)(void*, uint32_t))0xa011b0)(g, trait);
    if (now > 0.05f && now < 1.3f) { ((void (__thiscall*)(void*, uint32_t, float, int))0xa012d0)(g, trait, 4.f / 3.f, 1); static bool said = false; if (!said) { said = true; Log("The menus' lines: %.2f wide, now %.2f", now, 4.f / 3.f); } }
}
