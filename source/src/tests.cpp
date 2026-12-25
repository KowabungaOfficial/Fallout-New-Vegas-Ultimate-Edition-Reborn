// Tests that go on by themselves (debug remote only): every setting at every value, and hours of play by chance.
// matrix [page]: each setting at each of its values, time standing still: how much the picture changes and how fast it is drawn.
// stress <minutes> <seed>: settings, places, menus, saving, loading, turning and walking by chance; stress.txt says what came last.
#include "common.h"
#include "at.h"
#include <stdio.h>
#include <math.h>
#include <io.h>
#include <vector>
#include <string>
#include <algorithm>
struct DefView { const char* name; int page; bool restart; int values, now; const char* const* names; };
bool DefLook(int i, DefView& v); void DefPut(int i, int value); void DefPutNow();
bool RemotePicture(std::vector<uint8_t>& d, int& w, int& h); float RemoteFps(int ms); void RemoteConsole(const std::string& s); void RemoteKey(const char* k, int ms); void RemoteTurn(float z, float x); int RemoteMenu(); bool RemoteInWorld(); void RemoteShot(const std::string&);
static char g_testLine[200];
static void Differ(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, float& mean, float& many) {
    mean = many = -1; if (a.size() != b.size() || a.empty()) return; double s = 0; size_t n = 0, m = a.size() / 3;
    for (size_t i = 0; i < m; ++i) { const int x = std::max({abs(a[i * 3] - b[i * 3]), abs(a[i * 3 + 1] - b[i * 3 + 1]), abs(a[i * 3 + 2] - b[i * 3 + 2])}); s += x; n += x > 8; }
    mean = (float)(s / m); many = 100.f * n / m;
}
void MatrixTest(FILE* f, int page, bool live) {
    std::vector<uint8_t> base, d; int w, h; g_dbgFreeze = !live; const int idle = g_cfg.idleCamera; g_cfg.idleCamera = 0; DefPutNow(); Sleep(1500); if (!RemotePicture(base, w, h)) { g_dbgFreeze = false; fprintf(f, "no picture\n"); return; }
    float a, b; Sleep(600); RemotePicture(d, w, h); Differ(base, d, a, b); fprintf(f, "nothing changed: differs by %.2f, %.2f%% of the picture\n", a, b);
    DefView v; for (int i = 0; DefLook(i, v); ++i) {
        if (v.restart || v.values < 2 || (page && v.page != page)) continue;
        const int was = v.now; RemotePicture(base, w, h); if (live) { Sleep(700); RemotePicture(d, w, h); Differ(base, d, a, b); fprintf(f, "%s: (by itself %.2f/%.1f%%)", v.name, a, b); } else fprintf(f, "%s:", v.name);
        const int step = std::max(1, v.values / 6);
        for (int k = 0; k < v.values; k += step) { DefPut(i, k); DefPutNow(); Sleep(live ? 1300 : k == was ? 300 : 650); const float fps = RemoteFps(400); if (!RemotePicture(d, w, h)) { fprintf(f, " no picture"); continue; } Differ(base, d, a, b); fprintf(f, " %s%s %.2f/%.1f%% %.0ffps;", v.names[k], k == was ? "*" : "", a, b, fps); }
        DefPut(i, was); DefPutNow(); Sleep(500); RemotePicture(d, w, h); Differ(base, d, a, b); fprintf(f, " back %.2f/%.1f%%\n", a, b); fflush(f);
    }
    g_dbgFreeze = false; g_cfg.idleCamera = idle; DefPutNow();
}
static const char* const kPlaces[] = {
#include "places.inc"
};
void StressTest(FILE* f, float minutes, uint32_t seed) {
    uint32_t r = seed * 2654435761u + 77; auto R = [&](int n) { r = r * 1664525u + 1013904223u; return (int)((r >> 9) % (uint32_t)std::max(1, n)); };
    FILE* l = _wfopen((g_modDir + L"stress.txt").c_str(), L"ab"); if (!l) return; const DWORD end = GetTickCount() + (DWORD)(minutes * 60000.f), start = GetTickCount();
    std::vector<int> live; std::vector<int> was; DefView v; for (int i = 0; DefLook(i, v); ++i) if (!v.restart && v.values > 1) { live.push_back(i); was.push_back(v.now); }
    fprintf(l, "---- seed %u, %.0f minutes, %d settings, %d places\n", seed, minutes, (int)live.size(), (int)(sizeof kPlaces / sizeof *kPlaces)); int steps = 0, moves = 0, loads = 0, stuck = 0; float slow = 1e9f;
    auto Say = [&](const char* t) { fprintf(l, "%6.1f s  %s\n", (GetTickCount() - start) / 1000.f, t); fflush(l); FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(l))); };
    RemoteConsole("tgm"); RemoteConsole("setgs iXPBase 100000000");
    while ((int)(end - GetTickCount()) > 0) {
        char t[200]; const int what = R(100); ++steps;
        if (what < 26) {
            const char* p = kPlaces[R(sizeof kPlaces / sizeof *kPlaces)]; snprintf(t, sizeof t, "coc %s", p); Say(t); RemoteConsole(t); ++moves; Sleep(500);
            if (!RemoteInWorld()) { ++stuck; Say("STUCK: not in the world after 45 s"); break; } Sleep(300 + R(2500));
        } else if (what < 62) {
            const int many = 1 + R(5); for (int k = 0; k < many; ++k) { const int i = live[R((int)live.size())]; if (!DefLook(i, v)) continue; const int val = R(v.values); snprintf(t, sizeof t, "%s = %s", v.name, v.names[val]); Say(t); DefPut(i, val); } DefPutNow(); Sleep(100 + R(700));
        } else if (what < 70) { Say("Pip-Boy"); RemoteKey("tab", 80); Sleep(700 + R(1200)); if (R(2)) RemoteKey("right", 60); Sleep(200); RemoteKey("tab", 80); Sleep(900); }
        else if (what < 75) { Say("pause menu"); RemoteKey("esc", 80); Sleep(500 + R(800)); RemoteKey("esc", 80); Sleep(500); }
        else if (what < 85) { snprintf(t, sizeof t, "turning, walking"); Say(t); RemoteTurn((float)(R(360) - 180), (float)(R(40) - 20)); RemoteKey("w", 400 + R(1500)); RemoteTurn(0, 0); }
        else if (what < 89) { snprintf(t, sizeof t, "set gamehour to %d", R(24)); Say(t); RemoteConsole(t); Sleep(600); }
        else if (what < 92) { Say("other view"); RemoteKey("f", 250); Sleep(600); }
        else if (what < 95) { Say("save rebstress"); RemoteConsole("save rebstress 1"); Sleep(1200); }
        else if (what < 97 && loads < 1 + moves / 4) { Say("load rebtest"); RemoteConsole("load rebtest"); ++loads; Sleep(1500); if (!RemoteInWorld()) { ++stuck; Say("STUCK after loading"); break; } }
        else { Say("shooting"); RemoteKey("r", 80); Sleep(300); }
        if (RemoteMenu()) RemoteInWorld();       // a message or a menu that stands in the way
        const float fps = RemoteFps(300); if (fps > 0 && fps < slow) slow = fps; if (fps < 1.f) { Sleep(3000); if (RemoteFps(1000) < 1.f) { ++stuck; Say("STUCK: no pictures"); break; } }
    }
    for (size_t k = 0; k < live.size(); ++k) DefPut(live[k], was[k]); DefPutNow();
    snprintf(g_testLine, sizeof g_testLine, "%d steps, %d places, %d loads, stuck %d, slowest third of a second %.0f fps", steps, moves, loads, stuck, slow); Say(g_testLine); fclose(l); fprintf(f, "%s\n", g_testLine);
}

