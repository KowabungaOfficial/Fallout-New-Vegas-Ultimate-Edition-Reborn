// FalloutNV.exe (1.4.0.525): start-up, the engine's settings, frame time, physics steps, cameras.
// Nothing on disk is changed: the mod writes the engine's settings in memory, after the game has read its two INI files,
// so Fallout.ini and FalloutPrefs.ini stay the player's own.
#include "common.h"
#include "cfg.h"
#include "scene.h"
#include <mmsystem.h>
#include <math.h>
#include <algorithm>

#include "at.h"
volatile bool g_dbgFreeze = false; bool g_dbgOldJump = false; volatile float g_dbgStep = 0.f;
float g_aspect = 16.f / 9.f;
Cam g_cam = {};

static LARGE_INTEGER s_qpf;
volatile LONG g_mainTurns;                                           // how often the main thread came round
static int64_t s_nextFrame = 0, s_lastPresent = 0, s_lastTick = 0;
static float s_debt = 0.f;               // real time minus the time given to the game
float g_dt = 1.f / 60.f;                 // the frame time the game was given last


// A call instruction of the game's, turned to the mod. expect: where it must lead now.
bool WriteCall(uint32_t at, uint32_t expect, void* to, const char* what) {
    const uint8_t* p = (const uint8_t*)(uintptr_t)at;
    if (*p != 0xE8 || at + 5 + *(const int32_t*)(p + 1) != expect) { Log("%s: the code at %08X is not what it should be, left alone", what, at); return false; }
    int32_t rel = (int32_t)((uint8_t*)to - (p + 5));
    return WriteMem((void*)(p + 1), &rel, 4);
}

// ------------------------------------------------------------------ frame rate
volatile bool g_screenChanged = true;     // (window.cpp: Windows says that the screen's mode has changed)
int AutoFps() {
    static int desktopHz = 0;
    if (g_screenChanged) { g_screenChanged = false; const int was = desktopHz;  DEVMODEW dm = {}; dm.dmSize = sizeof(dm); EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm); desktopHz = dm.dmDisplayFrequency; if (desktopHz < 30) desktopHz = 60; if (desktopHz != was) Log("Screen: %d Hz", desktopHz); }
    return desktopHz;
}
int TargetFps() { return g_cfg.fpsCap > 0 ? g_cfg.fpsCap : AutoFps(); }

static void PaceFrame() {
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    int64_t period = s_qpf.QuadPart / TargetFps();
    int64_t target = s_nextFrame + period;
    if (s_nextFrame == 0 || now.QuadPart > target + period) { s_nextFrame = now.QuadPart; return; }     // a slow frame waits for nothing
    for (;;) {
        QueryPerformanceCounter(&now);
        int64_t left = target - now.QuadPart;
        if (left <= 0) break;
        if (left > s_qpf.QuadPart / 500) Sleep(1); else if (left > s_qpf.QuadPart / 5000) Sleep(0); else YieldProcessor();
    }
    s_nextFrame = target;
}
// Each Present, before the picture is handed over.
void FixesFrame();
void PatchesFrame() {
    FixesFrame();
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    // VSync does not hold back a window nobody sees, and a screen that Windows runs at two rates in turns (120 and 240 Hz) takes the
    // pictures two at a time: 240 a second, 1 and 7 ms apart, of which 120 are shown. The limiter helps out when the last 64 frames
    // came faster than they should.
    static int64_t since = 0, lastAt = 0; static int frames = 0, fast = 0; const int64_t each = s_qpf.QuadPart / TargetFps();
    if (!lastAt || now.QuadPart - lastAt > 4 * each) { since = now.QuadPart; frames = 0; } lastAt = now.QuadPart;
    if (++frames > 64) { const int64_t took = now.QuadPart - since; if (took * 100 < 64 * each * 90) fast = 8; else if (fast) --fast; since = now.QuadPart; frames = 1; }
    if (!(g_cfg.vsync && TargetFps() >= AutoFps()) || fast) { PerfScope pp(PF_PACE); PaceFrame(); }
    QueryPerformanceCounter(&now); s_lastPresent = now.QuadPart;
}
void PresentReturned() {}

