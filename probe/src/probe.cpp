// Throwaway, for tests in the game only: makes machines where a text file says, carries a part of a bridge as a crane would, and writes down how things stand.
#include "../../src/game/game.h"
#include "../../src/game/machine.h"
#include "../../src/game/hold.h"
#include "../../src/game/chain.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <windows.h>
static const MLApi* ml; static const char* MOD = "concrete_probe";
static unsigned ticks = 0;
static uintptr_t hook = 0; static double at[3], to[3]; static bool have = false; static float turned[4];
static std::string watch;
static size_t Index(uintptr_t s, uintptr_t m) { for (size_t i = 0; i < machine::Count(s); i++) if (machine::Get(s, i) == m) return i; return (size_t)-1; }
static void Tell(uintptr_t s, const char* item) {
    for (int n = 0;; n++) {
        const uintptr_t m = machine::Find(s, item, n);
        if (!m) break;
        double w[3]; game::Where(m, w);
        machine::Part b{}; const bool thing = machine::Body(m, "thing", &b) || machine::Body(m, "chassis", &b);
        std::string j; char name[64];
        for (int k = 0; machine::NameOf(m, machine::JOINT, k, name, sizeof name); k++) { double v; if (machine::Joint(m, name, &v) && !strstr(name, "wheel") && !strstr(name, "susp")) { char t[96]; snprintf(t, sizeof t, " %s=%.2f", name, v); j += t; } }
        ml->Log(MOD, "%s #%d origin %.3f %.3f %.3f up %.3f yaw %.1f%s%s", item, n, b.at[0], b.at[1], b.at[2], b.up[1], std::atan2(b.forward[0], b.forward[2]) * 57.296, thing ? "" : " (no body)", j.c_str());
        machine::Part c; if (machine::Body(m, "arm_c", &c)) { const double tip[3] = { 0, 3.53, -6.1 }; double p[3]; machine::Place(c, tip, p); ml->Log(MOD, "   hose from %.2f %.2f %.2f, ground there %.2f", p[0], p[1], p[2], game::Ground(s, p[0], p[2])); }
    }
}
static void Do(uintptr_t s, const char* line) {
    char w[24] = "", a[64] = "", b[64] = ""; double x = 0, y = 0, z = 0, d = 0;
    if (sscanf_s(line, "%23s", w, 24u) != 1) return;
    ml->Log(MOD, "> %s", line);
    if (!strcmp(w, "make") && sscanf_s(line, "%*s %63s %lf %lf %lf %lf", a, 64u, &x, &y, &z, &d) == 5) {
        const double p[3] = { x, game::Ground(s, x, z) + y, z }; uintptr_t m = 0;
        ml->Log(MOD, "made %d", game::Make(s, a, p, d / 57.29578, &m));
    } else if (!strcmp(w, "tell")) { sscanf_s(line, "%*s %63s", a, 64u); Tell(s, a); }
    else if (!strcmp(w, "watch")) { sscanf_s(line, "%*s %63s", a, 64u); watch = a; }
    else if (!strcmp(w, "ground") && sscanf_s(line, "%*s %lf %lf", &x, &z) == 2) { for (int i = -8; i <= 8; i += 2) { char t[200]; int n = 0; for (int k = -8; k <= 8; k += 2) n += snprintf(t + n, sizeof t - n, "%6.2f ", game::Ground(s, x + k, z + i)); ml->Log(MOD, "%s", t); } }
    else if (!strcmp(w, "hook") && sscanf_s(line, "%*s %lf %lf %lf", &x, &y, &z) == 3) {      // a footing that hangs in the air by itself is the crane
        uintptr_t m = 0; const double p[3] = { x, y, z };
        if (game::Make(s, "conc_footing", p, 0, &m)) { hook = m; have = false; memcpy(at, p, sizeof at); memcpy(to, p, sizeof to); at[1] += .225; to[1] += .225; }
        ml->Log(MOD, "hook %d", hook != 0);
    } else if (!strcmp(w, "chain") && sscanf_s(line, "%*s %63s %lf %lf", a, 64u, &x, &y) == 3) {      // chain item nth length
        const uintptr_t m = machine::Find(s, a, (int)x);
        ml->Log(MOD, "chained %d", m && m != hook && game::ChainOn(s, Index(s, hook), 0, Index(s, m), 0, y));
    } else if (!strcmp(w, "to") && sscanf_s(line, "%*s %lf %lf %lf", &x, &y, &z) == 3) { to[0] = x; to[1] = y; to[2] = z; }
    else if (!strcmp(w, "sell") && sscanf_s(line, "%*s %63s %lf", a, 64u, &x) == 2) { const uintptr_t m = machine::Find(s, a, (int)x); if (m) ml->Log(MOD, "sold %d", game::SendBack(s, Index(s, m))); }
    (void)b;
}
static void Tick(uintptr_t s) {
    static uintptr_t was = 0;
    if (s != was) { was = s; ticks = 0; hook = 0; have = false; }
    if (hook && Index(s, hook) == (size_t)-1) hook = 0;
    if (hook) {
        const float kg = 2750, damp = .35f; game::Lying l;
        double from[3]; memcpy(from, at, sizeof from);
        if (machine::Part b; machine::Body(hook, "thing", &b)) { const double mid[3] = { 0, .225, 0 }; machine::Place(b, mid, from); }
        game::Stir(s, hook, from, kg, damp);
        if (game::Lies(s, hook, from, kg, damp, &l)) {
            if (!have) { have = true; memcpy(turned, l.turned, sizeof turned); ml->Log(MOD, "the hook hangs"); }
            for (int i = 0; i < 3; i++) { at[i] += std::fmax(-.5 / 60, std::fmin(.5 / 60, to[i] - at[i])); l.at[i] = at[i]; }
            memcpy(l.turned, turned, sizeof turned);
            game::Lay(s, hook, from, kg, damp, l);
        }
    }
    if (++ticks % 20 == 0) {
        char path[MAX_PATH]; GetTempPathA(MAX_PATH, path); strcat_s(path, "concrete_probe.txt");
        FILE* f = nullptr;
        if (!fopen_s(&f, path, "r") && f) { char line[256]; std::string all; while (fgets(line, sizeof line, f)) { all += line; } fclose(f); DeleteFileA(path); size_t p = 0; while (p < all.size()) { size_t e = all.find('\n', p); if (e == std::string::npos) e = all.size(); std::string l = all.substr(p, e - p); while (!l.empty() && l.back() == '\r') l.pop_back(); Do(s, l.c_str()); p = e + 1; } }
    }
    if (ticks % 60 == 0 && !watch.empty()) Tell(s, watch.c_str());
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h); ml = MLBind(); if (!ml || ml->version < 5) return TRUE;
    if (game::Init(ml, MOD, nullptr) && machine::Init(ml, MOD) && ml->Subscribe(MOD, ML_TICK, (void*)&Tick)) ml->Log(MOD, "ready");
    return TRUE;
}
