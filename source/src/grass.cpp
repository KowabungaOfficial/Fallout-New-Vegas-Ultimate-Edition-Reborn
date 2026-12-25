// Grass without jolts. The engine goes over the grass around the player whenever he has walked 64 units or turned a little (0x94C130), and
//  - takes away all that is out of sight (0x57D93B), to grow it anew when he turns back: a look over the shoulder costs as much as arriving;
//  - tries again each time at every spot where nothing grew the last time (0x57DAD4);
//  - grows all of a new square of land within one picture.
// Now what is out of sight stays as long as it is near enough, a spot that stayed bare three times is left alone until the player is in another square,
// and while he walks and turns only so much is grown with each picture, the nearest always; the rest follows with the next ones. It is the same grass.
// (That these three are the cause was found by mrfury97, "FNV Grass Stutter Fix"; this is a solution of its own.)
#include "common.h"
#include <math.h>
#include <unordered_map>
#include "at.h"
extern bool g_dbgOldFixes;
static double s_msAll = 0, s_msMost = 0; static uint32_t s_updates = 0, s_grown = 0, s_bare = 0, s_left = 0, s_later = 0, s_kept = 0;
static bool s_walking = false, s_more = false; static LONGLONG s_until = 0; static float s_with[7];
static std::unordered_map<uint64_t, uint8_t> s_tried; static int s_square[2] = {1 << 30, 0};
static LONGLONG Now() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
static double Ms(LONGLONG t) { static double f = 0; if (!f) { LARGE_INTEGER q; QueryPerformanceFrequency(&q); f = 1000. / q.QuadPart; } return t * f; }

// out of sight: taken away only when it is too far off as well
static bool __cdecl KeepIt(float distance, float most) { if (g_dbgOldFixes || !(distance < most)) return false; ++s_kept; return true; }
__attribute__((naked)) static void OutOfSight() {
    asm volatile("testl %ecx, %ecx\n jz 1f\n pushl $0x57d941\n ret\n 1: pushl 0x2c(%ebp)\n pushl -0x1b0(%ebp)\n call _GrassKeep\n addl $8, %esp\n testb %al, %al\n jnz 2f\n pushl $0x57dc48\n ret\n 2: pushl $0x57dd3a\n ret");
}
extern "C" bool GrassKeep(float d, float m) { return KeepIt(d, m); }

typedef void (__cdecl* Grow_t)(int, int, int, void*, int, float*, void*, float, float, float, uint32_t*, void*, float, float, int, int, float, int, int);
static void __cdecl Grow(int gx, int gy, int quad, void* land, int spot, float* at, void* node, float x, float y, float z, uint32_t* kind, void* form, float fade, float most, int w, int n, float water, int a, int b) {
    const auto grow = (Grow_t)0x57de00; if (g_dbgOldFixes) { ++s_grown; grow(gx, gy, quad, land, spot, at, node, x, y, z, kind, form, fade, most, w, n, water, a, b); return; }
    const uint64_t key = (uint64_t)kind[1] << 32 | (uint32_t)spot; const auto t = s_tried.find(key); if (t != s_tried.end() && t->second >= 3) { ++s_left; return; }
    if (s_walking && hypotf(at[0] + 256.f - x, at[1] + 256.f - y) > 3000.f && Now() > s_until) { s_more = true; ++s_later; return; }
    ++s_grown; grow(gx, gy, quad, land, spot, at, node, x, y, z, kind, form, fade, most, w, n, water, a, b);
    if (!((bool (__cdecl*)(uint32_t, int))0xb617b0)(kind[1], spot)) { ++s_bare; ++s_tried[key]; }
}
static void Update(const float* p) { ((void (__cdecl*)(float, float, float, float, float, float, float))0x57d0a0)(p[0], p[1], p[2], p[3], p[4], p[5], p[6]); }
static void Timed(const float* p, double most) {
    const LONGLONG t = Now(); static double perMs = 0; if (perMs == 0) { LARGE_INTEGER q; QueryPerformanceFrequency(&q); perMs = q.QuadPart / 1000.; }
    s_until = t + (LONGLONG)(most * perMs); s_walking = !g_dbgOldFixes; s_more = false; Update(p); s_walking = false;
    const double ms = Ms(Now() - t); s_msAll += ms; if (ms > s_msMost) s_msMost = ms; ++s_updates;
}
static void __cdecl WalkedOrTurned(float x, float y, float z, float dx, float dy, float dz, float angle) {
    const int sq[2] = {(int)floorf(x / 4096.f), (int)floorf(y / 4096.f)}; if (sq[0] != s_square[0] || sq[1] != s_square[1]) { s_square[0] = sq[0]; s_square[1] = sq[1]; s_tried.clear(); }
    const float p[7] = {x, y, z, dx, dy, dz, angle}; memcpy(s_with, p, sizeof p); Timed(p, 2.);
}
// The rest of the grass comes with the next pictures, unless the player is somewhere else by then: his old place may be going out of memory just now.
void GrassFrame(bool inWorld) {
    if (!s_more) return; const uint8_t* p = *(const uint8_t* const*)0x11dea3c; const float* at = p ? (const float*)(p + 0x30) : nullptr;
    if (!inWorld || !at || fabsf(at[0] - s_with[0]) > 512.f || fabsf(at[1] - s_with[1]) > 512.f) { s_more = false; return; } Timed(s_with, 2.);
}
void GrassForget() { s_tried.clear(); }
void GrassTell(FILE* f) {
    fprintf(f, "grass: %u updates, %.2f ms each, %.1f ms the longest; grown %u, stayed bare %u, left alone %u, put off %u, kept out of sight %u\n", s_updates, s_updates ? s_msAll / s_updates : 0., s_msMost, s_grown, s_bare, s_left, s_later, s_kept);
    s_msAll = s_msMost = 0; s_updates = s_grown = s_bare = s_left = s_later = s_kept = 0;
}
void GrassInstall() {
    if (!g_cfg.grassSteady) return;
    const uint8_t was[] = {0x0f, 0x84, 0x07, 0x03, 0, 0}; if (memcmp((const void*)0x57d93b, was, 6)) { Log("Grass: unexpected code at 57D93B"); return; }
    if (!WriteCall(0x94c130, 0x57d0a0, (void*)&WalkedOrTurned, "Grass") || !WriteCall(0x57dc1d, 0x57de00, (void*)&Grow, "Grass")) return;
    uint8_t now[6] = {0xe9, 0, 0, 0, 0, 0x90}; const uint32_t rel = (uint32_t)(uintptr_t)&OutOfSight - (0x57d93b + 5); memcpy(now + 1, &rel, 4); WriteMem((void*)0x57d93b, now, 6);
}