// bench <seconds> <places>: at each place one full turn on the spot: the average, the slowest hundredth of the pictures, the longest one
static std::vector<float> s_ft; static volatile bool s_ftOn = false; static LARGE_INTEGER s_ftLast;
void TestFrame() { if (!s_ftOn) { s_ftLast.QuadPart = 0; return; } LARGE_INTEGER n, q; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&q); if (s_ftLast.QuadPart && s_ft.size() < 200000) s_ft.push_back((float)((n.QuadPart - s_ftLast.QuadPart) * 1000.0 / q.QuadPart)); s_ftLast = n; }
void BenchTest(FILE* f, float sec, const std::vector<std::string>& places) {
    s_ft.reserve(200000); double all = 0; int n = 0; RemoteConsole("tm");
    for (auto& p : places) {
        if (p != "here") { RemoteConsole("coc " + p); Sleep(500); if (!RemoteInWorld()) { uint8_t* im = *(uint8_t**)0x11d8a80; fprintf(f, "%-28s not reached, menu %x\n", p.c_str(), im ? ((uint32_t (__thiscall*)(void*))0x714f00)(im) : 0); fflush(f); RemoteConsole("tm"); Sleep(500); RemoteShot("stuck_" + p); RemoteConsole("tm"); continue; } Sleep(3500); }
        s_ft.clear(); RemoteTurn(360.f / sec, 0); s_ftOn = true; Sleep((DWORD)(sec * 1000)); s_ftOn = false; RemoteTurn(0, 0); Sleep(60);
        std::vector<float> t = s_ft; if (t.size() < 20) { fprintf(f, "%-28s no pictures\n", p.c_str()); continue; } double sum = 0; for (float x : t) sum += x; std::sort(t.begin(), t.end());
        const size_t w = std::max<size_t>(1, t.size() / 100); double slow = 0; for (size_t i = t.size() - w; i < t.size(); ++i) slow += t[i]; const double fps = t.size() * 1000.0 / sum; all += fps; ++n;
        fprintf(f, "%-28s %6.1f fps, slowest 1%% %6.1f fps, longest picture %5.1f ms\n", p.c_str(), fps, 1000.0 * w / slow, t.back()); fflush(f);
    }
    if (n > 1) fprintf(f, "average of %d places %.1f fps\n", n, all / n); RemoteConsole("tm");
}

