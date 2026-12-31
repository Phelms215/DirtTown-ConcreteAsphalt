#include "wet.h"
#include "company.h"
#include "trucks.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

using namespace host;
namespace wet {
constexpr double SEEN = 150;                                       // m
static int models[3] = { -1, -1, -1 }, hard[2] = { -1, -1 }, side = -1, tris[3] = { -1, -1, -1 }, hard_tri = -1;
struct Seen { std::vector<mix::Block> blocks; mix::Edge edge; };
static std::unordered_map<uint32_t, Seen> blocks;        // of each slab that has set
static unsigned known = ~0u; static size_t next = 0;
static std::vector<mix::Piece> surface;
static std::vector<mix::Tri> cut;                                  // of it, along boards that stand askew
static unsigned drawn = ~0u, drawn_at = 0;
static bool ours = false;                                          // we are the ones who spill
static size_t turn = 0;

// ---- where it lands
bool Over(double* x, double* z, double reach) {
    if (ground.FormAt(ground.CellAt(*x, *z))) return true;
    const mix::At lo = land.Cell(*x - reach, *z - reach), hi = land.Cell(*x + reach, *z + reach);
    double best = reach;
    mix::At to;
    for (int i = lo.x; i <= hi.x; i++) for (int k = lo.z; k <= hi.z; k++) {
        const double d = std::hypot(land.X({ i, k }) - *x, land.Z({ i, k }) - *z);
        if (d < best && ground.FormAt({ i, k })) { best = d; to = { i, k }; }
    }
    if (best >= reach) return false;
    *x = land.X(to); *z = land.Z(to);
    return true;
}
static double BarrowSets() {                                       // Hand Tools has a setting of its own for how long it takes in a wheelbarrow
    char s[64] = "";
    const double v = ml->Setting("dirttown_hand_tools", "minutes until concrete sets", s, sizeof s) ? strtod(s, nullptr) : 0;
    return v > 0 ? v * 60 : 600;
}
static const HandBarrow* Barrow(double x, double z) {
    static HandBarrow b[64];
    const int n = std::min(hands->Barrows(b, 64), 64);
    const HandBarrow* best = nullptr;
    double near_to = .8;
    for (int i = 0; i < n; i++) if (const double d = std::hypot(b[i].at[0] - x, b[i].at[2] - z); d < near_to) { near_to = d; best = &b[i]; }
    return best;
}
bool BarrowAt(double x, double z, bool* full) {
    HandBarrow b[64];
    const int n = std::min(hands->Barrows(b, 64), 64);
    bool any = false;
    *full = false;
    for (int i = 0; i < n; i++) {                                  // its place is the axle, the tray is behind that
        if (std::hypot(b[i].at[0] - std::sin(b[i].yaw) * .5 - x, b[i].at[2] - std::cos(b[i].yaw) * .5 - z) > .45) continue;
        any = true;
        *full |= b[i].load.m3 > hands->BarrowHolds() - 1e-4;
    }
    return any;
}
Poured Pour(double x, double z, double m3, double age) {
    Poured p;
    if (!(m3 > 0)) return p;
    if (age < ground.sets) {
        ours = true;
        p.took = hands->Spill(site, "wet_concrete", x, z, m3);
        ours = false;
        if (const HandBarrow* b = p.took > 0 ? Barrow(x, z) : nullptr) {      // it is as old there as it was here
            HandLoad l = b->load;
            if (!strcmp(l.material, "wet_concrete") && l.m3 > 0 && !l.set) {
                l.age += age / ground.sets * BarrowSets() * std::min(1., p.took / l.m3);
                hands->SetLoad(b->id, &l);
            }
        }
        if (bool full; p.took <= 0 && BarrowAt(x, z, &full) && full) { p.full = "The wheelbarrow is full"; return p; }
        if (p.took > 0 && p.took < m3 - 1e-9) { p.full = "The wheelbarrow is full"; return p; }
        if (p.took > 0) return p;
    }
    const mix::Form* f = ground.FormAt(ground.CellAt(x, z));
    const double room = f ? ground.Room(*f) : 0;
    p.took = ground.Pour(x, z, m3, age);
    if (f && room > 1e-3 && room <= m3) p.full = "The form is full";
    return p;
}
static double Take(uintptr_t s, const char* material, double x, double z, double m3) {
    if (ours || !site || s != site || !material) return 0;
    if (!strcmp(material, "gravel") || !strcmp(material, "quartz_gravel")) return trucks::Gravel(x, z, m3);
    if (strcmp(material, "wet_concrete")) return 0;
    double age = 0;
    if (const HandBarrow* b = Barrow(x, z); b && !strcmp(b->load.material, "wet_concrete")) age = std::min(b->load.age / BarrowSets(), .95) * ground.sets;
    Over(&x, &z, .6);
    return ground.Pour(x, z, m3, age);
}
static int Way(uintptr_t s, const HandSpot* spot) { return site && s == site && trucks::Under(spot->x, spot->z) ? HAND_OPEN : HAND_NO_SAY; }
void Join() {
    if (!hands->Takes(Take)) ml->Log(MOD, "Hand Tools does not pass on what is poured: wheelbarrows cannot be tipped into a form");
    hands->Way(Way);
}
void Open() {
    static const char* const NAMES[] = { "wet_rough.mesh", "wet_stiff.mesh", "wet_smooth.mesh" };
    static const char* const TRIS[] = { "tri_rough.mesh", "tri_stiff.mesh", "tri_smooth.mesh" };
    for (int i = 0; i < 3; i++) { models[i] = Model(NAMES[i]); tris[i] = Model(TRIS[i]); }
    hard_tri = Model("tri_hard.mesh");
    hard[0] = Model("hard_rough.mesh"); hard[1] = Model("hard_smooth.mesh"); side = Model("hard_side.mesh");
    blocks.clear(); known = ~0u; next = 0;
    surface.clear(); cut.clear();
    drawn = ~0u; drawn_at = 0;
}

// ---- time goes by
static void Steps() {
    if (foot) ground.Tread(me[0], me[2]);
    HandBarrow b[64];
    const int n = std::min(hands->Barrows(b, 64), 64);
    for (int i = 0; i < n; i++) if (b[i].held) ground.Tread(b[i].at[0], b[i].at[2]);
}
static void Tracks() {                                             // of what drives or slides through it
    static std::vector<std::pair<uintptr_t, mix::Rect>> was;
    std::vector<std::pair<uintptr_t, mix::Rect>> now;
    for (size_t i = 0; i < game::Machines(site); i++) {
        mix::Rect r; double low;
        const uintptr_t m = game::Machine(site, i);
        if (!m || !MachineRect(i, &r, &low)) continue;
        now.push_back({ m, r });
        const auto o = std::find_if(was.begin(), was.end(), [&](const auto& w) { return w.first == m; });
        if (o == was.end() || std::hypot(o->second.x - r.x, o->second.z - r.z) < .03) continue;
        r.half_w *= .9; r.half_l *= .75;                           // a chute or a bucket reaches out over it
        if (!ground.Under(r)) continue;
        const double reach = std::hypot(r.half_w, r.half_l);
        const mix::At lo = land.Cell(r.x - reach, r.z - reach), hi = land.Cell(r.x + reach, r.z + reach);
        for (int x = lo.x; x <= hi.x; x++) for (int z = lo.z; z <= hi.z; z++) {
            const double px = land.X({ x, z }), pz = land.Z({ x, z });
            const mix::Wet* w = mix::Covers(r, px, pz) ? ground.WetAt({ x, z }) : nullptr;
            if (w && std::fabs(w->ground + w->m - low) < 1.5) ground.Tread(px, pz);
        }
    }
    was = std::move(now);
}
static void Counts() {
    static unsigned counted = ~0u;
    static double m2 = 0, curb = 0;
    if (counted != ground.slab_changes) {
        counted = ground.slab_changes; m2 = curb = 0;
        for (const mix::Slab& s : ground.Slabs()) if (s.finished) m2 += s.M2(land.cell);
        for (const mix::Slab& s : ground.Slabs()) curb += mix::Curb(s, land.cell);
    }
    company::Slabs(m2);
    company::Curbs(curb);
    for (uint32_t id : ground.fresh) for (const mix::Slab& s : ground.Slabs()) if (s.id == id)
        ml->Toast(Says("The slab is hard: %.1f m2, %.0f cm thick", s.M2(land.cell), s.Thick(land.cell) * 100).c_str());
    ground.fresh.clear();
}
void Tick() {
    ground.now += 1 / 60.;
    ground.Settle();
    if (!ground.All().empty()) {
        Steps();
        if (ticks % 10 == 0) Tracks();
    }
    if (ticks % 600 == 7 && !ground.Forms().empty()) ground.Look();      // 7: not in the tick in which a truck's batch lands
    else if (ticks % 30 == 7) ground.Check(turn++);                // somebody may dig beside a form
    if (!ground.fresh.empty() || ticks % 300 == 0) Counts();
}

// ---- what one sees
static void Slabs() {
    const auto& all = ground.Slabs();
    if (known != ground.slab_changes) {
        known = ground.slab_changes;
        for (auto i = blocks.begin(); i != blocks.end();) i = std::none_of(all.begin(), all.end(), [&](const mix::Slab& s) { return s.id == i->first; }) ? blocks.erase(i) : std::next(i);
        for (const mix::Slab& s : all) if (!blocks.count(s.id)) blocks[s.id] = { mix::Blocks(land, s), mix::EdgeOf(land, s) };
    }
    if (!all.empty() && ticks % 10 == 0) {                         // somebody may break one up, or pour more on it: one after the other is looked at again
        const mix::Slab& s = all[next++ % all.size()];
        if (!s.cells.empty() && std::hypot(land.X(s.cells[0].at) - me[0], land.Z(s.cells[0].at) - me[2]) < SEEN) blocks[s.id] = { mix::Blocks(land, s), mix::EdgeOf(land, s) };
    }
    for (const auto& [id, list] : blocks) for (const mix::Block& b : list.blocks) {
        const double x = (b.from.x + b.w / 2.) * land.cell, z = (b.from.z + b.l / 2.) * land.cell, w = b.w * land.cell, l = b.l * land.cell;
        if (std::hypot(x - me[0], z - me[2]) > SEEN) continue;
        Pose q = Upright(x, b.top + .004, z, 0);
        q.x[0] = (float)w; q.z[2] = (float)l;
        game::Draw(site, hard[b.look], q);
        if (b.top - b.low < .05) continue;
        q.at[1] = b.top - .02; q.y[1] = (float)(b.top - b.low + .15);      // into the ground, which is not as level as its cells
        game::Draw(site, side, q);
    }
    for (const auto& [id, list] : blocks) {
        const mix::Edge& e = list.edge;
        for (mix::Tri t : e.tops) {
            if (std::hypot(t.p[0][0] - me[0], t.p[0][2] - me[2]) > SEEN) continue;
            for (auto& p : t.p) p[1] += .004;
            DrawTri(hard_tri, t);
        }
        if (e.top - e.low >= .03) for (const mix::Line& l : e.sides) {
            const double x = (l.x0 + l.x1) / 2, z = (l.z0 + l.z1) / 2, yaw = std::atan2(l.x1 - l.x0, l.z1 - l.z0), wide = .02;
            if (std::hypot(x - me[0], z - me[2]) > SEEN) continue;
            Pose q = Upright(x - std::cos(yaw) * wide / 2, e.top - .001, z + std::sin(yaw) * wide / 2, yaw);      // the braces were to its left, so the slab is to its right
            const float lng = (float)std::hypot(l.x1 - l.x0, l.z1 - l.z0);
            for (int i = 0; i < 3; i++) { q.x[i] *= (float)wide; q.z[i] *= lng; }
            q.y[1] = (float)(e.top - e.low + .15);
            game::Draw(site, side, q);
        }
    }
}
void Draw() {
    Slabs();
    const bool older = !(surface.empty() && cut.empty()) && ticks - drawn_at >= 600;      // it gets stiff though nothing changes
    if (older || (drawn != ground.changes && (ticks - drawn_at >= 6 || drawn_at > ticks || drawn == ~0u))) {
        surface = ground.Surface(&cut);
        drawn = ground.changes; drawn_at = ticks;
    }
    for (const mix::Tri& t : cut) if (std::hypot(t.p[0][0] - me[0], t.p[0][2] - me[2]) < SEEN) DrawTri(tris[t.look], t);
    for (const mix::Piece& p : surface) {
        const double x = (p.from.x + p.w / 2.) * land.cell, z = (p.from.z + p.l / 2.) * land.cell;
        if (std::hypot(x - me[0], z - me[2]) > SEEN) continue;
        Pose q = Upright(x, p.y, z, 0);
        const double w = p.w * land.cell, l = p.l * land.cell;
        q.x[0] = (float)w; q.x[1] = (float)(w * p.dx);
        q.z[2] = (float)l; q.z[1] = (float)(l * p.dz);
        game::Draw(site, models[p.look], q);
    }
}
}
