#include "site.h"
#include <algorithm>
#include <unordered_set>
#include <utility>

namespace mix {
constexpr double AWAY = 60;                                        // m: what is not closed within that is open ground
constexpr double SAME = .02;                                       // ground that near to the brim closes a form: a slab set at the same level
constexpr double LIP = .02;                                        // how far a mound rises over the boards before it runs over them
constexpr double HIGHEST = .5;                                     // m: a mound where no board holds it
constexpr double FALL = .5, RISE = 1;                              // m: a heap does not go over a step like that, or that far up
constexpr double STAYS = .02;                                      // m: a layer that thin does not run any further
constexpr int TILE = 8;                                            // cells: the longest side of one piece of the surface

static double Apart(At a, At b) { return std::hypot(a.x - b.x, a.z - b.z); }
// The least x at which rises(x) comes to want. It never falls, is at most want at lo and at least want at hi
template <class F> static double Solve(double lo, double hi, double want, F rises) {
    for (int i = 0; i < 60 && hi - lo > 1e-12; i++) { const double mid = (lo + hi) / 2; (rises(mid) > want ? hi : lo) = mid; }
    return hi;
}

// ---- the forms
void Site::Boards(const std::vector<Board>& standing) {
    const auto was = std::move(walls[0]), before = std::move(walls[1]);
    boards = standing;
    walls[0].clear(); walls[1].clear();
    for (const Board& b : boards) for (int i = 0; i < Cells(b); i++) {
        const At a = AlongX(b) ? At{ b.from + i, b.line } : At{ b.line, b.from + i };
        const auto [w, is_new] = walls[AlongX(b)].try_emplace(KeyOf(a), b.top);
        if (!is_new) w->second = std::max(w->second, b.top);
    }
    for (int along : { 0, 1 }) for (const auto& [k, top] : along ? before : was) if (!walls[along].count(k)) {      // what leaned on it
        const At a = CellOf(k), o = Next(a, along ? 3 : 2);
        for (At c : { a, o }) if (wet.count(KeyOf(c))) loose.push_back(c);
    }
    Look();
}
const double* Site::Wall(At a, int way) const {
    const At at = way < 2 ? Next(a, way) : a;
    const auto& w = walls[way & 1];
    const auto i = w.find(KeyOf(at));
    return i == w.end() ? nullptr : &i->second;
}
const Form* Site::FormAt(At a) const {
    const auto i = in.find(KeyOf(a));
    return i == in.end() ? nullptr : &forms[(size_t)i->second];
}
// All that concrete reaches from here below this level. It looks away from where it began first, so that open ground is found out soon.
// escaped: cells that open ground was reached from already, and at what level
Site::Flood Site::Run(At from, double level, std::unordered_map<Key, double, Hash>& escaped) {
    Flood f;
    const double least = level - SAME;
    if (!(H(from) < least)) return f;
    const auto out = [&](At a) { const auto e = escaped.find(KeyOf(a)); return e != escaped.end() && e->second <= level; };
    const int reach = (int)(AWAY / land.cell) + 2, wide = 2 * reach + 1;      // nothing farther off is asked about
    if (passed.size() != (size_t)wide * (size_t)wide) { passed.assign((size_t)wide * (size_t)wide, 0); search = 0; }
    search++;
    const auto first = [&](At a) { return std::exchange(passed[(size_t)(a.x - from.x + reach) * (size_t)wide + (size_t)(a.z - from.z + reach)], search) != search; };
    first(from);
    std::vector<At> todo{ from };
    f.open = out(from);
    while (!todo.empty() && !f.open) {
        const At a = todo.back();
        todo.pop_back();
        f.cells.push_back(a);
        if (Apart(a, from) * land.cell > AWAY) { f.open = true; break; }
        int ways[4] = { 0, 1, 2, 3 }, far[4];
        for (int way : ways) { const At n = Next(a, way); far[way] = (n.x - from.x) * (n.x - from.x) + (n.z - from.z) * (n.z - from.z); }
        std::sort(ways, ways + 4, [&](int p, int q) { return far[p] < far[q]; });
        for (int way : ways) {
            if (const double* top = Wall(a, way)) { f.lowest = std::min(f.lowest, *top); continue; }
            const At n = Next(a, way);
            if (!first(n)) continue;
            const double h = H(n);
            if (!std::isfinite(h)) { f.open = true; break; }
            if (!(h < least)) continue;
            if (out(n)) { f.open = true; break; }                  // asked here and not when its turn comes, or each cell along a board runs its own 60 m
            todo.push_back(n);
        }
    }
    if (f.open) for (At a : f.cells) {
        const auto [e, is_new] = escaped.try_emplace(KeyOf(a), level);
        if (!is_new) e->second = std::min(e->second, level);
    }
    return f;
}
void Site::Look() {
    forms.clear(); in.clear();
    std::vector<Board> order = boards;                             // the lowest board first: it sets the brim of its form
    std::stable_sort(order.begin(), order.end(), [](const Board& a, const Board& b) { return a.top < b.top; });
    std::unordered_map<Key, double, Hash> escaped;
    for (const Board& b : order) for (int i = 0; i < Cells(b); i++) for (const At a : { Face(b, i), Brace(b, i) }) {
        if (in.count(KeyOf(a))) continue;
        double level = b.top;
        Flood f = Run(a, level, escaped);
        while (!f.open && f.lowest < level - 1e-9) { level = f.lowest; f = Run(a, level, escaped); }
        if (f.open || f.cells.empty()) continue;
        Form form;
        form.brim = level;
        for (At c : f.cells) if (in.emplace(KeyOf(c), (int)forms.size()).second) form.cells.push_back(c);
        forms.push_back(std::move(form));
    }
    for (auto& [k, w] : wet) if (std::isfinite(w.brim) && !w.counted && !in.count(k) && Share(w) < STIFF) {      // its form is gone
        w.brim = NONE;
        loose.push_back(CellOf(k));
    }
    sweeps = 0;
    Changed();
}
bool Site::Check(size_t turn) {
    if (forms.empty()) return false;
    const Form& f = forms[turn % forms.size()];
    std::unordered_map<Key, double, Hash> escaped;
    const Flood is = Run(f.cells[0], f.brim, escaped);
    if (!is.open && is.cells.size() == f.cells.size()) return false;
    Look();
    return true;
}
double Site::Room(const Form& f) const {
    double v = 0;
    for (At a : f.cells) {
        const Wet* w = WetAt(a);
        v += std::max(0., f.brim - H(a) - (w ? w->m : 0));
    }
    return v * Area();
}
double Site::Holds(const Form& f, double* age) const {
    double v = 0, aged = 0;
    for (At a : f.cells) if (const Wet* w = WetAt(a)) { v += w->m; aged += w->m * Age(*w); }
    if (age) *age = v > 0 ? aged / v : 0;
    return v * Area();
}
double Site::Leans(const Board& b) const {
    double left = 0;
    for (int i = 0; i < Cells(b); i++) for (At a : { Face(b, i), Brace(b, i) })
        if (const Wet* w = WetAt(a)) left = std::max(left, std::max(1., sets - Age(*w)));
    return left;
}

// ---- pouring
const Wet* Site::WetAt(At a) const { const auto i = wet.find(KeyOf(a)); return i == wet.end() ? nullptr : &i->second; }
double Site::Volume() const { double v = 0; for (const auto& [k, w] : wet) v += w.m; return v * Area(); }
bool Site::Under(const Rect& r) const {
    const double reach = std::hypot(r.half_w, r.half_l);
    const At lo = land.Cell(r.x - reach, r.z - reach), hi = land.Cell(r.x + reach, r.z + reach);
    for (int x = lo.x; x <= hi.x; x++) for (int z = lo.z; z <= hi.z; z++)
        if (WetAt({ x, z }) && Covers(r, land.X({ x, z }), land.Z({ x, z }))) return true;
    return false;
}
void Site::Add(At a, double m, double age, double ground, double brim) {
    Wet& w = wet[KeyOf(a)];
    w.born = now - (w.m * (w.m > 0 ? Age(w) : 0) + m * age) / (w.m + m);
    w.m += m; w.ground = (float)ground; w.finish = ROUGH;
    if (std::isfinite(brim)) w.brim = brim;
}

// Runs level. What is stiff already stays as it is, and the new concrete goes over it
double Site::Fill(const Form& f, double m3, double age) {
    struct Slot { At at; double floor, m, over; };
    std::vector<Slot> all;
    all.reserve(f.cells.size());
    double held = 0, was = 0, pool = 0, room = 0, lowest = 1e18;
    const bool stiff = Holds(f, &was) > 0 && was >= STIFF * sets;
    for (At a : f.cells) {
        const Wet* w = WetAt(a);
        Slot s{ a, H(a), w ? w->m : 0, 0 };
        held += s.m;
        s.over = std::max(0., s.floor + s.m - f.brim);             // the mound on a full form does not take part
        if (stiff) s.floor += s.m; else pool += s.m - s.over;
        room += std::max(0., f.brim - s.floor);
        lowest = std::min(lowest, s.floor);
        all.push_back(s);
    }
    const double more = std::min(m3 / Area(), room - pool);
    if (!(more > 1e-9)) return 0;
    const double want = pool + more;
    const auto takes = [&](double level) { double v = 0; for (const Slot& s : all) v += std::max(0., level - s.floor); return v; };
    const double level = want >= room - 1e-12 ? f.brim : Solve(lowest, f.brim, want, takes);
    const double k = want / takes(level), born = now - (held * was + more * age) / (held + more);
    for (const Slot& s : all) {
        const double t = std::max(0., level - s.floor) * k, m = stiff ? s.m + t : t + s.over;
        if (!(m > 0)) { wet.erase(KeyOf(s.at)); continue; }
        Wet& w = wet[KeyOf(s.at)];
        if (!stiff || t > 0) w.finish = ROUGH;
        w.m = m; w.born = born; w.brim = f.brim; w.ground = (float)(stiff ? s.floor - s.m : s.floor);
    }
    return more * Area();
}
// On a full form it heaps up where it comes down, until it stands over the boards
double Site::Mound(const Form& f, At at, double m3, double age) {
    struct Slot { At at; double ground, from; };                   // from: how high the point of the mound is before this cell gets any
    std::vector<Slot> all;
    double most = f.brim + HIGHEST, lowest = 1e18;
    for (At a : f.cells) {
        const double down = Apart(a, at) * land.cell * SLOPE;
        if (down > HIGHEST + .2) continue;
        const Wet* w = WetAt(a);
        const double g = H(a);
        all.push_back({ a, g, g + (w ? w->m : 0) + down });
        lowest = std::min(lowest, all.back().from);
        for (int way = 0; way < 4; way++) if (Wall(a, way)) { most = std::min(most, f.brim + LIP + down); break; }
    }
    const auto takes = [&](double top) { double v = 0; for (const Slot& s : all) v += std::max(0., top - s.from); return v; };
    const double want = std::min(m3 / Area(), takes(most));
    if (!(want > 1e-9)) return 0;
    const double top = Solve(lowest, most, want, takes), k = want / takes(top);
    for (const Slot& s : all) if (top > s.from) Add(s.at, (top - s.from) * k, age, s.ground, f.brim);
    return want * Area();
}
double Site::Over(const Form& f, At at, double m3, double age) {
    At best;
    double least = 1e18;
    for (At a : f.cells) for (int way = 0; way < 4; way++) {
        const At n = Next(a, way);
        const double d = Apart(n, at);
        if (d < least && Wall(a, way) && FormAt(n) != &f && std::isfinite(H(n))) { least = d; best = n; }
    }
    return least < 1e18 ? PourAt(best, m3, age) : 0;
}
// A cone with sides of one in eight. On a slope it lies on the ground like a blanket and does not run down it
double Site::Heap(At at, double m3, double age) {
    struct Slot { At at; double ground, from, d; };
    std::vector<Slot> all;
    const double g0 = H(at), want = m3 / Area();
    double top = 0, k = 1;
    for (double r = 3; ; r *= 2) {
        all.clear();
        double lowest = 1e18;
        std::unordered_set<Key, Hash> seen{ KeyOf(at) };
        std::vector<std::pair<At, double>> todo{ { at, g0 } };
        for (size_t i = 0; i < todo.size(); i++) {
            const auto [a, g] = todo[i];
            const double d = Apart(a, at) * land.cell;
            const Wet* w = WetAt(a);
            all.push_back({ a, g, (w ? w->m : 0) + d * SLOPE + std::max(0., g - g0), d });
            lowest = std::min(lowest, all.back().from);
            for (int way = 0; way < 4; way++) {
                const At n = Next(a, way);
                if (Apart(n, at) * land.cell > r || Wall(a, way) || in.count(KeyOf(n)) || !seen.insert(KeyOf(n)).second) continue;
                const double h = H(n);
                if (std::isfinite(h) && std::fabs(h - g) <= FALL && h - g0 <= RISE) todo.push_back({ n, h });
            }
        }
        const auto takes = [&](double t) { double v = 0; for (const Slot& s : all) v += std::max(0., t - s.from); return v; };
        top = Solve(lowest, lowest + want, want, takes);
        k = want / takes(top);
        if (r >= 24 || std::none_of(all.begin(), all.end(), [&](const Slot& s) { return s.d > r - 2 * land.cell && top > s.from; })) break;
    }
    for (const Slot& s : all) if (top > s.from) Add(s.at, (top - s.from) * k, age, s.ground, NONE);
    return m3;
}
double Site::PourAt(At at, double m3, double age) {
    if (!(m3 > 1e-9) || !std::isfinite(H(at))) return 0;
    const Form* f = FormAt(at);
    if (!f) return Heap(at, m3, age);
    if (depth > 3) return 0;                                       // full forms all round
    double left = m3 - Fill(*f, m3, age);
    if (left > 1e-9) left -= Mound(*f, at, left, age);
    double all = 0;
    Holds(*f, &all);
    for (At a : f->cells) if (const auto w = wet.find(KeyOf(a)); w != wet.end()) w->second.born = now - all;      // it is all one mix
    if (left > 1e-9) { depth++; left -= Over(*f, at, left, age); depth--; }
    return m3 - std::max(left, 0.);
}
double Site::Pour(double x, double z, double m3, double age) {
    if (land.concrete < 0 || !(m3 > 0) || !std::isfinite(m3) || !std::isfinite(age)) return 0;
    if (!hard.empty()) Harden((size_t)-1);
    const double took = PourAt(land.Cell(x, z), m3, std::max(age, 0.));
    if (took > 0) Changed();
    return took;
}

// ---- working it
void Site::Tread(double x, double z) {
    const auto i = wet.find(KeyOf(land.Cell(x, z)));
    if (i == wet.end() || i->second.finish == ROUGH || Share(i->second) >= FLOAT_TO) return;
    i->second.finish = ROUGH;
    Changed();
}
Site::Work Site::Float(double x, double z, double reach) {
    bool done = false, early = false, late = false, high = false, changed = false;
    const At lo = land.Cell(x - reach, z - reach), hi = land.Cell(x + reach, z + reach);
    for (int cx = lo.x; cx <= hi.x; cx++) for (int cz = lo.z; cz <= hi.z; cz++) {
        const auto i = wet.find(KeyOf({ cx, cz }));
        if (i == wet.end() || std::hypot(land.X({ cx, cz }) - x, land.Z({ cx, cz }) - z) > reach) continue;
        Wet& w = i->second;
        const double share = Share(w);
        if (share < FLOAT_FROM) early = true;
        else if (share > FLOAT_TO || w.counted) late = true;
        else if (w.ground + w.m > w.brim + .01) high = true;       // never so on open ground, where the brim is no number
        else { done = true; changed |= w.finish != SMOOTH; w.finish = SMOOTH; }
    }
    if (changed) Changed();
    return done ? DONE : high ? HIGH : late ? LATE : early ? EARLY : NOTHING;
}
// It takes off what stands over the boards, fills what lies lower, and pushes the rest along before it: at the end over the boards
Site::Work Site::Screed(double x0, double z0, double x1, double z1, double yaw, double half) {
    const double ux = std::sin(yaw), uz = std::cos(yaw);
    double nx = uz, nz = -ux, go = (x1 - x0) * nx + (z1 - z0) * nz;
    if (go < 0) { nx = -nx; nz = -nz; go = -go; }
    if (go < land.cell / 2) return NOTHING;
    struct Under { At at; double on; };                            // on: how far along the way it was drawn
    std::vector<Under> all;
    const double reach = std::hypot(half, go + 1);
    const At lo = land.Cell(x0 - reach, z0 - reach), hi = land.Cell(x0 + reach, z0 + reach);
    const Form* f = nullptr;
    for (int x = lo.x; x <= hi.x; x++) for (int z = lo.z; z <= hi.z; z++) {
        const At a{ x, z };
        const double dx = land.X(a) - x0, dz = land.Z(a) - z0, on = dx * nx + dz * nz;
        if (std::fabs(dx * ux + dz * uz) > half || on < -land.cell / 2 || on > go + 2 * land.cell) continue;
        all.push_back({ a, on });
        if (!f && on <= go && WetAt(a)) f = FormAt(a);
    }
    if (!f) return NOTHING;
    double age = 0;
    Holds(*f, &age);
    if (age >= STIFF * sets) return LATE;
    std::vector<At> swept, ahead;
    double carried = 0;
    for (const Under& u : all) {
        if (FormAt(u.at) != f) continue;
        if (u.on > go) { ahead.push_back(u.at); continue; }
        const auto i = wet.find(KeyOf(u.at));
        if (i == wet.end()) continue;
        swept.push_back(u.at);
        Wet& w = i->second;
        const double over = std::min(w.m, w.ground + w.m - f->brim);
        if (over > 0) { w.m -= over; carried += over; }
    }
    const auto low = [&](const std::vector<At>& cells) {
        for (At a : cells) {
            const Wet* w = WetAt(a);
            const double g = H(a), put = std::min(carried, f->brim - g - (w ? w->m : 0));
            if (put > 1e-9) { Add(a, put, age, g, f->brim); carried -= put; }
        }
    };
    const auto spread = [&](const std::vector<At>& cells) {
        const double each = carried / (double)cells.size();
        for (At a : cells) Add(a, each, age, H(a), f->brim);
        carried = 0;
    };
    low(swept);
    low(ahead);
    if (carried > 1e-9 && !ahead.empty()) spread(ahead);
    if (carried > 1e-9) carried -= Over(*f, land.Cell(x1, z1), carried * Area(), age) / Area();
    if (carried > 1e-9) spread(swept);
    bool done = false;
    for (At a : swept) {
        const auto i = wet.find(KeyOf(a));
        if (i == wet.end()) continue;
        Wet& w = i->second;
        if (!(w.m > 0)) { wet.erase(i); continue; }
        if (std::fabs(w.ground + w.m - f->brim) > .006) continue;
        w.finish = LEVEL;
        done = true;
    }
    Changed();
    return done ? DONE : LOW;
}

// ---- time goes by
static double Any(At a) { return (double)(Hash{}(KeyOf(a)) & 0xFFFF) / 65535; }
void Site::Settle() {
    if (!loose.empty()) Relax();
    if (changes != looked || now >= due) {
        double oldest = 1e18;
        std::vector<At> old, heap;
        std::unordered_set<Key, Hash> todo;
        for (const auto& [k, w] : wet) {
            if (w.counted) continue;
            if (Age(w) >= sets) { old.push_back(CellOf(k)); todo.insert(k); } else oldest = std::min(oldest, w.born);
        }
        for (At a : old) {
            if (!todo.erase(KeyOf(a))) continue;
            if (!std::isfinite(wet[KeyOf(a)].brim)) { heap.push_back(a); continue; }
            std::vector<At> body{ a };                             // all that hangs together in one form
            for (size_t i = 0; i < body.size(); i++) for (int way = 0; way < 4; way++) {
                const At n = Next(body[i], way);
                if (Wall(body[i], way) || !todo.count(KeyOf(n)) || !std::isfinite(wet[KeyOf(n)].brim)) continue;
                todo.erase(KeyOf(n));
                body.push_back(n);
            }
            Finished(body);
            Count(body);
        }
        Finished(heap);
        looked = changes; due = oldest + sets;
    }
    if (!hard.empty()) Harden(400);
}
void Site::Finished(const std::vector<At>& cells) {                // nobody made it level, so it is not. On the whole nothing is added
    double sum = 0, weight = 0;
    const auto rough = [](const Wet& w) { return (w.finish == ROUGH ? UNEVEN : w.finish == LEVEL ? STRUCK : 0) * std::min(1., w.m / .03); };
    for (At a : cells) { const double r = rough(wet[KeyOf(a)]); sum += r * Any(a); weight += r; }
    for (At a : cells) {
        Wet& w = wet[KeyOf(a)];
        if (weight > 0) w.m += rough(w) * (Any(a) - sum / weight);
        w.counted = true;
        hard.push_back(a);
    }
}
void Site::Harden(size_t most) {
    for (; !hard.empty() && most; most--) {
        const At a = hard.back();
        hard.pop_back();
        const auto w = wet.find(KeyOf(a));
        if (w == wet.end()) continue;
        Raise(land, a, w->second.m, land.concrete);
        wet.erase(w);
    }
    if (hard.empty()) Look(); else Changed();
}
void Site::Relax() {
    const double steep = SLOPE * land.cell;
    for (int go = 0; go < 4 && !loose.empty(); go++) {
        std::unordered_set<Key, Hash> next;
        for (At a : loose) {
            const auto i = wet.find(KeyOf(a));
            if (i == wet.end() || i->second.counted || Share(i->second) >= STIFF) continue;
            Wet& w = i->second;
            for (int way = 0; way < 4 && w.m > STAYS; way++) {
                const At n = Next(a, way);
                if (Wall(a, way) || in.count(KeyOf(n))) continue;
                const double g = H(n);
                const Wet* o = WetAt(n);
                const double down = w.ground + w.m - g - (o ? o->m : 0) - steep;
                if (!(down > .0005)) continue;
                const double move = std::min(down * .3, w.m - STAYS);
                w.m -= move;
                Add(n, move, Age(w), g, NONE);
                w.finish = ROUGH;
                next.insert(KeyOf(n));
                next.insert(KeyOf(a));
                for (int k = 0; k < 4; k++) if (WetAt(Next(a, k))) next.insert(KeyOf(Next(a, k)));
            }
        }
        loose.clear();
        if (++sweeps < 4000) for (Key k : next) loose.push_back(CellOf(k));
    }
    Changed();
}

// ---- what counts
void Site::Count(const std::vector<At>& body) {
    slab_changes++;
    const double brim = wet[KeyOf(body[0])].brim;
    std::unordered_set<Key, Hash> ours, barred;
    for (At a : body) ours.insert(KeyOf(a));
    for (const Bar& b : bars) for (int i = 0; i < b.cells; i++) for (int off = -1; off < 2; off++)      // a bar holds the cells it lies in and those beside it
        barred.insert(KeyOf(b.along_x ? At{ b.from.x + i, b.from.z + off } : At{ b.from.x + off, b.from.z + i }));
    std::erase_if(bars, [&](const Bar& b) { return ours.count(KeyOf(b.from)) != 0; });

    // a pad poured a second time is the same pad
    std::unordered_map<size_t, size_t> shared;
    size_t taken = 0, slab = slabs.size();
    for (At a : body) if (const auto o = owner.find(KeyOf(a)); o != owner.end()) { shared[o->second]++; taken++; }
    if (taken * 2 >= body.size()) {
        size_t most = 0;
        for (const auto& [k, n] : shared) if (n > most || (n == most && k < slab)) { most = n; slab = k; }
    } else { slabs.push_back({}); slabs.back().id = next_id++; }
    Slab& s = slabs[slab];

    if (!s.finished) {
        const Form* f = FormAt(body[0]);
        double held = 0;                                           // what the form took from here on
        size_t covered = 0;
        for (At a : f ? f->cells : body) {
            const auto o = owner.find(KeyOf(a));
            if (o != owner.end() && o->second != slab) continue;
            covered += o != owner.end();
            held += std::max(0., brim - H(a)) * Area();
        }
        const double beside = s.cells.empty() ? 0 : std::max(0., s.room - s.m3) * (1 - (double)covered / (double)s.cells.size());
        s.room = s.m3 + held + beside; s.top = brim;
    }
    std::unordered_map<Key, SlabCell*, Hash> known;
    s.cells.reserve(s.cells.size() + body.size());                 // so that what points into it stays right
    for (const auto& [k, n] : shared) for (SlabCell& c : slabs[k].cells) known[KeyOf(c.at)] = &c;
    for (At a : body) {
        const Wet& w = wet[KeyOf(a)];
        const bool bar = barred.count(KeyOf(a)) != 0;
        const auto [o, is_new] = owner.try_emplace(KeyOf(a), slab);
        if (is_new) s.cells.push_back({ a, w.finish, bar });
        else {
            SlabCell& c = *known[KeyOf(a)];
            c.finish = w.finish; c.bar |= bar;
        }
        slabs[o->second].m3 += w.m * Area();
    }
    if (!s.finished && s.Thick(land.cell) >= THIN - 1e-6 && s.m3 >= FULL * s.room - 1e-9) { s.finished = true; fresh.push_back(s.id); }
}

// ---- bars
At BarCell(const Bar& b, int i) { return b.along_x ? At{ b.from.x + i, b.from.z } : At{ b.from.x, b.from.z + i }; }
std::string Site::Refuses(const Bar& b) const {
    const Form* f = FormAt(b.from);
    for (int i = 0; i < b.cells; i++) {
        const At a = BarCell(b, i);
        if (!FormAt(a)) return "Bars go inside a closed form";
        if (FormAt(a) != f || (i && Wall(a, b.along_x ? 2 : 3))) return "It does not fit in the form this way";
        if (WetAt(a)) return "The concrete is in already. Bars go in first";
    }
    for (const Bar& o : bars) if (o.along_x == b.along_x) for (int i = 0; i < b.cells; i++) for (int k = 0; k < o.cells; k++)
        if (BarCell(b, i) == BarCell(o, k)) return "A bar lies there already";
    return "";
}
bool Site::Lay(const Bar& b) {
    if (!Refuses(b).empty()) return false;
    bars.push_back(b);
    Changed();
    return true;
}
int Site::BarNear(double x, double z, double within) const {
    int best = -1;
    for (size_t i = 0; i < bars.size(); i++) for (int k = 0; k < bars[i].cells; k++) {
        const At a = BarCell(bars[i], k);
        const double d = std::hypot(land.X(a) - x, land.Z(a) - z);
        if (d < within && !WetAt(a)) { within = d; best = (int)i; }
    }
    return best;
}
void Site::Lift(size_t bar) { if (bar < bars.size()) { bars.erase(bars.begin() + (ptrdiff_t)bar); Changed(); } }

// ---- what one sees of it: cells of one height together, those of a heap each with its slope
std::vector<Piece> Site::Surface() const {
    struct Tile { At at; double y, dx, dz; int look; bool flat, used; };
    std::vector<Tile> all;
    std::unordered_map<Key, size_t, Hash> index;
    all.reserve(wet.size()); index.reserve(wet.size());
    const auto top = [](const Wet& w) { return w.ground + w.m; };
    for (const auto& [k, w] : wet) {
        Tile t{ CellOf(k), top(w), 0, 0, w.finish == SMOOTH ? 2 : Share(w) >= STIFF ? 1 : 0, true, false };
        double slope[2] = {};
        for (int axis : { 0, 1 }) {
            double sum = 0; int n = 0;
            for (int way : { axis, axis + 2 }) {
                const Wet* o = Wall(t.at, way) ? nullptr : WetAt(Next(t.at, way));
                if (o) { sum += (top(*o) - t.y) * (way < 2 ? 1 : -1); n++; }
            }
            if (n) slope[axis] = std::clamp(sum / n / land.cell, -.3, .3);
        }
        t.flat = std::fabs(slope[0]) < .008 && std::fabs(slope[1]) < .008;
        if (!t.flat) { t.dx = slope[0]; t.dz = slope[1]; }
        all.push_back(t);
    }
    std::sort(all.begin(), all.end(), [](const Tile& a, const Tile& b) { return a.at.z != b.at.z ? a.at.z < b.at.z : a.at.x < b.at.x; });
    for (size_t i = 0; i < all.size(); i++) index[KeyOf(all[i].at)] = i;
    std::vector<Piece> out;
    for (Tile& t : all) {
        if (t.used) continue;
        Piece p{ t.at, 1, 1, t.y, t.dx, t.dz, t.look };
        const auto same = [&](At a) {
            const auto i = index.find(KeyOf(a));
            if (i == index.end()) return false;
            const Tile& o = all[i->second];
            return !o.used && o.flat && o.look == t.look && std::fabs(o.y - t.y) < .001;
        };
        if (t.flat) {
            while (p.w < TILE && same({ t.at.x + p.w, t.at.z })) p.w++;
            for (bool more = true; more && p.l < TILE;) {
                for (int x = 0; x < p.w && more; x++) more = same({ t.at.x + x, t.at.z + p.l });
                p.l += more;
            }
        }
        for (int x = 0; x < p.w; x++) for (int z = 0; z < p.l; z++) all[index[KeyOf({ t.at.x + x, t.at.z + z })]].used = true;
        out.push_back(p);
    }
    return out;
}

// ---- for the file
Site::Kept Site::Keep() const {
    Kept k;
    k.wet.reserve(wet.size());
    for (const auto& [key, w] : wet) { k.wet.push_back({ CellOf(key), w }); k.wet.back().second.born = -Age(w); }
    k.bars = bars; k.slabs = slabs;
    return k;
}
void Site::Take(const Kept& k) {
    wet.clear(); hard.clear(); loose.clear(); owner.clear(); fresh.clear();
    bars = k.bars; slabs = k.slabs; slab_changes++;
    for (size_t i = 0; i < slabs.size(); i++) {
        next_id = std::max(next_id, slabs[i].id + 1);
        for (const SlabCell& c : slabs[i].cells) owner[KeyOf(c.at)] = i;
    }
    for (const auto& [a, kept] : k.wet) {
        const double g = H(a);
        if (!std::isfinite(g) || !(kept.m > 0) || (On(land, a) == land.concrete && g > kept.ground + kept.m * .7)) continue;      // that save has it as ground
        Wet w = kept;
        w.born += now; w.ground = (float)g;
        if (w.counted) hard.push_back(a);
        wet[KeyOf(a)] = w;
    }
    Look();
}

std::vector<Block> Blocks(Land& land, const Slab& s) {
    std::vector<Block> out;
    std::vector<double> h;
    for (const SlabCell& c : s.cells) if (const double y = High(land, c.at); std::isfinite(y)) h.push_back(y);
    if (h.size() < s.cells.size() || h.empty()) return out;
    std::vector<double> sorted = h;
    std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
    const double level = sorted[sorted.size() / 2];
    struct Tile { At at; int look; bool used; };
    std::vector<Tile> all;
    double top = level;
    for (size_t i = 0; i < h.size(); i++) {
        if (h[i] < level - .05) continue;
        all.push_back({ s.cells[i].at, s.cells[i].finish == ROUGH ? 0 : 1, false });
        top = std::max(top, std::min(h[i], level + .015));
    }
    std::sort(all.begin(), all.end(), [](const Tile& a, const Tile& b) { return a.at.z != b.at.z ? a.at.z < b.at.z : a.at.x < b.at.x; });
    std::unordered_map<Key, size_t, Hash> index;
    for (size_t i = 0; i < all.size(); i++) index[KeyOf(all[i].at)] = i;
    for (Tile& t : all) {
        if (t.used) continue;
        Block b{ t.at, 1, 1, top, top, t.look };
        const auto same = [&](At a) { const auto i = index.find(KeyOf(a)); return i != index.end() && !all[i->second].used && all[i->second].look == t.look; };
        while (b.w < TILE && same({ t.at.x + b.w, t.at.z })) b.w++;
        for (bool more = true; more && b.l < TILE;) {
            for (int x = 0; x < b.w && more; x++) more = same({ t.at.x + x, t.at.z + b.l });
            b.l += more;
        }
        const auto beside = [&](At a) { if (!index.count(KeyOf(a))) if (const double y = High(land, a); std::isfinite(y)) b.low = std::min(b.low, y); };
        for (int x = 0; x < b.w; x++) { beside({ t.at.x + x, t.at.z - 1 }); beside({ t.at.x + x, t.at.z + b.l }); }
        for (int z = 0; z < b.l; z++) { beside({ t.at.x - 1, t.at.z + z }); beside({ t.at.x + b.w, t.at.z + z }); }
        for (int x = 0; x < b.w; x++) for (int z = 0; z < b.l; z++) all[index[KeyOf({ t.at.x + x, t.at.z + z })]].used = true;
        out.push_back(b);
    }
    return out;
}
double Curb(const Slab& s, double cell) {                          // how wide: the shorter of the runs through a cell, for most of them
    if (s.cells.empty() || !s.finished) return 0;
    std::unordered_map<Key, bool, Hash> in;
    for (const SlabCell& c : s.cells) in[KeyOf(c.at)] = true;
    std::vector<int> runs;
    for (const SlabCell& c : s.cells) {
        int run[2] = { 1, 1 };
        for (int k = 0; k < 2; k++) for (int way = -1; way <= 1; way += 2)
            for (int d = 1; d < 5 && in.count(KeyOf({ c.at.x + (k ? 0 : d * way), c.at.z + (k ? d * way : 0) })); d++) run[k]++;
        runs.push_back(std::min(run[0], run[1]));
    }
    std::nth_element(runs.begin(), runs.begin() + runs.size() / 2, runs.end());
    const double wide = runs[runs.size() / 2] * cell, m = (double)s.cells.size() * cell * cell / wide;
    return wide <= .8 && m >= 2 * wide ? m : 0;
}
}