// battle <minutes> <seed>: opponents, weapons, explosions, V.A.T.S., weather, places of the add-ons, the Pip-Boy clicked by chance,
// saving and loading. battle.txt says what came last.
#include "fight.inc"
void RemoteButton(int b); void RemoteMouseAdd(int x, int y, int z);
static bool Stop() { const std::wstring w = g_modDir + L"stop.txt"; return GetFileAttributesW(w.c_str()) != INVALID_FILE_ATTRIBUTES && DeleteFileW(w.c_str()); }
// far <minutes> <seed>: the player is moved many squares at once, again and again, sometimes before the distance around him is there: the loading of what
// is not wanted any more is called off while it runs.
void FarTest(FILE* f, float minutes, uint32_t seed) {
    uint32_t r = seed * 2654435761u + 7; auto R = [&](int n) { r = r * 1664525u + 1013904223u; return (int)((r >> 9) % (uint32_t)std::max(1, n)); };
    const DWORD end = GetTickCount() + (DWORD)(minutes * 60000.f), start = GetTickCount(); int n = 0, stuck = 0; if (At<uint8_t>(0x11e07ba) != 1) RemoteConsole("tgm");
    RemoteConsole("cow WastelandNV 0 0"); Sleep(500); RemoteInWorld();
    while ((int)(end - GetTickCount()) > 0 && !Stop()) {
        char t[80]; snprintf(t, sizeof t, "player.setpos x %d", R(200000) - 100000); RemoteConsole(t); if (R(3)) { snprintf(t, sizeof t, "player.setpos y %d", R(200000) - 100000); RemoteConsole(t); } RemoteConsole("player.setpos z 14000");
        ++n; Sleep(R(4) ? 30 + R(500) : 500 + R(3000)); if (n % 16 == 0 && RemoteFps(300) < 1.f) { Sleep(4000); if (RemoteFps(1000) < 1.f && !RemoteInWorld()) { ++stuck; break; } }
    }
    fprintf(f, "%d times moved in %.0f s, stuck %d\n", n, (GetTickCount() - start) / 1000.f, stuck);
}
void BattleTest(FILE* f, float minutes, uint32_t seed, const std::string& only) {
    uint32_t r = seed * 2654435761u + 7; auto R = [&](int n) { r = r * 1664525u + 1013904223u; return (int)((r >> 9) % (uint32_t)std::max(1, n)); };
    FILE* l = _wfopen((g_modDir + L"battle.txt").c_str(), L"ab"); if (!l) return; const DWORD end = GetTickCount() + (DWORD)(minutes * 60000.f), start = GetTickCount();
    fprintf(l, "---- battle, seed %u, %.0f minutes\n", seed, minutes); int steps = 0, moves = 0, loads = 0, stuck = 0, foes = 0, clicks = 0, shots = 0; float slow = 1e9f; DWORD placeAt = 0;
    auto Say = [&](const char* t) { fprintf(l, "%6.1f s  %s\n", (GetTickCount() - start) / 1000.f, t); fflush(l); FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(l))); };
    static const char* const kWorlds[] = {"WastelandNV", "TheStripWorldNew", "FreesideWorld", "NVDLC02ZionCanyon", "NVDLC03BigMT", "NVDLC04DivideWorld", "NVDLC01Villa"};
    const bool mortal = only == "mortal"; auto God = [&]() { if (At<uint8_t>(0x11e07ba) != (mortal ? 0 : 1)) RemoteConsole("tgm"); };      // mortal: he dies, and the game loads the last save by itself
    God(); RemoteConsole("setgs iXPBase 100000000"); RemoteConsole("tcl 0"); RemoteConsole("player.setav strength 10");
    while ((int)(end - GetTickCount()) > 0 && !Stop()) {
        char t[240]; int what = R(100); ++steps; if (only == "menus" && what >= 12) what = 72;
        if (!placeAt || GetTickCount() - placeAt > 60000) what = 0;
        if (what < 9) {
            if (R(4) == 0) { const int w = R(7); snprintf(t, sizeof t, "cow %s %d %d", kWorlds[w], w ? R(9) - 4 : R(60) - 30, w ? R(9) - 4 : R(60) - 30); }
            else snprintf(t, sizeof t, "coc %s", R(2) ? kPlaces[R(sizeof kPlaces / sizeof *kPlaces)] : kFar[R(sizeof kFar / sizeof *kFar)]);
            Say(t); RemoteConsole(t); ++moves; placeAt = GetTickCount(); foes = 0; Sleep(500); if (!RemoteInWorld()) { ++stuck; Say("STUCK: not in the world after 45 s"); break; } Sleep(500);
        } else if (what < 26) { if (foes > 24) { Say("killall"); RemoteConsole("killall"); foes = 0; Sleep(1500); }
            const uint32_t id = kFoes[R(sizeof kFoes / 4)]; const int n = 1 + R(4); snprintf(t, sizeof t, "player.placeatme %08x %d", id, n); Say(t); RemoteConsole(t); foes += n; Sleep(300 + R(900));
        } else if (what < 58) {
            const uint32_t* w = kArms[R(sizeof kArms / sizeof *kArms)]; snprintf(t, sizeof t, "player.additem %08x 1", w[0]); Say(t); RemoteConsole(t);
            if (w[1]) { snprintf(t, sizeof t, "player.additem %08x 200", w[1]); RemoteConsole(t); } snprintf(t, sizeof t, "player.equipitem %08x", w[0]); RemoteConsole(t); Sleep(900 + R(700));
            const int bursts = 1 + R(4); for (int k = 0; k < bursts; ++k) { RemoteTurn((float)(R(240) - 120), (float)(R(20) - 10)); RemoteButton(1); Sleep(200 + R(1800)); RemoteButton(0); ++shots; Sleep(150 + R(400)); if (R(6) == 0) RemoteKey("r", 80); } RemoteTurn(0, 0); if (R(3) == 0) RemoteKey("w", 300 + R(1500));
        } else if (what < 64) { snprintf(t, sizeof t, "player.placeatme %08x 1", kBlasts[R(sizeof kBlasts / 4)]); Say(t); RemoteConsole(t); Sleep(600 + R(900)); }
        else if (what < 70) { Say("V.A.T.S."); RemoteKey("v", 80); Sleep(900); for (int k = 1 + R(3); k > 0; --k) { RemoteButton(1); Sleep(80); RemoteButton(0); Sleep(150); if (R(2)) RemoteMouseAdd(R(400) - 200, 0, 0); Sleep(150); } RemoteKey(R(3) ? "e" : "tab", 80); Sleep(2500); }
        else if (what < 78) {
            static const char* const kOpen[] = {"tab", "f1", "f2", "f3"}; const char* k = kOpen[R(4)]; const int n = 6 + R(20); snprintf(t, sizeof t, "Pip-Boy (%s), %d clicks", k, n); Say(t); RemoteKey(k, 80); Sleep(1300);
            for (int i = 0; i < n && RemoteMenu(); ++i) { static const char* const kKeys[] = {"up", "down", "left", "right", "enter", "e", "r", "a", "d", "x"}; const int q = R(10); if (q < 6) { RemoteMouseAdd(R(900) - 450, R(600) - 300, 0); Sleep(60); RemoteButton(1); Sleep(70); RemoteButton(0); } else if (q < 7) RemoteMouseAdd(0, 0, R(2) ? 120 : -120); else RemoteKey(kKeys[R(10)], 60); ++clicks; Sleep(60 + R(160)); }
            for (int k2 = 0; k2 < 4 && RemoteMenu(); ++k2) { RemoteKey("tab", 80); Sleep(1000); } }
        else if (what < 81) { snprintf(t, sizeof t, "fw %08x", kSkies[R(sizeof kSkies / 4)]); Say(t); RemoteConsole(t); Sleep(300); }
        else if (what < 84) { snprintf(t, sizeof t, "set gamehour to %d", R(24)); Say(t); RemoteConsole(t); Sleep(300); }
        else if (what < 86) { Say("killall"); RemoteConsole("killall"); foes = 0; Sleep(1500); }
        else if (what < 88) { Say("other view"); RemoteKey("f", 250); Sleep(600); }
        else if (what < 90) { Say("sneaking"); RemoteKey("ctrl", 80); Sleep(400); RemoteKey("w", 900); RemoteKey("ctrl", 80); }
        else if (what < 93) { Say("save rebstress"); RemoteConsole("save rebstress 1"); Sleep(1500); }
        else if (what < 95) { Say(R(2) ? "load rebstress" : "load rebtest"); RemoteConsole(R(2) ? "load rebstress" : "load rebtest"); ++loads; foes = 0; Sleep(1500); if (!RemoteInWorld()) { ++stuck; Say("STUCK after loading"); break; } God(); RemoteConsole("setgs iXPBase 100000000"); }
        else if (what < 97) { static const char* const kMenu[] = {"ShowRepairMenu", "ShowRecipeMenu", "ShowSleepWaitMenu", "ShowTraitMenu", "ShowRaceMenu", "ShowSlotMachineMenu"}; const char* m = kMenu[R(3)]; Say(m); RemoteConsole(m); Sleep(1200); for (int k = 0; k < 4 && RemoteMenu(); ++k) { RemoteKey(k & 1 ? "tab" : "esc", 80); Sleep(700); } }
        else { Say("dropping everything"); RemoteConsole("player.dropallitems"); Sleep(700); }
        for (int k = 0; k < 3 && RemoteMenu(); ++k) { RemoteKey(k == 1 ? "enter" : k == 2 ? "tab" : "esc", 80); Sleep(600); }
        if (RemoteMenu()) RemoteInWorld();
        const float fps = RemoteFps(300); if (fps > 0 && fps < slow) slow = fps; if (fps < 1.f) { Sleep(3000); if (RemoteFps(1000) < 1.f) { ++stuck; Say("STUCK: no pictures"); break; } }
    }
    snprintf(g_testLine, sizeof g_testLine, "%d steps, %d places, %d loads, %d bursts, %d clicks, stuck %d, slowest third of a second %.0f fps", steps, moves, loads, shots, clicks, stuck, slow); Say(g_testLine); fclose(l); fprintf(f, "%s\n", g_testLine);
}

