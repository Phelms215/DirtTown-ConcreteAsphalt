// What makes a road of a bridge's parts: beams from cap to cap, the deck on the beams, barriers on the deck, and the slab behind each end. Two caps
// 4 m apart are a pier, two abutments 4 m apart an end, and beams between two of those a span. Where each part goes, and what is missing when it does not.
// No calls into the game: test/bridge.cpp tries it, and drives over it.
#pragma once
#include "parts.h"
#include <functional>

namespace mix::bridge {
constexpr double PAIR = 4, PAIR_BY = .15;                          // between the two halves of a pier or an end, m
constexpr double NEXT = 4.7;                                       // from the half of one bridge to that of another that runs beside it
constexpr double SPANS[] = { 10, 15 };                             // from pier to pier, as long as the beams are
constexpr double PANEL = 2.5;                                      // of deck, along the road
constexpr double OUTER = 3.35;                                     // the seats at the edge, from the middle of the road
constexpr double GRADE = .05, RAMP = .08;                          // how steep a span and the slab behind an end may lie
constexpr double TOE = .01;                                        // that slab's end over the ground there

struct Stood { const Kind* k; const Part* p; };                    // one that is up
using Ups = std::vector<Stood>;
struct Goes {                                                      // one that hangs on a hook: where it goes now
    bool there = false, close = false;                             // it goes down there; it is over some place, if not yet near enough
    Part p;
    std::string on, why;                                           // "the cap and the abutment"; or why not, for the player
};
struct Span {
    double a[3] = {}, b[3] = {};                                   // the middle of the road at both ends, on top of its beams
    double yaw = 0, pitch = 0;                                     // from a to b
    size_t from[2] = {}, to[2] = {};                               // what its beams lie on, as numbers in Ups
    std::vector<size_t> beams;
    int slots = 0;                                                 // panels of deck it takes
    std::string why;                                               // "": a deck can go on it
    Part Slot(int i) const;                                        // where panel i lies
};
std::vector<Span> Spans(const Ups& all);
bool Rests(size_t i, const Ups& all, const std::vector<Span>& spans);      // what it stands on is there
bool Bears(size_t i, const Ups& all, const std::vector<Span>& spans);      // something stands on it
bool Free(const Ups& all, const double seat[3], const std::string& type, const double* way = nullptr);      // way: where the rest of it lies from there
// hung: where it hangs now. up: the cosine of its lean. high: the ground. Over asks the right one of the others
Goes Over(const Kind& k, const Part& hung, double up, const Ups& all, const std::vector<Span>& spans, const std::function<double(double, double)>& high);
Goes OnSeat(const Kind& k, const Part& hung, double up, const Ups& all);      // what goes onto one seat: a column, a cap, an abutment
Goes Across(const Kind& k, const Part& hung, double up, const Ups& all, const std::vector<Span>& spans);      // a beam, a barrier
Goes OnBeams(const Kind& k, const Part& hung, double up, const Ups& all, const std::vector<Span>& spans);     // a panel of deck
Goes Behind(const Kind& k, const Part& hung, double up, const Ups& all, const std::function<double(double, double)>& high);      // the slab behind an abutment
// A cap or an abutment lies along its pair, and an abutment looks to the river. yaw: as it hangs. column: what it goes onto stands there
double Along(const Kind& k, double yaw, double to, const double column[3], const Ups& all);
// A footing that is set down near the place where the next one belongs goes there. ground: how high it is there. "": it may stand. Otherwise why not
std::string Lines(const Kind& k, double at[3], double* yaw, double ground, const Ups& all, bool* moved);

struct Road { double high = 0, normal[3] = { 0, 1, 0 }; size_t part = 0; };
bool RoadAt(const Ups& all, double x, double z, double over, double under, Road* out);      // the highest between these heights that one can drive on
// The ground may be this high here once this slab lies behind its abutment: not over the slab, nor over the abutment. False: as high as it likes
bool Bed(const Stood& slab, const Ups& all, double x, double z, double* most);
struct Whole {                                                     // a bridge, from end to end
    double from[3] = {}, to[3] = {}, wide = 0;                     // the middle of the road at both ends
    int spans = 0, panels = 0, panels_of = 0, hard = 0, barriers = 0, barriers_of = 0, ends = 0, slabs = 0;      // ends, slabs: of four each
    bool Open() const { return spans > 0 && panels == panels_of && hard == panels && ends == 4 && slabs == 4; }
};
std::vector<Whole> Bridges(const Ups& all, const std::vector<Span>& spans, double sets);      // sets: seconds until concrete is hard

// ---- drawn up, before anything stands: how many columns under each cap, and how deep each footing goes
constexpr double LOW = .45, COLUMNS[] = { 2.5, 1 }, CAPPED = .766, SEATED = .75, OVER = 1.05;      // from the underside of a footing to its top; columns; a cap and an abutment to where beams lie; from there to the road
constexpr int SPANS_MOST = 6;
constexpr double FILL = .35;                                       // a pier's footing may be planned this far over the ground, m
struct Drawn {
    struct Foot { double along = 0, road = 0, bottom = 0, dig = 0; int tall = 0, small_ = 0; };      // dig: under the ground there is now
    double length = 0, high[2] = {}, slope = 0;                    // of the road at both ends
    std::vector<Foot> feet;                                        // two stand side by side at each
    std::vector<int> spans;                                        // the length of each, m
};
std::vector<int> Row(int spans, double ends, double middle);       // 3, 10, 15: 10 + 15 + 10 m
// columns: tall * 10 + small_ under each pier, as it was drawn up before somebody dug there. Empty: worked out
Drawn Draw(const std::vector<int>& spans, const double high[2], const std::function<double(double side, double along)>& ground, const std::vector<int>& columns = {});
struct Slab { double at[3], half[3], pitch; };                     // a box of it, in its own space: along is z, from its middle
std::vector<Slab> Shape(const Drawn& d);
}
