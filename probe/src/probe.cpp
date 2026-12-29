// Throwaway: do boards with braces, as one loose piece each, stand on their own and stay where they are put?
#include "../../src/game/game.h"
#include <cmath>
#include <vector>
#include <windows.h>
static const MLApi* ml; static const char* MOD = "concrete_probe";
struct Try { game::Half h; double at[3]; float yaw; };
static std::vector<Try> put; static unsigned ticks = 0; static uintptr_t was = 0;
static void Tick(uintptr_t s) {
    std::string f, sv, t; if (s != was) { was = s; ticks = 0; put.clear(); }
    if (++ticks % 30 || !game::SiteFiles(s, &f, &sv, &t)) return;
    if (ticks == 300) {
        double me[3]; ml->PlayerPos(s, me); float a, b, c; if (!game::Look(s, &a, &b, &c)) { ticks = 270; return; }
        const float way = -b - 3.14159f; const double fx = std::sin(way), fz = std::cos(way);
        const float tall[4] = { .15f, .30f, .60f, .15f }, lng[4] = { 2.4f, 2.4f, 1.2f, .6f };
        for (int i = 0; i < 4; i++) {
            const float D = .15f + tall[i] * .5f, T = .04f; Try k{ { (T + D) / 2, tall[i] / 2, lng[i] / 2 }, {}, way + (i % 2 ? 1.5708f : -1.5708f) };
            const double on = 2.5 + i * 2.5; k.at[0] = me[0] + fx * on; k.at[2] = me[2] + fz * on; float g = -1e9f; const double fx = std::sin(k.yaw), fz = std::cos(k.yaw);
            for (int e = -2; e <= 2; e++) for (int w = -1; w <= 1; w++) g = std::fmax(g, game::Ground(s, k.at[0] + fx * e * k.h.z / 2 + fz * w * k.h.x, k.at[2] + fz * e * k.h.z / 2 - fx * w * k.h.x));
            k.at[1] = g + k.h.y + .08; const float in = -1 + 2 * T / (T + D); const float cross[4][2] = { { -1, -1 }, { 1, -1 }, { -1, 1 }, { in, 1 } };
            const bool ok = game::AddBar(s, k.h, cross, 25 + 60 * tall[i] * lng[i], k.at, k.yaw); ml->Log(MOD, "board %d: %.2f high, %.1f long, made %d", i, tall[i], lng[i], ok); put.push_back(k);
        }
    }
    if (ticks > 300 && ticks % 60 == 0 && ticks < 40000) for (size_t n = 0; n < put.size(); n++) for (size_t i = 0; i < game::Rocks(s); i++) if (Pose p; game::IsPiece(s, i, put[n].h) && game::RockAt(s, i, &p)) {
        static float last[4]; const float now = (float)(p.at[0] + p.at[1] * 3 + p.at[2] + p.y[1]); if (std::fabs(now - last[n]) < .002f) continue; last[n] = now;
        ml->Log(MOD, "t %.0f board %zu: moved %.3f, up %.3f, lean %.1f deg, turned %.1f deg", ticks / 60., n, std::hypot(p.at[0] - put[n].at[0], p.at[2] - put[n].at[2]), p.at[1] - put[n].at[1], std::acos(std::fmin(1.f, p.y[1])) * 57.3, std::remainder(std::atan2(p.z[0], p.z[2]) - put[n].yaw, 6.2832f) * 57.3);
    }
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE; DisableThreadLibraryCalls(h); ml = MLBind(); if (!ml || ml->version < 5) return TRUE;
    if (game::Init(ml, MOD, nullptr) && ml->Subscribe(MOD, ML_TICK, (void*)&Tick)) ml->Log(MOD, "ready"); return TRUE;
}