// gone <rounds> <seed> [which]: people who are taken away in the middle of something, as scripts do: while they talk to the player or to
// each other, while their voice sounds, while V.A.T.S. aims at them, right after they came back from the dead, as ash, in the water;
// and the player moved with setpos. gone.txt says what came last; the crash guard's count says what would have ended the game.
static std::vector<uint32_t> Near() { std::vector<uint32_t> v; uint8_t* const* a = At<uint8_t* const*>(0x11e0e88); const uint32_t n = At<uint32_t>(0x11e0ea4); for (uint32_t i = 0; a && i < n && i < 1000; ++i) { uint8_t* r = nullptr; uint32_t id = 0; if (ReadMem((uint32_t)(uintptr_t)(a + i), &r, 4) && r && r != At<uint8_t*>(0x11dea3c) && ReadMem((uint32_t)(uintptr_t)r + 0xc, &id, 4)) v.push_back(id); } return v; }
int RescueCount();
void GoneTest(FILE* f, int rounds, uint32_t seed, const std::string& only) {
    uint32_t r = seed * 2654435761u + 5; auto R = [&](int n) { r = r * 1664525u + 1013904223u; return (int)((r >> 9) % (uint32_t)std::max(1, n)); };
    FILE* l = _wfopen((g_modDir + L"gone.txt").c_str(), L"ab"); if (!l) return; const DWORD start = GetTickCount(); char t[300]; int stuck = 0; const int saved0 = RescueCount(); int per[9] = {}, avoided[9] = {};
    auto Say = [&](const char* s) { fprintf(l, "%6.1f s  %s\n", (GetTickCount() - start) / 1000.f, s); fflush(l); FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(l))); };
    static const uint32_t kPeople[] = {0x00104e84, 0x000e6197, 0x0011a0e9, 0x0013dd6e, 0x0015b4e4, 0x00121b36}; static const char* const kKinds[9] = {"talks to the player", "voice", "two talk", "V.A.T.S.", "back from the dead", "ash", "water", "setpos", "activate"};
    fprintf(l, "---- gone, seed %u, %d rounds\n", seed, rounds); RemoteConsole("tgm"); RemoteConsole("setgs iXPBase 100000000"); RemoteConsole("tcai 0");
    auto Con = [&](uint32_t id, const char* what) { snprintf(t, sizeof t, "#%08x %s", id, what); RemoteConsole(t); };
    auto Make = [&](int n, bool person) { const std::vector<uint32_t> was = Near(); const uint32_t base = person ? kPeople[R(6)] : kFoes[R(sizeof kFoes / 4)]; snprintf(t, sizeof t, "player.placeatme %08x %d", base, n); RemoteConsole(t); std::vector<uint32_t> v;
        for (int k = 0; k < 25 && (int)v.size() < n; ++k) { Sleep(100); v.clear(); for (uint32_t id : Near()) if (std::find(was.begin(), was.end(), id) == was.end()) v.push_back(id); } return v; };
    auto World = [&]() {
        if (RemoteInWorld()) return true;
        const uint8_t *im = At<uint8_t*>(0x11d8a80), *p = At<uint8_t*>(0x11dea3c); const uint32_t top = im ? ((uint32_t (__fastcall*)(const void*))0x714f00)(im) : 0;
        snprintf(t, sizeof t, "NO WORLD: menu %x, menu mode %d, cell %p, z %.0f, fps %.0f", top, RemoteMenu(), *(void* const*)(p + 0x40), *(const float*)(p + 0x38), RemoteFps(500)); Say(t); RemoteShot("noworld"); return false; };
    for (int i = 0; i < rounds && !Stop(); ++i) {
        const int k = only.empty() ? R(9) : atoi(only.c_str()); const int before = RescueCount(); ++per[k];
        if (k == 6 || i % 25 == 0) { static const char* const kWet[] = {"LakeMeadMonument", "GoodspringsSource", "CampGolf", "CottonwoodCove", "Vault34", "BlueParadiseVacations"}; snprintf(t, sizeof t, "coc %s", k == 6 ? kWet[R(6)] : R(2) ? kPlaces[R(sizeof kPlaces / sizeof *kPlaces)] : kFar[R(sizeof kFar / sizeof *kFar)]); Say(t); RemoteConsole(t); Sleep(500); if (!World()) { ++stuck; Say("STUCK"); break; } }
        if (k < 7) { std::vector<uint32_t> v = Make(k == 2 ? 2 : 1 + R(3), k < 3 || R(2)); snprintf(t, sizeof t, "%s: %d", kKinds[k], (int)v.size()); Say(t); if (v.empty()) continue;
            const char* const kAway[] = {"disable", "markfordelete", "moveto player", "kill"}; char c[80];
            if (k == 0) { Con(v[0], "StartConversation player GREETING"); Sleep(200 + R(1600)); }
            else if (k == 1) { for (uint32_t id : v) Con(id, R(2) ? "SayTo player GREETING" : "SayTo player HELLO"); Sleep(80 + R(700)); }
            else if (k == 2 && v.size() > 1) { snprintf(c, sizeof c, "StartConversation %08x HELLO", v[1]); Con(v[0], c); Sleep(200 + R(1500)); if (R(2)) std::swap(v[0], v[1]); }
            else if (k == 3) { RemoteTurn(0, 0); RemoteKey("v", 80); Sleep(300 + R(900)); if (R(2)) { RemoteButton(1); Sleep(70); RemoteButton(0); Sleep(200); } if (R(3) == 0) { RemoteKey("e", 70); Sleep(300 + R(600)); } }
            else if (k == 4) { for (uint32_t id : v) { Con(id, "kill"); if (R(2)) Sleep(R(900)); Con(id, "resurrect 1"); if (R(2)) Sleep(R(300)); Con(id, "moveto player"); } }
            else if (k == 5) { for (uint32_t id : v) { Con(id, "kill player"); Con(id, "SetCriticalStage 4"); Con(id, "AttachAshPile"); } Sleep(R(1500)); if (R(2)) { RemoteConsole("save rebgone 1"); Sleep(1200); } if (R(2)) for (uint32_t id : v) Con(id, "resurrect 1"); }
            else if (k == 6) { for (uint32_t id : v) if (R(2)) Con(id, "kill"); Sleep(300 + R(1500)); }
            for (uint32_t id : v) { Con(id, kAway[R(4)]); if (R(2)) Sleep(R(500)); }
            Sleep(200 + R(900)); for (uint32_t id : v) { Con(id, "disable"); Con(id, "markfordelete"); }
            if (k == 5 && R(4) == 0) { Say("load rebgone"); RemoteConsole("load rebgone"); Sleep(1500); if (!World()) { ++stuck; Say("STUCK after loading"); break; } }
        } else if (k == 7) { const uint8_t* p = At<uint8_t*>(0x11dea3c); snprintf(t, sizeof t, "player.setpos %s %.0f", R(2) ? "x" : "y", *(const float*)(p + 0x30 + 4 * R(2)) + R(60000) - 30000); Say(t); RemoteConsole(t); Sleep(1500);
            World(); }
        else { const std::vector<uint32_t> v = Near(); if (!v.empty()) { const uint32_t id = v[R((int)v.size())]; snprintf(t, sizeof t, "activate %08x", id); Say(t); Con(id, "activate player"); Sleep(500 + R(900)); if (R(2)) Con(id, "disable"); Sleep(400); if (R(2)) Con(id, "enable"); } }
        for (int q = 0; q < 6 && RemoteMenu(); ++q) { RemoteKey(q % 3 == 0 ? "tab" : q % 3 == 1 ? "esc" : "enter", 80); Sleep(500); }
        avoided[k] += RescueCount() - before; if (RescueCount() != before) { snprintf(t, sizeof t, "  the crash guard stepped in %d times", RescueCount() - before); Say(t); }
        if (RemoteFps(300) < 1.f) { Sleep(3000); if (RemoteFps(1000) < 1.f) { ++stuck; Say("STUCK: no pictures"); break; } }
    }
    std::string s; for (int k = 0; k < 9; ++k) if (per[k]) { snprintf(t, sizeof t, "%s %d (%d); ", kKinds[k], per[k], avoided[k]); s += t; }
    Say(s.c_str()); snprintf(t, sizeof t, "crashes avoided %d, stuck %d", RescueCount() - saved0, stuck); Say(t); fclose(l); fprintf(f, "%s\n%s\n", s.c_str(), t);
}

