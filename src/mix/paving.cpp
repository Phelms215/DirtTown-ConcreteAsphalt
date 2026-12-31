#include "paving.h"
#include <algorithm>

namespace mix {
constexpr double LEAST = .004;                                     // m: less than this is no layer
constexpr double FADES = 120;                                      // s: what is on its way for so long is only gravel
constexpr double PAUSE = .4;                                       // s without the roller, and its next time counts as another pass
constexpr double WAITS = 3;                                        // s until what rose with nothing on its way is gravel of somebody else's
constexpr int NEAR_BY = 2;                                         // cells round hot mix into which it may be pushed next

// ---- what one sees of it
std::vector<Piece> Merge(double cell, std::vector<Tile> t, double off, int most) {
    std::sort(t.begin(), t.end(), [](const Tile& a, const Tile& b) { return a.at.z != b.at.z ? a.at.z < b.at.z : a.at.x < b.at.x; });
    std::unordered_map<Key, size_t, Hash> index;
    index.reserve(t.size());
    for (size_t i = 0; i < t.size(); i++) index[KeyOf(t[i].at)] = i;
    std::vector<char> used(t.size());
    const auto at = [&](At a) { const auto i = index.find(KeyOf(a)); return i == index.end() ? t.size() : i->second; };
    std::vector<Piece> out;
    for (size_t i = 0; i < t.size(); i++) {
        if (used[i]) continue;
        const Tile& o = t[i];
        const auto slope = [&](int way) {                          // over four cells when there are so many: one alone is too bumpy
            At a = o.at;
            for (int k = 1; k <= 4; k++) {
                const At b = Next(a, way);
                const size_t j = at(b);
                if (j == t.size() || used[j] || t[j].look != o.look) break;
                a = b;
            }
            const int n = std::abs(a.x - o.at.x) + std::abs(a.z - o.at.z);
            return n ? std::clamp((t[at(a)].y - o.y) / (n * cell), -1.5, 1.5) : 0.;
        };
        const double sx = slope(0), sz = slope(1);
        const auto fits = [&](int x, int z) {
            const size_t j = at({ o.at.x + x, o.at.z + z });
            return j != t.size() && !used[j] && t[j].look == o.look && std::fabs(t[j].y - (o.y + (x * sx + z * sz) * cell)) < off;
        };
        int w = 1, l = 1;
        while (w < most && fits(w, 0)) w++;
        for (bool more = true; more && l < most;) {
            for (int x = 0; x < w && more; x++) more = fits(x, l);
            l += more;
        }
        for (int x = 0; x < w; x++) for (int z = 0; z < l; z++) used[at({ o.at.x + x, o.at.z + z })] = 1;
        out.push_back({ o.at, w, l, o.y + ((w - 1) * sx + (l - 1) * sz) / 2 * cell, sx, sz, o.look });
    }
    return out;
}

// ---- hot mix on the ground
double Hot::Lay(At a, double by, double age) {
    if (!Raise(land, a, by, land.loose)) return 0;
    HotCell& c = hot[KeyOf(a)];
    c.age = (c.age * c.m + age * by) / (c.m + by);
    c.m += by;
    c.passes = 0;
    fresh.erase(KeyOf(a)); watched.erase(KeyOf(a));
    changes++;
    return by * land.cell * land.cell;
}
void Hot::Watch(At a) {
    const Key k = KeyOf(a);
    if (hot.count(k)) return;
    if (const auto i = watched.find(k); i != watched.end()) { i->second.until = now + 30; return; }
    if (const double h = High(land, a); std::isfinite(h)) watched[k] = { h, now + 30 };
}
void Hot::Watch(const Rect& r) { Each(land, r, [&](At a) { Watch(a); }); }
void Hot::Ring(At a) { for (int x = -NEAR_BY; x <= NEAR_BY; x++) for (int z = -NEAR_BY; z <= NEAR_BY; z++) if (x || z) Watch(At{ a.x + x, a.z + z }); }
void Hot::Drop(double m3, double age) {
    if (!(m3 > 0)) return;
    moving_age = (moving_age * moving + age * m3) / (moving + m3);
    moving += m3; moved = now;
}
double Hot::Undrop(double m3) {
    const double back = std::clamp(m3, 0., moving);
    moving -= back;
    return back;
}
void Hot::Forget(At a) { hot.erase(KeyOf(a)); fresh.erase(KeyOf(a)); changes++; }
bool Hot::Waits(Spot& s) const {
    if (s.rose < 0) s.rose = now;
    return now - s.rose < WAITS;
}
bool Hot::See(Key k) {
    const At a = CellOf(k);
    HotCell& c = hot[k];
    const double area = land.cell * land.cell, h = High(land, a);
    double thick = 0;
    const int on = On(land, a, &thick);
    // The ground under it is not kept: what the game's top layer lost or won is what was moved
    if (!std::isfinite(h) || on != land.loose) {
        if (std::isfinite(h)) Drop(c.m * area, c.age);
        hot.erase(k); changes++;
        if (std::isfinite(h)) watched[k] = { h, now + 30 }; else watched.erase(k);
        return false;
    }
    Spot& w = watched.try_emplace(k, Spot{ h, now + 30 }).first->second;      // for a hot cell: how high its surface was when we last looked
    const double by = h - w.high;
    if (std::fabs(by) < .001) { w.rose = -1; if (!c.passes) c.m = std::min(c.m, thick); return true; }
    if (by > 0) {
        const double in = std::min(by, moving / area);
        if (in > 1e-6) {
            c.age = (c.age * c.m + moving_age * in) / (c.m + in);
            c.m += in; moving = std::max(0., moving - in * area); moved = now; c.passes = 0; w.high += in; changes++;
        }
        if (by - in > .001 && !Waits(w)) { w.high = h; w.rose = -1; }
        return true;
    }
    w = { h, now + 30 };
    changes++;
    const double out = std::min(-by, c.m);
    if (c.passes) return true;                                     // under a roller it only gets denser
    c.m -= out; Drop(out * area, c.age);
    if (c.m >= LEAST) return true;
    Drop(c.m * area, c.age);
    hot.erase(k);
    return false;
}
void Hot::Follow(size_t most) {
    if (round.empty()) {
        if (hot.empty() && watched.empty()) { moving = 0; return; }
        round.reserve(hot.size() + watched.size());
        for (const auto& [k, c] : hot) { round.push_back(k); if (!watched.count(k)) watched[k] = { High(land, CellOf(k)), now + 30 }; }
        for (const auto& [k, s] : watched) if (!hot.count(k)) round.push_back(k);
        if (moving > 0 && now - moved > FADES) moving = 0;
    }
    const double area = land.cell * land.cell;
    for (; most && !round.empty(); most--) {
        const Key k = round.back();
        const At a = CellOf(k);
        round.pop_back();
        if (const auto h = hot.find(k); h != hot.end()) {
            if (!See(k)) continue;
            HotCell& c = hot[k];
            if (c.passes >= PASSES && now - c.seen > PAUSE) { Set(k, false); continue; }
            if (c.age >= lasts) { Set(k, true); continue; }
            Ring(a);
            continue;
        }
        const auto w = watched.find(k);
        if (w == watched.end()) continue;
        const double high = High(land, a);
        if (moving > 1e-6 && high > w->second.high + LEAST && On(land, a) == land.loose) {
            const double in = std::min(high - w->second.high, moving / area);
            hot[k] = { in, moving_age };
            moving = std::max(0., moving - in * area); moved = now;
            w->second = { high, now + 30 };
            fresh.erase(k);
            changes++;
            Ring(a);
            continue;
        }
        if (std::isfinite(high) && !(high > w->second.high + LEAST && On(land, a) == land.loose && Waits(w->second))) { w->second.high = high; w->second.rose = -1; }
        if (w->second.until >= now) continue;
        bool beside = !std::isfinite(high);
        for (int x = -NEAR_BY; x <= NEAR_BY && !beside; x++) for (int z = -NEAR_BY; z <= NEAR_BY && !beside; z++) beside = hot.count(KeyOf({ a.x + x, a.z + z })) != 0;
        if (beside && std::isfinite(high)) w->second.until = now + 30; else watched.erase(k);
    }
}
void Hot::Roll(const Rect& drum) {
    if (hot.empty()) return;
    Each(land, drum, [&](At a) {
        const auto i = hot.find(KeyOf(a));
        if (i == hot.end()) return;
        HotCell& c = i->second;
        if (now - c.seen > PAUSE && c.passes < 200) c.passes++;
        c.seen = now;
    });
}
void Hot::Cool(double seconds) {
    for (auto& [k, c] : hot) c.age += seconds * std::clamp(.08 / std::max(c.m, .01), .35, 1.5);
    if (moving > 0) moving_age += seconds;
    for (auto i = fresh.begin(); i != fresh.end();) i = now - i->second.born >= grays ? (changes++, fresh.erase(i)) : std::next(i);
}
void Hot::Set(Key k, bool cold) {
    const At a = CellOf(k);
    const HotCell c = hot[k];
    hot.erase(k); watched.erase(k); changes++;
    const double had = Lower(land, a, c.m, land.loose);
    if (!(had > 0)) return;
    double thick = std::min(had, c.m * (cold ? SETTLED : ROLLED));      // the game's own roller has pressed it already
    if (!cold) {                                                   // the drum evens out what is beside it
        double sum = 0; int n = 0;
        const double mine = High(land, a) + thick;
        for (int x = -1; x <= 1; x++) for (int z = -1; z <= 1; z++) {
            const At b{ a.x + x, a.z + z };
            const double h = High(land, b);
            const auto o = hot.find(KeyOf(b));
            const double y = !x && !z ? mine : o != hot.end() ? h - o->second.m * (1 - ROLLED) : fresh.count(KeyOf(b)) ? h : NONE;
            if (std::isfinite(y) && std::fabs(y - mine) < .04) { sum += y; n++; }
        }
        thick = std::max(LEAST, thick + std::clamp(sum / n - mine, -.012, .012));
        rolled++;
    } else went_cold++;
    if (land.asphalt < 0 || !Raise(land, a, thick, land.asphalt)) { Raise(land, a, had, land.loose); return; }
    fresh[k] = { now, (float)High(land, a), cold };
}
double Hot::Volume() const { double v = 0; for (const auto& [k, c] : hot) v += c.m; return v * land.cell * land.cell; }

// ---- its colour: black, and gray after a while
int Hot::Shade(const NewCell& n) const {
    const int third = std::clamp((int)((now - n.born) / grays * 3), 0, 2);
    return n.rough ? (third ? ROUGH_DARK : ROUGH_BLACK) : BLACK + third;
}
unsigned Hot::LookChanges() const { return changes + (fresh.empty() ? 0 : (unsigned)(now / std::max(grays / 30, 1.))); }
std::vector<Piece> Hot::Surface(double x, double z, double reach) {
    std::vector<Tile> t;
    const auto close = [&](At a) { return std::hypot(land.X(a) - x, land.Z(a) - z) < reach; };
    for (const auto& [k, c] : hot) if (const At a = CellOf(k); close(a)) if (const double h = High(land, a); std::isfinite(h)) t.push_back({ a, h, HOT });
    for (auto i = fresh.begin(); i != fresh.end();) {
        const At a = CellOf(i->first);
        if (!close(a)) { ++i; continue; }
        const double h = High(land, a);
        if (On(land, a) != land.asphalt || std::fabs(h - i->second.y) > .015) { i = fresh.erase(i); continue; }      // broken up, or something lies on it
        t.push_back({ a, h, Shade(i->second) });
        ++i;
    }
    return Merge(land.cell, std::move(t));
}

// ---- for the file
Hot::Kept Hot::Keep() const {
    Kept k;
    for (const auto& [key, c] : hot) k.hot.push_back({ CellOf(key), c });
    for (const auto& [key, n] : fresh) k.fresh.push_back({ CellOf(key), { n.born - now, n.y, n.rough } });
    return k;
}
void Hot::Take(const Kept& k) {
    hot.clear(); watched.clear(); fresh.clear(); round.clear();
    moving = moving_age = 0; went_cold = rolled = 0; changes++;
    for (const auto& [a, c] : k.hot) {
        double thick = 0;
        if (On(land, a, &thick) != land.loose || !(c.m > 0)) continue;      // that save has it as something else
        HotCell n = c;
        n.m = std::min(n.m, thick); n.seen = -1e9;
        hot[KeyOf(a)] = n;
    }
    for (const auto& [a, n] : k.fresh) if (On(land, a) == land.asphalt) fresh[KeyOf(a)] = { now + n.born, (float)High(land, a), n.rough };
}

// ---- the machines
double Pave(Land& land, Hot& hot, Paver& p, double x, double z, double yaw, double left, double age) {
    constexpr double THIN = .05, MOST = .30;                       // m over bare ground, which would show through, and in a hollow
    const double fx = std::sin(yaw), fz = std::cos(yaw);
    if (!p.rolling || std::hypot(x - p.x, z - p.z) > 3) { p.rolling = true; p.level = NONE; p.x = x; p.z = z; }
    const double went = (x - p.x) * fx + (z - p.z) * fz;
    if (went < land.cell) {
        if (went < -.05) { p.x = x; p.z = z; }
        return 0;
    }
    double sum = 0; int n = 0;                                     // it rides on the ground ahead of it, evened out over a few metres
    Each(land, { x + fx, z + fz, yaw, p.wide / 2, .5 }, [&](At a) { if (const double h = High(land, a); std::isfinite(h) && !hot.HotAt(a)) { sum += h; n++; } });
    if (!n) return 0;
    p.level = std::isfinite(p.level) ? p.level + (sum / n - p.level) * std::min(1., went / 2) : sum / n;
    const double area = land.cell * land.cell, thick = p.deep / ROLLED;
    double used = 0;
    Each(land, { x - fx * went / 2, z - fz * went / 2, yaw, p.wide / 2, (went + land.cell) / 2 }, [&](At a) {
        const double h = High(land, a);
        if (!std::isfinite(h)) return;
        const bool paved = hot.HotAt(a) || On(land, a) == land.asphalt;
        const double want = std::min(std::max(p.level + thick, paved ? h : h + THIN), h + MOST), by = std::min(want - h, (left - used) / area);
        if (by >= LEAST) used += hot.Lay(a, by, age);
    });
    p.x = x; p.z = z;
    return std::min(used, left);
}
static int Below(Land& land, At a) {                               // what lies under the top layer
    Layer in[4];
    float base = 0;
    if (!land.Get(land.X(a), land.Z(a), in, &base)) return -1;
    int t = 3;
    while (t > 0 && in[t].thick <= 0) t--;
    for (t--; t >= 0; t--) if (in[t].thick > 0) return in[t].material;
    return -1;
}
double Grind(Land& land, Hot& hot, Mill& m, double x, double z, double yaw) {
    const double fx = std::sin(yaw), fz = std::cos(yaw);
    if (!m.rolling || std::hypot(x - m.x, z - m.z) > 3) { m.rolling = true; m.level = NONE; m.x = x; m.z = z; }
    const double went = (x - m.x) * fx + (z - m.z) * fz;
    if (went < land.cell) {
        if (went < -.05) { m.x = x; m.z = z; }
        return 0;
    }
    double sum = 0; int n = 0;                                     // its shoes slide on the road ahead of the drum
    Each(land, { x + fx * .6, z + fz * .6, yaw, GRIND / 2, .4 }, [&](At a) { if (const double h = High(land, a); std::isfinite(h)) { sum += h; n++; } });
    if (!n) return 0;
    m.level = std::isfinite(m.level) ? m.level + (sum / n - m.level) * std::min(1., went / 2) : sum / n;
    double off = 0;
    Each(land, { x - fx * went / 2, z - fz * went / 2, yaw, GRIND / 2, (went + land.cell) / 2 }, [&](At a) {
        const double h = High(land, a);
        if (!std::isfinite(h) || hot.HotAt(a)) return;
        double by = std::min(h - (m.level - m.deep), m.deep + .08);
        if (by < .003) return;
        if (Below(land, a) == land.asphalt && On(land, a) == land.loose) {      // loose stones on the road come along. A gravel road it leaves alone
            const double took = Lower(land, a, by, land.loose);
            off += took; by -= took;
        }
        if (const double got = Lower(land, a, by, land.asphalt); got > 0) { off += got; hot.Forget(a); }
    });
    m.x = x; m.z = z;
    return off * land.cell * land.cell;
}
double Heap(Land& land, double x, double z, double m3) {
    constexpr double R = .6;
    double shares = 0;
    const Rect r{ x, z, 0, R, R };
    const auto share = [&](At a) { return std::max(0., R - std::hypot(land.X(a) - x, land.Z(a) - z)); };
    Each(land, r, [&](At a) { shares += share(a); });
    double laid = 0;
    if (shares > 0) Each(land, r, [&](At a) { if (const double by = m3 * share(a) / shares / (land.cell * land.cell); by > 0 && Raise(land, a, by, land.loose)) laid += by; });
    return laid * land.cell * land.cell;
}
double Paved(Land& land, const Rect& r, const int* materials, int n) {
    int all = 0, good = 0;
    Each(land, r, [&](At a) {
        const int on = On(land, a);
        all++;
        good += on >= 0 && std::find(materials, materials + n, on) != materials + n;
    });
    return all ? (double)good / all : 0;
}
}
