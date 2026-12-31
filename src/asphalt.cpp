#include "asphalt.h"
#include "company.h"
#include "trucks.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

using namespace host;
namespace asphalt {
constexpr unsigned STEP = 10, BATCH = 15;                          // ticks: we look at the beds that often, and load one that often
constexpr double LOADS = .6, FEEDS = 1.2;                          // m3 a second: out of the plant, from a bed into a hopper
constexpr double NOTHING = .02;                                    // m3
constexpr double REACH = 2.6;                                      // m between the end of a bed and the middle of a hopper. With the truck's wheels at the rollers it is 1.3
constexpr double TIPS = 12, LEVEL = 8;                             // degrees: above the first a bed is up, until it is below the second. The game's loads break loose at about 30
constexpr unsigned SETTLES = 900;                                  // ticks after a bed came down until what is in it lies still
constexpr double LIFT = .075;                                      // m: the game draws loose gravel with lumps that stand out of the ground
constexpr double SEEN = 130;                                       // m
constexpr double SHARE = .3, SAVES = .25;                          // of new mix that may be grindings, and what that takes off its price
constexpr size_t LOOKS = 1500;                                     // cells in one tick
static const char* const KEY = "load at the plant";
mix::Hot hot(land);

struct Bedded { uintptr_t m = 0; size_t bed = 0; };                // a machine with a bed one can haul with
struct Load_ {
    uintptr_t m = 0;
    mix::Haul h;
    double was = 0;                                                // loose material in its bed when we last looked
    unsigned pours = 0;                                            // it is being tipped until
    double out = 0;                                                // m3 that left the cells since the bed went up
    unsigned settles = 0;                                          // until then some of it may lie in the bed again
    bool sat = false, stiff = false, up = false, full = false;
};
static std::vector<Bedded> beds;
static std::vector<Load_> loads;
static std::vector<mix::Haul> saved;
static double grindings = 0, owed = 0;
static unsigned changes = 0;
static uintptr_t loading = 0;                                      // the truck that stands at the plant and is being filled, or emptied
static bool unloading = false;
static std::vector<mix::Piece> surface;
static unsigned drawn = ~0u, drawn_at = 0;
static double drawn_from[2] = {};
static int models[mix::Hot::LOOKS];
static std::string rival;                                          // the other mod that changes the game's asphalt
static bool warned = false;

unsigned Changes() { return changes + hot.changes; }
bool Any() { return hot.Cells() > 0 || hot.NewCells() > 0 || !loads.empty(); }
double Charged(double m3) {
    const double with = std::min(m3, grindings / SHARE);
    grindings = std::max(0., grindings - with * SHARE);
    return m3 - with * SAVES;
}

// ---- another mod for asphalt
static std::string Lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
static std::string Rival() {
    namespace fs = std::filesystem;
    std::error_code e;
    const fs::path mods = fs::path(std::u8string(folder.begin(), folder.end())).parent_path().parent_path();
    for (const auto& d : fs::directory_iterator(mods, e)) {
        const auto u = d.path().filename().u8string();
        const std::string name(u.begin(), u.end());
        if (name.empty() || name[0] == '_' || name[0] == '.') continue;      // switched off, or the loader's own
        const std::string low = Lower(name);
        if (low.size() > 4 && low.rfind(".zip") == low.size() - 4 && low.find("native") != std::string::npos && low.find("asphalt") != std::string::npos) return "Native Asphalt";
        std::ifstream f(d.path() / "mod.toml");                    // a folder without one is only what is left of a mod
        bool is = f && name == "paving_native", off = false;
        for (std::string line; f && std::getline(f, line) && line.find("[[") != 0;) {
            const std::string l = Lower(line);
            if (l.find("name") == 0 && l.find("native asphalt") != std::string::npos) is = true;
            if (l.find("enabled") == 0 && l.find("false") != std::string::npos) off = true;
        }
        if (is && !off) return "Native Asphalt";
    }
    return "";
}
static void Warn() {
    if (rival.empty() || warned || ticks < 400) return;
    warned = true;
    ml->Toast((rival + " is in as well. Both mods change the game's asphalt: take one of the two out").c_str());
}

// ---- machines with beds
static size_t IndexOf(uintptr_t m) { for (size_t i = 0, n = game::Machines(site); i < n; i++) if (game::Machine(site, i) == m) return i; return (size_t)-1; }
static bool RectOf(uintptr_t m, mix::Rect* r, double* low) { const size_t i = IndexOf(m); return i != (size_t)-1 && MachineRect(i, r, low); }
static bool BedRect(const Bedded& b, const mix::Bed& bed, mix::Rect* r, double* low) {      // the truck may bend in the middle: its bed counts
    mix::Rect own;
    if (!RectOf(b.m, r, low)) return false;
    if (mix::StandsAt(bed, &own)) *r = own;
    return true;
}
static void Find() {
    std::vector<Bedded> now;
    std::vector<double> area;
    for (size_t b = 0, n = game::Beds(site); b < n; b++) {
        const uintptr_t m = game::BedOwner(site, b);
        mix::Bed bed;
        if (!m || IndexOf(m) == (size_t)-1 || !game::ReadBed(site, b, &bed) || !mix::Hauls(bed)) continue;
        const double a = bed.nx * bed.dx * bed.nz * bed.dz;
        const auto o = std::find_if(now.begin(), now.end(), [&](const Bedded& k) { return k.m == m; });
        if (o == now.end()) { now.push_back({ m, b }); area.push_back(a); }
        else if (double& most = area[(size_t)(o - now.begin())]; a > most) { most = a; o->bed = b; }
    }
    beds = std::move(now);
}
static const Bedded* BedOf(uintptr_t m) {
    for (const Bedded& b : beds) if (b.m == m) return game::BedOwner(site, b.bed) == m ? &b : nullptr;
    return nullptr;
}
static Load_* LoadOf(uintptr_t m) { for (Load_& l : loads) if (l.m == m) return &l; return nullptr; }
static void Say(uintptr_t m, const std::string& what) {
    double at[3];
    if (game::Where(m, at) && std::hypot(at[0] - me[0], at[2] - me[2]) < 60) ml->Toast(what.c_str());
}
static std::string ItemOf(uintptr_t m) {                           // the game numbers them anew when it reads a save
    char name[128] = "";
    game::Name(m, name, sizeof name);
    std::string n = name;
    if (n.rfind("delivered_", 0) == 0) n = n.substr(10);
    const size_t cut = n.find_last_of('_');
    if (cut != std::string::npos && cut + 1 < n.size() && n.find_first_not_of("0123456789", cut + 1) == std::string::npos) n.resize(cut);
    return n;
}
static Load_& Begin(uintptr_t m, bool back, double loose) {
    if (Load_* l = LoadOf(m)) return *l;
    Load_ l;
    l.m = m; l.h.item = ItemOf(m); l.h.back = back; l.was = loose;
    loads.push_back(l);
    return loads.back();
}
static void Match() {                                              // what the save had in it
    for (const Bedded& b : beds) {
        if (LoadOf(b.m)) continue;
        double at[3], m3 = 0, age = 0;
        mix::Bed bed;
        if (!game::Where(b.m, at) || !game::ReadBed(site, b.bed, &bed)) continue;
        const std::string name = ItemOf(b.m);
        const double loose = mix::Volume(bed, land.loose);
        size_t best = saved.size();
        double near_to = 6;
        for (size_t i = 0; i < saved.size(); i++) if (saved[i].item == name && (loose > NOTHING || saved[i].held > 0))
            if (const double d = std::hypot(saved[i].at[0] - at[0], saved[i].at[1] - at[1], saved[i].at[2] - at[2]); d < near_to) { near_to = d; best = i; }
        bool back = false;
        if (best < saved.size()) {
            Load_& l = Begin(b.m, saved[best].back, loose);
            l.h = saved[best]; l.h.m3 = std::min(l.h.m3 - l.h.held, loose) + l.h.held;
            saved.erase(saved.begin() + (ptrdiff_t)best);
        } else if (loose > NOTHING && company::KeptMix(b.m, &m3, &age, &back) && m3 > NOTHING) {      // it came from another map with its load
            Load_& l = Begin(b.m, back, loose);
            l.h.m3 = std::min(m3, loose); l.h.age = std::max(0., age);
        }
    }
}

// ---- what is in them gets less when it is tipped, and older all the time
// When a bed is tipped, all of its load leaves the game's cells at once, long before it is out of the bed. At a hopper we take it out first, and it runs
// in as there is room, for as long as the bed is up. Elsewhere it falls as the game lets it fall, and what is still in the bed when that is down was never out.
static bool PutBack(Load_& l, const Bedded& b, mix::Bed& bed) {
    const double in = mix::Lade(bed, land.loose, l.h.held);
    if (!(in > 0) || !game::LayBed(site, b.bed, bed)) return false;
    l.h.held = l.h.held - in < 1e-3 ? 0 : l.h.held - in;
    l.was = mix::Volume(bed, land.loose);
    changes++;
    return true;
}
static void Pours(Load_& l, const Bedded& b) {
    mix::Rect r; double low;
    mix::Bed bed;
    if (!game::ReadBed(site, b.bed, &bed) || !BedRect(b, bed, &r, &low)) return;
    const bool up = l.up ? bed.tilt > LEVEL : bed.tilt > TIPS;
    l.up = up;
    if (up || l.pours > ticks) { mix::Rect round = r; round.half_w += 2.5; round.half_l += 3.5; hot.Watch(round); }
    const double loose = mix::Volume(bed, land.loose), lost = l.was - loose;
    if (lost > .001) {
        const double out = std::min(l.h.m3 - l.h.held, lost * std::min(1., (l.h.m3 - l.h.held) / std::max(l.was, 1e-6)));
        if (!up && l.pours <= ticks) { mix::Rect round = r; round.half_w += 2.5; round.half_l += 3.5; hot.Watch(round); }
        l.pours = ticks + 180;
        l.h.m3 -= out; l.out += out;
        if (!l.h.back) hot.Drop(out, l.h.age);
        changes++;
    } else if (lost < -.001 && l.out > 0) {                        // it lies in the bed again
        const double in = l.h.back ? std::min(-lost, l.out) : hot.Undrop(std::min(-lost, l.out));
        l.h.m3 += in; l.out -= in;
        changes++;
    }
    l.was = loose;
    if (up) { l.settles = ticks + SETTLES; hot.Wait(); }
    else if (l.settles <= ticks) l.out = 0;
    if (up && l.pours > ticks) l.pours = std::max(l.pours, ticks + 60);
    const int p = up ? trucks::HopperNear(r, l.h.held > 0 ? REACH + 1 : REACH) : -1;      // the paver pushes the truck along: it may be a little off for a moment
    if (p < 0) { if (l.h.held > 0) PutBack(l, b, bed); return; }
    if (l.h.back) return;                                          // it went cold while it waited
    if (const double in = l.h.m3 - l.h.held; in > NOTHING) {
        const double took = mix::Take(bed, land.loose, in);
        if (took > 0 && game::LayBed(site, b.bed, bed)) { l.h.held += took; l.was = mix::Volume(bed, land.loose); l.full = false; changes++; }
    }
    const double room = trucks::HopperRoom(p), runs = std::min({ FEEDS * STEP / 60, room, l.h.held });
    if (runs > 0) { trucks::Feed(p, runs, l.h.age); l.h.held -= runs; l.h.m3 -= runs; changes++; }
    if (l.h.held > NOTHING && room - runs < 1e-3 && !l.full && trucks::HopperHas(p) > mix::HOPPER - .01) { l.full = true; Say(l.m, Says("The hopper is full. %.1f m3 stay in the bed and run in while it paves", l.h.held)); }
}
static void Loads() {
    for (Load_& l : loads) {
        const Bedded* b = BedOf(l.m);
        if (!b) { if (ticks % 60 == 0) l.h.m3 = 0; continue; }
        game::Where(l.m, l.h.at);
        Pours(l, *b);
        if (l.h.back) continue;
        l.h.age += STEP / 60.;
        if (!l.stiff && l.h.age > lasts * mix::STIFFENS && l.h.age < lasts) { l.stiff = true; Say(l.m, "The asphalt in the bed is getting cold. It is good for " + In(lasts - l.h.age)); }
        if (l.h.age >= lasts && l.h.m3 > NOTHING) { l.h.back = true; changes++; Say(l.m, "The asphalt in the bed is cold. The batch plant takes it back"); }
    }
    for (const Load_& l : loads) if (l.h.m3 <= NOTHING && BedOf(l.m)) company::KeepMix(l.m, 0, 0, false);
    std::erase_if(loads, [](const Load_& l) { return l.h.m3 <= NOTHING && l.m != loading && (l.settles <= ticks || !BedOf(l.m)); });
    if (ticks % 120 < STEP) for (const Load_& l : loads) if (BedOf(l.m)) company::KeepMix(l.m, l.h.m3, l.h.age, l.h.back);
}

// ---- at the plant
static void Pay() { if (owed > 0) company::Charge(company::ASPHALT, owed); owed = 0; }
static void Stop() { Pay(); loading = 0; }
static std::string Heat(double age) { return Says("%.0f C", mix::Heat({ 1, age }, lasts)); }
static void Show(const char* title, const std::string& state, const char* what, const char* hint = nullptr) {
    static std::string held, key;                                  // the loader reads them after we are gone
    char k[32] = "";
    held = state;
    ml->KeyName(MOD, KEY, k, sizeof k);
    key = k;
    MLCard c{};
    c.title = title; c.state = held.c_str(); c.hint = hint;
    if (what) { c.keys = 1; c.key[0] = key.c_str(); c.what[0] = what; }
    ml->Card(&c);
}
static void Fill(uintptr_t m, const Bedded& b) {
    if (ticks % BATCH) return;
    mix::Bed bed;
    if (!game::ReadBed(site, b.bed, &bed)) { Stop(); return; }
    const double loose = mix::Volume(bed, land.loose), most = LOADS * BATCH / 60;
    if (unloading) {
        Load_* l = LoadOf(m);
        const double out = l ? mix::Take(bed, land.loose, std::min(most * 2, l->h.m3)) : 0;
        if (out > 0 && game::LayBed(site, b.bed, bed)) { l->h.m3 -= out; l->was = loose - out; grindings += out; changes++; }
        if (out > 0 && l->h.m3 > NOTHING) return;
        Say(m, company::Playing() ? Says("The plant has %.1f m3 of grindings. They make new asphalt cheaper", grindings) : "The plant took it");
        if (l) l->h.m3 = 0;
        Stop();
        return;
    }
    const double can = company::Affords(company::ASPHALT, owed + most) - owed;
    if (can < most - 1e-9) { Stop(); Say(m, "There is no money for more asphalt"); return; }
    const double in = mix::Lade(bed, land.loose, most);
    if (in > 1e-4 && game::LayBed(site, b.bed, bed)) {
        Load_& l = Begin(m, false, loose);
        l.h.age *= l.h.m3 / (l.h.m3 + in);
        l.h.m3 += in; l.was = loose + in; l.stiff = false;
        owed += Charged(in);
        changes++;
        if (owed > 1) Pay();
    }
    if (in > most - 1e-4) return;
    const Load_* l = LoadOf(m);
    Say(m, l ? Says("Full: %.1f m3 of hot asphalt, good for ", l->h.m3) + In(lasts - l->h.age) : "There is no room in the bed");
    Stop();
}
static void Plant() {
    const bool key = ml->KeyPressed(MOD, KEY) != 0;                // asked always, or one pressed long ago counts at the plant
    const uintptr_t m = machine::Driven(site);
    for (Load_& l : loads) {                                       // the driver does not see into the bed
        const bool sat = l.m == m;
        if (sat && !l.sat && l.h.m3 > NOTHING) Say(m, l.h.back ? Says("%.1f m3 for the batch plant in the bed", l.h.m3) : Says("%.1f m3 of hot asphalt in the bed, good for ", l.h.m3) + In(lasts - l.h.age));
        l.sat = sat;
    }
    if (loading && loading != m) Stop();
    const Bedded* b = m ? BedOf(m) : nullptr;
    double at[3];
    if (!b || land.loose < 0 || !game::Where(m, at)) { if (loading) Stop(); return; }
    const Load_* l = LoadOf(m);
    const bool still = std::fabs(machine::Speed(m)) < .5;
    const bool plant = trucks::PlantAt(at);
    if (!plant && loading) { Stop(); return; }
    bool behind = false;                                           // a paver stands near, but not near enough
    if (!loading && l && !l->h.back && l->h.m3 > NOTHING) {        // a paver at the plant: the hopper is what this is about
        mix::Rect r; double low;
        mix::Bed bed;
        const bool there = game::ReadBed(site, b->bed, &bed) && BedRect(*b, bed, &r, &low);
        const int p = there ? trucks::HopperNear(r, 8) : -1;
        behind = p >= 0 && trucks::HopperNear(r, REACH) < 0;
        if (p >= 0 && !(plant && behind)) {
            const bool full = trucks::HopperRoom(p) < 1e-3;
            Show("Hot asphalt", Says("%.1f m3 in the bed, %.1f m3 in the hopper, ", l->h.m3, trucks::HopperHas(p)) + Heat(l->h.age), nullptr, trucks::HopperNear(r, REACH) < 0 ? "Back up to the hopper of the paver, then raise the bed" : full ? "The hopper is full. The rest runs in while it paves" : l->up ? "It runs into the hopper" : "Raise the bed, and it goes into the hopper");
            return;
        }
    }
    if (!plant) {
        return;
    }
    if (loading) {
        if (key || !still) { Stop(); return; }
        Show(unloading ? "Unloading" : "Loading hot asphalt", Says("%.1f m3 in the bed", l ? l->h.m3 : 0.), "Stop");
        Fill(m, *b);
        return;
    }
    static struct { uintptr_t m = 0; unsigned when = 0; double other = 0, holds = 0; } seen;      // reading a bed is not free
    if (seen.m != m || ticks - seen.when > 30 || seen.when > ticks) {
        mix::Bed bed;
        seen = { m, ticks, 0, 0 };
        if (game::ReadBed(site, b->bed, &bed)) { seen.other = mix::Volume(bed) - (l ? l->h.m3 : 0); seen.holds = mix::Holds(bed); }
    }
    const bool back = l && l->h.back && l->h.m3 > NOTHING, other = !back && seen.other > .1, full = l && !back && l->h.m3 > seen.holds - .05;
    const std::string state = back ? Says("%.1f m3 for the plant in the bed", l->h.m3) : other ? "There is something else in the bed. Tip it out first" : l ? Says("%.1f of %.1f m3 in the bed", l->h.m3, seen.holds) : Says("The bed holds %.1f m3", seen.holds);
    Show("Batch plant", !still ? "Stop the truck here" : state, !still || other || full ? nullptr : back ? "Give it back" : "Load hot asphalt", behind ? "For the paver: back up to its hopper, then raise the bed" : grindings > .1 ? "There are grindings at the plant: new asphalt costs less" : nullptr);
    if (key && still && !other && !full) { loading = m; unloading = back; }
}

// ---- the roller
static bool IsRoller(uintptr_t m) {
    static std::string names;
    static unsigned read = ~0u;
    if (read != ticks / 300) {
        char s[256] = "";
        read = ticks / 300;
        names = ml->Setting(MOD, "rollers", s, sizeof s) && *s ? Lower(s) : "compactor, roller";
    }
    char name[128] = "";
    if (!game::Name(m, name, sizeof name)) return false;
    const std::string item = Lower(name);
    for (size_t from = 0; from < names.size();) {
        const size_t to = std::min(names.find(',', from), names.size());
        std::string n = names.substr(from, to - from);
        n.erase(std::remove(n.begin(), n.end(), ' '), n.end());
        if (!n.empty() && item.find(n) != std::string::npos) return true;
        from = to + 1;
    }
    return false;
}
static void Rollers() {
    if (!hot.Cells()) return;
    static std::vector<std::pair<uintptr_t, mix::Rect>> was;
    std::vector<std::pair<uintptr_t, mix::Rect>> now;
    for (size_t i = 0, n = game::Machines(site); i < n; i++) {
        const uintptr_t m = game::Machine(site, i);
        mix::Rect r; double low;
        if (!m || !IsRoller(m) || !MachineRect(i, &r, &low)) continue;
        now.push_back({ m, r });
        const double y = mix::High(land, land.Cell(r.x, r.z));
        const auto o = std::find_if(was.begin(), was.end(), [&](const auto& w) { return w.first == m; });
        if (o == was.end() || std::hypot(o->second.x - r.x, o->second.z - r.z) < .005 || !(std::fabs(y - low) < 1.5)) continue;      // it stands, or it is on a trailer
        hot.Roll(r);
    }
    was = std::move(now);
}

// ---- grindings
static const Bedded* Below(const double at[3]) {
    const Bedded* best = nullptr;
    double near_to = .7;
    for (const Bedded& b : beds) {
        mix::Rect r; double low;
        mix::Bed bed;
        if (!RectOf(b.m, &r, &low) || std::fabs(low - at[1]) > 6 || std::hypot(r.x - at[0], r.z - at[2]) > 25 || !game::ReadBed(site, b.bed, &bed) || !BedRect(b, bed, &r, &low)) continue;
        if (const double d = mix::Away(r, at[0], at[2]); d < near_to) { near_to = d; best = &b; }
    }
    return best;
}
bool Under(const double at[3]) { return Below(at) != nullptr; }
double Load(const double at[3], double m3) {
    const Bedded* b = Below(at);
    mix::Bed bed;
    if (!b || !game::ReadBed(site, b->bed, &bed)) return 0;
    const double loose = mix::Volume(bed, land.loose), in = mix::Lade(bed, land.loose, m3);
    if (in <= 0 || !game::LayBed(site, b->bed, bed)) return 0;
    Load_& l = Begin(b->m, true, loose);
    if (!l.h.back) { l.h.back = true; Say(b->m, "Grindings on hot asphalt: all of it goes back to the plant"); }
    l.h.m3 += in; l.was = loose + in;
    changes++;
    return in;
}

// ---- all of it
void Open(const mix::State& was) {
    beds.clear(); loads.clear(); saved = was.hauls; grindings = was.grindings; owed = 0; loading = 0; changes = 0;
    for (const char* n : { "gravel", "quartz_gravel", "moraine", "sand" }) if (land.loose < 0) land.loose = game::Material(site, n);
    if (land.asphalt < 0 || land.loose < 0) ml->Log(MOD, "this map has no asphalt or no gravel in its ground: nothing can be paved here");
    hot.now = 0; hot.lasts = lasts;
    hot.Take(was.asphalt);
    static const char* const NAMES[] = { "mix_hot.mesh", "road_black.mesh", "road_dark.mesh", "road_gray.mesh", "lump_black.mesh", "lump_dark.mesh" };
    for (int i = 0; i < mix::Hot::LOOKS; i++) models[i] = Model(NAMES[i]);
    surface.clear(); drawn = ~0u; drawn_at = 0;
    rival = Rival();
    if (!rival.empty()) ml->Log(MOD, "%s is in the mods folder as well. Both change the game's asphalt: take one of the two out", rival.c_str());
    warned = false;
    char s[16] = "";
    if (rival.empty() && !(ml->Setting(MOD, "our own color for asphalt", s, sizeof s) && s[0] == 'n')) {
        constexpr game::Colors GAME = { { .36f, .35f, .34f }, { .19f, .20f, .23f }, { .49f, .48f, .46f } }, OURS = { { .27f, .27f, .28f }, { .16f, .165f, .18f }, { .38f, .38f, .385f } };
        ml->Log(MOD, game::Tint(site, land.asphalt, GAME, OURS) ? "asphalt has our own gray on this map" : "the game's asphalt keeps its own color on this map");
    }
}
void Keep(mix::State* s) {
    s->asphalt = hot.Keep(); s->grindings = grindings;
    for (const Load_& l : loads) if (l.h.m3 > NOTHING) s->hauls.push_back(l.h);
    s->hauls.insert(s->hauls.end(), saved.begin(), saved.end());
}
static void Words() {
    static unsigned cold = 0, rolled = 0; static size_t cells = 0;
    if (hot.went_cold < cold) cold = 0;
    if (hot.rolled < rolled) rolled = 0;
    if (hot.went_cold > cold + 40) ml->Toast("Asphalt went cold before it was rolled. It is hard now, and rough");
    else if (cells && !hot.Cells() && hot.rolled > rolled + 40) ml->Toast("The asphalt is rolled");
    if (hot.went_cold > cold + 40 || !hot.Cells()) { cold = hot.went_cold; rolled = hot.rolled; }
    cells = hot.Cells();
}
void Tick() {
    hot.now += 1 / 60.;
    hot.lasts = lasts; hot.grays = grays;
    if (ticks % 30 == 3) Find();
    if (ticks % 30 == 4 && !(saved.empty() && ticks > 1200)) Match();
    if (ticks > 1200) saved.clear();
    if (ticks % STEP == 5) Loads();
    Plant();
    if (ticks % 6 == 1) Rollers();
    if (ticks % 60 == 2) { hot.Cool(1); Words(); }
    hot.Follow(LOOKS);
    Warn();
}
void Draw() {
    const unsigned shades = hot.LookChanges();
    const bool walked = std::hypot(drawn_from[0] - me[0], drawn_from[1] - me[2]) > 25;
    if (walked || (shades != drawn && (ticks - drawn_at >= 20 || drawn_at > ticks || drawn == ~0u))) {
        surface = hot.Surface(me[0], me[2], SEEN);
        drawn = shades; drawn_at = ticks; drawn_from[0] = me[0]; drawn_from[1] = me[2];
    }
    for (const Load_& l : loads) {                                 // what is in a bed: to the game it is gravel, and would be gray
        const Bedded* b = l.h.back || l.h.m3 - l.h.held <= NOTHING || std::hypot(l.h.at[0] - me[0], l.h.at[2] - me[2]) > SEEN ? nullptr : BedOf(l.m);
        mix::Bed bed;
        if (!b || !game::ReadBed(site, b->bed, &bed) || !bed.placed) continue;
        for (const mix::Piece& p : mix::Merge(bed.dx, mix::Top(bed), .03, 24)) {
            const double at[3] = { bed.from[0] + (p.from.x + p.w / 2.) * bed.dx, p.y + LIFT, bed.from[1] + (p.from.z + p.l / 2.) * bed.dz };
            Pose q = Upright(0, 0, 0, 0);
            double o[3];
            for (int i = 0; i < 3; i++) {
                o[i] = bed.at[i] + at[0] * bed.x[i] + at[1] * bed.y[i] + at[2] * bed.z[i];
                q.x[i] = (float)((bed.x[i] + bed.y[i] * p.dx) * p.w * bed.dx); q.y[i] = (float)bed.y[i]; q.z[i] = (float)((bed.z[i] + bed.y[i] * p.dz) * p.l * bed.dz);
            }
            q.at[0] = o[0]; q.at[1] = o[1]; q.at[2] = q.at[3] = o[2];
            game::Draw(site, models[mix::Hot::HOT], q);
        }
    }
    int many = 0;
    for (const mix::Piece& p : surface) {
        if (++many > 4000) break;
        const double x = (p.from.x + p.w / 2.) * land.cell, z = (p.from.z + p.l / 2.) * land.cell, w = p.w * land.cell, l = p.l * land.cell;
        Pose q = Upright(x, p.y + (p.look == mix::Hot::HOT ? LIFT + .06 * (std::fabs(p.dx) + std::fabs(p.dz)) : .008), z, 0);
        q.x[0] = (float)w; q.x[1] = (float)(w * p.dx);
        q.z[2] = (float)l; q.z[1] = (float)(l * p.dz);
        game::Draw(site, models[p.look], q);
    }
}
}
