#include "paint.h"
#include <algorithm>
#include <cstdio>
#include <unordered_map>
#include <utility>

namespace mix {
static double Turned(double a) { return std::remainder(a, 2 * PI); }
double Course::Length() const { double m = 0; for (size_t i = 1; i < p.size(); i++) m += std::hypot(p[i].x - p[i - 1].x, p[i].z - p[i - 1].z); return m; }
Course::Hit Course::Near(double x, double z) const {
    Hit h;
    double run = 0;
    for (size_t i = 1; i < p.size(); i++) {
        const double dx = p[i].x - p[i - 1].x, dz = p[i].z - p[i - 1].z, m = std::hypot(dx, dz);
        if (m < 1e-9) continue;
        const double f = std::clamp(((x - p[i - 1].x) * dx + (z - p[i - 1].z) * dz) / (m * m), 0., 1.), ox = x - p[i - 1].x - dx * f, oz = z - p[i - 1].z - dz * f, off = std::hypot(ox, oz);
        if (off < h.off) h = { run + f * m, oz * dx - ox * dz >= 0 ? off : -off, off, std::atan2(dx, dz) };
        run += m;
    }
    return h;
}
double Course::Beyond(double x, double z, const Hit& h) const {
    if (p.empty() || (h.s > 1e-6 && h.s < Length() - 1e-6)) return 0;
    const Dot& e = h.s > 1e-6 ? p.back() : p.front();
    return std::fabs((x - e.x) * std::sin(h.yaw) + (z - e.z) * std::cos(h.yaw));
}
Dot Course::At(double s, double beside, double* yaw) const {
    if (p.empty()) return {};
    const auto way = [&](size_t i) { return std::atan2(p[i + 1].x - p[i].x, p[i + 1].z - p[i].z); };
    size_t i = 0;
    double m = 0;
    for (; i + 1 < p.size(); i++) { m = std::hypot(p[i + 1].x - p[i].x, p[i + 1].z - p[i].z); if (s <= m || i + 2 >= p.size()) break; s -= m; }
    if (i + 1 >= p.size()) { if (yaw) *yaw = 0; return p[0]; }
    const double f = m > 1e-9 ? std::clamp(s / m, 0., 1.) : 0, here = way(i);
    const double before = i ? Turned(way(i - 1) - here) / 2 : 0, after = i + 2 < p.size() ? Turned(way(i + 1) - here) / 2 : 0;
    const double turn = here + before * (1 - f) + after * f;       // at a corner it looks halfway, so what runs beside it has no step there
    if (yaw) *yaw = turn;
    return { p[i].x + (p[i + 1].x - p[i].x) * f - std::cos(turn) * beside, p[i].z + (p[i + 1].z - p[i].z) * f + std::sin(turn) * beside };
}
Course Course::Part(double from, double to) const {
    Course c;
    double run = 0;
    c.p.push_back(At(from));
    for (size_t i = 1; i < p.size(); i++) { run += std::hypot(p[i].x - p[i - 1].x, p[i].z - p[i - 1].z); if (run > from + 1e-6 && run < to - 1e-6) c.p.push_back(p[i]); }
    c.p.push_back(At(to));
    return c;
}
std::vector<Chain> Chains(const std::vector<Link>& all, const std::function<Dot(uint32_t)>& at) {
    std::unordered_map<uint32_t, std::vector<size_t>> of;
    for (size_t i = 0; i < all.size(); i++) { of[all[i].a].push_back(i); of[all[i].b].push_back(i); }
    std::vector<char> used(all.size());
    std::vector<Chain> out;
    const auto Walk = [&](size_t i, uint32_t from) {
        Chain c;
        c.way.p.push_back(at(from));
        for (;;) {
            used[i] = 1; c.ids.push_back(all[i].id);
            from = all[i].a == from ? all[i].b : all[i].a;
            c.way.p.push_back(at(from));
            const auto& on = of[from];
            if (on.size() != 2) break;
            const size_t n = on[0] == i ? on[1] : on[0];
            if (used[n]) break;
            i = n;
        }
        out.push_back(std::move(c));
    };
    for (size_t i = 0; i < all.size(); i++) for (const uint32_t end : { all[i].a, all[i].b }) if (!used[i] && of[end].size() != 2) Walk(i, end);
    for (size_t i = 0; i < all.size(); i++) if (!used[i]) Walk(i, all[i].a);      // rings
    return out;
}
std::vector<Dot> Fewer(const std::vector<Dot>& p, double off) {
    if (p.size() < 3) return p;
    std::vector<char> stays(p.size());
    stays.front() = stays.back() = 1;
    std::vector<std::pair<size_t, size_t>> todo{ { 0, p.size() - 1 } };
    while (!todo.empty()) {
        const auto [a, b] = todo.back();
        todo.pop_back();
        size_t worst = 0;
        double most = off;
        for (size_t i = a + 1; i < b; i++) if (const double d = Course{ { p[a], p[b] } }.Near(p[i].x, p[i].z).off; d < 1e8 && d > most) { most = d; worst = i; }
        if (worst) { stays[worst] = 1; todo.push_back({ a, worst }); todo.push_back({ worst, b }); }
    }
    std::vector<Dot> out;
    for (size_t i = 0; i < p.size(); i++) if (stays[i]) out.push_back(p[i]);
    return out;
}
std::vector<Dot> Curve(const std::vector<Dot>& q, double step) {
    if (q.size() < 3) return q;
    std::vector<Dot> out{ q[0] };
    const auto P = [&](size_t i, int by) -> Dot {
        if (by < 0 && i == 0) return { 2 * q[0].x - q[1].x, 2 * q[0].z - q[1].z };
        const size_t n = i + (size_t)by;
        return by < 0 ? q[i - 1] : n < q.size() ? q[n] : Dot{ 2 * q.back().x - q[q.size() - 2].x, 2 * q.back().z - q[q.size() - 2].z };
    };
    for (size_t i = 0; i + 1 < q.size(); i++) {
        const Dot a = P(i, -1), b = q[i], d = q[i + 1], e = P(i, 2);
        const double m = std::hypot(d.x - b.x, d.z - b.z), in = m / std::max(1., std::hypot(d.x - a.x, d.z - a.z)), on = m / std::max(1., std::hypot(e.x - b.x, e.z - b.z));
        const int n = std::clamp((int)std::ceil(m / step), 1, 400);
        for (int j = 1; j <= n; j++) {
            const double s = (double)j / n, s2 = s * s, s3 = s2 * s, h0 = 2 * s3 - 3 * s2 + 1, h1 = s3 - 2 * s2 + s, h2 = -2 * s3 + 3 * s2, h3 = s3 - s2;
            out.push_back({ h0 * b.x + h1 * (d.x - a.x) * in + h2 * d.x + h3 * (e.x - b.x) * on, h0 * b.z + h1 * (d.z - a.z) * in + h2 * d.z + h3 * (e.z - b.z) * on });
        }
    }
    return out;
}
Strip::Strip(const double* xyz, int points, double f, double t, double by, double w) : from(f), to(t), beside(by), wide(w > 0 ? w : 10) {
    for (int i = 0; xyz && i < points; i++) if (std::isfinite(xyz[i * 3] + xyz[i * 3 + 2])) line.p.push_back({ xyz[i * 3], xyz[i * 3 + 2] });
    const double all = line.Length();
    from = std::clamp(std::isfinite(from) ? from : 0, 0., all); to = to > 0 ? std::min(to, all) : all;
    if (!std::isfinite(beside)) beside = 0;
}
bool Strip::Has(double x, double z, double* s) const {
    const Course::Hit h = line.Near(x, z);
    if (s) *s = h.s;
    return h.off <= std::fabs(beside) + wide / 2 && std::fabs(h.beside - beside) <= wide / 2 && h.s >= from - 1e-9 && h.s <= to + 1e-9;
}

namespace paint {
// 10 cm is the least a line in the US has, 15 cm the edges of a fast road
const Look LOOKS[KINDS] = {
    { "double_yellow", "Yellow, double", true, 2, { { -.10, .10, false }, { .10, .10, false } }, 0 },
    { "broken_yellow", "Yellow, broken", true, 1, { { 0, .10, true } }, 0 },
    { "solid_broken_yellow", "Yellow, solid and broken", true, 2, { { -.10, .10, true }, { .10, .10, false } }, 0 },
    { "white_edge", "White edge line", false, 1, { { 0, .15, false } }, 0 },
    { "broken_white", "White lane line, broken", false, 1, { { 0, .10, true } }, 0 },
    { "stop_bar", "Stop bar", false, 1, { { 0, .45, false } }, 0 },
    { "arrow_straight", "Arrow, straight on", false, 0, {}, .75 },
    { "arrow_left", "Arrow, left", false, 0, {}, .9 },
    { "arrow_right", "Arrow, right", false, 0, {}, .9 },
    { "arrow_straight_left", "Arrow, straight on and left", false, 0, {}, 1.3 },
    { "arrow_straight_right", "Arrow, straight on and right", false, 0, {}, 1.3 },
    { "off", "Take paint off", false, 0, {}, 0 } };
int KindOf(const std::string& id) { for (int i = 0; i < MARKS; i++) if (id == LOOKS[i].id) return i; return -1; }
double Liters(int kind, double m) {
    const Look& l = LOOKS[kind];
    double m2 = l.m2;
    for (int i = 0; i < l.tracks; i++) m2 += m * l.track[i].wide * (l.track[i].broken ? DASH / EVERY : 1);
    return m2 * M2;
}
static double Half(int kind) { double w = 0; for (int i = 0; i < LOOKS[kind].tracks; i++) w = std::max(w, std::fabs(LOOKS[kind].track[i].off) + LOOKS[kind].track[i].wide / 2); return w; }

void Paint::Take(const Kept& k) {
    *this = {};
    for (const Stroke& s : k.lines) { Line l; l.id = next++; l.s = s; l.length = s.way.Length(); if (l.length > .01) lines.push_back(std::move(l)); }
    for (const Mark& m : k.marks) { Arrow a; a.m = m; marks.push_back(a); }
}
Kept Paint::Keep() const {
    Kept k;
    for (const Line& l : lines) if (l.length > .05) k.lines.push_back(l.s);      // not one that has just begun
    for (const Arrow& a : marks) k.marks.push_back(a.m);
    return k;
}
Paint::Line* Paint::Of(uint32_t id) { for (Line& l : lines) if (l.id == id) return &l; return nullptr; }
const Paint::Line* Paint::Near(double x, double z, double within, Course::Hit* hit, uint32_t but) const {
    const Line* best = nullptr;
    Course::Hit got;
    got.off = within;
    for (const Line& l : lines) if (l.id != but && l.s.kind != STOP) if (const Course::Hit h = l.s.way.Near(x, z); h.off < got.off) { got = h; best = &l; }
    if (best && hit) *hit = got;
    return best;
}

void Paint::Begin(int kind, bool deck, double x, double z, double yaw) {
    Lift();
    if (kind < 0 || kind >= LINES) return;
    constexpr double TO = .4;
    double phase = 0;
    for (Line& l : lines) {
        if (l.s.kind != kind || l.s.deck != deck || l.s.way.p.size() < 2) continue;
        const Dot end = l.s.way.p.back();
        const Course::Hit h = l.s.way.Near(x, z);
        if (h.off > TO) continue;
        const double turn = std::fabs(Turned(h.yaw - yaw));
        if (std::hypot(end.x - x, end.z - z) < TO && turn < .7) { pen = l.id; since.clear(); since.push_back(end); return; }      // it goes on
        if (turn < .7) phase = std::fmod(l.s.phase + h.s, EVERY);
        else if (turn > PI - .7) phase = std::fmod(DASH - l.s.phase - h.s + 1000 * EVERY, EVERY);      // the same pattern, from the other side
    }
    Line l;
    l.id = pen = next++;
    l.s = { kind, deck, phase, { { { x, z } } } };
    lines.push_back(std::move(l));
    since.clear();
}
double Paint::To(double x, double z) {
    Line* l = Of(pen);
    if (!l) { pen = 0; return 0; }
    std::vector<Dot>& p = l->s.way.p;
    const Dot last = p.back();
    const double d = std::hypot(x - last.x, z - last.z);
    if (d < .05 || d > 3) return 0;
    const double was = l->length;
    // as long as all places since the last corner lie on the way from there to here, that corner and this place are enough
    bool straight = p.size() > 1 && since.size() < 400 && !since.empty();
    if (straight) {
        const Course to{ { p[p.size() - 2], { x, z } } };
        for (const Dot& q : since) if (to.Near(q.x, q.z).off > .012) { straight = false; break; }
        if (std::hypot(x - p[p.size() - 2].x, z - p[p.size() - 2].z) < std::hypot(last.x - p[p.size() - 2].x, last.z - p[p.size() - 2].z)) straight = false;      // back where one came from
    }
    if (straight) p.back() = { x, z };
    else { p.push_back({ x, z }); since.clear(); }
    since.push_back({ x, z });
    l->length = l->s.way.Length();
    Changed(*l, was - CHUNK / 4);
    Wipe(last, { x, z }, Half(l->s.kind), pen);
    changes++;
    return std::max(0., Of(pen)->length - was);
}
void Paint::Lift() {
    if (Line* l = Of(pen); l && l->length < .15) std::erase_if(lines, [&](const Line& o) { return o.id == pen; });
    else if (l) { l->s.way.p = Fewer(l->s.way.p, .012); l->length = l->s.way.Length(); }
    pen = 0; since.clear();
}
void Paint::Put(const Mark& m) { Arrow a; a.m = m; marks.push_back(a); changes++; }
void Paint::Changed(Line& l, double from) {                        // what is drawn from there on is another
    const int k = (int)std::floor((l.org + std::max(0., from)) / CHUNK);
    l.flats.erase(l.flats.lower_bound(k), l.flats.end());
}
void Paint::Cut(size_t i, double from, double to) {
    Line& l = lines[i];
    const double all = l.length;
    const auto first = [](double org) { return (int)std::ceil(org / STEP - 1e-6); };
    const bool left = from > LEAST, right = all - to > LEAST;
    const int k0 = first(l.org);
    Line r;
    if (right) {
        r.id = next++; r.org = l.org + to;
        r.s = { l.s.kind, l.s.deck, std::fmod(l.s.phase + to, EVERY), l.s.way.Part(to, all) };
        r.length = r.s.way.Length();
        const int k = first(r.org) - k0;
        if (k < (int)l.high.size()) r.high.assign(l.high.begin() + std::max(0, k), l.high.end());
        for (const auto& [c, f] : l.flats) if (c * CHUNK >= r.org) r.flats[c] = f;
        if (pen == l.id) pen = r.id;
    }
    changes++;
    if (left) {
        Changed(l, from - 1e-6);
        l.s.way = l.s.way.Part(0, from);
        l.length = l.s.way.Length();
        l.high.resize(std::min(l.high.size(), (size_t)std::max(0, (int)std::floor((l.org + from) / STEP + 1e-6) - k0 + 1)));
        if (right) lines.push_back(std::move(r));
        else if (pen == l.id) { pen = 0; since.clear(); }
        return;
    }
    if (right) { lines[i] = std::move(r); return; }
    if (pen == l.id) { pen = 0; since.clear(); }
    lines.erase(lines.begin() + (ptrdiff_t)i);
}
double Paint::Wipe(Dot a, Dot b, double half, uint32_t but, bool any) {
    double gone = 0;
    const double way = std::atan2(b.x - a.x, b.z - a.z);
    for (size_t i = lines.size(); i-- > 0;) {
        const Line& l = lines[i];
        if (l.id == but || l.s.way.p.size() < 2) continue;
        const Course::Hit p = l.s.way.Near(a.x, a.z), q = l.s.way.Near(b.x, b.z);
        const double reach = half + Half(l.s.kind) - .01;
        const bool on_a = p.off < reach, on_b = q.off < reach;
        if (!(any ? on_a || on_b : on_a && on_b)) continue;
        if (!any && std::fabs(std::sin(p.yaw - way)) > .5) continue;      // it only crosses: a stop bar and the line at the edge
        double from = std::min(on_a ? p.s : q.s, on_b ? q.s : p.s), to = std::max(on_a ? p.s : q.s, on_b ? q.s : p.s);
        if (any) { from -= half; to += half; }
        from = std::max(0., from); to = std::min(l.length, to);
        if (to - from < .01) continue;
        gone += to - from;
        Cut(i, from, to);
    }
    if (any) gone += (double)std::erase_if(marks, [&](const Arrow& m) { const double dx = b.x - m.m.x, dz = b.z - m.m.z, s = std::sin(m.m.yaw), c = std::cos(m.m.yaw); return std::fabs(dx * s + dz * c) < ARROW / 2 && std::fabs(dx * c - dz * s) < ARROW_W / 2; });
    if (gone > 0) changes++;
    return gone;
}

// ---- is the road still there
bool Paint::Check(const RoadHigh& h, int many) {
    const unsigned was = changes;
    for (int turn = 0; many > 0 && turn < 2;) {                    // at most once round
        if (at_line >= lines.size()) { at_line = at_step = 0; turn++; if (lines.empty()) break; continue; }
        Line& l = lines[at_line];
        const int k0 = (int)std::ceil(l.org / STEP - 1e-6), n = std::max(1, (int)std::floor((l.org + l.length) / STEP + 1e-6) - k0 + 1);
        if ((int)l.high.size() != n) l.high.resize((size_t)n, NAN);
        double from = -1, to = -1;
        for (; at_step < (size_t)n && many > 0; at_step++, many--) {
            const double s = ((int)at_step + k0) * STEP - l.org;
            const Dot p = l.s.way.At(s);
            const double y = h(p.x, p.z, l.s.deck);
            if (y >= WAIT) continue;
            float& high = l.high[at_step];
            const bool gone = y <= GONE || !std::isfinite(y) || (std::isfinite(high) && std::fabs(y - high) > DEEP);
            if (!gone) { if (std::isfinite(high)) { if (from >= 0) break; } else { high = (float)y; if (from >= 0) break; } continue; }
            const auto half = [&](int way) {                       // how far it is gone on that side: a quarter of a meter closer
                const int o = (int)at_step + way;
                const double at = s + way * STEP / 2;
                if (at < 0 || at > l.length || !std::isfinite(high)) return STEP / 2;
                const Dot q = l.s.way.At(at);
                const double y2 = h(q.x, q.z, l.s.deck), was_ = o >= 0 && o < n && std::isfinite(l.high[(size_t)o]) ? (high + l.high[(size_t)o]) / 2. : high;
                return y2 <= GONE || (y2 < WAIT && std::fabs(y2 - was_) > DEEP) ? STEP - .02 : STEP / 2;
            };
            if (from < 0) from = s - half(-1);
            to = s + half(1);
        }
        if (from >= 0) {
            const uint32_t id = l.id;
            Cut(at_line, std::max(0., from), std::min(l.length, to));
            if (at_line < lines.size() && lines[at_line].id != id) at_step = 0;      // its front went
            continue;
        }
        if (at_step >= (size_t)n) { at_step = 0; at_line++; }
    }
    for (int i = 0; i < 4 && !marks.empty(); i++) {
        if (++at_mark >= marks.size()) at_mark = 0;
        Arrow& a = marks[at_mark];
        bool gone = false;
        for (int k = 0; k < 3; k++) {
            const double along = (k - 1) * ARROW * .4, y = h(a.m.x + std::sin(a.m.yaw) * along, a.m.z + std::cos(a.m.yaw) * along, a.m.deck);
            if (y >= WAIT) continue;
            gone = gone || y <= GONE || !std::isfinite(y) || (std::isfinite(a.high[k]) && std::fabs(y - a.high[k]) > DEEP);
            if (!std::isfinite(a.high[k])) a.high[k] = (float)y;
        }
        if (gone) { marks.erase(marks.begin() + (ptrdiff_t)at_mark); changes++; }
    }
    return changes != was;
}
bool Paint::CheckAll(const RoadHigh& h) {
    const unsigned was = changes;
    at_line = at_step = 0;
    double all = 1000;
    for (const Line& l : lines) all += l.length / STEP + 2;
    Check(h, (int)all * 2);
    for (size_t i = 0; i < marks.size(); i += 4) Check(h, 0);
    return changes != was;
}

// ---- what one sees
void Paint::Make(Line& l, int chunk, const RoadHigh& h) {
    std::vector<Flat>& out = l.flats[chunk];
    out.clear();
    const double begin = std::max(0., chunk * CHUNK - l.org), end = std::min(l.length, (chunk + 1) * CHUNK - l.org);
    const Look& look = LOOKS[l.s.kind];
    struct Spot { double s, x, y, z; };
    std::vector<Spot> v;
    for (int t = 0; t < look.tracks; t++) {
        const Track& track = look.track[t];
        const auto Run = [&](double from, double to) {             // straight pieces as long as the road and the line allow
            if (to - from < .02) return;
            v.clear();
            const int n = std::max(1, (int)std::ceil((to - from) / .25));
            for (int i = 0; i <= n; i++) {
                const double s = from + (to - from) * i / n;
                const Dot p = l.s.way.At(s, track.off);
                const double y = h(p.x, p.z, l.s.deck);
                v.push_back({ s, p.x, y, p.z });
            }
            for (size_t i = 0; i < v.size();) {
                if (!(std::fabs(v[i].y) < 1e8)) { i++; continue; }      // no road, or not there yet
                size_t last = i;
                double up = 0;
                for (size_t j = i + 1; j < v.size() && v[j].s - v[i].s <= 24.01; j++) {
                    if (!(std::fabs(v[j].y) < 1e8)) break;
                    double most = 0, least = 0, off = 0;
                    const Course c{ { { v[i].x, v[i].z }, { v[j].x, v[j].z } } };
                    for (size_t k = i + 1; k < j; k++) {
                        const double f = (v[k].s - v[i].s) / (v[j].s - v[i].s), e = v[k].y - (v[i].y + (v[j].y - v[i].y) * f);
                        most = std::max(most, e); least = std::min(least, e);
                        off = std::max(off, c.Near(v[k].x, v[k].z).off);
                    }
                    if (most - least > .02 || off > .012) break;
                    last = j; up = most;
                }
                if (last == i) { i++; continue; }
                Flat f{ { v[i].x, v[i].y + up, v[i].z }, { v[last].x, v[last].y + up, v[last].z }, (float)track.wide, 0, look.yellow };
                if (track.wide > .3) {                             // a bar is wide enough to lean with the road
                    const double x = (v[i].x + v[last].x) / 2, z = (v[i].z + v[last].z) / 2, yaw = std::atan2(v[last].x - v[i].x, v[last].z - v[i].z), c = std::cos(yaw) * track.wide / 2, s = std::sin(yaw) * track.wide / 2;
                    if (const double r = h(x - c, z + s, l.s.deck), q = h(x + c, z - s, l.s.deck); std::fabs(r) < 1e8 && std::fabs(q) < 1e8) f.lean = (float)std::clamp((r - q) / track.wide, -.3, .3);
                }
                out.push_back(f);
                i = last;
            }
        };
        if (!track.broken) { Run(begin, end); continue; }
        for (double s = begin - std::fmod(l.s.phase + begin, EVERY); s < end; s += EVERY) Run(std::max(s, begin), std::min(s + DASH, end));
    }
}
int Paint::See(double x, double z, double within, const RoadHigh& h, int chunks, std::vector<const Flat*>* out) {
    int left = 0;
    out->clear();
    for (Line& l : lines) {
        if (l.length < .05) continue;
        const int first = (int)std::floor(l.org / CHUNK), last = (int)std::floor((l.org + l.length - 1e-6) / CHUNK);
        for (int c = first; c <= last; c++) {
            const double a = std::max(0., c * CHUNK - l.org), b = std::min(l.length, (c + 1) * CHUNK - l.org);
            const Dot m = l.s.way.At((a + b) / 2);
            if (std::hypot(m.x - x, m.z - z) > within + (b - a) / 2) continue;
            if (!l.flats.count(c)) { if (chunks <= 0) { left++; continue; } chunks--; Make(l, c, h); }
            for (const Flat& f : l.flats[c]) if (std::hypot((f.a[0] + f.b[0]) / 2 - x, (f.a[2] + f.b[2]) / 2 - z) < within) out->push_back(&f);
        }
        for (auto i = l.flats.begin(); i != l.flats.end();) {      // those far off are made again when one comes back
            const Dot m = l.s.way.At((i->first + .5) * CHUNK - l.org);
            if (std::hypot(m.x - x, m.z - z) > within * 2 + CHUNK) i = l.flats.erase(i); else ++i;
        }
    }
    return left;
}

// ---- counting
bool Paint::Painted(int kind, double x, double z, double yaw, double off) const {
    for (const Line& l : lines) {
        if (kind < 0 ? l.s.kind == STOP : l.s.kind != kind) continue;
        if (const Course::Hit h = l.s.way.Near(x, z); h.off < off && std::fabs(std::sin(h.yaw - yaw)) < .5) return true;
    }
    return false;
}
double Done(const Paint& p, const Planned& one) {
    const double all = one.way.Length();
    const int n = std::max(1, (int)std::ceil(all));
    int yes = 0;
    for (int i = 0; i < n; i++) { double yaw; const Dot d = one.way.At(all * (i + .5) / n, 0, &yaw); yes += p.Painted(one.kind, d.x, d.z, yaw, .3); }
    return (double)yes / n;
}
double Share(const Paint& p, const std::vector<Planned>& plan, const Strip& s) {
    if (s.line.p.size() < 2 || s.to <= s.from) return 0;
    size_t all = 0, yes = 0;
    for (const Planned& one : plan) {
        const double m = one.way.Length();
        const int n = std::max(1, (int)std::ceil(m));
        for (int i = 0; i < n; i++) {
            double yaw;
            const Dot d = one.way.At(m * (i + .5) / n, 0, &yaw);
            if (!s.Has(d.x, d.z)) continue;
            all++; yes += p.Painted(one.kind, d.x, d.z, yaw, .3);
        }
    }
    if (all) return 100. * (double)yes / (double)all;
    // Nothing is planned. A long line counts for a side when it runs in the outer three quarters of it
    const double half = s.wide / 2;
    std::vector<const Paint::Line*> some;
    for (const Paint::Line& l : p.lines) if (l.s.kind != STOP) some.push_back(&l);
    const int n = std::max(1, (int)std::ceil(s.to - s.from));
    std::vector<char> side[2] = { std::vector<char>((size_t)n), std::vector<char>((size_t)n) };
    for (const Paint::Line* l : some) for (double at = 0; at <= l->length; at += .5) {      // walked along once, not searched for each meter
        double yaw;
        const Dot d = l->s.way.At(at, 0, &yaw);
        const Course::Hit h = s.line.Near(d.x, d.z);
        const double by = h.beside - s.beside;
        if (h.s < s.from || h.s > s.to || std::fabs(by) < half * .25 || std::fabs(by) > half + .5 || std::fabs(std::sin(h.yaw - yaw)) > .5) continue;
        side[by > 0][(size_t)std::min(n - 1, (int)((h.s - s.from) / (s.to - s.from) * n))] = 1;
    }
    for (const auto& v : side) yes += (size_t)std::count(v.begin(), v.end(), (char)1);
    return 100. * (double)yes / (2. * n);
}

// ---- following
double Even(double beside, double half) {                          // the middle of the road, its lanes, and its edges with the whole line on the road
    double best = std::round(beside / .05) * .05, off = .3;
    const auto maybe = [&](double at) { if (const double d = std::fabs(beside - at); d < off) { off = d; best = at; } };
    maybe(0);
    if (half > 0) for (double side : { -1., 1. }) maybe(side * (half - .15));
    for (int lane : { -3, -2, -1, 1, 2, 3 }) if (!(half > 0) || std::fabs(lane * 3.6) < half - .5) maybe(lane * 3.6);
    return best;
}
bool Guide::At(double x, double z, double within, Dot* to, double* yaw, bool* past) const {
    if (what == NOTHING || way.p.size() < 2) return false;
    const Course::Hit h = way.Near(x, z);
    const double on = way.Beyond(x, z, h);
    if (past) *past = on > .1;
    if (on > .1) {                                                 // straight on from there
        if (!past) return false;
        *to = way.At(h.s, beside, yaw);
        const double by = h.s > 1e-6 ? on : -on, s = std::sin(*yaw), c = std::cos(*yaw), dx = x - to->x, dz = z - to->z;
        if (std::fabs(dx * c - dz * s) > within) return false;
        *to = { to->x + s * by, to->z + c * by };
        if (back) *yaw = Turned(*yaw + PI);
        return true;
    }
    if (std::fabs(h.beside - beside) > within) return false;
    *to = way.At(h.s, beside, yaw);
    if (back) *yaw = Turned(*yaw + PI);
    return true;
}
Guide Find(double x, double z, double yaw, const std::vector<Planned>& plan, const std::vector<Road>& roads, const Paint& p) {
    Guide g;
    double best = 1.5;
    const auto good = [&](const Course& c, const Course::Hit& h) { return h.off < best && std::fabs(std::sin(h.yaw - yaw)) < .6 && c.Beyond(x, z, h) < .1; };
    const auto take = [&](Guide::What what, const Course& c, const Course::Hit& h, double beside, int kind) { best = h.off; g.what = what; g.way = c; g.beside = beside; g.back = std::cos(h.yaw - yaw) < 0; g.kind = kind; };
    for (const Planned& one : plan) if (const Course::Hit h = one.way.Near(x, z); good(one.way, h)) take(Guide::PLAN, one.way, h, 0, one.kind);
    if (g.what != Guide::NOTHING) return g;
    best = 9;                                                      // m: two lanes and a shoulder
    for (const Road& c : roads) if (const Course::Hit h = c.way.Near(x, z); good(c.way, h)) take(Guide::BESIDE, c.way, h, Even(h.beside, c.wide / 2), -1);
    if (g.what != Guide::NOTHING) return g;
    for (const Paint::Line& l : p.lines) if (l.s.kind != STOP && l.length > 2) if (const Course::Hit h = l.s.way.Near(x, z); h.off > .3 && good(l.s.way, h)) take(Guide::BESIDE, l.s.way, h, Even(h.beside, 0), -1);
    return g;
}
Guide Across(double x, double z, double yaw, const std::vector<Road>& roads, const Paint& p) {
    double best = 9, way = NAN;
    const auto look = [&](const Course& c) { if (const Course::Hit h = c.Near(x, z); h.off < best && std::fabs(std::cos(h.yaw - yaw)) < .6) { best = h.off; way = h.yaw; } };
    for (const Road& c : roads) look(c.way);
    if (!std::isfinite(way)) for (const Paint::Line& l : p.lines) if (l.s.kind != STOP && l.length > 2) look(l.s.way);
    Guide g;
    if (!std::isfinite(way)) return g;
    const double to = std::cos(way + PI / 2 - yaw) > 0 ? way + PI / 2 : way - PI / 2;
    g.what = Guide::BESIDE;
    g.way.p = { { x - std::sin(to) * 15, z - std::cos(to) * 15 }, { x + std::sin(to) * 15, z + std::cos(to) * 15 } };
    return g;
}
std::vector<Dot> Way(const std::vector<Dot>& q, const std::vector<Road>& roads) {
    if (q.size() < 2) return q;
    std::vector<Dot> out, free_{ q[0] };
    const Road* was = nullptr;
    double beside = 0;
    const auto flush = [&] { const std::vector<Dot> c = Curve(free_, 2); for (const Dot& d : c) if (out.empty() || std::hypot(d.x - out.back().x, d.z - out.back().z) > .01) out.push_back(d); free_.clear(); };
    for (size_t i = 0; i + 1 < q.size(); i++) {
        const Road* on = nullptr;
        Course::Hit a, b;
        double best = 18;
        for (const Road& r : roads) {
            const Course::Hit h = r.way.Near(q[i].x, q[i].z), k = r.way.Near(q[i + 1].x, q[i + 1].z);
            if (h.off > 9 || k.off > 9 || h.off + k.off >= best || std::fabs(h.s - k.s) < 1 || std::fabs(h.beside - k.beside) > 1.5) continue;
            best = h.off + k.off; on = &r; a = h; b = k;
        }
        if (!on) { free_.push_back(q[i + 1]); was = nullptr; continue; }
        if (on != was) beside = Even(a.beside, on->wide / 2);
        if (!free_.empty()) { free_.back() = on->way.At(a.s, beside); flush(); }
        const int n = std::max(1, (int)std::ceil(std::fabs(b.s - a.s)));
        for (int j = 1; j <= n; j++) out.push_back(on->way.At(a.s + (b.s - a.s) * j / n, beside));
        was = on;
        if (i + 2 < q.size()) free_ = { out.back() };
    }
    if (free_.size() > 1) flush();
    return Fewer(out, .03);
}
}
}
