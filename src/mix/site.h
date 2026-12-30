// The concrete of one map: the forms that boards and ground make, what is wet in them and beside them, the bars, and the slabs that
// came of it. Wet concrete is not ground: it is kept here, cell by cell, and becomes ground when it has set.
// No concrete appears or vanishes: what is poured is what lies here, and what sets is what the ground gets.
#pragma once
#include "boards.h"
#include <unordered_map>
#include <vector>

namespace mix {
constexpr double THIN = .05;                                       // m: a layer thinner than this on average is no pad
constexpr double FULL = .90;                                       // of its form, for a slab that counts
constexpr double STIFF = .50, FLOAT_FROM = .10, FLOAT_TO = .80;    // shares of the time it takes to set
constexpr double SLOPE = 1 / 8.;                                   // of a heap's sides
constexpr double UNEVEN = .012, STRUCK = .004;                     // m: how uneven it sets as it was poured, and after the screed

enum Finish { ROUGH, LEVEL, SMOOTH };
struct Wet {
    double m = 0;                                                  // how thick
    double born = 0;                                               // on the site's clock
    double brim = NONE;                                            // of the form it was poured in. Not a number: open ground
    float ground = 0;                                              // height of what it lies on
    uint8_t finish = ROUGH;
    bool counted = false;                                          // it has set, a slab knows of it, and only the ground does not have it yet
};
struct Form { double brim = 0; std::vector<At> cells; };
struct Bar { At from; bool along_x = false; int cells = 4; };
At BarCell(const Bar& b, int i);
struct SlabCell { At at; uint8_t finish = ROUGH; bool bar = false; };
struct Slab {
    uint32_t id = 0;
    double top = 0;                                                // the brim of its form
    double m3 = 0, room = 0;                                       // what is in it, and what the form held
    std::vector<SlabCell> cells;
    bool finished = false;                                         // thick enough, and filled up: then it stays so
    double Thick(double cell) const { return cells.empty() ? 0 : m3 / ((double)cells.size() * cell * cell); }
};
double Curb(const Slab& s, double cell);                          // its length in metres when it is as narrow as a curb, else 0
// A slab as one sees it once it is hard: level tops with straight sides, over the ground it has become, which the game draws rounded.
// top, and how far down its sides show. Where somebody dug into it there is none
struct Block { At from; int w = 1, l = 1; double top = 0, low = 0; int look = 0; };
std::vector<Block> Blocks(Land& land, const Slab& s);
struct Piece { At from; int w = 1, l = 1; double y = 0, dx = 0, dz = 0; int look = 0; };      // of the surface: cells across x and z, its height in the middle, its slopes. look: ROUGH, 1 stiff, SMOOTH

class Site {
public:
    explicit Site(Land& land) : land(land) {}
    double sets = 600;                                             // seconds
    double now = 0;                                                // the clock: add to it
    unsigned changes = 0;                                          // goes up when something here is another
    double Age(const Wet& w) const { return now - w.born; }
    double Share(const Wet& w) const { return Age(w) / sets; }     // of the time it takes

    // ---- the boards that stand. Each time they are others, or the ground is
    void Boards(const std::vector<Board>& standing);
    void Look();                                                   // finds the forms anew
    bool Check(size_t turn);                                       // one form at a time: has the ground changed it? It looks anew then
    const std::vector<Form>& Forms() const { return forms; }
    const Form* FormAt(At a) const;
    double Room(const Form& f) const;                              // m3 it still takes
    double Holds(const Form& f, double* age = nullptr) const;      // m3 of wet concrete in it
    double Leans(const Board& b) const;                            // seconds until the wet concrete against it is hard. 0: there is none
    const double* Wall(At a, int way) const;                       // the top of the board between a cell and the next, or null

    // ---- wet concrete
    double Pour(double x, double z, double m3, double age);        // how much was taken. In a form it runs level, elsewhere it makes a heap
    const Wet* WetAt(At a) const;
    const std::unordered_map<Key, Wet, Hash>& All() const { return wet; }
    double Volume() const;
    bool Under(const Rect& r) const;                               // there is some there
    void Settle();                                                 // each tick: what lost its form runs out, what has set becomes ground
    void Tread(double x, double z);                                // a boot or a wheel
    enum Work { NOTHING, DONE, EARLY, LATE, HIGH, LOW };           // LOW: the form is not full, HIGH: it lies above the boards
    Work Float(double x, double z, double reach);
    Work Screed(double x0, double z0, double x1, double z1, double yaw, double half);      // drawn from here to there. half: of its length, which lies along yaw
    std::vector<Piece> Surface() const;

    // ---- bars
    std::string Refuses(const Bar& b) const;                       // "" when it can lie there
    bool Lay(const Bar& b);
    int BarNear(double x, double z, double within) const;          // one that no concrete lies on. -1: none
    void Lift(size_t bar);
    const std::vector<Bar>& Bars() const { return bars; }

    // ---- slabs
    const std::vector<Slab>& Slabs() const { return slabs; }
    unsigned slab_changes = 0;                                     // goes up when one of them is another
    std::vector<uint32_t> fresh;                                   // finished since this was emptied

    struct Kept { std::vector<std::pair<At, Wet>> wet; std::vector<Bar> bars; std::vector<Slab> slabs; };      // born: how old it is, less than 0
    Kept Keep() const;
    void Take(const Kept& k);                                      // after Boards. What the ground already has is left out

private:
    struct Flood { bool open = false; double lowest = 1e9; std::vector<At> cells; };
    Flood Run(At from, double level, std::unordered_map<Key, double, Hash>& escaped);
    double Fill(const Form& f, double m3, double age);
    double Mound(const Form& f, At at, double m3, double age);
    double Heap(At at, double m3, double age);
    double Over(const Form& f, At at, double m3, double age);      // over the boards, to the nearest place outside
    double PourAt(At at, double m3, double age);
    void Add(At a, double m, double age, double ground, double brim);
    void Count(const std::vector<At>& body);
    void Finished(const std::vector<At>& cells);                   // they have set
    void Harden(size_t most);
    void Relax();
    double H(At a) const { return High(land, a); }
    double Area() const { return land.cell * land.cell; }
    void Changed() { changes++; }

    std::vector<uint32_t> passed; uint32_t search = 0;             // of Run: which search came by here last
    Land& land;
    std::vector<Board> boards;
    std::unordered_map<Key, double, Hash> walls[2];                // [0]: between a cell and the one at x - 1, [1]: at z - 1
    std::vector<Form> forms;
    std::unordered_map<Key, int, Hash> in;                         // which form a cell is in
    std::unordered_map<Key, Wet, Hash> wet;
    std::vector<At> loose, hard;                                   // what runs out, and what waits to become ground
    int sweeps = 0, depth = 0;
    unsigned looked = ~0u;                                         // changes when Settle last went through all of it
    double due = 0;                                                // and when the next of it sets
    std::vector<Bar> bars;
    std::vector<Slab> slabs;
    std::unordered_map<Key, size_t, Hash> owner;                   // which slab a cell belongs to
    uint32_t next_id = 1;
};
}
