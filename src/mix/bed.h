// What lies in the bed of a truck. To the game it is a small ground of its own: cells with four layers each.
// Any truck with a bed can haul hot mix and grindings, ours or not.
#pragma once
#include <cstdint>
#include "paving.h"
#include <vector>

namespace mix {
struct BedCell { float base = 0; uint8_t mat[4] = {}; float thick[4] = {}; };      // base: height of the floor there. A material's upper three bits are a state of the game's own
struct Bed {
    int nx = 0, nz = 0;
    double dx = 0, dz = 0;                                         // m: how large one cell is
    std::vector<BedCell> cells;
    double tilt = 0;                                               // degrees, against level ground
    bool placed = false;                                           // the next ones are known: where it is, which way its three axes point, and where on it the first cell begins
    double at[3] = {}, x[3] = {}, y[3] = {}, z[3] = {}, from[2] = {};
    std::vector<double> dust;                                      // m3 of each material that lies in no cell yet
};
double Volume(const Bed& b);
double Volume(const Bed& b, int material);
bool Hauls(const Bed& b);                                          // large enough for a truck's. The game counts buckets as beds too
double Holds(const Bed& b);                                        // m3 of loose material we fill it with, heaped a little
double Lade(Bed& b, int material, double m3);                      // spreads it level on what is there. How much went in: no more than it holds
bool StandsAt(const Bed& b, Rect* r);                                // the ground under it. false: we do not know where it is
std::vector<Tile> Top(const Bed& b);                               // the load as one sees it, in the bed's own directions. Cells: x across, z along
double Take(Bed& b, int material, double m3);                      // how much came out
}
