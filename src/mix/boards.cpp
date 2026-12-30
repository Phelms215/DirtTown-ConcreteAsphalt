#include "boards.h"
#include <algorithm>
#include <cstdio>

namespace mix {
constexpr double GAP = .01;                                        // between the ends of two bodies in a row, on each side
constexpr double SHORTEST = .10;                                   // half of the shortest body that still stands
constexpr double LEVEL = .5;                                       // of its height the ground under a board may be out, and its top off its neighbour's
constexpr int CLOSE = 2;                                           // cells from the end of a board to the end it is drawn to

int SizeNamed(const std::string& name) {
    for (int i = 0; i < SIZE_COUNT; i++) if (name == std::to_string(SIZES[i].high) + "x" + std::to_string(SIZES[i].lng)) return i;
    return -1;
}
static At Beside(const Board& b, int i, int off) { return AlongX(b) ? At{ b.from + i, b.line + off } : At{ b.line + off, b.from + i }; }
static bool Up(const Board& b) { return b.side == 0 || b.side == 3; }      // its braces are toward the higher numbers
At Face(const Board& b, int i) { return Beside(b, i, Up(b) ? -1 : 0); }
At Brace(const Board& b, int i) { return Beside(b, i, Up(b) ? 0 : -1); }
At End(const Board& b, int which) { return Beside(b, which ? Cells(b) : 0, 0); }
void Middle(const Board& b, double cell, double* x, double* z) {
    const double on = b.line * cell, along = (b.from + Cells(b) / 2.) * cell;
    *x = AlongX(b) ? along : on;
    *z = AlongX(b) ? on : along;
}

double Wide(int size) { return .15 + SIZES[size].high / 200.; }
static double Cut(int size) { return SIZES[size].high == 60 ? .55 : SIZES[size].high == 30 ? .32 : .30; }      // a little more than the braces, and nowhere near whole cells: so one sees by its place which end is cut
double HalfLength(int size, int cuts) { return SIZES[size].lng / 200. - GAP - cuts * Cut(size) / 2; }
Body BodyOf(const Board& b, double cell) {
    const double low = b.cut & 1 ? Cut(b.size) : 0, high = b.cut & 2 ? Cut(b.size) : 0;
    Body o;
    Middle(b, cell, &o.x, &o.z);
    o.yaw = b.side * PI / 2;
    o.half_x = Wide(b.size) / 2; o.half_y = Height(b) / 2; o.half_z = HalfLength(b.size, (b.cut & 1) + (b.cut >> 1));
    (AlongX(b) ? o.z : o.x) += Up(b) ? o.half_x : -o.half_x;
    (AlongX(b) ? o.x : o.z) += (low - high) / 2;
    return o;
}
bool FromBody(int size, int cuts, double x, double y, double z, double yaw, double cell, Board* out) {
    const long quarter = std::lround(yaw / (PI / 2));
    if (std::fabs(yaw - (double)quarter * PI / 2) > .14) return false;
    Board b;
    b.size = size; b.side = (int)((quarter % 4 + 4) % 4); b.top = y + Height(b) / 2;
    double best = .08;
    for (int cut = 0; cut < 4; cut++) {
        if ((cut & 1) + (cut >> 1) != cuts) continue;
        b.cut = cut; b.line = b.from = 0;
        const Body at = BodyOf(b, cell);                           // of one at the middle of the map: how many cells off is it
        const double dx = (x - at.x) / cell, dz = (z - at.z) / cell, nx = std::round(dx), nz = std::round(dz);
        const double off = std::max(std::fabs(dx - nx), std::fabs(dz - nz)) * cell;
        if (off >= best) continue;
        best = off;
        *out = b;
        out->line = (int)(AlongX(b) ? nz : nx);
        out->from = (int)(AlongX(b) ? nx : nz);
    }
    return best < .08;
}

static bool SameEdges(const Board& a, const Board& b) {
    return AlongX(a) == AlongX(b) && a.line == b.line && a.from < b.from + Cells(b) && b.from < a.from + Cells(a);
}
static bool Taken(const Board& b, const std::vector<Board>& standing) {
    return std::any_of(standing.begin(), standing.end(), [&](const Board& o) { return SameEdges(b, o); });
}
static double Litres(const Body& o) { return 8000 * o.half_x * o.half_y * o.half_z * SOLID; }
static bool Room(Board* b, const std::vector<Board>& standing, double cell) {      // round an inner corner the braces of two boards would meet
    for (int cut : { 0, 1, 2, 3 }) {
        b->cut = cut;
        const Body body = BodyOf(*b, cell);
        if (body.half_z < SHORTEST || Litres(body) < LITRES) continue;
        if (std::none_of(standing.begin(), standing.end(), [&](const Board& o) { return Depth(RectOf(body), RectOf(BodyOf(o, cell))) > .004; })) return true;
    }
    b->cut = 0;
    return false;
}
// The least move that brings one of its ends to the free end of another
static void Meet(Board* b, const std::vector<Board>& standing) {
    const auto shares = [](const Board& a, At p) { return End(a, 0) == p || End(a, 1) == p; };
    int best = 2 * CLOSE + 1;
    const Board was = *b;
    for (const Board& o : standing) for (int e : { 0, 1 }) {
        const At p = End(o, e);
        if (std::count_if(standing.begin(), standing.end(), [&](const Board& k) { return shares(k, p); }) > 1) continue;
        for (int mine : { 0, 1 }) {
            const At q = End(was, mine);
            const int dx = p.x - q.x, dz = p.z - q.z, far_off = std::abs(dx) + std::abs(dz);
            if (std::abs(dx) > CLOSE || std::abs(dz) > CLOSE || far_off >= best) continue;
            Board moved = was;
            moved.line += AlongX(was) ? dz : dx;
            moved.from += AlongX(was) ? dx : dz;
            if (Taken(moved, standing)) continue;
            best = far_off;
            *b = moved;
        }
    }
}
Spot Stand(Land& land, const std::vector<Board>& standing, int size, int side, double x, double z) {
    Spot s;
    Board& b = s.board;
    b.size = size; b.side = side;
    const double across = AlongX(b) ? z : x, along = AlongX(b) ? x : z;
    b.line = (int)std::lround(across / land.cell);
    b.from = (int)std::lround(along / land.cell - Cells(b) / 2.);
    std::vector<Board> near_by;
    for (const Board& o : standing) {
        const At p = End(o, 0), q = End(b, 0);
        if (std::abs(p.x - q.x) < 32 && std::abs(p.z - q.z) < 32) near_by.push_back(o);
    }
    Meet(&b, near_by);

    s.low = 1e9; s.high = -1e9;
    const int out = b.side == 0 || b.side == 3 ? 1 : -1;
    for (int i = 0; i < Cells(b); i++) for (int row = 0; (row + .5) * land.cell < Wide(size); row++) {
        At a = Brace(b, i);
        (AlongX(b) ? a.z : a.x) += row * out;
        const double h = High(land, a);
        if (!std::isfinite(h)) { s.why = "That is off the map"; b.top = s.low = s.high = 0; return s; }
        s.low = std::min(s.low, h); s.high = std::max(s.high, h);
    }
    const double tall = Height(b), own = s.high + tall;
    b.top = own;
    double best = tall * LEVEL + 1e-9;                             // level with the board it meets, or with the slab it joins
    const auto level = [&](double top) { if (const double off = std::fabs(top - own); off < best) { best = off; b.top = top; } };
    for (const Board& o : near_by) for (int k = 0; k < 4; k++) if (End(b, k & 1) == End(o, k >> 1)) level(o.top);
    if (b.top == own && land.concrete >= 0) for (int e : { 0, 1 }) for (int k = 0; k < 4; k++) {
        const At p = End(b, e), a = { p.x - (k & 1), p.z - (k >> 1) };
        if (On(land, a) == land.concrete) level(High(land, a));
    }

    char why[96];
    if (Taken(b, near_by)) s.why = "A board stands there already";
    else if (s.high - s.low > tall * LEVEL) {
        snprintf(why, sizeof why, tall < .5 ? "The ground is %.0f cm out of level here. Dig it level, or use higher boards" : "The ground is %.0f cm out of level here. Dig it level first", std::ceil((s.high - s.low) * 100));
        s.why = why;
    } else if (!Room(&b, near_by, land.cell)) {                     // too short to give way itself: then the other one does
        const auto fits = [&](const Board& o) {
            const Body body = BodyOf(o, land.cell);
            return body.half_z >= SHORTEST && Litres(body) >= LITRES && std::none_of(near_by.begin(), near_by.end(), [&](const Board& k) { return !SameEdges(k, o) && Depth(RectOf(body), RectOf(BodyOf(k, land.cell))) > .004; });
        };
        s.why = Cells(b) * land.cell < .9 ? "The braces of another board are in the way. Use a longer board at this corner" : "The braces of another board are in the way";
        for (size_t i = 0; i < standing.size() && !s.why.empty(); i++) for (int mine : { 0, 1 }) for (int e : { 0, 1 }) {
            Board o = standing[i];
            if (s.why.empty() || End(o, e) != End(b, mine) || AlongX(o) == AlongX(b) || o.cut & (1 << e)) continue;
            o.cut |= 1 << e;
            if (!fits(o)) continue;
            std::vector<Board> then = near_by;
            for (Board& k : then) if (SameEdges(k, o)) k = o;
            if (Room(&b, then, land.cell)) { s.why.clear(); s.gives = (int)i; s.gives_cut = o.cut; }
        }
    }
    return s;
}
}