// The game's clock (BSTimer at 0x11F6394, updated once a loop at 0x86F296). The game counts whole milliseconds, never
// fewer than 10 a frame (it sleeps: a hidden limit of 100 FPS), from a Windows counter that itself moves in steps of 15.6:
// the well-known stutter. Its own "clamp" path takes a frame time as a fraction, so the measured one is given to that.
// Physics: Havok does round(time / fMaxTime) steps, 1 to 3, and none in frames shorter than 1/120 s, where it saves the time
// for the next: above 120 FPS things moved in every other frame. fMaxTime follows the frame time (1/60 s at most) and the
// 1/120 becomes 1/2000, so each frame is one step of its own length.
// The steps have to be of one length: bodies hang together by joints, and Havok puts each joint right by its error over the
// step's length. With V-Sync the frames are shown evenly but begin unevenly (2 and 14 ms in turns, not 8 and 8), and with steps
// like that the bodies of the dead got more speed with every step and flew about the room for good. So the game is given the
// mean of the last 16 frames. Nothing is lost by it: each frame's time comes in 16 parts. One long frame (something was loaded)
// is not spread, it is given at once.
bool g_dbgRough = false; float g_steps[3][256]; volatile LONG g_stepAt = 0;       // (tests: measured, given, the physics' steps)
struct Even {
    enum { N = 16 }; float was[N]; int n, at, longs; float sum;
    float operator()(float dt) {
        if (g_dbgRough) { n = 0; sum = 0.f; return dt; }
        if (n == N) {
            const float mean = sum / N;
            if (!(dt > 2.5f * mean && dt > mean + 0.012f)) longs = 0;
            else if (++longs > 2) { n = longs = 0; sum = 0.f; return dt; }        // (not one: the frames are longer from here on)
            else { const float extra = dt - mean; sum += mean - was[at]; was[at] = mean; at = (at + 1) % N; return mean + extra; }
            sum += dt - was[at]; was[at] = dt; at = (at + 1) % N;
            if (!at) { sum = 0.f; for (float x : was) sum += x; }
            return sum / N;
        }
        if (n == 0) at = 0;
        was[n] = dt; sum += dt; ++n; return dt;
    }
};
static Even s_even = {};
struct BSTimer { uint8_t off, pad[3]; float clamp, rest, delta, real; uint32_t last, first; uint8_t slow, same; };      // delta: slowed down in V.A.T.S. and with drugs, real: not
static_assert(offsetof(BSTimer, last) == 0x14 && offsetof(BSTimer, slow) == 0x1c, "");
typedef void (__fastcall* TimerUpdate_t)(BSTimer* t, void*, uint32_t now);
static void __fastcall Hk_TimerUpdate(BSTimer* t, void* e) {
    const uint32_t ms = timeGetTime();
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    float dt = s_lastTick ? (float)((double)(now.QuadPart - s_lastTick) / (double)s_qpf.QuadPart) : 1.f / 60.f;
    s_lastTick = now.QuadPart;
    dt = std::max(0.0005f, std::min(dt, 0.1f));
    const int si = g_stepAt % 256; g_steps[0][si] = dt; g_steps[2][si] = (float)At<int>(0x12677b4) + At<float>(0x12677ac); dt = s_even(dt);
    // Frames shown at a steady rate are measured a few tenths of a millisecond apart from each other; the game is given the
    // frame period instead, with the difference paid back by at most 1% a frame.
    float period = 1.f / (float)TargetFps();
    if (g_cfg.steadyTime && fabsf(dt - period) < 0.25f * period) {
        s_debt += dt - period;
        float c = std::max(std::min(s_debt, 0.01f * period), -0.01f * period), most = 0.5f * period;
        if (s_debt - c > most) c = s_debt - most; else if (s_debt - c < -most) c = s_debt + most;
        s_debt -= c; dt = period + c;
    } else { dt = std::max(dt + s_debt, 0.0005f); s_debt = 0.f; }
    { if (g_rec.on) dt = g_rec.phase == g_rec.refs ? g_rec.step : 1e-6f;       /* (the picture shows it a frame later) */ else if (g_dbgStep > 0.f) dt = g_dbgStep; }
    if (g_dbgFreeze) dt = 1e-6f;
    // On Radeon cards the engine keeps the shadow map's distances in 8 bits (0xB4F710: D3DFMT_A8R8G8B8, for cards of 2006):
    // steps of 2.5 units in the light's direction, so shadows came off what casts them and spots appeared on lit walls.
    // They get the 32-bit kind GeForce cards have. The map is made with the first world, after this.
    static bool map32 = false; if (!map32) { map32 = true; if (At<uint32_t>(0x11ad870) == 0x15) { At<uint32_t>(0x11ad870) = 0x72; Log("Shadow map: 32-bit distances"); } }
    g_dt = dt; g_steps[1][si] = dt; g_stepAt = g_stepAt + 1;
    cfg::fMaxTime = std::min(dt, 1.f / 60.f);
    t->clamp = dt * 1000.f;
    ((TimerUpdate_t)0xaa4ee0)(t, e, ms);
    { void NativeMenuFrame(), UpdateFrame(); NativeMenuFrame(); UpdateFrame(); }
    { static bool room = false; if (!room) { room = true; ULONG spare = 0x10000; SetThreadStackGuarantee(&spare); } }      // when the stack is used up, there is still room to write down where
    { void MistTick(), MenuLines(); MistTick(); MenuLines(); } { extern bool PlayInWorld(); void BugsFrame(bool), GrassFrame(bool); BugsFrame(PlayInWorld()); GrassFrame(PlayInWorld()); if (g_cfg.dbgRemote) { void FrameNote(); FrameNote(); } } PlayFrame(dt); SavesTick(false); InterlockedIncrement(&g_mainTurns);
    if (g_cfg.dbgRemote) { void RemoteGameTick(); RemoteGameTick(); }
}
// The engine's other timers (the game screen's, the menus'). Each slept until 10 ms had gone by, every frame: the game
// screen's does it on the AI thread, which the main thread waits for at the end of a frame. That kept the game under about
// 170 FPS with a third of the main thread's time spent waiting. They get the real time since their last update instead.
static TimerUpdate_t o_TimerUpdate;
static struct { BSTimer* volatile t; int64_t last; Even even; } s_timers[32];
static void __fastcall Hk_AnyTimer(BSTimer* t, void* e, uint32_t ms) {
    if (t->off || t->clamp != 0.f) { o_TimerUpdate(t, e, ms); return; }
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    for (auto& s : s_timers) {
        if (s.t != t && (s.t || InterlockedCompareExchangePointer((void* volatile*)&s.t, t, nullptr))) continue;
        const double dt = s.last ? (double)(now.QuadPart - s.last) / (double)s_qpf.QuadPart : 0.01;
        s.last = now.QuadPart;
        t->last = ms - t->first; t->same = 0;
        t->real = s.even((float)std::max(0.0, std::min(dt, 0.166))); t->delta = t->real * At<float>(0x11ac3a0);
        return;
    }
    o_TimerUpdate(t, e, ms);
}
// Jumps. The jump state (0xCD4280) gives the speed that reaches the jump's height, sqrt(2 g h), then the first step of falling
// takes g dt off it before the character moves at all: a jump lost v dt / 2 of its height, 8% at 30 FPS and 0.5% at 450. The
// speed is corrected by g (dt - 1/60) / 2, which puts every step on the path the jump has at 60 FPS: nothing changes there.
// The height is asked for that gives this speed, and put back.
float g_jumpSeen[5];       // (tests)
static void (__stdcall* o_Jump)(uint8_t*);
static void __stdcall Hk_Jump(uint8_t* c) {
    float& h = *(float*)(c + 0x540); const float was = h, dt = *(float*)(c + 0x4e8);
    if (!g_dbgOldJump) if (const uint8_t* w = ((const uint8_t* (__thiscall*)(void*))(*(void***)c)[0x94 / 4])(c)) {
        const float* v = (const float*)(w + 0x10); const float g = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) * fabsf(*(float*)(c + 0x54c));
        const float up = sqrtf(2.f * fabsf(was) * g) + g * (dt - 1.f / 60.f) * 0.5f;
        if (g > 0.01f && dt > 0.f && dt < 0.11f && up > 0.f) h = up * up / (2.f * g);
        g_jumpSeen[0] += 1; g_jumpSeen[1] = g; g_jumpSeen[2] = dt; g_jumpSeen[3] = was; g_jumpSeen[4] = h;
    }
    o_Jump(c); h = was;
}
static DWORD WINAPI Hk_GetTickCount() { return timeGetTime(); }       // the same clock, in steps of 1 ms

