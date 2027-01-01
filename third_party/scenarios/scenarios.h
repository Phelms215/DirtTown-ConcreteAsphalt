// Scenarios SDK. This one header is all a code mod needs.
//
// A scenario is a contract with steps, written in a text file (docs/scenarios.md). Each step asks for things that are counted: cones on a road, trees in a
// strip, a house that has power. With this header your mod can
//   - count something that steps may ask for
//   - ask which step the player is at
//
// Scenarios is optional for your mod. Call ScenariosBind() from your first tick, not from DllMain, so it does not matter which mod loads first. It returns
// null when Scenarios is not installed, or is off because it does not know the game's version.
//
// Call everything here from the game's main thread. Texts you hand over are copied. Lengths are meters, places are x and z on the map.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SCENARIOS_API 1

// What a step asks for. Yours to read until you return. Later versions may add fields at its end: `size` says how long it is
typedef struct ScenarioAsk {
    int size;
    const char* metric;  // "mymod.cones"
    const char *contract, *step;
    int there;           // 1: it is about a place, `at` and `within`
    double at[2], within;
    const double* line;  // or about a strip along a line: x, height, z of each point. The height is not a number where the line has none. Null: no line
    int points;
    double from, to;     // meters along the line
    double beside;       // how far the middle of the strip is to the right of the line. Below 0: to the left
    double wide;         // of the strip. 0: the file does not say
    double at_least, at_most;      // what the step wants. One of the two is not a number
    const char* const* notes; int note_count;      // everything else in its table: key, text, key, text. note_count counts the pairs
} ScenarioAsk;

// The step the player is at on the map that is open
typedef struct ScenarioNow {
    char contract[48], name[96], step[48], title[96];
    int number, of;      // 1 is the first. More than `of`: all are done, and the job can be handed in
    double percent;      // of this step
} ScenarioNow;

typedef struct ScenariosApi {
    int version;
    // You count this. count is asked about once a second while a step needs it: answer with how much there is now, or below 0 while you cannot say yet.
    // It is asked for the place, or the strip, in the question. The same metric again replaces what you said before. Null: you do not count it any more
    int (*Counts)(const char* mod, const char* metric, double (*count)(uintptr_t site, const ScenarioAsk* ask));
    int (*Now)(ScenarioNow* out);                                 // 0: there is no scenario under way here
} ScenariosApi;

typedef const ScenariosApi* (*ScenariosGetFn)(int version);
#ifdef __cplusplus
}
#endif
#ifdef _WIN32
#include <windows.h>
static inline const ScenariosApi* ScenariosBind(void) {
    HMODULE h = GetModuleHandleA("dirttown_scenarios.dll");
    ScenariosGetFn get = h ? (ScenariosGetFn)(void*)GetProcAddress(h, "ScenariosGet") : 0;
    return get ? get(1) : 0;                                      // a newer Scenarios answers as well: look at `version` before you use what came later
}
#endif
