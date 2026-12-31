// 40 x 40 m of ground, or more, to try things on, and forms to put on it
#pragma once
#include "../src/mix/site.h"
#include "check.h"
#include <cmath>
#include <map>
#include <vector>
using namespace mix;
#ifndef FIELD_HALF
#define FIELD_HALF 80                                              // cells
#endif

struct Field : Land {
    struct Cell_ { float base; Layer in[4]; };
    static constexpr int HALF = FIELD_HALF;
    std::vector<Cell_> cells;
    double (*shape)(double, double);
    Field(double (*shape)(double, double) = nullptr) : cells(4 * HALF * HALF), shape(shape) {
        concrete = 7; asphalt = 8;
        for (int x = -HALF; x < HALF; x++) for (int z = -HALF; z < HALF; z++) {
            Cell_& c = *Find({ x, z });
            c = { 97 + (float)(shape ? shape(X({ x, z }), Z({ x, z })) : 0), {} };
            c.in[0] = { 0, 0, 2 }; c.in[1] = { 1, 5, 1 };
        }
    }
    Cell_* Find(At a) { return a.x < -HALF || a.z < -HALF || a.x >= HALF || a.z >= HALF ? nullptr : &cells[(size_t)((a.x + HALF) * 2 * HALF + a.z + HALF)]; }
    bool Get(double x, double z, Layer out[4], float* base) override {
        const Cell_* c = Find(Cell(x, z));
        if (c) { std::copy(c->in, c->in + 4, out); *base = c->base; }
        return c != nullptr;
    }
    bool Set(double x, double z, const Layer in[4]) override {
        Cell_* c = Find(Cell(x, z));
        if (c) std::copy(in, in + 4, c->in);
        return c != nullptr;
    }
    double Volume(int material) const {
        double v = 0;
        for (const Cell_& c : cells) for (const Layer& l : c.in) if (l.material == material) v += l.thick;
        return v * cell * cell;
    }
};
inline bool Near(double a, double b, double by = 1e-6) { return std::fabs(a - b) <= by; }

// The boards round these cells, wherever a cell of the shape has a neighbour that is none. The shape is made of blocks as long as one board
template <class F> std::vector<Board> Round(F inside, double top, int size = 0) {
    std::vector<Board> all;
    const int n = SIZES[size].lng / 25;
    for (int x = -60; x < 60; x += n) for (int z = -60; z < 60; z += n) {
        if (!inside(x, z)) continue;
        Board b;
        b.size = size; b.top = top;
        if (!inside(x + n, z)) { b.side = 0; b.line = x + n; b.from = z; all.push_back(b); }
        if (!inside(x - n, z)) { b.side = 2; b.line = x; b.from = z; all.push_back(b); }
        if (!inside(x, z + n)) { b.side = 3; b.line = z + n; b.from = x; all.push_back(b); }
        if (!inside(x, z - n)) { b.side = 1; b.line = z; b.from = x; all.push_back(b); }
    }
    return all;
}
struct Box { int x0, z0, x1, z1; bool operator()(int x, int z) const { return x >= x0 && x < x1 && z >= z0 && z < z1; } };
inline void Wait(Site& s, double seconds) { s.now += seconds; for (int i = 0; i < 60; i++) s.Settle(); }
// Everything there is: wet, and in the ground
inline double Total(const Site& s, const Field& f) { return s.Volume() + f.Volume(f.concrete); }
