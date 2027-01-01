// Concrete & Asphalt: forms of any shape out of boards one carries, concrete that runs level in them, is worked by hand and sets, and
// asphalt for the roads
#include "api.h"
#include "asphalt.h"
#include "clock.h"
#include "company.h"
#include "crossing.h"
#include "forms.h"
#include "jersey.h"
#include "lines.h"
#include "parts.h"
#include "pieces.h"
#include "road.h"
#include "trucks.h"
#include "wet.h"
#include "work.h"
#include "off.h"
#include "game/build.h"
#include <windows.h>

using namespace host;
constexpr unsigned SETTLED = 75;                                   // ticks after which everything on a map lies where it lies
static bool joined = false;

static mix::State Now() {
    mix::State s;
    s.boards = forms::All(); s.site = ground.Keep(); s.rigs = trucks::Keep();
    asphalt::Keep(&s);
    s.parts = parts::Keep(); s.pallets = pieces::Keep();
    lines::Keep(&s);
    return s;
}
static void OpenMap(uintptr_t s, const std::string& file, const std::string& save) {
    const mix::State was = Open(s, file.substr(file.find_last_of("/\\") + 1), save);
    api::Open();
    pieces::Open(was.pallets);
    forms::Open(was.boards);
    ground.Take(was.site);
    wet::Open();
    asphalt::Open(was);
    trucks::Open(was.rigs);
    parts::Open(was.parts);
    road::Open();
    crossing::Open();
    jersey::Open();
    lines::Open(was);
    work::Open();
}
static void CloseMap() {
    if (site) store.Put(Now());
    parts::Close();
    site = 0;
    store.Close();
}
static unsigned Loads() { return trucks::Changes() + asphalt::Changes() + parts::Changes() + pieces::Changes() + lines::Changes(); }
static void Files(uintptr_t s) {                                   // often while something is going on, now and then while concrete only gets older
    static unsigned wrote = 0, was_ground = 0, was_trucks = 0;
    static size_t was_boards = 0;
    if (ticks == SETTLED) { wrote = ticks; was_ground = ground.changes; was_trucks = Loads(); was_boards = forms::All().size(); }
    const bool changed = ground.changes != was_ground || Loads() != was_trucks || forms::All().size() != was_boards;
    const bool ages = !ground.All().empty() || trucks::Any() || asphalt::Any() || parts::Any();
    if ((changed && ticks - wrote >= 120) || (ages && ticks - wrote >= 1200)) {
        store.Put(Now());
        wrote = ticks; was_ground = ground.changes; was_trucks = Loads(); was_boards = forms::All().size();
    }
    std::string f, save, title;
    if (ticks % 15 == 0 && game::SiteFiles(s, &f, &save, &title) && store.Saved(save)) { lines::Fresh(); store.Mark(save, Now()); }
    if (ticks % 60 == 30) store.Again();
    if (const std::string note = store.Note(); !note.empty()) ml->Log(MOD, "%s", note.c_str());
    if (const std::string trouble = store.Trouble(); !trouble.empty()) {
        ml->Log(MOD, "%s", trouble.c_str());
        ml->Toast("Wet concrete, hot asphalt and what is in the trucks could not be saved");
    }
}
static Clock tick_clock{ "tick" }, draw_clock{ "draw" };
static void Tick(uintptr_t s) {
    static uintptr_t was = 0;
    static std::string file;
    static unsigned n = 0;
    if (!api::on) return;
    if (!joined) {
        joined = true;
        if (!Join()) { ml->Log(MOD, "off: it needs the mod Hand Tools"); ml->Toast("Concrete & Asphalt is off: it needs the mod Hand Tools"); api::on = false; return; }
        pieces::Join();
        wet::Join();
        api::Join();
    }
    if (ml->Session(nullptr)) {                                    // the players' maps would drift apart
        static bool said = false;
        if (!said) { ml->Log(MOD, "it does nothing in multiplayer"); ml->Toast("Concrete & Asphalt does nothing in multiplayer"); }
        said = true; site = 0; was = 0;
        store.Close();
        return;
    }
    if (std::string f, save, title; s != was || n++ % 30 == 0) {
        if (!game::SiteFiles(s, &f, &save, &title)) f.clear();
        if (s != was || f != file) {
            CloseMap();
            was = s; file = f;
            if (!f.empty()) OpenMap(s, f, save);
        }
    }
    if (!site) return;
    ticks++;
    tick_clock.Start();
    Look();
    parts::Early();
    if (ticks < SETTLED) return;
    if (ticks % 60 == 0) Settings();
    static constexpr struct { const char* of; void (*tick)(); } PARTS[] = {
        { "pieces", pieces::Tick }, { "forms", forms::Tick }, { "wet", wet::Tick }, { "parts", parts::Tick }, { "trucks", trucks::Tick }, { "asphalt", asphalt::Tick }, { "work", work::Tick }, { "road", road::Tick }, { "crossing", crossing::Tick }, { "jersey", jersey::Tick }, { "lines", lines::Tick } };
    tick_clock.Lap("look");
    for (const auto& part : PARTS) { part.tick(); tick_clock.Lap(part.of); }
    Files(s); tick_clock.Lap("files");
    tick_clock.Stop();
}
static void Draw(uintptr_t s) {
    if (!api::on || !site || s != site || ticks < SETTLED) return;
    draw_clock.Start();
    forms::Draw(game::Carried(site)); draw_clock.Lap("forms");
    wet::Draw(); draw_clock.Lap("wet");
    asphalt::Draw(); draw_clock.Lap("asphalt");
    trucks::Draw(); draw_clock.Lap("trucks");
    parts::Draw(); draw_clock.Lap("parts");
    work::Draw(); draw_clock.Lap("work");
    jersey::Draw(); draw_clock.Lap("jersey");
    lines::Draw(); draw_clock.Lap("lines");
    draw_clock.Stop();
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    const MLApi* api = MLBind();
    if (!api) return TRUE;
    if (api->version < 5) { api->Log(MOD, "off: it needs Dirt Town Mod Loader 4.0 or newer"); return TRUE; }
    wchar_t at[MAX_PATH] = L"";
    GetModuleFileNameW(h, at, MAX_PATH);
    if (wchar_t* cut = wcsrchr(at, L'\\')) cut[1] = 0;
    char u[MAX_PATH * 3] = "";
    WideCharToMultiByte(CP_UTF8, 0, at, -1, u, sizeof u, nullptr, nullptr);
    folder = u;
    for (char& c : folder) if (c == '\\') c = '/';
    ml = api;
    if (!game::Init(api, MOD, Draw)) { off::Say(api, MOD, "Concrete & Asphalt", FindBuild(api->game_id)); return TRUE; }
    if (!machine::Init(api, MOD)) { ml->Log(MOD, "off: the trucks cannot be reached in this version of the game"); off::Say(api, MOD, "Concrete & Asphalt", false); return TRUE; }
    if (!ml->Subscribe(MOD, ML_TICK, (void*)&Tick)) { ml->Log(MOD, "off: the loader does not call it"); return TRUE; }
    api::on = true;
    ml->Log(MOD, "ready");
    return TRUE;
}
