// An example of a mod that works with Concrete & Asphalt. One key stands a pole where the player is, and says when the concrete round it
// holds. Another pours fresh concrete. And it says what each new slab came to. Without Concrete & Asphalt the mod still loads, and says so.
#include "../concrete.h"
#include "modloader.h"
#include <cmath>
#include <cstdio>
#include <vector>

static const char* const MOD = "concrete_example";
static const MLApi* ml;
static const ConcreteApi* concrete;
static uint32_t pole = 0;
static int stood = CONCRETE_LOOSE;

static void Pole(uintptr_t site, const double me[3]) {
    if (ml->KeyPressed(MOD, "pole")) {
        if (pole) concrete->Gone(pole);
        pole = concrete->Stand(site, me[0], me[2], .15);
        stood = CONCRETE_LOOSE;
        ml->Toast(pole ? "A pole stands here. Pour concrete round it" : "No pole can stand here");
    }
    double deep = 0;
    const int stands = pole ? concrete->Holds(pole, &deep) : CONCRETE_LOOSE;
    if (stands == stood) return;
    stood = stands;
    char s[96];
    snprintf(s, sizeof s, stands == CONCRETE_HOLDS ? "The pole holds, %.0f cm deep" : stands == CONCRETE_SETTING ? "%.0f cm of concrete round the pole. Now it has to set" : "The pole is loose", deep * 100);
    ml->Toast(s);
}
static void Slabs(uintptr_t site) {
    static unsigned seen = 0;
    if (concrete->Changes() == seen) return;
    seen = concrete->Changes();
    std::vector<ConcreteSlab> all((size_t)concrete->Slabs(site, nullptr, 0));
    concrete->Slabs(site, all.data(), (int)all.size());
    for (const ConcreteSlab& s : all)
        ml->Log(MOD, "slab %u: %.1f m2, %.0f cm thick, %.0f %% smooth, %.0f %% with rebar%s", s.id, s.m2, s.thick * 100, s.smooth * 100, s.reinforced * 100, s.finished ? "" : ", not finished");
}
static void Tick(uintptr_t site) {
    static bool joined = false;
    static unsigned ticks = 0;
    if (!joined) {                                                 // from the first tick, so it does not matter which mod loads first
        joined = true;
        concrete = ConcreteBind();
        if (!concrete) ml->Log(MOD, "Concrete & Asphalt is not installed: nothing to do");
    }
    double me[3];
    if (!concrete || !ml->PlayerPos(site, me)) return;
    if (++ticks % 15) return;
    Pole(site, me);
    Slabs(site);
    if (ml->KeyHeld(MOD, "pour") && concrete->Pour(site, me[0], me[2] + 1.5, .02, 0) <= 0) ml->Toast("Nothing takes it here");
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH || (ml = MLBind()) == nullptr) return TRUE;
    DisableThreadLibraryCalls(h);
    ml->Subscribe(MOD, ML_TICK, (void*)&Tick);
    return TRUE;
}