// leap <base of the target> <base of who leaps at it> <how many> <distance>: something large that stands still, and small ones that leap at it, before the player
void LeapTest(FILE* f, uint32_t target, uint32_t small, int n, float far_) {
    char t[200]; auto Make = [&](uint32_t base, int k, float d) { const std::vector<uint32_t> was = Near(); snprintf(t, sizeof t, "player.placeatme %08x %d %.0f 0", base, k, d); RemoteConsole(t); std::vector<uint32_t> v;
        for (int i = 0; i < 40 && (int)v.size() < k; ++i) { Sleep(100); v.clear(); for (uint32_t id : Near()) if (std::find(was.begin(), was.end(), id) == was.end()) v.push_back(id); } return v; };
    const std::vector<uint32_t> a = Make(target, 1, far_); if (a.empty()) { fprintf(f, "no target\n"); return; }
    for (const char* c : {"setrestrained 1", "setav health 100000", "setav paralysis 1"}) { snprintf(t, sizeof t, "#%08x %s", a[0], c); RemoteConsole(t); }
    const std::vector<uint32_t> b = Make(small, n, far_ + 150);
    for (uint32_t id : b) for (const char* c : {"setav aggression 3", "setav confidence 4", "setav health 100000"}) { snprintf(t, sizeof t, "#%08x %s", id, c); RemoteConsole(t); }
    for (uint32_t id : b) { snprintf(t, sizeof t, "#%08x startcombat %08x", id, a[0]); RemoteConsole(t); }
    Sleep(2500); const uint8_t *who = ((const uint8_t* (__cdecl*)(uint32_t))0x4839c0)(a[0]), *p = At<uint8_t*>(0x11dea3c); if (!who) return;
    const float *w = (const float*)(who + 0x30), *m = (const float*)(p + 0x30); fprintf(f, "target %08X at %.0f %.0f %.0f, %d that leap, player at %.0f %.0f %.0f\n", a[0], w[0], w[1], w[2], (int)b.size(), m[0], m[1], m[2]);
    const float side = 230.f; for (int i = 0; i < 2; ++i) { snprintf(t, sizeof t, "player.setpos %s %.0f", i ? "y" : "x", w[i] + (i ? -side * 0.3f : -side)); RemoteConsole(t); } snprintf(t, sizeof t, "player.setpos z %.0f", w[2] + 30); RemoteConsole(t); Sleep(1500);
    snprintf(t, sizeof t, "player.setangle z %.1f", atan2f(w[0] - m[0], w[1] - m[1]) * 57.29578f); RemoteConsole(t); RemoteConsole("player.setangle x 22"); Sleep(300);
    fprintf(f, "player now at %.0f %.0f %.0f\n", m[0], m[1], m[2]);
}

