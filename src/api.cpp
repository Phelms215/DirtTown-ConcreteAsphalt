#include "api.h"
#include "../sdk/concrete.h"
#include "host.h"
#include "mix/pole.h"
#include "parts.h"
#include "wet.h"
#include <algorithm>
#include <cmath>
#include <map>

using namespace host;
namespace api {
bool on = false;
struct Standing { double x, z, radius; };
static std::map<uint32_t, Standing> poles;
static uint32_t next_pole = 1;
void Open() { poles.clear(); }
static bool Here(uintptr_t s) { return on && site && s == site; }

static int Wet(uintptr_t s, double x, double z, ConcreteWet* out) {
    const mix::Wet* w = Here(s) && std::isfinite(x) && std::isfinite(z) ? ground.WetAt(ground.CellAt(x, z)) : nullptr;
    if (w && out) *out = { w->m, w->ground + w->m, ground.Age(*w), std::max(0., ground.sets - ground.Age(*w)), w->finish, std::isfinite(w->brim) };
    return w != nullptr;
}
static uint32_t Stand(uintptr_t s, double x, double z, double radius) {
    if (!Here(s) || !std::isfinite(x) || !std::isfinite(z) || !(radius > 0 && radius < 5)) return 0;
    for (auto& [id, p] : poles) if (std::hypot(p.x - x, p.z - z) < .02) { p.radius = radius; return id; }
    poles[next_pole] = { x, z, radius };
    return next_pole++;
}
static int Holds(uint32_t pole, double* deep) {
    if (deep) *deep = 0;
    const auto p = poles.find(pole);
    return on && site && p != poles.end() ? (int)mix::Pole(land, ground, p->second.x, p->second.z, p->second.radius, deep) : (int)CONCRETE_LOOSE;
}
static void Gone(uint32_t pole) { poles.erase(pole); }
static int Slabs(uintptr_t s, ConcreteSlab* out, int most) {
    if (!Here(s)) return 0;
    const auto& all = ground.Slabs();
    for (int i = 0; out && i < most && i < (int)all.size(); i++) {
        const mix::Slab& b = all[(size_t)i];
        const mix::Figures f = mix::Of(b, land.cell);
        out[i] = { b.id, b.finished, (int)b.cells.size(), f.m2, b.m3, f.thick, b.top, f.smooth, f.reinforced, { f.from[0], f.from[1] }, { f.to[0], f.to[1] } };
    }
    return (int)all.size();
}
static int Cells(uint32_t slab, ConcreteCell* out, int most) {
    if (!on || !site) return 0;
    for (const mix::Slab& b : ground.Slabs()) if (b.id == slab) {
        for (int i = 0; out && i < most && i < (int)b.cells.size(); i++) {
            const mix::SlabCell& c = b.cells[(size_t)i];
            out[i] = { land.X(c.at), land.Z(c.at), c.finish, c.bar };
        }
        return (int)b.cells.size();
    }
    return 0;
}
static unsigned Changes() { return ground.slab_changes; }
static double Pour(uintptr_t s, double x, double z, double m3, double age) {
    return Here(s) && std::isfinite(x) && std::isfinite(z) && m3 > 0 && m3 < 1000 && age >= 0 ? wet::Pour(x, z, m3, age).took : 0;
}
static int AddPart(const ConcreteKind* k) {
    if (!on || !k || !k->item || !k->name || !k->onto || k->seat_count < 0 || k->seat_count > 64 || (k->seat_count && !k->seats)) return 0;
    mix::Kind n;
    n.item = k->item; n.name = k->name; n.tall = k->tall; n.kg = k->kg; n.damp = k->damping;
    std::string word;
    for (const char c : std::string(k->onto) + ",") if (c == ',') { if (!word.empty()) n.onto.push_back(word); word.clear(); } else if (c != ' ') word += c;
    for (int i = 0; i < 3; i++) { n.foot[i] = k->foot[i]; n.middle[i] = k->middle[i]; n.eye[i] = k->eye[i]; }
    for (int i = 0; i < 2; i++) n.half[i] = k->half[i];
    for (int i = 0; i < k->seat_count; i++) if (k->seats[i].type) n.seats.push_back({ { k->seats[i].at[0], k->seats[i].at[1], k->seats[i].at[2] }, k->seats[i].type });
    return parts::Add(n);
}
static int Parts(uintptr_t s, ConcretePart* out, int most) {
    mix::Part p;
    uintptr_t m = 0;
    if (!Here(s)) return 0;
    const int n = parts::Standing(-1, &p, &m);
    for (int i = 0; out && i < n && i < most; i++) {
        parts::Standing(i, &p, &m);
        out[i] = {};
        snprintf(out[i].item, sizeof out[i].item, "%s", p.item.c_str());
        out[i].machine = m; out[i].yaw = p.yaw; out[i].hard = p.m3 > 0 && p.age >= ground.sets;
        for (int k = 0; k < 3; k++) out[i].foot[k] = p.foot[k];
        for (const mix::Kind& k : parts::Kinds()) if (k.item == p.item && k.holds > 0) out[i].concrete = p.m3 / k.holds;
    }
    return n;
}
static_assert((int)CONCRETE_LOOSE == mix::LOOSE && (int)CONCRETE_SETTING == mix::SETTING && (int)CONCRETE_HOLDS == mix::HOLDS);
static_assert((int)CONCRETE_ROUGH == mix::ROUGH && (int)CONCRETE_LEVEL == mix::LEVEL && (int)CONCRETE_SMOOTH == mix::SMOOTH);
static const ConcreteApi API = { CONCRETE_API, Wet, Stand, Holds, Gone, Slabs, Cells, Changes, Pour, AddPart, Parts, parts::Changes };
}
extern "C" __declspec(dllexport) const ConcreteApi* ConcreteGet(int version) {
    return api::on && version >= 1 && version <= CONCRETE_API ? &api::API : nullptr;
}