// ------------------------------------------------------------------ the engine's settings
// Each setting the mod changes is remembered as the game had it: "the game's own" gives it back, and when the game writes
// its settings file it writes the player's values, not the mod's.
struct Own { uint32_t at; int size; uint32_t was, now; };
static std::vector<Own> s_own;
static Own* OwnOf(uint32_t a) { for (auto& o : s_own) if (o.at == a) return &o; return nullptr; }
template <class T> static T Was(volatile T& r) { Own* o = OwnOf((uint32_t)(uintptr_t)&r); if (!o) return r; T v; memcpy(&v, &o->was, sizeof(T)); return v; }
template <class T> static void Set(volatile T& r, T v) {
    const uint32_t a = (uint32_t)(uintptr_t)&r; Own* o = OwnOf(a);
    if (!o) { Own n = {a, (int)sizeof(T), 0, 0}; T w = r; memcpy(&n.was, &w, sizeof(T)); s_own.push_back(n); o = &s_own.back(); }
    memcpy(&o->now, &v, sizeof(T)); r = v;
}
// (not "far": Windows' headers make that word vanish)
template <class T, class U> static void Level(volatile T& r, int level, U one, U two) { Set(r, level <= 0 ? Was(r) : std::max(Was(r), (T)(level == 1 ? one : two))); }
// (0x5E01B0 writes one collection of settings into its file: when the Settings are left, when the console asks for it)
static bool (__fastcall* o_SaveIni)(void*, void*, const char*);
static bool __fastcall Hk_SaveIni(void* set, void* e, const char* file) {
    for (auto& o : s_own) { memcpy(&o.now, (void*)(uintptr_t)o.at, o.size); memcpy((void*)(uintptr_t)o.at, &o.was, o.size); }
    const bool ok = o_SaveIni(set, e, file);
    for (auto& o : s_own) memcpy((void*)(uintptr_t)o.at, &o.now, o.size);
    return ok;
}
static char s_none[4] = "";
static int s_msaa = 0;
int MsaaNow() { return s_msaa; }
void EngineApply(bool start) {
    const Settings& s = g_cfg;
    if (start) {
        g_aspect = (float)g_renderW / (float)std::max(1, g_renderH);
        Set(cfg::iSize_W, (int32_t)g_renderW); Set(cfg::iSize_H, (int32_t)g_renderH);
        Set(cfg::bFull_Screen, (uint8_t)(RunDisplayMode() == DM_FULLSCREEN));
        cfg::iLocation_X = 0; cfg::iLocation_Y = 0; Set(cfg::bEnableEyefinity, (uint8_t)0);      // (its own way for three screens on Radeon cards draws the menus at 1280x720)
        // MSAA is the engine's own; the mod's kinds of anti-aliasing need it off
        s_msaa = s.aaMode >= 9 ? 1 << (s.aaMode - 8) : 0;
        Set(cfg::iMultiSample, s_msaa);
        Set(cfg::iWaterMultiSamples, s.msaaWater ? s_msaa : 0); Set(cfg::bTransparencyMultisampling, (uint8_t)(s_msaa && s.msaaAlpha));
        Set(cfg::iMaxAnisotropy, s.aniso); Set(cfg::iTexMipMapSkip, 0); Set(cfg::iTexMipMapMinimum, 0); Set(cfg::uiEGTClampSize, 50u);   // textures in full, and all parts of a made face's colors
        Set(cfg::iPresentInterval, s.vsync ? 1 : 0);
        cfg::bAllow30Shaders = 1; cfg::bDoHighDynamicRange = 1; cfg::bUseBlurShader = 0;
        cfg::bUseRefractionShader = 1; cfg::bImageSpaceEffects = 1; cfg::bAllow20HairShader = 1;
        Set(cfg::bDrawShadows, (uint8_t)1);
        Set(cfg::iShadowMapResolution, s.shadowRes); Set(cfg::iShadowFilter, 2);
        Set(cfg::iWaterReflectWidth, s.water ? 2048 : Was(cfg::iWaterReflectWidth)); Set(cfg::iWaterReflectHeight, s.water ? 2048 : Was(cfg::iWaterReflectHeight));
        if (s.water) {
            Set(cfg::bUseWaterReflections, (uint8_t)1); Set(cfg::bUseWaterRefractions, (uint8_t)1); Set(cfg::bUseWaterDepth, (uint8_t)1); Set(cfg::bUseWaterDisplacements, (uint8_t)1);
            Set(cfg::bForceHighDetailReflections, (uint8_t)1); Set(cfg::bAutoWaterSilhouetteReflections, (uint8_t)0); cfg::bUseWaterHiRes = 1;
        }
        if (s.dbgRemote) cfg::bAlwaysActive = 1;
        if (s.fixCrashes) {
            cfg::bUseThreadedAI = 1; cfg::iNumHWThreads = 2;
            if (cfg::iAudioCacheSize < 4096) cfg::iAudioCacheSize = 4096;
        }
        if (!s.mouseAccel) cfg::fForegroundMouseAccelBase = cfg::fForegroundMouseAccelTop = cfg::fForegroundMouseBase = cfg::fForegroundMouseMult = 0.f;
        if (s.skipIntro || GetEnvironmentVariableW(L"NVR_LOAD", nullptr, 0)) { for (uint32_t a : {0x11de72cu, 0x11de740u}) At<char*>(a + 4) = s_none;   // not sIntroMovie: the story's film at the start of a new game
            cfg::bPreloadIntroSequence = 0; }
    }
    // distances: the launcher's Ultra is the game's own; the engine takes more. "Maximum" is all there is: everything the
    // engine has loaded is drawn, and in full, whatever its distance.
    Level(cfg::fLODFadeOutMultObjects, s.distObjects, 25.f, 100.f); Level(cfg::fLODFadeOutMultActors, s.distActors, 25.f, 100.f); Level(cfg::fLODFadeOutMultItems, s.distItems, 25.f, 100.f);
    // (New Vegas can turn them down on the Strip, in rooms and where much is going on; as it comes it does not)
    if (s.distObjects > 0) { cfg::fLODFadeOutObjectMultCity = cfg::fLODFadeOutObjectMultComplex = cfg::fLODFadeOutObjectMultInterior = 1.f; }
    if (s.distActors > 0) { cfg::fLODFadeOutActorMultCity = cfg::fLODFadeOutActorMultComplex = cfg::fLODFadeOutActorMultInterior = 1.f; }
    if (s.distItems > 0) { cfg::fLODFadeOutItemMultCity = cfg::fLODFadeOutItemMultComplex = cfg::fLODFadeOutItemMultInterior = 1.f; }
    Level(cfg::fObjectLODMax, s.distObjects, 25.f, 100.f); Level(cfg::fActorLODMax, s.distActors, 25.f, 100.f); Level(cfg::fItemLODMax, s.distItems, 25.f, 100.f);
    // the values in use, one for each kind of thing (the engine fills them in at the start only)
    for (uint32_t a : {0x11ad7b8u, 0x11ad7bcu, 0x11ad7c8u, 0x11ad7ccu, 0x11ad7d8u}) At<float>(a) = cfg::fLODFadeOutMultObjects;
    At<float>(0x11ad7c4) = cfg::fLODFadeOutMultActors; At<float>(0x11ad7c0) = cfg::fLODFadeOutMultItems;
    Level(cfg::fLodDistance, s.distActors, 750.f, 3000.f); Level(cfg::fTalkingDistance, s.distActors, 1250.f, 4000.f);      // faces: looks and blinking, lips
    Level(cfg::fBlockLoadDistance, s.distLand, 180000.f, 400000.f); Level(cfg::fBlockLoadDistanceLow, s.distLand, 75000.f, 180000.f); Level(cfg::fSplitDistanceMult, s.distLand, 2.2f, 5.f);
    Level(cfg::fHighBlockLoadDistanceLow, s.distLand, 75000.f, 180000.f);
    Level(cfg::fTreeLoadDistance, s.distTrees, 65000.f, 200000.f); Level(cfg::fHighTreeLoadDistance, s.distTrees, 65000.f, 200000.f);
    Set(cfg::bForceFullLOD, (uint8_t)(s.distTrees >= 2 || Was(cfg::bForceFullLOD)));
    if (uint8_t* trees = At<uint8_t*>(0x11d5c48)) trees[0x1b] = cfg::bForceFullLOD;                       // near trees: all their leaves and branches
    Level(cfg::fGrassStartFadeDistance, s.distGrass, 9000.f, 16000.f); Level(cfg::fGrassMaxStartFadeDistance, s.distGrass, 9000.f, 16000.f); Level(cfg::fGrassFadeRange, s.distGrass, 2000.f, 3000.f);
    Set(cfg::iMinGrassSize, s.grassDensity <= 0 ? Was(cfg::iMinGrassSize) : s.grassDensity == 1 ? 60 : 40);
    Set(cfg::iMaxGrassTypesPerTexure, s.grassDensity >= 2 ? std::max(Was(cfg::iMaxGrassTypesPerTexure), 8) : Was(cfg::iMaxGrassTypesPerTexure));
    Level(cfg::fLightLODStartFade, s.distLights, 7000.f, 20000.f); Level(cfg::fLightLODMaxStartFade, s.distLights, 7000.f, 20000.f); Level(cfg::fLightLODRange, s.distLights, 1000.f, 1500.f);
    Level(cfg::fSpecularLODStartFade, s.distLights, 5000.f, 20000.f); Level(cfg::fSpecularLODMaxStartFade, s.distLights, 5000.f, 20000.f); Level(cfg::fSpecularLODRange, s.distLights, 800.f, 1500.f);
    Level(cfg::fEnvMapLOD1, s.distLights, 4000.f, 20000.f); Level(cfg::fEnvMapLOD2, s.distLights, 5000.f, 21000.f);
    Level(cfg::fEyeEnvMapLOD1, s.distLights, 750.f, 3000.f); Level(cfg::fEyeEnvMapLOD2, s.distLights, 1200.f, 4000.f);
    At<float>(0x11f9444) = cfg::fLightLODStartFade; At<float>(0x11f9448) = cfg::fLightLODStartFade + cfg::fLightLODRange;
    At<float>(0x11f9454) = cfg::fSpecularLODStartFade; At<float>(0x11f9458) = cfg::fSpecularLODStartFade + cfg::fSpecularLODRange;
    At<float>(0x11f945c) = cfg::fEnvMapLOD1; At<float>(0x11f9460) = cfg::fEnvMapLOD2; At<float>(0x11f9464) = cfg::fEyeEnvMapLOD1; At<float>(0x11f9468) = cfg::fEyeEnvMapLOD2;
    // decals (bullet holes, blood): more of them, for longer, from further away
    Level(cfg::iMaxDecalsPerFrame, s.decals, 30, 60); Level(cfg::uMaxDecals, s.decals, 400u, 1000u); Level(cfg::fDecalLifetime, s.decals, 60.f, 300.f);
    Level(cfg::iMaxSkinDecalsPerFrame, s.decals, 6, 10);
    Level(cfg::fDecalLOD0, s.decals, 2000.f, 4000.f); Level(cfg::fDecalLOD1, s.decals, 2500.f, 5000.f); Level(cfg::fDecalLOD2, s.decals, 3500.f, 7000.f);
    At<float>(0x11f946c) = cfg::fDecalLOD1; At<float>(0x11f9470) = cfg::fDecalLOD2; if (At<int>(0x119c298) != -1) At<int>(0x119c298) = (int)cfg::uMaxDecals;      // the values in use
    // people's shadows
    const int none = s.shadows ? 0 : 1;
    Set(cfg::iActorShadowCountExt, none ? 0 : s.shadowCount <= 0 ? Was(cfg::iActorShadowCountExt) : std::max(Was(cfg::iActorShadowCountExt), s.shadowCount == 1 ? 10 : 16));
    Set(cfg::iActorShadowCountInt, none ? 0 : s.shadowCount <= 0 ? Was(cfg::iActorShadowCountInt) : std::max(Was(cfg::iActorShadowCountInt), s.shadowCount == 1 ? 10 : 16));
    Level(cfg::fShadowLODStartFade, s.shadowDist, 2500.f, 5000.f); Level(cfg::fShadowLODMaxStartFade, s.shadowDist, 2500.f, 5000.f); Level(cfg::fShadowLODRange, s.shadowDist, 500.f, 1000.f);
    At<float>(0x11f944c) = cfg::fShadowLODStartFade; At<float>(0x11f9450) = cfg::fShadowLODStartFade + cfg::fShadowLODRange;
    cfg::bActorSelfShadowing = s.selfShadow != 0;
    Set(cfg::bDoCanopyShadowPass, (uint8_t)(s.canopy != 0));
    // wide screens: the interface spans the screen; "centered" keeps the HUD in the middle 16:9
    Set(cfg::iSafeZoneXWide, Was(cfg::iSafeZoneXWide) + (s.hudEdges ? 0 : std::max(0, (int)((960.f * g_aspect - 1706.67f) * 0.25f))));
    // the view
    Set(cfg::fDefaultWorldFOV, s.fov); Set(cfg::fDefault1stPersonFOV, s.fovWeapon); Set(cfg::fPipboy1stPersonFOV, s.fovPipboy);
    Set(cfg::bDisableAutoVanityMode, (uint8_t)!s.idleCamera);
    Set(cfg::fXenonHorizLookSpeed, Was(cfg::fXenonHorizLookSpeed) * s.camSensX); Set(cfg::fXenonVertLookSpeed, Was(cfg::fXenonVertLookSpeed) * s.camSensY);
    Set(At<float>(0x11f7170), s.fixAudio ? 0.f : Was(At<float>(0x11f7170)));      // fFilterdBAttenuation: what is filtered (radios, distance) is made this much quieter
    // single effects
    Set(cfg::bDoMotionBlur, (uint8_t)(s.motionBlur != 0)); Set(cfg::bDoDepthOfField, (uint8_t)(s.dof != 0));      // the blur of hits and drinks: blur.cpp
    cfg::bUseSunbeams = 0;                               // a pass Bethesda left unfinished: it blends old pictures together
}
void PatchesUpdate() { EngineApply(false); }

