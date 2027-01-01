#include "parts.h"
#include "ground.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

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
        for (const auto& [key, to] : { std::pair{ "road", k.road }, { "top", k.top } }) if (t->Find(key)) {
            const std::vector<double> v = t->Numbers(key);
            if (v.size() != 4) { *why = "the part \"" + k.item + "\" has a " + key + " that is not four numbers"; return false; }
            std::copy(v.begin(), v.end(), to);
        }
        all.push_back(k);
    }
    for (const Table* t : d.All("part_seat")) {
        Seat s;
        s.type = t->Text("type");
        const auto k = std::find_if(all.begin(), all.end(), [&](const Kind& o) { return o.item == t->Text("part"); });
        if (k == all.end() || s.type.empty() || !Three(*t, "at", s.at)) { *why = "a seat belongs to no part"; return false; }
        s.ahead = t->Flag("ahead");
        k->seats.push_back(s);
    }
    for (const char* what : { "part_foot", "part_eye" }) for (const Table* t : d.All(what)) {
        Seat s;
        s.type = t->Text("onto");
        const bool foot = !strcmp(what, "part_foot");
        const auto k = std::find_if(all.begin(), all.end(), [&](const Kind& o) { return o.item == t->Text("part"); });
        if (k == all.end() || (foot && s.type.empty()) || !Three(*t, "at", s.at)) { *why = std::string("a ") + what + " belongs to no part"; return false; }
        if (foot) k->feet.push_back(s); else k->eyes.push_back({ { s.at[0], s.at[1], s.at[2] } });
    }
    for (const Kind& k : all) if (!k.feet.empty() && !k.Lies()) { *why = "the part \"" + k.item + "\" has to lie on two feet"; return false; }
    *out = std::move(all);
    return true;
}
void Axes(double yaw, double pitch, double a[3][3]) {
    const double c = std::cos(yaw), s = std::sin(yaw), u = std::cos(pitch), v = std::sin(pitch);
    const double is[3][3] = { { c, 0, -s }, { -s * v, u, -c * v }, { s * u, v, c * u } };
    for (int i = 0; i < 3; i++) std::copy(is[i], is[i] + 3, a[i]);
}
Pos Placed(const Kind& k, const Part& p, const double in[3]) {
    double a[3][3];
    Pos w;
    Axes(p.yaw, p.pitch, a);
    for (int i = 0; i < 3; i++) w.at[i] = p.foot[i] + a[0][i] * (in[0] - k.foot[0]) + a[1][i] * (in[1] - k.foot[1]) + a[2][i] * (in[2] - k.foot[2]);
    return w;
}
SeatSpot SeatAt(const Kind& k, const Part& p, size_t seat) { const Pos w = Placed(k, p, k.seats[seat].at); return { { w.at[0], w.at[1], w.at[2] }, p.yaw }; }
bool SitsOn(const Kind& k, const Part& p, const double foot[3]) {
    if (std::fabs(p.foot[0] - foot[0]) > 20 || std::fabs(p.foot[2] - foot[2]) > 20) return false;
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
