// The boom of the pump truck without the game: where its arms are, what it keeps clear of, its legs, and folding up from anywhere
#include "../src/mix/pump.h"
#include "check.h"
#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <string>
using namespace mix;
static bool Near(double a, double b, double by = 1e-6) { return std::fabs(a - b) <= by; }
static const FloorFn FLAT = [](double, double) { return 0.; };
struct Rams {                                                      // what the game does with what is asked
    PumpRead r;
    double lifted = 0;
    void Move(const PumpAsk& a, double dt = 1 / 60.) {
        static const double RATE[3] = { 6, 10, 12 }, MOST[3] = { 84, 178, 178 };
        for (int i = 0; i < 4; i++) { r.leg[i] = std::clamp(r.leg[i] + a.legs[i] * .3 * dt, 0., LEG_STROKE); r.gap[i] = std::max(0., .47 - .937 * r.leg[i]); }
        r.slew = std::clamp(r.slew + a.slew * 7 * dt, -175., 175.);
        for (int i = 0; i < 3; i++) r.arm[i] = std::clamp(r.arm[i] + a.arm[i] * RATE[i] * dt, 0., MOST[i]);
    }
};
int main() {
    const BoomShape b;
    {   // folded: three arms over each other. Stretched: one straight line
        const double zero[3] = {}, straight[3] = { 0, 180, 180 }, hangs[3] = { 0, 180, 90 };
        const Arms o = Stretch(b, zero);
        CHECK(Near(o.to[0].out, 6.6) && Near(o.from[1].out, 6.6) && Near(o.from[1].y, 3.27) && Near(o.to[1].out, .4) && Near(o.to[1].y, 3.27) && Near(o.from[2].y, 3.69) && Near(o.to[2].out, 6.3));
        const Arms s = Stretch(b, straight);
        CHECK(Near(s.to[2].out, 18.7) && Near(s.to[2].y, 2.85) && Near(s.from[1].y, 2.85));
        CHECK(Stretch(b, hangs).to[2].y < 2.85 - 5.5);
        CHECK(Clearance(b, 0, zero, FLAT) >= 0);
        const double low[3] = { 10, 0, 0 }, high[3] = { 50, 0, 0 };
        CHECK(Clearance(b, 180, low, FLAT) < 0 && Clearance(b, 180, high, FLAT) >= 0);      // the cab
        CHECK(Clearance(b, 90, low, FLAT) >= 0);
    }
    {   // the hose gets to the ground everywhere between 7 and 18 m from the turntable. Nearer the first arm is in the way
        for (double r = 7; r <= 18; r += 1) {
            bool ok = false;
            for (double a = 0; a <= 84 && !ok; a += 2) for (double c = 0; c <= 178 && !ok; c += 3) for (double e = 0; e <= 178 && !ok; e += 3) {
                const double arm[3] = { a, c, e };
                const Up t = Stretch(b, arm).to[2];
                ok = std::fabs(t.out - r) < .4 && t.y < HOSE + .3 && t.y > .4 && Clearance(b, 90, arm, FLAT) >= 0;
            }
            CHECK(ok);
            if (!ok) printf("not at %.0f m\n", r);
        }
    }
    {   // nothing moves before it stands. The legs go down until they have lifted it a little
        Pump p; Rams t;
        PumpWish w; w.arm[0] = 1;
        PumpAsk a = p.Step(b, t.r, w, FLAT, 1 / 60.);
        CHECK(a.arm[0] == 0 && a.says && std::string(a.says) == "Put the legs down first");
        w = {}; w.legs = 1;
        for (int i = 0; i < 300; i++) t.Move(p.Step(b, t.r, w, FLAT, 1 / 60.));
        CHECK(Pump::Stands(t.r) && Near(t.r.leg[2], .47 / .937 + .07 - .03 / .937, .02));
        w = {}; w.arm[0] = 1;
        for (int i = 0; i < 60 * 4; i++) t.Move(p.Step(b, t.r, w, FLAT, 1 / 60.));
        CHECK(t.r.arm[0] > 15 && t.r.arm[0] < 25);
        w = {}; w.legs = -1;                                       // not with the boom out
        a = p.Step(b, t.r, w, FLAT, 1 / 60.);
        CHECK(a.legs[0] == 0 && a.says);
    }
    {   // a leg over a hole
        Pump p; PumpRead r; PumpWish w; w.legs = 1;
        for (int i = 0; i < 4; i++) { r.leg[i] = LEG_STROKE; r.gap[i] = i == 2 ? .3 : 0; }
        const PumpAsk a = p.Step(b, r, w, FLAT, 1 / 60.);
        CHECK(a.says && a.legs[2] == 0 && !Pump::Stands(r));
    }
    {   // whatever levers are pulled, for a long time and anyhow: it never goes into the truck or the ground, and folds up from there
        srand(5);
        const FloorFn hilly = [](double x, double z) { return .4 * std::sin(x * .3) + .3 * std::cos(z * .25) - .3; };
        int stuck = 0; double worst = 9;
        for (int run = 0; run < 60; run++) {
            const FloorFn& floor = run % 2 ? hilly : FLAT;
            Pump p; Rams t;
            for (int i = 0; i < 4; i++) { t.r.leg[i] = .6; t.r.gap[i] = 0; }
            PumpWish w;
            for (int i = 0; i < 60 * 90; i++) {
                if (i % 90 == 0) { w = {}; w.slew = rand() % 3 - 1; for (double& v : w.arm) v = rand() % 3 - 1; if (i < 600) w.arm[0] = 1; }
                t.Move(p.Step(b, t.r, w, floor, 1 / 60.));
                if (i % 10 == 0) worst = std::min(worst, Clearance(b, t.r.slew, t.r.arm, floor));
            }
            w = {}; w.fold = true;
            t.Move(p.Step(b, t.r, w, floor, 1 / 60.)); w.fold = false;
            int n = 0;
            for (; n < 60 * 150 && !Pump::Folded(t.r); n++) { t.Move(p.Step(b, t.r, w, floor, 1 / 60.)); if (n % 10 == 0) worst = std::min(worst, Clearance(b, t.r.slew, t.r.arm, floor)); }
            if (!Pump::Folded(t.r)) { stuck++; printf("run %d stays at %.0f, %.0f %.0f %.0f, room %.2f\n", run, t.r.slew, t.r.arm[0], t.r.arm[1], t.r.arm[2], Clearance(b, t.r.slew, t.r.arm, floor)); }
        }
        printf("the least room the boom ever had: %.3f m under its %.2f\n", worst, .35);
        CHECK(stuck == 0 && worst > -.15);
    }
    return Done();
}