// Quitting: everything is saved by now. The engine would take itself apart for seconds, and often hangs doing it; Windows
// does that by itself.
static void __cdecl Hk_Quit() { Log("The game ends"); SavesTick(true); SettingsSave(); TerminateProcess(GetCurrentProcess(), 0); }

// The camera's shake after an explosion: how strong (0x11DFED4) and for how long (0x11DFED8). The controller's own shake stays.
static void (__cdecl* o_Shake)(float, float*);
// Blood that hits the camera. The engine makes room for it only at the start, so the switch leaves its setting alone and
// keeps new drops away.
static void (__cdecl* o_ScreenBlood)(uint32_t, float);
static void __cdecl Hk_ScreenBlood(uint32_t a, float b) {
    if (g_cfg.dbgGfxProbe) Log("Blood on the screen: %u, %.2f%s", a, b, g_cfg.screenBlood ? "" : " (off)");
    if (g_cfg.screenBlood) o_ScreenBlood(a, b);
}
static void __cdecl Hk_Shake(float k, float* at) { o_Shake(k, at); if (!g_cfg.cameraShake) { At<float>(0x11dfed4) = 0.f; At<float>(0x11dfed8) = 0.f; } }

// Deep under water the engine hides the whole sky, and shows it again only when the player comes up slowly. Whoever leaves the water
// at once - a saved game is loaded after drowning, a journey - has a bare colour for a sky until the next bath (0x63BCE0, each frame).
static void (__fastcall* o_SkyFog)(uint8_t*); static bool s_skyHid = false;
static bool UnderWater() { return At<uint8_t>(0x11c7a59) || At<uint8_t>(0x11c7a58); }
static void __fastcall Hk_SkyFog(uint8_t* sky) {
    o_SkyFog(sky);
    uint8_t* root = *(uint8_t**)(sky + 4); const int mode = *(int*)(sky + 0xf8); if (!root || (mode != 2 && mode != 3)) return;
    if (UnderWater()) { s_skyHid = *(uint32_t*)(root + 0x30) & 1; return; }
    if (!s_skyHid) return;
    s_skyHid = false; auto show = [](uint8_t* n) { if (n) *(uint32_t*)(n + 0x30) &= ~1u; };
    uint8_t *air = *(uint8_t**)(sky + 0x20), *sun = *(uint8_t**)(sky + 0x28), *clouds = *(uint8_t**)(sky + 0x2c);
    show(root); if (air) show(*(uint8_t**)(air + 8)); if (sun) { show(*(uint8_t**)(sun + 8)); show(*(uint8_t**)(sun + 0xc)); }
    if (clouds) for (int i = 0, n = std::min<int>(32, *(uint16_t*)(clouds + 0x58)); i < n; ++i) show(*(uint8_t**)(clouds + 8 + 4 * i));
    Log("Out of the water at once: the sky is shown again");
}

