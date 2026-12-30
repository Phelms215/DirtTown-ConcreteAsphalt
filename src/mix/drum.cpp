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

// ---- asphalt
template <class F> static void Each(Land& land, const Rect& r, F f) {      // the cells whose middles lie in it
    const double reach = std::hypot(r.half_w, r.half_l);
    const At lo = land.Cell(r.x - reach, r.z - reach), hi = land.Cell(r.x + reach, r.z + reach);
    for (int x = lo.x; x <= hi.x; x++) for (int z = lo.z; z <= hi.z; z++) if (Covers(r, land.X({ x, z }), land.Z({ x, z }))) f(At{ x, z });
}
double Pave(Land& land, Paver& p, double x, double z, double yaw, double left) {
    constexpr double LEAST = .05, MOST = .25;                      // m over bare ground, which would show through, and in a hollow
    const double fx = std::sin(yaw), fz = std::cos(yaw);
    if (!p.rolling || std::hypot(x - p.x, z - p.z) > 3) p = { true, NONE, x, z };
    const double went = (x - p.x) * fx + (z - p.z) * fz;
    if (went < land.cell) {
        if (went < -.05) { p.x = x; p.z = z; }
        return 0;
    }
    double sum = 0; int n = 0;                                     // it rides on the ground ahead of it, evened out over a few metres
    Each(land, { x + fx, z + fz, yaw, MAT / 2, .5 }, [&](At a) { if (const double h = High(land, a); std::isfinite(h)) { sum += h; n++; } });
    if (!n) return 0;
    p.level = std::isfinite(p.level) ? p.level + (sum / n - p.level) * std::min(1., went / 2) : sum / n;
    const double area = land.cell * land.cell;
    double used = 0;
    Each(land, { x - fx * went / 2, z - fz * went / 2, yaw, MAT / 2, (went + land.cell) / 2 }, [&](At a) {
        const double h = High(land, a);
        if (!std::isfinite(h)) return;
        const bool paved = On(land, a) == land.asphalt;
        const double want = std::min(std::max(p.level + THICKNESS, paved ? h : h + LEAST), h + MOST), by = std::min(want - h, (left - used) / area);
        if (by >= .004 && Raise(land, a, by, land.asphalt)) used += by * area;
    });
    p.x = x; p.z = z;
    return std::min(used, left);
}
double Paved(Land& land, const Rect& r, const int* materials, int n) {
    int all = 0, good = 0;
    Each(land, r, [&](At a) {
        const int on = On(land, a);
        all++;
        good += on >= 0 && std::find(materials, materials + n, on) != materials + n;
    });
    return all ? (double)good / all : 0;
}
}
