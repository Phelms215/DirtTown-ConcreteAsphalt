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
double Yaw(const Board& b) { return b.askew ? b.yaw : b.side * PI / 2; }
static double Out(const Line& l, double x, double z) {             // how far on the side of its braces. A cell whose middle is right on it is on that side
    const double dx = l.x1 - l.x0, dz = l.z1 - l.z0, k = std::hypot(dx, dz);
    const double d = k > 0 ? ((x - l.x0) * dz - (z - l.z0) * dx) / k : 0;
    return std::fabs(d) < 1e-9 ? 1e-9 : d;
}
static At SideOf(const Board& b, int i, double cell, int way) {    // the nearest cell to that place on it whose middle is on this side
    const Line l = LineOf(b, cell);
    const double on = (i + .5) / Cells(b), x = l.x0 + (l.x1 - l.x0) * on, z = l.z0 + (l.z1 - l.z0) * on;
    const At mid = { (int)std::floor(x / cell), (int)std::floor(z / cell) };
    At best = mid;
    double least = 1e18;
    for (int dx = -1; dx < 2; dx++) for (int dz = -1; dz < 2; dz++) {
        const At a{ mid.x + dx, mid.z + dz };
        const double px = (a.x + .5) * cell, pz = (a.z + .5) * cell, d = std::hypot(px - x, pz - z);
        if (d < least && Out(l, px, pz) * way > 0) { least = d; best = a; }
    }
    return best;
}
At Face(const Board& b, int i, double cell) { return b.askew ? SideOf(b, i, cell, -1) : Beside(b, i, Up(b) ? -1 : 0); }
At Brace(const Board& b, int i, double cell) { return b.askew ? SideOf(b, i, cell, 1) : Beside(b, i, Up(b) ? 0 : -1); }
At End(const Board& b, int which) { return Beside(b, which ? Cells(b) : 0, 0); }
void Middle(const Board& b, double cell, double* x, double* z) {
    if (b.askew) { *x = b.x; *z = b.z; return; }
    const double on = b.line * cell, along = (b.from + Cells(b) / 2.) * cell;
    *x = AlongX(b) ? along : on;
    *z = AlongX(b) ? on : along;
}
Line LineOf(const Board& b, double cell) {
    double x, z;
    Middle(b, cell, &x, &z);
    const double half = SIZES[b.size].lng / 200., s = std::sin(Yaw(b)) * half, c = std::cos(Yaw(b)) * half;
    return { x - s, z - c, x + s, z + c };
}
bool Same(const Board& a, const Board& b) {
    if (a.size != b.size || a.askew != b.askew) return false;
    if (a.askew) return std::hypot(a.x - b.x, a.z - b.z) < .02 && std::fabs(std::remainder(a.yaw - b.yaw, 2 * PI)) < .03;
    return a.side == b.side && a.line == b.line && a.from == b.from;
}
bool Between(const Line& l, double ax, double az, double bx, double bz) {
    const double p = Out(l, ax, az), q = Out(l, bx, bz);
    if ((p > 0) == (q > 0)) return false;
    const double t = p / (p - q), x = ax + (bx - ax) * t, z = az + (bz - az) * t, dx = l.x1 - l.x0, dz = l.z1 - l.z0, k = std::hypot(dx, dz);
    const double on = ((x - l.x0) * dx + (z - l.z0) * dz) / k;
    return on >= -PAST && on <= k + PAST;
}

