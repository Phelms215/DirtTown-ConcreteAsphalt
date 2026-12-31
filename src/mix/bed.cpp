#include "bed.h"
#include <algorithm>
#include <cmath>

namespace mix {
static double Area(const Bed& b) { return b.dx * b.dz; }
static double Deep(const BedCell& c) { double d = 0; for (float t : c.thick) d += t; return d; }
double Volume(const Bed& b) {
    double v = 0, d = 0;
    for (const BedCell& c : b.cells) v += Deep(c);
    for (double m : b.dust) d += m;
    return v * Area(b) + d;
}
double Volume(const Bed& b, int material) {
    double v = 0;
    for (const BedCell& c : b.cells) for (int i = 0; i < 4; i++) if ((c.mat[i] & 31) == material) v += c.thick[i];
    return v * Area(b) + (material >= 0 && (size_t)material < b.dust.size() ? b.dust[(size_t)material] : 0);
}
bool Hauls(const Bed& b) {
    const double w = b.nx * b.dx, l = b.nz * b.dz;
    return std::min(w, l) >= 1.1 && std::max(w, l) >= 1.8 && w * l >= 2.4;
}
// The cells of the floor. At the sides and over the lip the shell stands higher, and there nothing is put
static std::vector<size_t> Floor(const Bed& b) {
    std::vector<float> h;
    for (const BedCell& c : b.cells) if (std::isfinite(c.base) && std::fabs(c.base) < 1e3f) h.push_back(c.base);
    std::vector<size_t> out;
    if (h.empty()) return out;
    std::nth_element(h.begin(), h.begin() + (ptrdiff_t)(h.size() / 4), h.end());
    const float low = h[h.size() / 4];
    for (size_t i = 0; i < b.cells.size(); i++) if (std::isfinite(b.cells[i].base) && std::fabs(b.cells[i].base - low) < .35f) out.push_back(i);
    return out;
}
double Holds(const Bed& b) {                                       // as deep as its sides may well be: a third of its width, and never over 0.9 m
    return (double)Floor(b).size() * Area(b) * std::clamp(std::min(b.nx * b.dx, b.nz * b.dz) / 3, .3, .9);
}
static void Put(BedCell& c, int material, double by) {
    int t = 3;
    while (t > 0 && c.thick[t] <= 0) t--;
    if (c.thick[t] > 0 && (c.mat[t] & 31) != material) {
        if (t == 3) {                                              // no layer is free: the two lowest become one
            c.thick[1] += c.thick[0];
            for (int i = 0; i < 3; i++) { c.mat[i] = c.mat[i + 1]; c.thick[i] = c.thick[i + 1]; }
        } else t++;
        c.thick[t] = 0;
    }
    if (c.thick[t] <= 0) c.mat[t] = (uint8_t)material;
    c.thick[t] = (float)(c.thick[t] + by);
}
double Lade(Bed& b, int material, double m3) {
    const double in = std::min(m3, Holds(b) - Volume(b)), area = Area(b);
    if (material < 0 || material > 31 || !(in > 0) || !(area > 0)) return 0;
    const std::vector<size_t> floor = Floor(b);
    const auto top = [&](size_t i) { return b.cells[i].base + Deep(b.cells[i]); };
    double lo = 1e9, hi = -1e9;
    for (size_t i : floor) { lo = std::min(lo, top(i)); hi = std::max(hi, top(i)); }
    hi += in / area + .01;
    for (int step = 0; step < 50; step++) {                        // the level up to which so much fits
        const double level = (lo + hi) / 2;
        double v = 0;
        for (size_t i : floor) v += std::max(0., level - top(i)) * area;
        (v < in ? lo : hi) = level;
    }
    for (size_t i : floor) if (const double by = hi - top(i); by > 0) Put(b.cells[i], material, by);
    return in;
}
double Take(Bed& b, int material, double m3) {
    const double has = Volume(b, material);
    const double out = std::clamp(m3, 0., has);
    if (!(out > 0)) return 0;
    const double keep = has - out < 1e-6 ? 0 : 1 - out / has;
    for (BedCell& c : b.cells) {
        for (int i = 0; i < 4; i++) if ((c.mat[i] & 31) == material) c.thick[i] = (float)(c.thick[i] * keep);
        for (int i = 0, to = 0; i < 4; i++) {                      // no gaps between the layers
            if (c.thick[i] <= 0) continue;
            if (to != i) { c.mat[to] = c.mat[i]; c.thick[to] = c.thick[i]; c.thick[i] = 0; }
            to++;
        }
    }
    if ((size_t)material < b.dust.size()) b.dust[(size_t)material] *= keep;
    return out;
}
bool StandsAt(const Bed& b, Rect* r) {
    if (!b.placed) return false;
    const double mx = b.from[0] + b.nx * b.dx / 2, mz = b.from[1] + b.nz * b.dz / 2;
    *r = { b.at[0] + mx * b.x[0] + mz * b.z[0], b.at[2] + mx * b.x[2] + mz * b.z[2], std::atan2(b.z[0], b.z[2]), b.nx * b.dx / 2, b.nz * b.dz / 2 * std::hypot(b.z[0], b.z[2]) };
    return true;
}
std::vector<Tile> Top(const Bed& b) {
    std::vector<Tile> t;
    for (int x = 0; x < b.nx; x++) for (int z = 0; z < b.nz; z++) {
        const BedCell& c = b.cells[(size_t)(x * b.nz + z)];
        const double high = (double)c.thick[0] + c.thick[1] + c.thick[2] + c.thick[3];
        if (high > .02 && std::isfinite(c.base)) t.push_back({ { x, z }, c.base + high, 0 });
    }
    return t;
}
}
