#include "parts.h"
#include "ground.h"
#include <algorithm>
#include <cmath>

namespace mix {
bool Kind::On(const char* type) const { return std::find(onto.begin(), onto.end(), type) != onto.end(); }
static bool Three(const Table& t, const char* key, double out[3]) {
    const std::vector<double> v = t.Numbers(key);
    if (v.size() != 3 || !std::isfinite(v[0] + v[1] + v[2])) return false;
    std::copy(v.begin(), v.end(), out);
    return true;
}
bool Read(const Data& d, std::vector<Kind>* out, std::string* why) {
    std::vector<Kind> all;
    for (const Table* t : d.All("part")) {
        Kind k;
        k.item = t->Text("item"); k.name = t->Text("name"); k.makes = t->Text("makes");
        k.onto = t->Texts("onto");
        const std::vector<double> half = t->Numbers("half");
        k.tall = t->Number("tall"); k.kg = t->Number("kg"); k.damp = t->Number("damping"); k.holds = t->Number("holds"); k.inside = t->Number("inside"); k.floor = t->Number("floor");
        if (k.item.empty() || k.name.empty() || k.onto.empty() || half.size() != 2 || !Three(*t, "foot", k.foot) || !Three(*t, "middle", k.middle) || !Three(*t, "eye", k.eye) || !(k.kg > 0) || !(k.tall > 0) || (k.holds > 0) != !k.makes.empty()) {
            *why = "the part \"" + k.item + "\" is not complete";
            return false;
        }
        k.half[0] = half[0]; k.half[1] = half[1];
        all.push_back(k);
    }
    for (const Table* t : d.All("part_seat")) {
        Seat s;
        s.type = t->Text("type");
        const auto k = std::find_if(all.begin(), all.end(), [&](const Kind& o) { return o.item == t->Text("part"); });
        if (k == all.end() || s.type.empty() || !Three(*t, "at", s.at)) { *why = "a seat belongs to no part"; return false; }
        k->seats.push_back(s);
    }
    *out = std::move(all);
    return true;
}
SeatSpot SeatAt(const Kind& k, const Part& p, size_t seat) {
    const double c = std::cos(p.yaw), s = std::sin(p.yaw), x = k.seats[seat].at[0] - k.foot[0], z = k.seats[seat].at[2] - k.foot[2];
    return { { p.foot[0] + x * c + z * s, p.foot[1] + k.seats[seat].at[1] - k.foot[1], p.foot[2] - x * s + z * c }, p.yaw };
}
bool SitsOn(const Kind& k, const Part& p, const double foot[3]) {
    for (size_t i = 0; i < k.seats.size(); i++) { const SeatSpot s = SeatAt(k, p, i); if (std::hypot(s.at[0] - foot[0], s.at[1] - foot[1], s.at[2] - foot[2]) < .1) return true; }
    return false;
}
double Square(double yaw, double to) { return std::remainder(to + std::round((yaw - to) / (PI / 2)) * PI / 2, 2 * PI); }
Fit Fits(const double off[3], double up) {
    const double flat = std::hypot(off[0], off[2]);
    if (flat < .7 && off[1] > -.5 && off[1] < .8) return up > .96 ? Fit::ONTO : Fit::TILTED;      // 16 degrees
    return flat < 1.8 && off[1] > -1.5 && off[1] < 2.5 ? Fit::NEARBY : Fit::AWAY;
}
}
