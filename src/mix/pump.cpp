#include "pump.h"
#include <algorithm>
#include <cmath>

namespace mix {
constexpr double RAD = PI / 180, KEEPS = .35;                      // m that stay free round the boom
constexpr double FARTHEST[4] = { 175, 84, 178, 178 };              // of the turntable, either way, and of the three arms

Arms Stretch(const BoomShape& b, const double arm[3]) {
    const double a = arm[0] * RAD, c = std::cos(arm[1] * RAD), s = std::sin(arm[1] * RAD), e = std::cos(arm[2] * RAD), f = std::sin(arm[2] * RAD);
    const auto add = [](Up p, Up d, double by) { return Up{ p.out + d.out * by, p.y + d.y * by }; };
    const auto mix = [](Up p, double u, Up q, double v) { return Up{ p.out * u + q.out * v, p.y * u + q.y * v }; };
    const Up d1{ std::cos(a), std::sin(a) }, n1{ -d1.y, d1.out };  // along an arm, and to the side the next one lies on
    const Up d2 = mix(d1, -c, n1, s), n2 = mix(n1, c, d1, s);
    const Up d3 = mix(d2, -e, n2, f);
    const Up n3 = mix(n2, e, d2, f);
    Arms o;
    o.from[0] = { 0, b.pivot[0] };
    o.to[0] = add(o.from[0], d1, b.arm[0]);
    o.from[1] = add(add(o.to[0], n1, b.step), n2, b.step);
    o.to[1] = add(o.from[1], d2, b.arm[1]);
    o.from[2] = add(add(o.to[1], n2, b.step), n3, b.step);
    o.to[2] = add(o.from[2], d3, b.arm[2]);
    return o;
}
static double Truck(double x, double z) {                          // how high it is there. 0: beside it
    if (std::fabs(x) > 1.75 || z < -7.4 || z > 5.4) return 0;
    return z > 1.35 && z < 3.3 ? 3.86 : z >= 3.3 ? 2.6 : 2.1;
}
static double Off(Up p, Up a, Up b) {                              // from a line
    const double dx = b.out - a.out, dy = b.y - a.y, t = std::clamp(((p.out - a.out) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy), 0., 1.);
    return std::hypot(p.out - a.out - dx * t, p.y - a.y - dy * t);
}
double Clearance(const BoomShape& b, double slew, const double arm[3], const FloorFn& floor) {
    const Arms o = Stretch(b, arm);
    const double s = std::sin(slew * RAD), c = std::cos(slew * RAD);
    double least = 9;
    for (int i = 0; i < 3; i++) for (int k = 0; k <= 8; k++) {
        const Up p{ o.from[i].out + (o.to[i].out - o.from[i].out) * k / 8, o.from[i].y + (o.to[i].y - o.from[i].y) * k / 8 };
        if (std::fabs(p.out) < .9 && p.y < b.pivot[0] + .8) continue;      // over its own turntable
        const double x = -s * p.out, z = b.pivot[1] - c * p.out;
        least = std::min(least, p.y - std::max(Truck(x, z), floor ? floor(x, z) : 0) - KEEPS);
        if (i == 2 && arm[1] > 60 && arm[2] > 15) least = std::min(least, Off(p, o.from[0], o.to[0]) - KEEPS);
    }
    return least;
}

bool Pump::Stands(const PumpRead& n) { for (int i = 0; i < 4; i++) if (n.gap[i] > .05 || n.leg[i] < .1) return false; return true; }
bool Pump::Folded(const PumpRead& n) { return std::fabs(n.slew) < 1.5 && n.arm[0] < 1.5 && n.arm[1] < 2 && n.arm[2] < 2; }
bool Pump::LegsUp(const PumpRead& n) { return std::all_of(n.leg, n.leg + 4, [](double l) { return l < .03; }); }
void Pump::Say(PumpAsk& a, const char* what) { if (quiet <= 0) { a.says = what; quiet = 4; } }

PumpAsk Pump::Step(const BoomShape& b, const PumpRead& now, const PumpWish& w, const FloorFn& floor, double dt) {
    PumpAsk a;
    quiet -= dt;
    double wish[4] = { w.slew, w.arm[0], w.arm[1], w.arm[2] };
    const double at[4] = { now.slew, now.arm[0], now.arm[1], now.arm[2] };
    const bool any = std::any_of(wish, wish + 4, [](double v) { return v != 0; }), folded = Folded(now);

    // ---- the legs: down until each foot stands and has lifted its corner a little
    if (w.legs > 0) for (int i = 0; i < 4; i++) {
        if (now.gap[i] > .03) touched[i] = -1; else if (touched[i] < 0) touched[i] = now.leg[i];
        if (now.leg[i] < LEG_STROKE - .005 && (touched[i] < 0 || now.leg[i] < touched[i] + .07)) a.legs[i] = 1;
        else if (touched[i] < 0) Say(a, "One leg does not reach the ground. Park it where it is flatter");
    }
    if (w.legs < 0) {
        if (!folded) Say(a, "Fold the boom up first, then the legs");
        else for (int i = 0; i < 4; i++) { a.legs[i] = now.leg[i] > .002 ? -1 : 0; touched[i] = -1; }
    }

    // ---- folding it up: high enough to clear the cab, the arms in from the last one, round to the back, and down
    if (w.fold) { folding = !folding && !folded; if (!folding) Say(a, folded ? "The boom is folded" : "It stops"); }
    if (any) folding = false;
    if (folded && folding) { folding = false; quiet = 0; Say(a, "The boom is folded. The legs can go up"); }
    if (folding) {
        const auto to = [&](int k, double goal, double near_to) { wish[k] = std::clamp((goal - at[k]) / near_to, -1., 1.); return std::fabs(goal - at[k]) < 1; };
        const bool in = now.arm[1] < 2 && now.arm[2] < 2, back = std::fabs(now.slew) < 1.2;
        if (!(in && back)) {
            if (to(1, 55, 6) || now.arm[0] > 40) {
                if (to(3, 0, 6)) to(2, 0, 8);
                if (in) to(0, 0, 6);
            }
        } else { to(1, 0, 6); to(2, 0, 8); to(3, 0, 8); }
    }
    const bool moves = any || folding;
    if (moves && !Stands(now)) {
        Say(a, now.leg[0] > .1 ? "It does not stand on all four legs yet" : "Put the legs down first");
        std::fill(wish, wish + 4, 0.); folding = false;
    }

    // ---- each of them slowly at first, and not where the boom would hit something
    const double room = moves ? Clearance(b, now.slew, now.arm, floor) : 0;
    for (int k = 0; k < 4; k++) {
        double v = std::clamp(wish[k], -1., 1.);
        if (v != 0) {
            const double far_ = k == 0 ? 3 : 2.5;
            double next = now.slew, arm[3] = { now.arm[0], now.arm[1], now.arm[2] };
            double& it = k == 0 ? next : arm[k - 1];
            it = std::clamp(it + (v > 0 ? far_ : -far_), k == 0 ? -FARTHEST[0] : 0., FARTHEST[k]);
            if (const double then = Clearance(b, next, arm, floor); then < 0 && then < room - 1e-4) {
                v = 0;
                if (!folding) Say(a, "The boom would hit something there");
            }
            if ((v > 0 && at[k] >= FARTHEST[k] - .1) || (v < 0 && at[k] <= (k == 0 ? -FARTHEST[0] : 0) + .02)) v = 0;
        }
        const double by = dt / (v == 0 ? .25 : 1.2);
        has[k] = v == 0 || has[k] * v < 0 ? has[k] - std::clamp(has[k], -by * 4, by * 4) : has[k] + std::clamp(v - has[k], -by, by);
        if (v != 0 && has[k] * v >= 0 && std::fabs(has[k]) < .15) has[k] = std::copysign(std::min(.15, std::fabs(v)), v);
    }
    a.slew = has[0]; a.arm[0] = has[1]; a.arm[1] = has[2]; a.arm[2] = has[3];
    return a;
}
}