// The world is drawn next (0x8706B0): its fog can be turned off (the sky object's fog: from, to).
static float* WorldFog() {
    uint8_t* p = At<uint8_t*>(0x11dea10);
    for (int o : {0x68, 0x20, 0x0c}) { if (!p) return nullptr; p = *(uint8_t**)(p + o); }
    return p ? (float*)(p + 0x2c) : nullptr;
}
static uint8_t* RoomNow() { uint8_t *pl = At<uint8_t*>(0x11dea3c), *c = pl ? *(uint8_t**)(pl + 0x40) : nullptr; return c && (c[0x24] & 1) ? c : nullptr; }      // (mist and dust that are objects: mist.cpp)
static void (__fastcall* o_World)(void*, void*, uint32_t, uint32_t, uint32_t);
static void __fastcall Hk_World(void* t, void* e, uint32_t a, uint32_t b, uint32_t c) {
    uint8_t* room = RoomNow();
    float *fog = (room ? g_cfg.fogIndoors : g_cfg.fog) || UnderWater() ? nullptr : WorldFog(), was[2];      // (murky water is no fog)
    if (fog) { was[0] = fog[0]; was[1] = fog[1]; fog[0] = 4e6f; fog[1] = 8e6f; }
    // The glow around the sun is a node of its own (TES, its sky, the sky's sun, +0x0c); off, it is not drawn at all.
    uint8_t* glow = g_cfg.sunGlare ? nullptr : At<uint8_t*>(0x11dea10); uint32_t flags = 0;
    if (glow) for (int o : {0x68, 0x28, 0x0c}) glow = glow ? *(uint8_t**)(glow + o) : nullptr;
    if (glow) { flags = *(uint32_t*)(glow + 0x30); *(uint32_t*)(glow + 0x30) |= 1; }
    TurnBegin(); o_World(t, e, a, b, c); TurnEnd();
    if (glow) *(uint32_t*)(glow + 0x30) = flags;
    if (fog) { fog[0] = was[0]; fog[1] = was[1]; }
}

