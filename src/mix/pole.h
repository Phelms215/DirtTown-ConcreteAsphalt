// A pole that stands in concrete, and the slabs in numbers: what other mods ask
#pragma once
#include "site.h"

namespace mix {
constexpr double DEEP = .30;                                       // m of concrete round a pole, on average, for it to hold
enum Stands { LOOSE, SETTING, HOLDS };
Stands Pole(Land& land, const Site& site, double x, double z, double radius, double* deep);
struct Figures { double m2 = 0, thick = 0, smooth = 0, reinforced = 0, from[2] = {}, to[2] = {}; };
Figures Of(const Slab& s, double cell);
}
