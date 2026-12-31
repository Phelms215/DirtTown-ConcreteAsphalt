#include "forms.h"
#include "company.h"
#include "pieces.h"
#include "work.h"
#include <algorithm>
#include <cmath>

using namespace host;
namespace forms {
static std::vector<mix::Board> all;
static std::vector<double> lows;                                   // of the ground under each
static int side = 0;                                               // the one that is toward the player
static work::Turner turner;
static struct { mix::Spot spot; bool ok = false; unsigned at = 0; } ghost;      // the picture of where it will stand
static int fits = -1, cut = -1, nothing = -1;

const std::vector<mix::Board>& All() { return all; }
using mix::Same;
static double Low(const mix::Board& b) {
    double low = b.top - mix::Height(b);
    for (int i = 0; i < mix::Cells(b); i++) for (const mix::At a : { mix::Brace(b, i, land.cell), mix::Face(b, i, land.cell) })
        if (const double h = mix::High(land, a); std::isfinite(h)) low = std::min(low, h);
    return std::max(low, b.top - mix::Height(b) * 1.4);
}
static void Now(std::vector<mix::Board> standing) {
    all = std::move(standing);
    lows.clear();
    for (const mix::Board& b : all) lows.push_back(Low(b));
    ground.Boards(all);
}
void Open(const std::vector<mix::Board>& saved) {
    ghost = {}; turner = {};
    fits = Model("stake_fits.mesh"); cut = Model("stake_cut.mesh"); nothing = Model("nothing.mesh");
    Now(saved);
}

// ---- which boards stand. The loose pieces say so: one that was knocked over holds nothing
static bool Stands(size_t rock, mix::Board* b) {
    int size, cuts;
    Pose p;
    if (!pieces::Variant(rock, &size, &cuts) || !game::RockAt(site, rock, &p) || p.y[1] < .95f) return false;
    for (const mix::Board& o : all) if (o.askew && mix::FromBody(size, cuts, p.at[0], p.at[2], std::atan2(p.z[0], p.z[2]), o, land.cell)) {
        *b = o;
        b->top = p.at[1] + mix::Height(o) / 2;
        return true;
    }
    return mix::FromBody(size, cuts, p.at[0], p.at[1], p.at[2], std::atan2(p.z[0], p.z[2]), land.cell, b);
}
// Its stakes hold it: pushed a little out of its place it still counts, and goes back there as soon as nothing is in the way
constexpr double GIVES = .22, TURNS = .26;                         // m and radians
static std::string InWay(const mix::Board& b, double low, int but = -1, bool sure = true);
static bool Shifted(size_t rock, const mix::Board& b) {
    int size, cuts;
    Pose p;
    if (!pieces::Variant(rock, &size, &cuts) || size != b.size || !game::RockAt(site, rock, &p) || p.y[1] < .9f) return false;
    const mix::Body o = mix::BodyOf(b, land.cell);
    return std::hypot(p.at[0] - o.x, p.at[2] - o.z) < GIVES && std::fabs(p.at[1] - (b.top - mix::Height(b) / 2)) < .3 && std::fabs(std::remainder(std::atan2(p.z[0], p.z[2]) - o.yaw, 2 * mix::PI)) < TURNS;
}
static double High(const mix::Board& b) {                          // what it rests on
    double high = -1e9;
    for (int i = 0; i < mix::Cells(b); i++) if (const double h = mix::High(land, mix::Brace(b, i, land.cell)); std::isfinite(h)) high = std::max(high, h);
    return high;
}
static void Back(size_t rock, const mix::Board& b) {
    static std::vector<std::pair<mix::Board, unsigned>> done;      // and when. What pushes it out again at once has its way
    std::erase_if(done, [](const auto& d) { return ticks - d.second > 600; });
    if (std::any_of(done.begin(), done.end(), [&](const auto& d) { return Same(d.first, b); })) return;
    if (!InWay(b, Low(b), (int)rock).empty() || !game::RemoveRock(site, rock)) return;
    done.push_back({ b, ticks });
    if (pieces::PutBoard(b, High(b))) return;
    double x, z;
    mix::Middle(b, land.cell, &x, &z);
    const double at[3] = { x, b.top - mix::Height(b), z };
    pieces::Put(b.size, at, mix::Yaw(b));
}
// One that a machine knocked over and that has come to rest is an ordinary board again: light, flat, and it can be picked up
static bool Fallen(size_t rock) {
    static struct { double at[3]; unsigned since, seen; } lies[16];
    int size, cuts;
    Pose p;
    if (!pieces::Variant(rock, &size, &cuts) || !game::RockAt(site, rock, &p)) return false;
    auto* e = std::find_if(std::begin(lies), std::end(lies), [&](const auto& l) { return l.seen && ticks - l.seen < 60 && std::hypot(l.at[0] - p.at[0], l.at[1] - p.at[1], l.at[2] - p.at[2]) < .02; });
    if (e == std::end(lies)) {
        e = std::min_element(std::begin(lies), std::end(lies), [](const auto& a, const auto& b) { return a.seen < b.seen; });
        *e = { { p.at[0], p.at[1], p.at[2] }, ticks, ticks };
    }
    e->seen = ticks;
    if (ticks - e->since < 120 || !game::RemoveRock(site, rock)) return false;
    *e = {};
    const double h = mix::High(land, land.Cell(p.at[0], p.at[2])), at[3] = { p.at[0], std::isfinite(h) ? std::max(h, p.at[1] - .15) : p.at[1] - .15, p.at[2] };
    pieces::Put(size, at, std::atan2(p.z[0], p.z[2]));
    return true;
}
static void Scan() {
    std::vector<mix::Board> now;
    std::vector<size_t> stand;
    bool same = true;
    int back = -1;
    mix::Board goes;
    const int in_arms = game::Carried(site);
    for (const size_t i : game::Pieces(site)) {
        mix::Board b;
        if ((int)i == in_arms || !Stands(i, &b)) continue;
        const auto was = std::find_if(all.begin(), all.end(), [&](const mix::Board& o) { return Same(o, b); });
        if (was != all.end() && std::fabs(was->top - b.top) < mix::Height(b) * .4 + .05) b = *was;      // its top is where it was put, whatever ground it sits on
        else same = false;
        now.push_back(b);
        stand.push_back(i);
        Pose p;
        const mix::Body o = mix::BodyOf(b, land.cell);
        if (was != all.end() && game::RockAt(site, i, &p) && std::hypot(p.at[0] - o.x, p.at[2] - o.z) > .03) { back = (int)i; goes = b; }
    }
    if (now.size() < all.size()) for (const mix::Board& o : std::vector<mix::Board>(all)) {
        if (std::any_of(now.begin(), now.end(), [&](const mix::Board& b) { return Same(o, b); })) continue;
        for (const size_t i : game::Pieces(site)) {
            if ((int)i == in_arms || std::find(stand.begin(), stand.end(), i) != stand.end() || !Shifted(i, o)) continue;
            now.push_back(o);
            stand.push_back(i);
            back = (int)i; goes = o;                               // one at a time: the others get new numbers when it goes
            break;
        }
    }
    if (back >= 0) Back((size_t)back, goes);
    else for (const size_t i : game::Pieces(site)) if ((int)i != in_arms && std::find(stand.begin(), stand.end(), i) == stand.end() && Fallen(i)) break;
    if (!same || now.size() != all.size()) Now(std::move(now));
}
// Lifted with the game's own key: it is a flat board then, or it goes back when wet concrete leans on it
static void Lifted(int rock) {
    int size, cuts;
    if (rock < 0 || !pieces::Variant((size_t)rock, &size, &cuts)) return;
    std::vector<mix::Board> left;                                  // which one it was: the one that is no longer in its place
    for (const size_t i : game::Pieces(site)) if (mix::Board b; (int)i != rock && Stands(i, &b)) left.push_back(b);
    const auto was = std::find_if(all.begin(), all.end(), [&](const mix::Board& b) {
        return b.size == size && std::none_of(left.begin(), left.end(), [&](const mix::Board& o) { return Same(o, b); }); });
    pieces::UseUp();
    if (was != all.end() && ground.Leans(*was) > 0) {
        ml->Toast("The concrete against it is still wet. The board stays");
        if (pieces::PutBoard(*was, High(*was))) return;
    }
    if (!pieces::TakeUp(size)) {
        const double at[3] = { me[0] + ahead[0], me[1] - .5, me[2] + ahead[1] };
        pieces::Put(size, at, std::atan2(ahead[1], -ahead[0]));
    }
    Scan();
}
void Tick() {
    if (carried >= 0) Lifted(carried);
    if (ticks % 15 == 0) Scan();
}

// ---- standing one up
// The rocks near the player. To ask all ten thousand where they lie takes too long for each tick, so they are gone through over 20 of them
static const std::vector<size_t>& Close() {
    constexpr double ROUND = 12, WALKS = 4;                        // m. A board stands up to 3 m off, and InWay looks 4 m round it
    static std::vector<size_t> found, next;
    static size_t upto = 0;
    static unsigned last = 0;
    static double from[2], began[2];                               // where the player was
    const size_t n = game::Rocks(site);
    const auto off = [](double x, double z) { return std::hypot(me[0] - x, me[2] - z); };
    const bool all_now = ticks - last > 2 || off(from[0], from[1]) > WALKS;
    if (all_now) { next.clear(); upto = 0; }
    if (!upto) { began[0] = me[0]; began[1] = me[2]; }
    for (const size_t end = all_now ? n : std::min(n, upto + n / 20 + 1); upto < end; upto++)
        if (Pose p; game::RockAt(site, upto, &p) && off(p.at[0], p.at[2]) < ROUND) next.push_back(upto);
    if (upto >= n) { found.swap(next); next.clear(); upto = 0; from[0] = began[0]; from[1] = began[1]; }
    last = ticks;
    return found;
}
static std::string InWay(const mix::Board& b, double low, int but, bool sure) {      // but: not this loose piece. sure: all rocks are asked, not only those Close knows of
    mix::Rect r = mix::RectOf(mix::BodyOf(b, land.cell));
    if (mix::Depth(r, { me[0], me[2], 0, .2, .2 }) > 0) return "You stand in the way";
    if (ground.Under(r)) return "Wet concrete is in the way";
    const int in_arms = game::Carried(site);
    const std::vector<size_t>* close = sure ? nullptr : &Close();
    for (size_t k = 0, n = close ? close->size() : game::Rocks(site); k < n; k++) {
        const size_t i = close ? (*close)[k] : k;
        Pose p; game::Half h; double from, to; mix::Board o;
        if ((int)i == in_arms || (int)i == but || !game::RockHalf(site, i, &h) || !game::RockAt(site, i, &p)) continue;
        if (std::hypot(p.at[0] - r.x, p.at[2] - r.z) > r.half_l + r.half_w + 3) continue;
        if (Stands(i, &o)) continue;                               // those it fits in with
        const mix::Rect at = RockRect(p, h, &from, &to);
        if (to < low + .03 || from > b.top || mix::Depth(r, at) < .02) continue;
        const int kind = pieces::KindOf(i);
        int size, cuts;
        return kind >= 0 ? pieces::Title(kind) + " lies in the way" : pieces::Variant(i, &size, &cuts) ? "A board that fell over is in the way" : "Something loose lies in the way";
    }
    for (size_t i = 0; i < game::Machines(site); i++) {
        mix::Rect at; double from;
        if (MachineRect(i, &at, &from) && std::fabs(from - low) < 3 && mix::Depth(r, at) > .02) return "A machine is in the way";
    }
    return "";
}
static double Toward(double square) {                              // the braces are on the player's side. It holds on to what it was while two are as good
    const auto fits_ = [&](int k) { const double yaw = square + k * mix::PI / 2; return -ahead[0] * std::cos(yaw) + ahead[1] * std::sin(yaw) + (k == side ? .15 : 0); };
    int best = side;
    for (int k = 0; k < 4; k++) if (fits_(k) > fits_(best)) best = k;
    side = best;
    return square + side * mix::PI / 2;
}
void Held(int size, HandHeld* h) {
    const bool open = company::WindowOpen();
    double x, z, bx, bz;
    Aim(3, &x, &z);
    const double square = turner.Square(work::Lies(x, z, &bx, &bz));
    turner.Step(h->smooth_held && !open, Toward(square));
    ghost.spot = turner.set || square != 0 ? mix::StandAt(land, all, size, turner.yaw, x, z) : mix::Stand(land, all, size, side, x, z);
    const int degrees = ((int)std::lround(mix::Yaw(ghost.spot.board) * 180 / mix::PI) % 360 + 360) % 360;
    std::string why = ghost.spot.why;
    if (why.empty()) why = InWay(ghost.spot.board, ghost.spot.low, -1, h->work_pressed != 0);
    ghost.ok = why.empty(); ghost.at = ticks;
    Card(pieces::Title(size).c_str(), !ghost.ok ? why : turner.set || square != 0 ? Says("Turned to %d degrees. Look where it is to stand", degrees) : "Look where it is to stand", ghost.ok ? "Stand it there" : nullptr, "Turn it. Hold to turn it slowly");
    if (!h->work_pressed || open || !work::Ready()) return;
    if (!ghost.ok) { ml->Toast(why.c_str()); return; }
    std::vector<mix::Board> now = all;
    if (const int g = ghost.spot.gives; g >= 0 && (size_t)g < now.size()) {      // the one round the corner gets out of its way
        for (const size_t r : game::Pieces(site)) if (mix::Board o; Stands(r, &o) && Same(o, now[(size_t)g])) { game::RemoveRock(site, r); break; }
        now[(size_t)g].cut = ghost.spot.gives_cut;
        pieces::PutBoard(now[(size_t)g], High(now[(size_t)g]));
    }
    if (!pieces::PutBoard(ghost.spot.board, ghost.spot.high)) { ml->Toast("There is no room for it there"); return; }
    pieces::UseUp();
    ghost.at = 0;
    now.push_back(ghost.spot.board);
    Now(std::move(now));
    work::Changed();
}

// ---- empty hands
static int Near(double* off) {                                     // the board one looks at
    double x, z;
    Aim(2.2, &x, &z);
    int best = -1;
    *off = .5;
    for (size_t i = 0; i < all.size(); i++) {
        const mix::Rect r = mix::RectOf(mix::BodyOf(all[i], land.cell));
        const double s = std::sin(r.yaw), c = std::cos(r.yaw), dx = x - r.x, dz = z - r.z, mx = me[0] - r.x, mz = me[2] - r.z;
        const auto away = [&](double px, double pz) { return std::hypot(std::max(0., std::fabs(px * c - pz * s) - r.half_w), std::max(0., std::fabs(px * s + pz * c) - r.half_l)); };
        if (std::fabs(me[1] - .9 - all[i].top) > 2 || away(mx, mz) > 2) continue;
        if (const double d = away(dx, dz); d < *off) { *off = d; best = (int)i; }
    }
    return best;
}
static std::string State(const mix::Board& b) {                    // of the form it belongs to
    const mix::Form* f = nullptr;
    for (int i = 0; i < mix::Cells(b) && !f; i++) f = ground.FormAt(mix::Face(b, i, land.cell));
    for (int i = 0; i < mix::Cells(b) && !f; i++) f = ground.FormAt(mix::Brace(b, i, land.cell));
    double x, z;
    mix::Middle(b, land.cell, &x, &z);                             // a cell that has all of its concrete, also beside a board that stands askew
    const double in = land.cell * (b.askew ? 1.3 : .5), yaw = mix::Yaw(b);
    const mix::At mid = land.Cell(x - std::cos(yaw) * in + std::sin(yaw) * .1, z + std::sin(yaw) * in + std::cos(yaw) * .1);
    const bool hard_there = land.concrete >= 0 && mix::On(land, mid) == land.concrete;
    double age = 0;
    if (!f && hard_there && mix::High(land, mid) > b.top - .04) return "The slab is hard. The boards can go";
    if (!f) return ground.Leans(b) > 0 ? "Wet concrete lies against it" : "The form is not closed: concrete runs out of it";
    const double room = ground.Room(*f), holds = ground.Holds(*f, &age);
    if (holds <= 0 && hard_there) return Says("Hard, but not full. It takes %.2f m3 more", room);
    if (holds <= 0) return Says("The form is closed. It takes %.2f m3", room);
    const std::string hard = "hard in " + In(ground.sets - age);
    return room < .005 ? "The form is full, " + hard : Says("%.2f of %.2f m3 are in, ", holds, holds + room) + hard;
}
bool Empty(bool can_press) {
    double off;
    const int i = Near(&off);
    if (i < 0) return false;
    const mix::Board b = all[(size_t)i];
    const double wet = ground.Leans(b);
    Card(pieces::Title(b.size).c_str(), State(b), wet > 0 ? nullptr : "Take it down", nullptr, wet > 0 ? "It stays until the concrete is hard" : nullptr);
    if (!work_pressed || !can_press) return true;
    if (wet > 0) { ml->Toast("The concrete against it is still wet"); return true; }
    for (const size_t r : game::Pieces(site)) {
        mix::Board o;
        if ((!Stands(r, &o) || !Same(o, b)) && !Shifted(r, b)) continue;
        if (!game::RemoveRock(site, r)) break;
        if (!pieces::TakeUp(b.size)) {                             // it lies where it stood then
            double x, z;
            mix::Middle(b, land.cell, &x, &z);
            const double at[3] = { x, b.top - mix::Height(b), z };
            pieces::Put(b.size, at, mix::Yaw(b));
        }
        std::vector<mix::Board> now = all;
        now.erase(now.begin() + i);
        Now(std::move(now));
        work::Changed();
        break;
    }
    return true;
}

// ---- what one sees
static void Cage(const mix::Spot& s, int model) {                  // the edges of the board and its braces, through which one sees the ground
    const mix::Board& b = s.board;
    double x, z;
    mix::Middle(b, land.cell, &x, &z);
    const double yaw = mix::Yaw(b), ox = std::cos(yaw), oz = -std::sin(yaw), ax = std::sin(yaw), az = std::cos(yaw);
    const double half = mix::Cells(b) * land.cell / 2, wide = mix::Wide(b.size), base = std::max(s.high, b.top - mix::Height(b)) + .01;
    const auto at = [&](double along, double out, double y, double p[3]) { p[0] = x + ax * along + ox * out; p[1] = y; p[2] = z + az * along + oz * out; };
    double p[2][3][3];
    for (int e : { 0, 1 }) {
        at(e ? half : -half, 0, base, p[e][0]); at(e ? half : -half, wide, base, p[e][1]); at(e ? half : -half, 0, b.top, p[e][2]);
        for (int k = 0; k < 3; k++) DrawBar(model, p[e][k], p[e][(k + 1) % 3], .015, .015);
    }
    for (int k = 0; k < 3; k++) DrawBar(model, p[0][k], p[1][k], k == 2 ? .03 : .015, k == 2 ? .03 : .015);
}
void Draw(int in_arms) {
    for (const size_t i : game::Pieces(site)) {
        int size, cuts;
        Pose p;
        mix::Board b;
        if (!pieces::Variant(i, &size, &cuts) || !game::RockAt(site, i, &p)) continue;
        game::Wear(site, i, nothing);
        const auto was = (int)i != in_arms && Stands(i, &b) ? std::find_if(all.begin(), all.end(), [&](const mix::Board& o) { return Same(o, b); }) : all.end();
        if (was != all.end()) {                                    // it reaches down to the lowest ground under it, or concrete would seem to run out there
            const double tall = mix::Height(*was), low = std::min(lows[(size_t)(was - all.begin())], was->top - tall);
            double x, z;
            mix::Middle(*was, land.cell, &x, &z);
            Pose q = Upright(x, low, z, mix::Yaw(*was));
            q.y[1] = (float)((was->top - low) / tall);
            pieces::DrawForm(size, q);
            continue;
        }
        const game::Half h = pieces::HalfOf(size, cuts);
        for (int k = 0; k < 3; k++) p.at[k] -= p.x[k] * h.x + p.y[k] * h.y;
        p.at[3] = p.at[2];
        pieces::DrawForm(size, p);
    }
    if (ghost.at && ticks - ghost.at < 3) Cage(ghost.spot, ghost.ok ? fits : cut);
}
}