double Wide(int size) { return .15 + SIZES[size].high / 200.; }
static double Cut(int size) { return SIZES[size].high == 60 ? .55 : SIZES[size].high == 30 ? .32 : .30; }      // a little more than the braces, and nowhere near whole cells: so one sees by its place which end is cut
double HalfLength(int size, int cuts) { return SIZES[size].lng / 200. - GAP - cuts * Cut(size) / 2; }
Body BodyOf(const Board& b, double cell) {
    const double low = b.cut & 1 ? Cut(b.size) : 0, high = b.cut & 2 ? Cut(b.size) : 0;
    Body o;
    Middle(b, cell, &o.x, &o.z);
    o.yaw = Yaw(b);
    o.half_x = Wide(b.size) / 2; o.half_y = Height(b) / 2; o.half_z = HalfLength(b.size, (b.cut & 1) + (b.cut >> 1));
    if (b.askew) {
        const double s = std::sin(b.yaw), c = std::cos(b.yaw), on = (low - high) / 2;
        o.x += c * o.half_x + s * on; o.z += -s * o.half_x + c * on;
        return o;
    }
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

bool FromBody(int size, int cuts, double x, double z, double yaw, const Board& b, double cell) {
    if (!b.askew || b.size != size || (b.cut & 1) + (b.cut >> 1) != cuts || std::fabs(std::remainder(yaw - b.yaw, 2 * PI)) > .14) return false;
    const Body o = BodyOf(b, cell);
    return std::hypot(x - o.x, z - o.z) < .08;
}

static bool SameEdges(const Board& a, const Board& b) {
    if (a.askew || b.askew) return Same(a, b);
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
    const auto shares = [](const Board& a, At p) { return !a.askew && (End(a, 0) == p || End(a, 1) == p); };
    int best = 2 * CLOSE + 1;
    const Board was = *b;
    for (const Board& o : standing) for (int e : { 0, 1 }) {
        if (o.askew) continue;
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
static std::vector<Board> NearBy(const Board& b, const std::vector<Board>& standing, double cell) {
    std::vector<Board> near_by;
    double x, z, ox, oz;
    Middle(b, cell, &x, &z);
    for (const Board& o : standing) { Middle(o, cell, &ox, &oz); if (std::hypot(ox - x, oz - z) < 8) near_by.push_back(o); }
    return near_by;
}
static bool Meets(const Board& a, int e, const Board& b, int f, double cell) {
    if (!a.askew && !b.askew) return End(a, e) == End(b, f);
    const Line p = LineOf(a, cell), q = LineOf(b, cell);
    return std::hypot((e ? p.x1 : p.x0) - (f ? q.x1 : q.x0), (e ? p.z1 : p.z0) - (f ? q.z1 : q.z0)) < PAST;
}
// Its height on the ground there, and whether that and the others leave it room
static void Rest(Land& land, const std::vector<Board>& standing, const std::vector<Board>& near_by, Spot* out) {
    Spot& s = *out;
    Board& b = s.board;
    s.low = 1e9; s.high = -1e9;
    const auto ground = [&](At a) { const double h = High(land, a); if (!std::isfinite(h)) return false; s.low = std::min(s.low, h); s.high = std::max(s.high, h); return true; };
    bool on_map = true;
    if (b.askew) {
        const Line l = LineOf(b, land.cell);
        const double c = std::cos(b.yaw), n = -std::sin(b.yaw);
        for (int i = 0; i < Cells(b) && on_map; i++) for (double off = land.cell / 2; off < Wide(b.size) && on_map; off += land.cell) {
            const double on = (i + .5) / Cells(b);
            on_map = ground(land.Cell(l.x0 + (l.x1 - l.x0) * on + c * off, l.z0 + (l.z1 - l.z0) * on + n * off));
        }
    } else {
        const int way = Up(b) ? 1 : -1;
        for (int i = 0; i < Cells(b) && on_map; i++) for (int row = 0; (row + .5) * land.cell < Wide(b.size) && on_map; row++) {
            At a = Brace(b, i);
            (AlongX(b) ? a.z : a.x) += row * way;
            on_map = ground(a);
        }
    }
    if (!on_map) { s.why = "That is off the map"; b.top = s.low = s.high = 0; return; }
    const double tall = Height(b), own = s.high + tall;
    b.top = own;
    double best = tall * LEVEL + 1e-9;                             // level with the board it meets, or with the slab it joins
    const auto level = [&](double top) { if (const double off = std::fabs(top - own); off < best) { best = off; b.top = top; } };
    for (const Board& o : near_by) for (int k = 0; k < 4; k++) if (Meets(b, k & 1, o, k >> 1, land.cell)) level(o.top);
    if (b.top == own && land.concrete >= 0) {
        const Line l = LineOf(b, land.cell);
        for (int e : { 0, 1 }) for (int k = 0; k < 4; k++) {
            const double x = (e ? l.x1 : l.x0) + (k & 1 ? -.5 : .5) * land.cell, z = (e ? l.z1 : l.z0) + (k >> 1 ? -.5 : .5) * land.cell;
            if (On(land, land.Cell(x, z)) == land.concrete) level(High(land, land.Cell(x, z)));
        }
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
            if (s.why.empty() || !Meets(o, e, b, mine, land.cell) || std::fabs(std::sin(Yaw(o) - Yaw(b))) < .1 || o.cut & (1 << e)) continue;
            o.cut |= 1 << e;
            if (!fits(o)) continue;
            std::vector<Board> then = near_by;
            for (Board& k : then) if (SameEdges(k, o)) k = o;
            if (Room(&b, then, land.cell)) { s.why.clear(); s.gives = (int)i; s.gives_cut = o.cut; }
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
    const std::vector<Board> near_by = NearBy(b, standing, land.cell);
    Meet(&b, near_by);
    Rest(land, standing, near_by, &s);
    return s;
}

// ---- at any angle
constexpr double SQUARE = 3 * PI / 180;                            // so close to square with something it goes square with it
constexpr double DRAWN = .4, BENDS = 8 * PI / 180;                 // m from an end of it to what draws it there, and how far it turns to meet something with the other
constexpr double SPARE = .045;                                     // m two ends may be apart and still count as closed: under PAST
static Dot Tip(const Board& b, int e) { const double l = SIZES[b.size].lng / 200. * (e ? 1 : -1); return { b.x + std::sin(b.yaw) * l, b.z + std::cos(b.yaw) * l }; }
static void Swing(Board* b, int e, Dot at, double yaw) {           // so that this end of it is there
    const double l = SIZES[b->size].lng / 200. * (e ? -1 : 1);
    b->yaw = yaw; b->x = at.x + std::sin(yaw) * l; b->z = at.z + std::cos(yaw) * l;
}
// The place on the inner face of a board that is nearest to there. false: that is past its ends
static bool Against(const Line& l, Dot p, Dot* on) {
    const double dx = l.x1 - l.x0, dz = l.z1 - l.z0, k = dx * dx + dz * dz, t = ((p.x - l.x0) * dx + (p.z - l.z0) * dz) / k;
    if (t < 0 || t > 1) return false;
    *on = { l.x0 + dx * t, l.z0 + dz * t };
    return true;
}
Spot StandAt(Land& land, const std::vector<Board>& standing, int size, double yaw, double x, double z) {
    Spot s;
    Board& b = s.board;
    b.size = size; b.askew = true; b.x = x; b.z = z; b.yaw = std::remainder(yaw, 2 * PI);
    const double lng = SIZES[size].lng / 100.;
    const std::vector<Board> near_by = NearBy(b, standing, land.cell);
    double off = SQUARE;
    const auto square = [&](double to, double at) { const double d = std::fabs(std::remainder(at - to, PI / 2)); return d; };
    double goes = b.yaw;
    if (const double d = square(0, b.yaw); d < off) { off = d; goes = b.yaw - std::remainder(b.yaw, PI / 2); }
    for (const Board& o : near_by) {
        double ox, oz;
        Middle(o, land.cell, &ox, &oz);
        if (!o.askew || std::hypot(ox - x, oz - z) > 5) continue;
        if (const double d = square(o.yaw, b.yaw); d < off) { off = d; goes = b.yaw - std::remainder(b.yaw - o.yaw, PI / 2); }
    }
    b.yaw = std::remainder(goes, 2 * PI);
    // an end of it to the end of another, else against a face
    std::vector<Line> lines;
    for (const Board& o : near_by) lines.push_back(LineOf(o, land.cell));
    int held = -1, by = -1;
    double least = DRAWN;
    Dot to{};
    for (int e : { 0, 1 }) for (size_t i = 0; i < lines.size(); i++) for (const Dot p : { Dot{ lines[i].x0, lines[i].z0 }, Dot{ lines[i].x1, lines[i].z1 } }) {
        int shared = 0;                                            // two meet there already
        for (const Line& l : lines) shared += std::hypot(l.x0 - p.x, l.z0 - p.z) < PAST || std::hypot(l.x1 - p.x, l.z1 - p.z) < PAST;
        const Dot t = Tip(b, e);
        if (const double d = std::hypot(t.x - p.x, t.z - p.z); shared < 2 && d < least) { least = d; held = e; by = (int)i; to = p; }
    }
    if (held < 0) for (int e : { 0, 1 }) for (size_t i = 0; i < lines.size(); i++) {
        Dot on; const Dot t = Tip(b, e);
        if (std::fabs(std::sin(b.yaw - Yaw(near_by[i]))) < .3 || !Against(lines[i], t, &on)) continue;
        if (const double d = std::hypot(t.x - on.x, t.z - on.z); d < least) { least = d; held = e; by = (int)i; to = on; }
    }
    if (held >= 0) {
        Swing(&b, held, to, b.yaw);
        const Dot far_end = Tip(b, !held);
        const double was = b.yaw;
        double bend = BENDS, turned = b.yaw;
        const auto aim = [&](Dot p) {                              // turned so that its other end points there
            const double d = held ? std::atan2(to.x - p.x, to.z - p.z) : std::atan2(p.x - to.x, p.z - to.z);
            if (const double by_ = std::fabs(std::remainder(d - was, 2 * PI)); by_ < bend) { bend = by_; turned = d; }
        };
        for (size_t i = 0; i < lines.size(); i++) for (const Dot p : { Dot{ lines[i].x0, lines[i].z0 }, Dot{ lines[i].x1, lines[i].z1 } })
            if ((int)i != by && std::fabs(std::hypot(p.x - to.x, p.z - to.z) - lng) < SPARE && std::hypot(p.x - far_end.x, p.z - far_end.z) < DRAWN) aim(p);
        if (bend >= BENDS) for (size_t i = 0; i < lines.size(); i++) {      // where a circle round the end that is held cuts the face of another
            const Line& l = lines[i];
            const double dx = l.x1 - l.x0, dz = l.z1 - l.z0, fx = l.x0 - to.x, fz = l.z0 - to.z, a = dx * dx + dz * dz, h = fx * dx + fz * dz, root = h * h - a * (fx * fx + fz * fz - lng * lng);
            if ((int)i == by || root < 0) continue;
            for (int k : { -1, 1 }) if (const double t = (-h + k * std::sqrt(root)) / a; t >= 0 && t <= 1) aim({ l.x0 + dx * t, l.z0 + dz * t });
        }
        if (bend < BENDS) Swing(&b, held, to, std::remainder(turned, 2 * PI));
    }
    // square to the map and on its lines: then it is one of the others, and the concrete against it needs no cutting
    if (std::fabs(std::remainder(b.yaw, PI / 2)) < 1e-6) {
        const int side = (int)((std::lround(b.yaw / (PI / 2)) % 4 + 4) % 4);
        const bool x_way = side & 1;
        const double across = (x_way ? b.z : b.x) / land.cell, low = (x_way ? b.x : b.z) / land.cell - Cells(b) / 2.;
        const bool on_lines = std::fabs(across - std::round(across)) < 1e-6 && std::fabs(low - std::round(low)) < 1e-6;
        if (held < 0) return Stand(land, standing, size, side, x, z);
        if (on_lines) { b.askew = false; b.side = side; b.line = (int)std::lround(across); b.from = (int)std::lround(low); b.x = b.z = b.yaw = 0; }
    }
    Rest(land, standing, near_by, &s);
    return s;
}
}