// leapme <base> <how many>: the camera stays where it is, the player goes some steps ahead of it, and small ones leap at him there
void LeapMe(FILE* f, uint32_t small, int n, float ahead) {
    char t[200]; const uint8_t* p = At<uint8_t*>(0x11dea3c); const float *m = (const float*)(p + 0x30), a = *(const float*)(p + 0x2c); const float x = m[0] + sinf(a) * ahead, y = m[1] + cosf(a) * ahead;
    RemoteConsole("tfc"); Sleep(500); snprintf(t, sizeof t, "player.setpos x %.0f", x); RemoteConsole(t); snprintf(t, sizeof t, "player.setpos y %.0f", y); RemoteConsole(t); Sleep(1500);
    const std::vector<uint32_t> was = Near(); snprintf(t, sizeof t, "player.placeatme %08x %d 100 1", small, n); RemoteConsole(t); std::vector<uint32_t> v;
    for (int i = 0; i < 40 && (int)v.size() < n; ++i) { Sleep(100); v.clear(); for (uint32_t id : Near()) if (std::find(was.begin(), was.end(), id) == was.end()) v.push_back(id); }
    for (uint32_t id : v) for (const char* c : {"setav aggression 3", "setav confidence 4", "setav health 100000", "startcombat player"}) { snprintf(t, sizeof t, "#%08x %s", id, c); RemoteConsole(t); }
    fprintf(f, "player from there to %.0f %.0f, %d that leap\n", x, y, (int)v.size());
}

