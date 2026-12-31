// Asphalt. Hot mix is loose: to the game it is gravel, so blades, buckets and beds move it as they move gravel, and here we know which
// gravel is hot. When it is rolled, or has gone cold, it becomes ground of the game's own asphalt.
// No mix appears or vanishes: what leaves a bed or a hopper is what lies here, or is still on its way.
#pragma once
#include "drum.h"
#include <unordered_map>
#include <vector>

namespace mix {
constexpr double ROLLED = .85, SETTLED = .94;                      // how thick a layer is once it is rolled, and once it went cold as it lay
constexpr int PASSES = 2;                                          // of a roller
constexpr double LUMPS = 1.2;                                      // m3 of grindings from one m3 of road

struct Tile { At at; double y = 0; int look = 0; };
std::vector<Piece> Merge(double cell, std::vector<Tile> tiles, double off = .008, int most = 12);      // tiles that lie in one plane, give or take `off`, as large pieces

struct HotCell {
    double m = 0;                                                  // how thick it lies, loose
    double age = 0;                                                // as in a truck, but thin layers get older faster
    double seen = -1e9;                                            // when a roller was last on it
    uint8_t passes = 0;
};
struct NewCell { double born = 0; float y = 0; bool rough = false; };      // asphalt that is not gray yet. rough: it went cold before it was rolled

class Hot {
public:
    explicit Hot(Land& land) : land(land) {}
    double now = 0, lasts = 1200, grays = 1800;                    // seconds: the clock, how long mix stays good, until new asphalt is gray
    unsigned changes = 0;                                          // goes up when it looks different
    unsigned went_cold = 0, rolled = 0;                            // cells, ever

    double Lay(At a, double by, double age);                       // the paver puts it here. m3
    void Watch(At a);                                              // some may land here: remembers how high the ground is
    void Watch(const Rect& r);
    void Drop(double m3, double age);                              // it has left a bed, and lands where we watch
    double Undrop(double m3);                                      // it had not left the bed after all. How much of it was still on its way
    void Wait() { if (moving > 0) moved = now; }                   // a bed is still up: what is on its way is not lost
    void Follow(size_t most);                                      // looks at so many cells: what was pushed on, dug up, or came down
    void Roll(const Rect& drum);
    void Cool(double seconds);
    void Forget(At a);                                             // somebody took it away: a grinder

    bool HotAt(At a) const { return hot.count(KeyOf(a)) != 0; }
    const HotCell* Find(At a) const { const auto i = hot.find(KeyOf(a)); return i == hot.end() ? nullptr : &i->second; }
    double Volume() const;                                         // m3 that lie on the ground
    double Moving() const { return moving; }                       // m3 on their way
    size_t Cells() const { return hot.size(); }
    size_t Watched() const { return watched.size(); }
    size_t NewCells() const { return fresh.size(); }
    enum Look { HOT, BLACK, DARK, GRAY, ROUGH_BLACK, ROUGH_DARK, LOOKS };
    std::vector<Piece> Surface(double x, double z, double reach);
    unsigned LookChanges() const;                                  // goes up when some of it turns another shade

    struct Kept { std::vector<std::pair<At, HotCell>> hot; std::vector<std::pair<At, NewCell>> fresh; };      // born: how long ago, as a number below 0
    Kept Keep() const;
    void Take(const Kept& k);
private:
    struct Spot { double high = 0, until = 0, rose = -1; };        // rose: since when it is higher and we do not know what with. It may be seen before the place it came from is
    bool Waits(Spot& s) const;
    bool See(Key k);                                               // false: it is not hot any more
    void Ring(At a);
    void Set(Key k, bool cold);
    int Shade(const NewCell& n) const;
    Land& land;
    std::unordered_map<Key, HotCell, Hash> hot;
    std::unordered_map<Key, Spot, Hash> watched;
    std::unordered_map<Key, NewCell, Hash> fresh;
    std::vector<Key> round;                                        // what is left to look at in this round
    double moving = 0, moving_age = 0, moved = 0;                  // moved: when some last left or landed
};

// The paver lays a mat behind its screed while it drives, the grinder takes a strip off
constexpr double WIDTH = 3, WIDTH_LEAST = 2.5, WIDTH_MOST = 5, WIDTH_STEP = .25;
constexpr double DEPTH = .06, DEPTH_LEAST = .04, DEPTH_MOST = .15, DEPTH_STEP = .01;      // once it is rolled
struct Paver { bool rolling = false; double level = 0, x = 0, z = 0, wide = WIDTH, deep = DEPTH; };
double Pave(Land& land, Hot& hot, Paver& p, double x, double z, double yaw, double left, double age);      // the screed is here now. m3 of loose mix that went out of the hopper

constexpr double GRIND = 2, GRIND_LEAST = .02, GRIND_MOST = .20, GRIND_STEP = .02;      // m: how wide the drum is, and how deep it goes
struct Mill { bool rolling = false; double level = 0, x = 0, z = 0, deep = .06; };
double Grind(Land& land, Hot& hot, Mill& m, double x, double z, double yaw);      // the drum is here now. m3 of road that came off
double Heap(Land& land, double x, double z, double m3);           // grindings that fall beside the truck: a small heap. m3

double Paved(Land& land, const Rect& r, const int* materials, int n);      // how much of it has one of these on top, 0 to 1
}
