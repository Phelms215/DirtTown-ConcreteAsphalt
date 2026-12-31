#include "pole.h"
#include <algorithm>

namespace mix {
Stands Pole(Land& land, const Site& site, double x, double z, double radius, double* deep) {
    const double reach = radius + land.cell;                       // the cells it stands in, and those round it
    const At lo = land.Cell(x - reach, z - reach), hi = land.Cell(x + reach, z + reach);
    double sum = 0;
    int all = 0;
    bool wet = false, open = false;
    for (int i = lo.x; i <= hi.x; i++) for (int k = lo.z; k <= hi.z; k++) {
        if (std::hypot(std::max(0., std::fabs(land.X({ i, k }) - x) - land.cell / 2), std::max(0., std::fabs(land.Z({ i, k }) - z) - land.cell / 2)) > radius) continue;
        double hard = 0;
        const Wet* w = site.WetAt({ i, k });
        if (On(land, { i, k }, &hard) != land.concrete || land.concrete < 0) hard = 0;
        all++;
        wet |= w != nullptr; open |= !w && hard <= 0;
        sum += hard + (w ? w->m : 0);
    }
    const double d = all ? sum / all : 0;
    if (deep) *deep = d;
    return !all || open || d < DEEP - 1e-6 ? LOOSE : wet ? SETTING : HOLDS;
}
Figures Of(const Slab& s, double cell) {
    Figures f;
    if (s.cells.empty()) return f;
    double n = 0;
    for (const SlabCell& c : s.cells) n += c.part;
    At lo = s.cells[0].at, hi = lo;
    for (const SlabCell& c : s.cells) {
        lo = { std::min(lo.x, c.at.x), std::min(lo.z, c.at.z) }; hi = { std::max(hi.x, c.at.x), std::max(hi.z, c.at.z) };
        f.smooth += c.finish == SMOOTH ? c.part / n : 0; f.reinforced += c.bar ? c.part / n : 0;
    }
    f.m2 = n * cell * cell; f.thick = s.Thick(cell);
    f.from[0] = lo.x * cell; f.from[1] = lo.z * cell; f.to[0] = (hi.x + 1) * cell; f.to[1] = (hi.z + 1) * cell;
    return f;
}
}
