// Is there a newer release of this mod on GitHub? Asked once, a few seconds after the start, in a thread of its own; without a
// connection nothing happens and nothing is said. If there is one, the main menu asks what to do (once a start): "Yes" gets the
// release's ZIP, looks it over, puts it in place and starts the game again; "No" is asked again next time; "Never Show Again" turns
// the setting off (Settings, Extras, Update Check turns it on again). Nothing is downloaded before "Yes" was said.
// What is put in place: d3d9.dll and the files of FalloutNVReborn, nothing else, and never the player's settings or his saves.
#include "common.h"
#include "at.h"
#include <winhttp.h>
#include <wincrypt.h>
#include <zlib-ng.h>
#include <algorithm>
#include <map>
#include <string.h>
#define NVR_REPO L"KowabungaOfficial/Fallout-New-Vegas-Ultimate-Edition-Reborn"
void MenuNote(const char* text, int ms);
namespace {
enum { IDLE, ASKING, FOUND, NOTHING, WANTED, LOADING, READY, FAILED };
volatile LONG s_state = IDLE; volatile LONG s_percent = -1; bool s_asked = false;
std::string s_tag, s_zip, s_sha; size_t s_size = 0; std::string s_why; std::wstring s_repo = NVR_REPO; std::string s_mine = NVR_VERSION;

struct Net {                                                              // winhttp.dll, only loaded when it is needed
    HMODULE m = LoadLibraryW(L"winhttp.dll");
#define WH(n) decltype(&::WinHttp##n) n = m ? (decltype(&::WinHttp##n))(void*)GetProcAddress(m, "WinHttp" #n) : nullptr
    WH(Open); WH(Connect); WH(OpenRequest); WH(SendRequest); WH(ReceiveResponse); WH(QueryHeaders); WH(ReadData); WH(CloseHandle); WH(CrackUrl); WH(SetTimeouts);
#undef WH
    bool ok() const { return m && Open && Connect && OpenRequest && SendRequest && ReceiveResponse && QueryHeaders && ReadData && CloseHandle && CrackUrl && SetTimeouts; }
};
// An https address into memory: at most so many bytes. (Redirects are followed by Windows, from https to https only.)
bool Fetch(const std::wstring& url, std::vector<uint8_t>& out, size_t most, volatile LONG* percent) {
    static Net w; out.clear(); if (!w.ok()) { s_why = "winhttp.dll is not there"; return false; }
    URL_COMPONENTS u = {}; u.dwStructSize = sizeof u; wchar_t host[256] = L"", path[2048] = L""; u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 2048;
    if (!w.CrackUrl(url.c_str(), 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) { s_why = "not an https address"; return false; }
    bool ok = false; HINTERNET s = w.Open(L"FalloutNewVegasUltimateEditionReborn/" NVR_VERSION_W, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) s = w.Open(L"FalloutNewVegasUltimateEditionReborn/" NVR_VERSION_W, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (s) w.SetTimeouts(s, 8000, 8000, 15000, 30000);
    HINTERNET c = s ? w.Connect(s, host, u.nPort, 0) : nullptr, r = c ? w.OpenRequest(c, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (r && w.SendRequest(r, L"Accept: application/vnd.github+json, application/octet-stream\r\n", (DWORD)-1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && w.ReceiveResponse(r, nullptr)) {
        DWORD code = 0, n = sizeof code; w.QueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &n, WINHTTP_NO_HEADER_INDEX);
        DWORD total = 0; n = sizeof total; if (!w.QueryHeaders(r, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &total, &n, WINHTTP_NO_HEADER_INDEX)) total = 0;
        if (code != 200) { char b[40]; snprintf(b, sizeof b, "answer %lu", code); s_why = b; }
        else for (std::vector<uint8_t> b(65536);;) {
            DWORD got = 0; if (!w.ReadData(r, b.data(), (DWORD)b.size(), &got)) { s_why = "the connection was lost"; break; }
            if (!got) { ok = !total || out.size() == total; if (!ok) s_why = "it did not come whole"; break; }
            if (out.size() + got > most) { s_why = "too big"; break; }
            out.insert(out.end(), b.begin(), b.begin() + got); if (percent && total) *percent = (LONG)(out.size() * 100ull / total);
        }
    } else { char b[40]; snprintf(b, sizeof b, "no connection (%lu)", GetLastError()); s_why = b; }
    for (HINTERNET h : {r, c, s}) if (h) w.CloseHandle(h);
    return ok;
}
// ---------------------------------------------------------------- what GitHub answers: just enough JSON for it
struct Json {
    const char *p, *e;
    void space() { while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) ++p; }
    bool is(char c) { space(); if (p < e && *p == c) { ++p; return true; } return false; }
    std::string text() {
        std::string o; if (!is('"')) return o;
        while (p < e && *p != '"') { if (*p == '\\' && p + 1 < e) { ++p; if (*p == 'u') { p += std::min<ptrdiff_t>(5, e - p); o += '?'; continue; } o += *p == 'n' ? '\n' : *p == 't' ? '\t' : *p; } else o += *p; ++p; }
        if (p < e) ++p; return o; }
    void skip(int deep = 0) {
        space(); if (p >= e || deep > 64) { p = e; return; }
        if (*p == '"') { text(); return; }
        if (*p == '{' || *p == '[') { const char close = *p++ == '{' ? '}' : ']'; while (p < e && !is(close)) { skip(deep + 1); if (!is(':')) is(','); } return; }
        while (p < e && *p != ',' && *p != '}' && *p != ']' && *p != ':') ++p; }
    std::string plain() { space(); if (p < e && *p == '"') return text(); const char* a = p; skip(); return std::string(a, p); }
    template <class T> void members(T each) { if (!is('{')) { skip(); return; } while (p < e && !is('}')) { const std::string k = text(); if (!is(':')) { p = e; return; } const char* a = p; each(k); if (p == a) { p = e; return; } is(','); } }
};
bool ReadRelease(const std::vector<uint8_t>& d) {
    Json j = {(const char*)d.data(), (const char*)d.data() + d.size()}; std::string tag; bool draft = false, early = false;
    j.members([&](const std::string& k) {
        if (k == "tag_name") tag = j.plain(); else if (k == "draft") draft = j.plain() == "true"; else if (k == "prerelease") early = j.plain() == "true";
        else if (k == "assets" && j.is('[')) { while (j.p < j.e && !j.is(']')) { std::string name, url, sha; size_t size = 0; const char* a = j.p;
            j.members([&](const std::string& m) { if (m == "name") name = j.plain(); else if (m == "browser_download_url") url = j.plain(); else if (m == "size") size = strtoul(j.plain().c_str(), nullptr, 10); else if (m == "digest") sha = j.plain(); else j.skip(); });
            if (name.size() > 4 && !_stricmp(name.c_str() + name.size() - 4, ".zip") && s_zip.empty()) { s_zip = url; s_size = size; s_sha = sha; }
            if (j.p == a) { j.p = j.e; break; } j.is(','); } }
        else j.skip(); });
    if (draft || early || tag.empty()) return false;
    s_tag = tag; while (!s_tag.empty() && !isdigit((uint8_t)s_tag[0])) s_tag.erase(0, 1); return !s_tag.empty();
}
// 1.2 < 1.10? The parts are numbers: 1.10 is the newer one. (This mod counts 1.09, 1.10: the same either way.)
int Compare(const std::string& a, const std::string& b) {
    const char *p = a.c_str(), *q = b.c_str();
    for (int i = 0; i < 4; ++i) { const long x = strtol(p, (char**)&p, 10), y = strtol(q, (char**)&q, 10); if (x != y) return x < y ? -1 : 1; if (*p == '.') ++p; if (*q == '.') ++q; }
    return 0;
}
std::string Sha256(const std::vector<uint8_t>& d) {
    std::string o; HCRYPTPROV h = 0; HCRYPTHASH s = 0; uint8_t b[32]; DWORD n = 32;
    if (CryptAcquireContextW(&h, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) { if (CryptCreateHash(h, CALG_SHA_256, 0, 0, &s)) { if (CryptHashData(s, d.data(), (DWORD)d.size(), 0) && CryptGetHashParam(s, HP_HASHVAL, b, &n, 0)) for (uint8_t v : b) { char t[3]; snprintf(t, 3, "%02x", v); o += t; } CryptDestroyHash(s); } CryptReleaseContext(h, 0); }
    return o;
}
// ---------------------------------------------------------------- the ZIP
uint32_t U32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; } uint16_t U16(const uint8_t* p) { uint16_t v; memcpy(&v, p, 2); return v; }
// Which of its files belong where: the path from the game's folder on, or nothing. A folder around everything is taken off.
std::string Belongs(std::string n) {
    for (char& c : n) if (c == '\\') c = '/'; if (n.empty() || n.back() == '/' || n.find("..") != std::string::npos || n.find(':') != std::string::npos || n[0] == '/') return "";
    for (char c : n) if ((uint8_t)c < 32 || c == '"' || c == '*' || c == '?' || c == '<' || c == '>' || c == '|') return "";
    std::string l = n; for (char& c : l) c = (char)tolower((uint8_t)c); size_t k = l.find("falloutnvreborn/"); const size_t d = l.rfind('/');
    if (k != std::string::npos && (k == 0 || l[k - 1] == '/')) { l = l.substr(k + 16); n = n.substr(k + 16); if (l.size() > 4 && !l.compare(l.size() - 4, 4, ".ini")) return ""; return l.empty() ? "" : "FalloutNVReborn/" + n; }
    return (d == std::string::npos ? l : l.substr(d + 1)) == "d3d9.dll" ? "d3d9.dll" : "";
}
bool Unzip(const std::vector<uint8_t>& z, std::map<std::string, std::vector<uint8_t>>& out) {
    if (z.size() < 22) { s_why = "not a ZIP"; return false; }
    size_t e = z.size() - 22; while (e && U32(&z[e]) != 0x06054b50 && z.size() - e < 65600) --e; if (U32(&z[e]) != 0x06054b50) { s_why = "not a ZIP"; return false; }
    const int n = U16(&z[e + 10]); size_t c = U32(&z[e + 16]); size_t all = 0;
    for (int i = 0; i < n; ++i) {
        if (c + 46 > z.size() || U32(&z[c]) != 0x02014b50) { s_why = "a damaged ZIP"; return false; }
        const int how = U16(&z[c + 10]); const uint32_t crc = U32(&z[c + 16]), packed = U32(&z[c + 20]), size = U32(&z[c + 24]), nl = U16(&z[c + 28]), xl = U16(&z[c + 30]), cl = U16(&z[c + 32]), at = U32(&z[c + 42]);
        if (c + 46 + nl > z.size()) { s_why = "a damaged ZIP"; return false; }
        const std::string to = Belongs(std::string((const char*)&z[c + 46], nl)); c += 46 + nl + xl + cl; if (to.empty()) continue;
        if (at + 30ull > z.size() || U32(&z[at]) != 0x04034b50) { s_why = "a damaged ZIP"; return false; }
        const size_t d = at + 30ull + U16(&z[at + 26]) + U16(&z[at + 28]); all += size; if (d + packed > z.size() || size > 64u << 20 || all > 256u << 20) { s_why = "a damaged ZIP"; return false; }
        std::vector<uint8_t>& o = out[to]; o.resize(size);
        if (how == 0 && packed == size) { if (size) memcpy(o.data(), &z[d], size); }
        else if (how == 8) { zng_stream s = {}; s.next_in = &z[d]; s.avail_in = packed; s.next_out = size ? o.data() : (uint8_t*)&s; s.avail_out = size; const bool ok = zng_inflateInit2(&s, -15) == Z_OK && zng_inflate(&s, Z_FINISH) == Z_STREAM_END && s.total_out == size; zng_inflateEnd(&s); if (!ok) { s_why = "a damaged ZIP"; return false; } }
        else { s_why = "a ZIP of an unknown kind"; return false; }
        if ((uint32_t)zng_crc32(0, o.data(), size) != crc) { s_why = "a damaged ZIP"; return false; }
    }
    // It has to be this mod: its library, for 32 bits, and its folder.
    auto it = out.find("d3d9.dll"); static const char kName[] = NVR_NAME;
    if (it == out.end() || out.size() < 3) { s_why = "this is not a release of the mod"; return false; }
    const std::vector<uint8_t>& l = it->second; const uint32_t pe = l.size() > 0x40 ? U32(&l[0x3c]) : 0;
    if (!pe || pe + 6 > l.size() || U32(&l[pe]) != 0x4550 || U16(&l[pe + 4]) != 0x14c || std::search(l.begin(), l.end(), kName, kName + sizeof kName - 1) == l.end()) { s_why = "this is not a release of the mod"; return false; }
    return true;
}
bool Write(const std::wstring& p, const std::vector<uint8_t>& d) {
    FILE* f = _wfopen(p.c_str(), L"wb"); if (!f) return false; const bool ok = fwrite(d.data(), 1, d.size(), f) == d.size() && !fflush(f); return !fclose(f) && ok;
}
// Everything is written next to its place first; only when all of it is there, it changes places. What Windows still uses (the
// library that runs now) can be renamed, not written over: the old ones get the name's end .old and go with the next start. If one
// of them does not move, those before it go back.
bool Install(const std::map<std::string, std::vector<uint8_t>>& files) {
    std::vector<std::wstring> to; bool ok = true;
    for (auto& f : files) {
        std::wstring p = g_gameDir + std::wstring(f.first.begin(), f.first.end()); for (wchar_t& c : p) if (c == L'/') c = L'\\';
        for (size_t k = g_gameDir.size(); (k = p.find(L'\\', k)) != std::wstring::npos; ++k) CreateDirectoryW(p.substr(0, k).c_str(), nullptr);
        if (!Write(p + L".new", f.second)) { ok = false; s_why = "no room, or no right to write into the game's folder"; } to.push_back(p); if (!ok) break;
    }
    size_t done = 0;
    for (; ok && done < to.size(); ++done) {
        const std::wstring& p = to[done]; DeleteFileW((p + L".old").c_str()); const bool was = GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
        if (was && !MoveFileExW(p.c_str(), (p + L".old").c_str(), MOVEFILE_REPLACE_EXISTING)) { ok = false; s_why = "a file could not be changed"; break; }
        if (!MoveFileExW((p + L".new").c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING)) { if (was) MoveFileW((p + L".old").c_str(), p.c_str()); ok = false; s_why = "a file could not be changed"; break; }
    }
    if (!ok) { for (size_t i = done; i-- > 0;) { DeleteFileW(to[i].c_str()); MoveFileW((to[i] + L".old").c_str(), to[i].c_str()); } for (auto& p : to) DeleteFileW((p + L".new").c_str()); return false; }
    std::string list; for (auto& p : to) if (GetFileAttributesW((p + L".old").c_str()) != INVALID_FILE_ATTRIBUTES && !DeleteFileW((p + L".old").c_str())) for (wchar_t c : p + L".old\n") list += (char)c;
    if (FILE* f = _wfopen((g_modDir + L"old.txt").c_str(), L"wb")) { fwrite(list.data(), 1, list.size(), f); fclose(f); }
    return true;
}
bool InstallZip(const std::vector<uint8_t>& z) { std::map<std::string, std::vector<uint8_t>> files; if (!Unzip(z, files) || !Install(files)) return false; Log("Update: %d files put in place", (int)files.size()); return true; }
DWORD WINAPI Look(LPVOID wait) {
    Sleep((DWORD)(uintptr_t)wait); std::vector<uint8_t> d;
    if (!Fetch(L"https://api.github.com/repos/" + s_repo + L"/releases/latest", d, 4u << 20, nullptr)) { Log("Update check: %s", s_why.c_str()); s_state = NOTHING; return 0; }
    if (!ReadRelease(d)) { Log("Update check: no release"); s_state = NOTHING; return 0; }
    const bool newer = Compare(s_mine, s_tag) < 0; Log("Update check: the newest release is %s, this is %s%s", s_tag.c_str(), s_mine.c_str(), newer && s_zip.empty() ? " (it has no ZIP)" : "");
    s_state = newer && !s_zip.empty() ? FOUND : NOTHING; return 0;
}
DWORD WINAPI Get(LPVOID) {
    std::vector<uint8_t> z; bool ok = Fetch(std::wstring(s_zip.begin(), s_zip.end()), z, 128u << 20, &s_percent);
    if (ok && s_size && z.size() != s_size) { ok = false; s_why = "it did not come whole"; }
    if (ok && !s_sha.compare(0, 7, "sha256:") && s_sha.substr(7) != Sha256(z)) { ok = false; s_why = "it is not what was published"; }
    if (ok) ok = InstallZip(z);
    if (!ok) Log("Update: %s", s_why.c_str());
    s_state = ok ? READY : FAILED; return 0;
}
void __cdecl Answer() {
    const char a = ((char (__cdecl*)())0x703fa0)(); Log("Update question: answer %d", a);
    if (a == 0) { s_state = WANTED; return; }
    s_state = NOTHING; if (a == 2) { g_cfg.updateCheck = 0; SettingsSave(); }
}
void __cdecl Nothing() { ((char (__cdecl*)())0x703fa0)(); }
}
bool UpdateMenuFree();                                                    // nativemenu.cpp: the main menu is there and nothing is open over it
void UpdateStart() {
    // what the last update could not delete, because it was still in use
    if (FILE* f = _wfopen((g_modDir + L"old.txt").c_str(), L"rb")) {
        char b[4096]; const size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f); bool all = true;
        for (char* p = strtok(b, "\n"); p; p = strtok(nullptr, "\n")) { std::wstring w; for (char* c = p; *c; ++c) w += (wchar_t)(uint8_t)*c; if (w.size() > 4 && !w.compare(w.size() - 4, 4, L".old") && !w.compare(0, g_gameDir.size(), g_gameDir)) if (!DeleteFileW(w.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) all = false; }
        if (all) DeleteFileW((g_modDir + L"old.txt").c_str());
    }
    if (!g_cfg.updateCheck) return;
    if (HANDLE h = CreateThread(nullptr, 0, &Look, (LPVOID)4000, 0, nullptr)) { s_state = ASKING; CloseHandle(h); }
}
// Each turn of the game's loop, on its thread
void UpdateFrame() {
    const LONG s = s_state; if (s <= ASKING || s == NOTHING) return;
    if (s == FOUND) {
        if (s_asked || !g_cfg.updateCheck || !UpdateMenuFree()) return; s_asked = true;
        static char t[300]; snprintf(t, sizeof t, "Update Available (%s -> %s)\n\nWould you like to download and install the latest update?", s_mine.c_str(), s_tag.c_str());
        ((uint32_t (__cdecl*)(const char*, void*, void*, void*, int, int, float, float, const char*, const char*, const char*, int))0x703e80)(t, nullptr, nullptr, (void*)&Answer, 0, 0x17, 0.f, 0.f, "Yes", "No", "Never Show Again", 0);
        return;
    }
    if (s == WANTED) { s_state = LOADING; s_percent = 0; if (HANDLE h = CreateThread(nullptr, 0, &Get, nullptr, 0, nullptr)) CloseHandle(h); else { s_why = "no thread"; s_state = FAILED; } return; }
    if (s == LOADING) { static LONG said = -1; const LONG p = s_percent; if (p != said) { said = p; char b[80]; snprintf(b, sizeof b, "Downloading version %s ... %ld%%", s_tag.c_str(), p); MenuNote(b, 60000); } return; }
    if (s == READY) {                                                     // (somebody may have gone on to play meanwhile: he is left alone)
        s_state = NOTHING; if (UpdateMenuFree()) { Log("Update: version %s is in place, the game starts again", s_tag.c_str()); RestartGame(); return; }
        Log("Update: version %s is in place", s_tag.c_str()); static char t[120]; snprintf(t, sizeof t, "Version %s is in place. It runs from the next start on.", s_tag.c_str()); MenuNote(t, 8000); return;
    }
    if (s == FAILED) {
        s_state = NOTHING; MenuNote("", 1); static char t[300]; snprintf(t, sizeof t, "The update could not be installed: %s.\n\nNothing was changed.", s_why.c_str());
        ((uint32_t (__cdecl*)(const char*, void*, void*, void*, int, int, float, float, const char*, int))0x703e80)(t, nullptr, nullptr, (void*)&Nothing, 0, 0x17, 0.f, 0.f, "OK", 0);
    }
}
// For tests: update check <repository> [this version]; update zip <file in the mod's folder>
void UpdateTest(FILE* f, const std::string& what, const std::string& a, const std::string& b) {
    if (what == "check") { s_repo.assign(a.begin(), a.end()); if (!b.empty()) s_mine = b; s_asked = false; s_zip.clear(); g_cfg.updateCheck = 1; s_state = ASKING; Look(nullptr); fprintf(f, "state %ld, newest %s, %s, %u bytes, %s\n", s_state, s_tag.c_str(), s_zip.c_str(), (unsigned)s_size, s_sha.c_str()); }
    else if (what == "dry") { s_repo.assign(a.begin(), a.end()); s_mine = "1.00"; s_asked = false; s_zip.clear(); g_cfg.updateCheck = 1; LONG got = IDLE; { s_state = ASKING; Look(nullptr); got = s_state; } s_state = ASKING; s_zip = "https://nowhere.invalid/none.zip"; s_state = got; fprintf(f, "asked, with nothing to load behind it\n"); }      // (the question alone: Yes finds nothing)
    else if (what == "zip") {
        std::vector<uint8_t> z; if (FILE* q = _wfopen((g_modDir + std::wstring(a.begin(), a.end())).c_str(), L"rb")) { fseek(q, 0, SEEK_END); z.resize(ftell(q)); fseek(q, 0, SEEK_SET); if (fread(z.data(), 1, z.size(), q) != z.size()) z.clear(); fclose(q); }
        std::map<std::string, std::vector<uint8_t>> files; s_why = ""; if (b == "look") { const bool ok = Unzip(z, files); fprintf(f, "%s %s\n", ok ? "good" : "refused:", s_why.c_str()); for (auto& x : files) fprintf(f, "  %s %u\n", x.first.c_str(), (unsigned)x.second.size()); }
        else { const bool ok = InstallZip(z); fprintf(f, "%s %s\n", ok ? "put in place" : "not:", s_why.c_str()); } }
    else fprintf(f, "state %ld, answer pending %d, update check %d\n", s_state, s_asked, g_cfg.updateCheck);
}