// The shine of surfaces (specular light): 0xB66B80 tells how much of it is left at an object's distance.
static float (__fastcall* o_Shine)(void*);
static float __fastcall Hk_Shine(void* p) { return o_Shine(p) * std::min(1.f, std::max(0.f, g_cfg.shine)); }

// WinMain's check whether the launcher has to run first (0x4DA570: "is the graphics card the one in FalloutPrefs.ini").
// It comes right after the INI files were read and before anything uses them. The launcher is not needed any more.
// The loading picture has its own thread, which draws 20 pictures a second: it looks as if the game stutters. (120 make the loading no slower, with vsync or without: measured.)
static void LoadingPicture() {
    static const uint8_t add[7] = {0xC7, 0x45, 0xF8, 0x32, 0x00, 0x00, 0x00};
    wchar_t v[8] = L""; GetEnvironmentVariableW(L"NVR_LOADMS", v, 8);
    const uint8_t ms = *v ? (uint8_t)_wtoi(v) : 8;
    if (!memcmp((void*)0x78d4a1, add, 7)) WriteMem((void*)0x78d4a4, &ms, 1); else Log("The loading picture's rate stays");
}
static uint32_t __cdecl Hk_LauncherCheck() {
    Log("The game's settings are read; the mod's go in");
    // The screen the launcher once chose, by number: with one screen less, or another card, the game crashes at the start. The
    // mod's window is on the main screen, and that is number 0.
    if (char v[8]; g_cfg.dbgRemote && GetEnvironmentVariableA("NVR_SCREEN", v, 8)) At<int>(0x11c7390) = atoi(v);     // (tests)
    if (int& screen = At<int>(0x11c7390)) { Log("Screen %d of an older setup: the main one instead", screen); screen = 0; }
    EngineApply(true);
    HooksTogether(true); EngineInstall(); HooksTogether(false); { void UpdateStart(); UpdateStart(); }
    LoadingPicture();
    // The main menu's "Downloadable Content" is DLC, in every language (the setting sDownloads, which only that menu reads).
    if (At<const char*>(0x11d4340)) At<const char*>(0x11d4340) = "DLC";
    return 0;
}