// parts <person> <weapon>: somebody gets a weapon, parts are put on it, he goes and comes back: does the engine know of the parts then?
void PartsTest(FILE* f, uint32_t base, uint32_t weapon) {
    char t[200]; const std::vector<uint32_t> was = Near(); snprintf(t, sizeof t, "player.placeatme %08x 1 150 0", base); RemoteConsole(t); uint32_t id = 0;
    for (int i = 0; i < 40 && !id; ++i) { Sleep(100); for (uint32_t x : Near()) if (std::find(was.begin(), was.end(), x) == was.end()) id = x; }
    if (!id) for (uint32_t x : Near()) { const uint8_t* r = ((const uint8_t* (__cdecl*)(uint32_t))0x4839c0)(x); if (r && r[4] == 0x3b && x != 0x14 && *(const int*)(r + 0x108) == 0) { id = x; snprintf(t, sizeof t, "#%08x moveto player", id); RemoteConsole(t); break; } }
    if (!id) { fprintf(f, "nobody\n"); return; } Sleep(2000);
    auto Do = [&](const char* what, int ms) { snprintf(t, sizeof t, "#%08x %s", id, what); RemoteConsole(t); Sleep(ms); }; char c[80];
    Do("removeallitems", 500); snprintf(c, sizeof c, "additem %08x 1", weapon); Do(c, 300); snprintf(c, sizeof c, "equipitem %08x", weapon); Do(c, 1500);
    for (int k = 1; k <= 3; ++k) { snprintf(c, sizeof c, "EnableWeaponMod %08x %d", weapon, k); Do(c, 300); }
    auto Slots = [&]() { uint8_t* r = ((uint8_t* (__cdecl*)(uint32_t))0x4839c0)(id); uint8_t* p = r ? *(uint8_t**)(r + 0x68) : nullptr; uint8_t* in = p ? ((uint8_t* (__fastcall*)(void*))(*(void***)p)[0x148 / 4])(p) : nullptr;
        uint8_t* b = r ? ((uint8_t* (__fastcall*)(void*))(*(void***)r)[0x1e8 / 4])(r) : nullptr; uint8_t* m = b ? *(uint8_t**)(b + 0x80) : nullptr;
        fprintf(f, "person %08X, weapon %08X, parts %d; seen: weapon %08X, model %s%s\n", id, in && *(uint8_t**)(in + 8) ? *(uint32_t*)(*(uint8_t**)(in + 8) + 12) : 0, in ? ((uint8_t (__fastcall*)(void*))0x4bd820)(in) : -1,
            b && *(uint8_t**)(b + 0x7c) ? *(uint32_t*)(*(uint8_t**)(b + 0x7c) + 12) : 0, m && *(char**)(m + 4) ? *(char**)(m + 4) : "-", b && *(void**)(b + 0x84) ? "" : " (not there)"); };
    Slots(); RemoteShot("parts0"); RemoteConsole("save rebgone 1"); Sleep(2000); RemoteConsole("load rebgone"); Sleep(1500); RemoteInWorld(); Sleep(2500); Slots();
    RemoteConsole("player.setangle x 0"); RemoteConsole("player.setangle z 0"); Do("moveto player 0 120 0", 100); Do("setangle z 90", 500); { extern bool g_dbgOldFixes; RemoteShot(g_dbgOldFixes ? "partsold" : "partsnew"); }
}
