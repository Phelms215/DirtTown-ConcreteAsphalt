#include "drum.h"
#include <algorithm>

namespace mix {
constexpr double NOTHING_LEFT = 1e-9;
double Fill(Drum& d, double m3, double holds) {
    const double in = std::min(m3, holds - d.m3);
    if (!(in > 0)) return 0;
    d.age *= d.m3 / (d.m3 + in);
    d.m3 += in;
    return in;
}
double Out(Drum& d, double m3) {
    const double out = std::clamp(m3, 0., d.m3);
    d.m3 -= out;
    if (d.m3 < NOTHING_LEFT) d.m3 = d.age = 0;
    return out;
}
Turn Age(Drum& d, double seconds, double lasts) {
    if (d.m3 <= 0) { d.age = 0; return Turn::none; }
    const double was = d.age;
    d.age += seconds;
    return was < lasts && d.age >= lasts ? Turn::off : was < lasts * STIFFENS && d.age >= lasts * STIFFENS ? Turn::stiff : Turn::none;
}
double Poured(const Drum& d, double lasts, double sets) { return d.age / lasts * sets * .5; }
double Heat(const Drum& d, double lasts) { return 20 + 140 * std::exp(-d.age / (lasts / .442)); }

double Gravel(Drum& d, double m3) {
    const double in = std::min(m3, TOWED - d.m3 - d.gravel);
    if (!(in > 0)) return 0;
    d.gravel += in; d.mixing = 0;
    return in;
}
bool Cement(Drum& d) {
    if (d.cement + BAG > TOWED - d.m3 + BAG / 2) return false;
    d.cement += BAG; d.mixing = 0;
    return true;
}
bool Mix(Drum& d, double seconds) {
    if (d.gravel <= NOTHING_LEFT || d.cement <= NOTHING_LEFT) { d.mixing = 0; return false; }
    if ((d.mixing += seconds) < TURNS) return false;
    const double made = std::min(d.gravel, d.cement);
    d.gravel -= made; d.cement -= made; d.mixing = 0;
    d.age *= d.m3 / (d.m3 + made);
    d.m3 += made;
    return true;
}
double Runs(const Drum& d, double tipped) { return std::max(0., d.m3 - TOWED * (1 - std::clamp(tipped, 0., 1.))); }
}