// ------------------------------------------------------------------ cameras
// 0xE6C780: NiDX9Renderer sets a camera: place, forward, up, right, frustum (left, right, top, bottom at distance 1, near,
// far, flat), viewport. It leaves the view at +0x980, the projection at +0x9C0 and both at +0xA00.
typedef void (__fastcall* SetCamera_t)(uint8_t* r, void*, float* pos, float* dir, float* up, float* right, float* fr, float* vp);
static SetCamera_t o_SetCamera;
static volatile LONG s_camLog = 0;
void CamLogNow() { s_camLog = 1; }
volatile LONG g_inWorld = 0;
bool SceneTargetNow(IDirect3DDevice9* d); void FixHandLights();
FILE* g_bobLog = nullptr; void (*g_animFrame)() = nullptr;       // tests
static void __fastcall Hk_SetCamera(uint8_t* r, void* e, float* pos, float* dir, float* up, float* right, float* fr, float* vp) {
    IDirect3DDevice9* dev = *(IDirect3DDevice9**)(r + 0x288);
    const bool screen = pos[0] == 0.f && pos[1] == 0.f && pos[2] == 1.f && dir[2] < -0.999f;       // the camera of full-screen passes
    if (dev && !*(uint8_t*)(fr + 6) && !screen && g_stage < ST_DONE && SceneTargetNow(dev)) {
        if (g_animFrame) g_animFrame();
        float f[7], jx = 0, jy = 0; memcpy(f, fr, sizeof(f));
        if (AaJitter(&jx, &jy)) {
            const float w = (fr[1] - fr[0]) * 0.5f * jx, h = (fr[2] - fr[3]) * 0.5f * jy;
            f[0] -= w; f[1] -= w; f[2] -= h; f[3] -= h;
        } else jx = jy = 0;
        TurnedCamera(dev, fr);
        o_SetCamera(r, e, pos, dir, up, right, f, vp);
        SceneCamera(dev, r, pos, fr, jx, jy); FixHandLights();
    } else o_SetCamera(r, e, pos, dir, up, right, fr, vp);
    if (s_camLog == 2) {
        IDirect3DDevice9* d = *(IDirect3DDevice9**)(r + 0x288); D3DVIEWPORT9 v = {}; D3DSURFACE_DESC sd = {}; IDirect3DSurface9* rt = nullptr;
        if (d) { d->GetViewport(&v); if (SUCCEEDED(d->GetRenderTarget(0, &rt)) && rt) { rt->GetDesc(&sd); rt->Release(); } }
        Log("cam from %p world %ld: pos %.1f %.1f %.1f dir %.3f %.3f %.3f fr %.4f %.4f %.4f %.4f near %.2f far %.0f flat %d; rt %ux%u fmt %d vp %lu %lu %lux%lu", __builtin_return_address(0), g_inWorld,
            pos[0], pos[1], pos[2], dir[0], dir[1], dir[2], fr[0], fr[1], fr[2], fr[3], fr[4], fr[5], *(uint8_t*)(fr + 6), sd.Width, sd.Height, (int)sd.Format, v.X, v.Y, v.Width, v.Height);
    }
}
// The interface is drawn next (0x870417): the picture is finished for it.
static void __cdecl Hk_Interface(uint32_t a, uint32_t b) {
    uint8_t* r = At<uint8_t*>(0x11f4748);
    IDirect3DDevice9* dev = r ? *(IDirect3DDevice9**)(r + 0x288) : nullptr;
    if (dev) { SceneFinish(dev); PostFxAaNow(dev); SamplersFull(dev, false); }
    ((void (__cdecl*)(uint32_t, uint32_t))0x7028b0)(a, b);
}
void CamLogFrame() { if (s_camLog == 2) s_camLog = 0; else if (s_camLog == 1) s_camLog = 2; }

bool MenuModeNow() { return At<uint8_t>(0x11dea2b) != 0; }

// The engine hands work of its AI threads to the main thread through a queue (vtable 0x1082F04) whose entries come from a
// small heap that only shrinks when its newest block is freed. The entries come from Windows' heap now; the engine holds
// its own lock around both calls.
struct TaskNode { TaskNode* next; uint32_t t[8]; };
struct TaskQueue { void* vt; LONG lock; void* heap; TaskNode* head; TaskNode** tail; };
static SLIST_HEADER __attribute__((aligned(16))) s_freeTasks;        // done with, for the next ones
static volatile LONG s_tasks = 0, s_tasksMost = 0;
static bool __fastcall Hk_TaskPush(TaskQueue* q, void*, const uint32_t* t) {
    TaskNode* n = (TaskNode*)InterlockedPopEntrySList(&s_freeTasks);
    if (!n) n = (TaskNode*)HeapAlloc(GetProcessHeap(), 0, sizeof(TaskNode));
    if (!n) return false;
    memcpy(n->t, t, 32); n->next = nullptr;
    if (!q->head) q->tail = &q->head;
    *q->tail = n; q->tail = &n->next;
    const LONG c = InterlockedIncrement(&s_tasks);
    if (c > s_tasksMost) { s_tasksMost = c; if (c == 20000 || c == 100000) { extern void LogStackHere(int); Log("%ld tasks wait for the main thread, this one of kind %u from thread %lu", c, t[0], GetCurrentThreadId()); if (c == 20000) LogStackHere(24); } }
    return true;
}
static bool __fastcall Hk_TaskPop(TaskQueue* q, void*, uint32_t* t) {
    TaskNode* n = q->head; if (!n) return false;
    memcpy(t, n->t, 32); q->head = n->next;
    if (QueryDepthSList(&s_freeTasks) < 4096) InterlockedPushEntrySList(&s_freeTasks, (SLIST_ENTRY*)n); else HeapFree(GetProcessHeap(), 0, n);
    InterlockedDecrement(&s_tasks);
    return true;
}
// The game can have 512 files open, and every plugin takes some of them: with many plugins it runs out. The file table of its
// C runtime grows to 2048, as _setmaxstdio would do it.
static void FileLimit() {
    static const uint8_t make[3] = {0x6a, 0x04, 0x50}, call[5] = {0xe8, 0xb3, 0x2d, 0x00, 0x00}; void**& table = At<void**>(0x1270a70); int& n = At<int>(0x1271a80);
    if (memcmp((void*)0xecdf69, make, 3) || memcmp((void*)0xecdf6c, call, 5) || n != 512 || !table) { Log("Files: the game's limit stays"); return; }
    void** t = ((void** (__cdecl*)(size_t, size_t))0xed0d24)(2048, sizeof(void*)); if (!t) return;
    memcpy(t, table, 512 * sizeof(void*)); table = t; n = 2048;
}
static void TaskQueueFix() {
    InitializeSListHead(&s_freeTasks);
    if (At<uint32_t>(0x1082f18) != 0x877be0 || At<uint32_t>(0x1082f1c) != 0x877cc0) { Log("Tasks: the game's queue stays"); return; }
    void* f[2] = {(void*)&Hk_TaskPush, (void*)&Hk_TaskPop};
    WriteMem((void*)0x1082f18, f, 8);
}

