// Boards that stand on edge as the side of a form. They stand on the lines between the ground's cells, square to them, and are a whole
// number of cells long. The braces are on one side, the concrete comes against the other.
#pragma once
#include "ground.h"
#include <vector>

namespace mix {
struct Size { int high, lng; };                                    // cm
constexpr Size SIZES[] = { { 15, 50 }, { 15, 100 }, { 15, 200 }, { 15, 300 }, { 30, 50 }, { 30, 100 }, { 30, 200 }, { 30, 300 }, { 60, 100 }, { 60, 200 } };
constexpr int SIZE_COUNT = sizeof SIZES / sizeof *SIZES;
int SizeNamed(const std::string& name);                            // "15x200". -1: none of these

struct Board {
    int size = 0;
    int side = 0;                                                  // where its braces are: +x, -z, -x, +z. Its yaw is that many quarter turns
    int line = 0, from = 0;                                        // the line it stands on, and the first cell along it
    double top = 0;                                                // height of its upper edge
    int cut = 0;                                                   // 1, 2: its body stops short of its low, its high end, for the braces round that corner
};
inline bool AlongX(const Board& b) { return b.side & 1; }
inline double Height(const Board& b) { return SIZES[b.size].high / 100.; }
inline int Cells(const Board& b) { return SIZES[b.size].lng / 25; }
At Face(const Board& b, int i);                                    // the i-th cell on the side of the concrete
At Brace(const Board& b, int i);                                   // and on the side of the braces
At End(const Board& b, int which);                                 // 0, 1: the corner of the cells where it ends
void Middle(const Board& b, double cell, double* x, double* z);    // of its inner face

// What stands there to the game: the board and its braces as one wedge
struct Body { double x = 0, z = 0, yaw = 0, half_x = 0, half_y = 0, half_z = 0; };
constexpr double PLANK = .04, PLYWOOD = .056;                      // how thick they are
inline double Thick(int size) { return SIZES[size].high == 60 ? PLYWOOD : PLANK; }
constexpr double LITRES = 13.6, SOLID = .97;                        // the game makes no loose piece under 13 litres. SOLID: what its slightly rounded ends leave of a box
double Wide(int size);                                             // from the inner face to the end of the braces, as the models have it
Body BodyOf(const Board& b, double cell);
inline Rect RectOf(const Body& b) { return { b.x, b.z, b.yaw, b.half_x, b.half_z }; }
double HalfLength(int size, int cuts);                             // of a body with this many ends cut. 0 or less: there is none
bool FromBody(int size, int cuts, double x, double y, double z, double yaw, double cell, Board* out);      // false: it stands askew

// Where a board held at x, z would stand: its end meets the end of one near it, its top is level with that one
struct Spot { Board board; double low = 0, high = 0; std::string why;     int gives = -1, gives_cut = 0;                                 // the one of `standing` round an inner corner that has to be put up again with this cut, first
};      // of the ground under it. why: "" when it can stand there
Spot Stand(Land& land, const std::vector<Board>& standing, int size, int side, double x, double z);
}
