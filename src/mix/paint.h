// Lines on the road: which ones there are, where they run, what is left of them, and how they are drawn with few pieces.
// A line is one row in the save, however long it is. No calls into the game: test/paint.cpp tries it.
#pragma once
#include "ground.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace mix {
struct Course {                                                    // a way over the map
    struct Hit { double s = 0, beside = 0, off = 1e9, yaw = 0; };  // along it; to its right, below 0 to its left; how far away; which way it goes there
    std::vector<Dot> p;
    double Length() const;
    Hit Near(double x, double z) const;
    Dot At(double s, double beside = 0, double* yaw = nullptr) const;      // round a bend at its side as well
    Course Part(double from, double to) const;
    double Beyond(double x, double z, const Hit& h) const;         // how far past one of its ends that place is. 0: beside it
};
struct Link { uint32_t id, a, b; };                                // a stretch of a plan, from one of its points to another
struct Chain { Course way; std::vector<uint32_t> ids; };
std::vector<Chain> Chains(const std::vector<Link>& all, const std::function<Dot(uint32_t)>& at);      // those that go on into each other, as one way
std::vector<Dot> Fewer(const std::vector<Dot>& p, double off);     // the same way with fewer points, nowhere further off than that
std::vector<Dot> Curve(const std::vector<Dot>& p, double step);    // in bends through all of them
struct Strip {                                                     // along a line, as Scenarios and the SDK ask for it
    Course line; double from = 0, to = 0, beside = 0, wide = 0;
    Strip(const double* xyz, int points, double from, double to, double beside, double wide);      // to 0: to its end. wide 0: 10 m
    bool Has(double x, double z, double* s = nullptr) const;
};

namespace paint {
enum Kind { DOUBLE, BROKEN, SOLID_BROKEN, EDGE, LANE, STOP, LINES, STRAIGHT = LINES, LEFT, RIGHT, STRAIGHT_LEFT, STRAIGHT_RIGHT, MARKS, WIPE = MARKS, KINDS };
struct Track { double off, wide; bool broken; };                   // off: to the right of the middle
struct Look { const char *id, *title; bool yellow; int tracks; Track track[2]; double m2; };      // m2: of an arrow
extern const Look LOOKS[KINDS];
int KindOf(const std::string& id);                                 // -1: there is none
constexpr double DASH = 3, EVERY = 12;                             // m: 3 m of line, 9 m of nothing
constexpr double PAIL = 20, TANK = 45, M2 = .4;                    // liters in a pail, in the striper of each color, and on a square meter: 500 m of a line of 10 cm from one pail
double Liters(int kind, double m);                                 // a stop bar or a line so long. An arrow: whatever m
constexpr double ARROW = 2.9, ARROW_W = 1.1;                       // as long and as wide as the longest

struct Stroke { int kind = 0; bool deck = false; double phase = 0; Course way; };      // deck: on a bridge, not on the ground. phase: how far into its pattern it begins
struct Mark { int kind = STRAIGHT; bool deck = false; double x = 0, z = 0, yaw = 0; };      // an arrow. x, z: its middle
struct Flat { double a[3], b[3]; float wide, lean; bool yellow; };      // a piece that is drawn. lean: how much its right side is higher, for each meter
struct Kept { std::vector<Stroke> lines; std::vector<Mark> marks; };

constexpr double GONE = -1e9, WAIT = 1e9;                          // for a height: no road there, and nobody knows yet
using RoadHigh = std::function<double(double x, double z, bool deck)>;      // of the road itself, without what lies on it

class Paint {
public:
    static constexpr double STEP = .5, CHUNK = 48, DEEP = .015, LEAST = .5;      // m. DEEP: a road that is that much higher or lower is another one
    struct Line {
        uint32_t id = 0;
        Stroke s;
        double org = 0;                                            // where it began before something was cut off in front: what belongs to a place on it stays there
        std::vector<float> high;                                   // the road's height every STEP, when it was painted. Not a number: not looked at yet
        std::map<int, std::vector<Flat>> flats;                    // of each CHUNK that was seen
        double Long() const { return length; }
        double length = 0;
    };
    struct Arrow { Mark m; float high[3] = { NAN, NAN, NAN }; };
    std::vector<Line> lines;
    std::vector<Arrow> marks;
    unsigned changes = 0;

    void Take(const Kept& k);
    Kept Keep() const;
    // The nozzle goes down here, looking that way. Where a line of this kind ends it goes on with it, and where one runs it keeps its rhythm
    void Begin(int kind, bool deck, double x, double z, double yaw);
    double To(double x, double z);                                 // and is pushed there. How much was painted, m
    void Lift();
    bool Down() const { return pen != 0; }
    uint32_t Pen() const { return pen; }
    void Put(const Mark& m);
    double Wipe(Dot a, Dot b, double half, uint32_t but = 0, bool any = false);      // takes off what runs along from a to b. any: also what crosses, and arrows. How much, m
    bool Check(const RoadHigh& h, int many);                         // looks at that many places. true: something is gone
    bool CheckAll(const RoadHigh& h);
    int See(double x, double z, double within, const RoadHigh& h, int chunks, std::vector<const Flat*>* out);      // what is drawn. Makes at most so many chunks anew; how many it left out
    bool Painted(int kind, double x, double z, double yaw, double off) const;      // is there a line of that kind, that way. kind -1: any long one
    const Line* Near(double x, double z, double within, Course::Hit* hit, uint32_t but = 0) const;
private:
    Line* Of(uint32_t id);
    void Cut(size_t i, double from, double to);
    void Changed(Line& l, double from);
    void Make(Line& l, int chunk, const RoadHigh& h);
    uint32_t next = 1, pen = 0;
    std::vector<Dot> since;                                        // the places since its last corner
    size_t at_line = 0, at_step = 0, at_mark = 0;                  // where Check is
};
// Percent of what was planned in the strip that is painted. Nothing planned: of a line along each side of it
struct Planned { int kind; Course way; };
double Share(const Paint& p, const std::vector<Planned>& plan, const Strip& s);
double Done(const Paint& p, const Planned& one);                   // 0 to 1

// Following something: a line of the plan, or a set distance from a road or from another line
struct Guide {
    enum What { NOTHING, PLAN, BESIDE } what = NOTHING;
    Course way;
    double beside = 0;
    bool back = false;                                             // one goes against its direction
    int kind = -1;                                                 // of the planned line
    bool At(double x, double z, double within, Dot* to, double* yaw, bool* past = nullptr) const;      // where the paint goes for a striper that is there. past: it is beyond the end, and goes straight on
};
struct Road { Course way; double wide; };
Guide Find(double x, double z, double yaw, const std::vector<Planned>& plan, const std::vector<Road>& roads, const Paint& p);
Guide Across(double x, double z, double yaw, const std::vector<Road>& roads, const Paint& p);      // straight across the road that is there: for a stop bar
// What a line of the plan does between two clicks: it keeps its distance from the middle of a road that is there. Otherwise it goes through them in bends
std::vector<Dot> Way(const std::vector<Dot>& clicked, const std::vector<Road>& roads);
double Even(double beside, double half);                           // to 5 cm, and to a lane of 3.6 m or the edge when it nearly is. half: of the road's width, 0: it is another line
}
}