// The culling for the two reflections of outdoor water: left out while no water is seen, and the drawing follows from it.
bool WaterHidden();
static void __fastcall Hk_ReflectA(void* w, void*, void* cam) { if (!WaterHidden()) ((void (__thiscall*)(void*, void*))0x4eaa00)(w, cam); }
static void __fastcall Hk_ReflectB(void* w, void*, void* cam) { if (!WaterHidden()) ((void (__thiscall*)(void*, void*))0x4eaf80)(w, cam); }
bool WaterCopyHidden();
static void __fastcall Hk_WaterCopy(void* fx, void*, uint32_t what, void* r, void* from, void* to, uint32_t a, uint32_t b) { if (!WaterCopyHidden()) ((void (__thiscall*)(void*, uint32_t, void*, void*, void*, uint32_t, uint32_t))0xb97550)(fx, what, r, from, to, a, b); }
void DiagInstall(); void ClockInstall(); void LoopsInstall(); void PipArtInstall(); void GrassArtInstall(); void GrassInstall(); void WindowInstall(); void InputInstall(); void SoundInstall(); void AuditInstall(); void BlurInstall(); void FixesInstall(); void FixesFrame(); void FixHandLights(); void RecordsInstall();
static DWORD s_early = 0;
void EngineEarly() { s_early = WriteCall(0x86ac60, 0x4da570, (void*)&Hk_LauncherCheck, "Start-up"); }
void EngineInstall() {
    QueryPerformanceFrequency(&s_qpf);
    timeBeginPeriod(1);
    HMODULE exe = GetModuleHandleW(nullptr);
    void* o;
    IatHook(exe, "KERNEL32.dll", "GetTickCount", (void*)&Hk_GetTickCount, &o);
    if (WriteCall(0x86f296, 0x771520, (void*)&Hk_TimerUpdate, "The game's clock") && At<uint32_t>(0xc66944) == 0x10c3c24) {
        static const float least = 1.f / 2000.f; const float* p = &least;
        WriteMem((void*)0xc66944, &p, 4);
        GameCodeHook((void*)0xaa4ee0, (void*)&Hk_AnyTimer, (void**)&o_TimerUpdate, "the engine's timers");
        Log("Clock and physics follow the real frame time");
    }
    GameCodeHook((void*)0xcd4280, (void*)&Hk_Jump, (void**)&o_Jump, "jumps");
    WriteCall(0x4e28e7, 0x4eaa00, (void*)&Hk_ReflectA, "Water reflections"); WriteCall(0x4e2922, 0x4eaf80, (void*)&Hk_ReflectB, "Water reflections (simple)"); WriteCall(0xb65cd1, 0xb97550, (void*)&Hk_WaterCopy, "Water: the picture under it");
    GameCodeHook((void*)0xe6c780, (void*)&Hk_SetCamera, (void**)&o_SetCamera, "the renderer's camera");
    if (g_cfg.fixCrashes) {
        TaskQueueFix(); FileLimit();
    }
    GameCodeHook((void*)0x5e01b0, (void*)&Hk_SaveIni, (void**)&o_SaveIni, "the settings file");
    if (g_cfg.fixLight) GameCodeHook((void*)0x63bce0, (void*)&Hk_SkyFog, (void**)&o_SkyFog, "the sky after the water");
    GameCodeHook((void*)0xb66b80, (void*)&Hk_Shine, (void**)&o_Shine, "the shine of surfaces");
    GameCodeHook((void*)0x4e0330, (void*)&Hk_ScreenBlood, (void**)&o_ScreenBlood, "blood on the screen");
    GameCodeHook((void*)0x8d1960, (void*)&Hk_Shake, (void**)&o_Shake, "the camera's shake");
    GameCodeHook((void*)0x8706b0, (void*)&Hk_World, (void**)&o_World, "the world's picture");
    if (g_cfg.fixCrashes) WriteCall(0x86b680, 0x703610, (void*)&Hk_Quit, "Quitting");
    WriteCall(0x870417, 0x7028b0, (void*)&Hk_Interface, "Before the HUD");
    DiagInstall(); WindowInstall(); InputInstall(); SoundInstall(); BlurInstall(); FixesInstall(); RecordsInstall(); AuditInstall(); NativeMenuInstall(); SavesInstall(); HandsInstall(); PlayInstall(); TurnsInstall(); ClockInstall(); if (g_cfg.steadyTime) LoopsInstall(); PipArtInstall(); GrassArtInstall(); GrassInstall();
}
// A line for the game's console (debug remote), run as the console itself does (0x71C802), on the game's thread.
bool ConsoleRun(const char* line) {
    void* con = ((void* (__cdecl*)(int))0x71b160)(0);
    if (!con) return false;
    alignas(16) uint8_t script[0x100] = {};
    ((void* (__fastcall*)(void*, void*))0x5aa0f0)(script, nullptr);
    ((void (__fastcall*)(void*, void*))0x484490)(script, nullptr);
    ((void (__fastcall*)(void*, void*, const char*))0x5abe50)(script, nullptr, line);
    ((void (__fastcall*)(void*, void*, void*, int, void*))0x5ac400)(script, nullptr, *(void**)con, 1, *(void**)(At<uint8_t*>(0x11d8a80) + 0xf0));
    ((void (__fastcall*)(void*, void*))0x5aa1a0)(script, nullptr);
    return true;
}
