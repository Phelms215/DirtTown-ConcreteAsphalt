// The boom of the concrete pump truck: three arms that lie folded over the truck, on a turntable behind the cab. What its levers may do just now,
// and folding it up by itself. No calls into the game: test/pump.cpp tries it.
//
// Degrees, metres and seconds, in the truck's own frame: +x left, +y up, +z ahead, the ground at y = 0. Zero of every joint is the folded boom.
#pragma once
#include "ground.h"
#include <array>
#include <functional>

namespace mix {
constexpr double PUMP_HOLDS = .6, PUMPS = .04;                     // m3 in its hopper, and m3 a second through the hose
constexpr double HOSE = 3;                                         // m that hang from the end of the last arm

struct BoomShape {                                                 // figures.toml, [pump]
    double pivot[2] = { 2.85, .20 };                               // the first arm's pin: y and z
    double arm[3] = { 6.6, 6.2, 5.9 };                             // from pin to pin, and to where the hose hangs
    double step = .21;                                             // half of what one arm lies above the other
};
struct Up { double out = 0, y = 0; };                              // a place in the plane the boom stands in: how far from the middle of the turntable, and how high
struct Arms { Up from[3], to[3]; };                                // the middle lines of the three arms
Arms Stretch(const BoomShape& b, const double arm[3]);

using FloorFn = std::function<double(double x, double z)>;            // how high the ground is there
// How much room is left between the boom and whatever is under it: the truck, its cab, the ground, and its own first arm. Less than 0: it is in it
double Clearance(const BoomShape& b, double slew, const double arm[3], const FloorFn& floor);

struct PumpRead {
    double slew = 0, arm[3] = {}, leg[4] = {};
    double gap[4] = { 9, 9, 9, 9 };                                // m of air under each foot
    double speed = 0;
};
struct PumpWish { double legs = 0, slew = 0, arm[3] = {}; bool fold = false; };      // -1 to 1. legs: more than 0 is down. fold: pressed just now
struct PumpAsk { double legs[4] = {}, slew = 0, arm[3] = {}; const char* says = nullptr; };      // shares of each ram's own rate. says: for whoever works it

class Pump {
public:
    PumpAsk Step(const BoomShape& b, const PumpRead& now, const PumpWish& w, const FloorFn& floor, double dt);
    static bool Stands(const PumpRead& now);                       // on all four legs
    static bool Folded(const PumpRead& now);
    static bool LegsUp(const PumpRead& now);
    bool Folding() const { return folding; }
private:
    double has[4] = {}, touched[4] = { -1, -1, -1, -1 };
    bool folding = false;
    double quiet = 0;
    void Say(PumpAsk& a, const char* what);
};
constexpr double LEG_STROKE = .88;                                 // m a leg goes out
}
