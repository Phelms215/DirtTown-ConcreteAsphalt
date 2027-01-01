#include "bridge.h"
#include "ground.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace mix::bridge {
static std::string Text(const char* format, ...) {
    char s[300];
    va_list a;
    va_start(a, format);
    vsnprintf(s, sizeof s, format, a);
    va_end(a);
    return s;
}
static double Turn(double a) { return std::remainder(a, 2 * PI); }
static double Way(const double a[3], const double b[3]) { return std::atan2(b[0] - a[0], b[2] - a[2]); }
static double Flat(const double a[3], const double b[3]) { return std::hypot(b[0] - a[0], b[2] - a[2]); }
static Pos FootAt(const Kind& k, const Part& p, size_t i) { return Placed(k, p, k.feet[i].at); }
static bool Beam(const Kind& k) { return k.Lies() && k.feet[0].type == "beam"; }
static bool Holds(const Kind& k, const char* type) { return std::any_of(k.seats.begin(), k.seats.end(), [&](const Seat& s) { return s.type == type; }); }
static double Long(const Kind& k) { return std::hypot(k.feet[1].at[0] - k.feet[0].at[0], k.feet[1].at[2] - k.feet[0].at[2]); }
static std::string A(const std::string& name) { return (std::string("aeiou").find(name[0]) != std::string::npos ? "an " : "a ") + name; }
static size_t Under(const Ups& all, const double foot[3], const std::string& type, size_t but) {      // whose seat that is
    for (size_t i = 0; i < all.size(); i++) if (i != but && std::fabs(all[i].p->foot[0] - foot[0]) < 20 && std::fabs(all[i].p->foot[2] - foot[2]) < 20)
        for (size_t n = 0; n < all[i].k->seats.size(); n++) if (all[i].k->seats[n].type == type) {
            const SeatSpot s = SeatAt(*all[i].k, *all[i].p, n);
            if (std::hypot(s.at[0] - foot[0], s.at[1] - foot[1], s.at[2] - foot[2]) < .12) return i;
        }
    return all.size();
}

// ---- spans
Part Span::Slot(int i) const {
    Part p;
    const double t = (i + .5) / slots;
    for (int k = 0; k < 3; k++) p.foot[k] = a[k] + (b[k] - a[k]) * t;
    p.yaw = yaw; p.pitch = pitch;
    return p;
}
static size_t Half(const Ups& all, size_t i) {                   // the other cap of this pier. all.size(): there is none
    size_t best = all.size();
    double off = PAIR_BY;
    for (size_t n = 0; n < all.size(); n++) if (n != i && Holds(*all[n].k, "beam")) {
        const double dx = all[n].p->foot[0] - all[i].p->foot[0], dz = all[n].p->foot[2] - all[i].p->foot[2], yaw = all[i].p->yaw;
        const double side = dx * std::cos(yaw) - dz * std::sin(yaw), front = dx * std::sin(yaw) + dz * std::cos(yaw);
        if (std::fabs(front) < PAIR_BY && std::fabs(std::fabs(side) - PAIR) < off && std::fabs(all[n].p->foot[1] - all[i].p->foot[1]) < 1) { off = std::fabs(std::fabs(side) - PAIR); best = n; }
    }
    return best;
}
std::vector<Span> Spans(const Ups& all) {
    struct Lying { size_t beam, on[2]; double top[2][3]; };
    std::vector<Span> v;
    std::vector<std::vector<Lying>> lie;
    std::vector<size_t> half(all.size(), all.size());
    for (size_t i = 0; i < all.size(); i++) if (Holds(*all[i].k, "beam")) half[i] = Half(all, i);
    for (size_t i = 0; i < all.size(); i++) if (Beam(*all[i].k)) {
        Lying l{ i, {}, {} };
        bool lies = true;
        for (size_t e = 0; e < 2; e++) {
            const Pos f = FootAt(*all[i].k, *all[i].p, e);
            l.on[e] = Under(all, f.at, "beam", i);
            lies = lies && l.on[e] < all.size();
            std::copy(f.at, f.at + 3, l.top[e]); l.top[e][1] += all[i].k->tall;
        }
        if (!lies) continue;
        size_t s = 0;
        const auto of = [&](size_t part, const size_t pair[2]) { return part == pair[0] || part == pair[1]; };
        for (; s < v.size(); s++) {
            if (of(l.on[0], v[s].from) && of(l.on[1], v[s].to)) break;
            if (of(l.on[1], v[s].from) && of(l.on[0], v[s].to)) { std::swap(l.on[0], l.on[1]); std::swap(l.top[0], l.top[1]); break; }
        }
        if (s == v.size()) {
            Span n;
            for (size_t e = 0; e < 2; e++) { size_t* pair = e ? n.to : n.from; pair[0] = l.on[e]; pair[1] = half[l.on[e]] < all.size() ? half[l.on[e]] : l.on[e]; }
            v.push_back(n); lie.push_back({});
        }
        v[s].beams.push_back(i); lie[s].push_back(l);
    }
    for (size_t s = 0; s < v.size(); s++) {
        Span& n = v[s];
        double uneven = 0;
        for (size_t e = 0; e < 2; e++) {
            const size_t* pair = e ? n.to : n.from;
            double* at = e ? n.b : n.a;
            double low = 1e9, high = -1e9;
            for (const Lying& l : lie[s]) { low = std::min(low, l.top[e][1]); high = std::max(high, l.top[e][1]); }
            for (int k : { 0, 2 }) at[k] = (all[pair[0]].p->foot[k] + all[pair[1]].p->foot[k]) / 2;
            at[1] = (low + high) / 2;
            uneven = std::max(uneven, high - low);
        }
        const double lng = Flat(n.a, n.b), c = std::cos(n.yaw = Way(n.a, n.b)), q = std::sin(n.yaw);
        n.pitch = std::atan2(n.b[1] - n.a[1], lng);
        n.slots = (int)std::lround(Long(*all[n.beams[0]].k) / PANEL);
        std::vector<double> side;
        for (const Lying& l : lie[s]) side.push_back(((l.top[0][0] + l.top[1][0] - n.a[0] - n.b[0]) * c - (l.top[0][2] + l.top[1][2] - n.a[2] - n.b[2]) * q) / 2);
        std::sort(side.begin(), side.end());
        double gap = 0;
        for (size_t i = 1; i < side.size(); i++) gap = std::max(gap, side[i] - side[i - 1]);
        if (n.from[0] == n.from[1] || n.to[0] == n.to[1]) n.why = "The deck is as wide as two caps side by side, 4 m from middle to middle. One end of these beams has only one";
        else if (side.front() > .2 - OUTER || side.back() < OUTER - .2) n.why = "The deck needs a beam on the outer seat on each side";
        else if (gap > 2.9) n.why = Text("There are %.1f m between two of these beams. Lay one more between them", gap);
        else if (uneven > .03) n.why = Text("One side of these beams is %.0f cm lower than the other. Both footings of a pier have to be level", uneven * 100);
    }
    return v;
}
static int SlotOf(const Span& s, const Part& p) {
    for (int i = 0; i < s.slots; i++) { const Part q = s.Slot(i); if (std::hypot(q.foot[0] - p.foot[0], q.foot[1] - p.foot[1], q.foot[2] - p.foot[2]) < .15) return i; }
    return -1;
}
static std::pair<int, int> Panel(const Part& p, const std::vector<Span>& spans) {      // which span it lies on, and where there
    for (size_t s = 0; s < spans.size(); s++) if (Flat(p.foot, spans[s].a) < 20) if (const int i = SlotOf(spans[s], p); i >= 0) return { (int)s, i };
    return { -1, -1 };
}

// ---- what bears what
bool Rests(size_t i, const Ups& all, const std::vector<Span>& spans) {
    const Stood& o = all[i];
    if (o.p->based) return true;
    if (o.k->Lies()) { for (size_t e = 0; e < 2; e++) if (Under(all, FootAt(*o.k, *o.p, e).at, o.k->feet[e].type, i) == all.size()) return false; return true; }
    if (o.k->On("deck")) { const auto [s, n] = Panel(*o.p, spans); return s >= 0 && spans[(size_t)s].why.empty(); }
    for (size_t n = 0; n < all.size(); n++) if (n != i && SitsOn(*all[n].k, *all[n].p, o.p->foot)) return true;
    return false;
}
bool Bears(size_t i, const Ups& all, const std::vector<Span>& spans) {
    for (size_t n = 0; n < all.size(); n++) if (n != i && !all[n].p->based) {
        const Stood& o = all[n];
        if (o.k->Lies()) { for (size_t e = 0; e < 2; e++) if (Under(all, FootAt(*o.k, *o.p, e).at, o.k->feet[e].type, n) == i) return true; }
        else if (o.k->On("deck")) { const auto [s, at] = Panel(*o.p, spans); if (s >= 0) for (size_t b : spans[(size_t)s].beams) if (b == i) return true; }
        else if (SitsOn(*all[i].k, *all[i].p, o.p->foot)) return true;
    }
    return false;
}
bool Free(const Ups& all, const double seat[3], const std::string& type, const double* way) {
    for (const Stood& o : all) {
        if (std::fabs(o.p->foot[0] - seat[0]) > 20 || std::fabs(o.p->foot[2] - seat[2]) > 20) continue;
        if (!o.k->Lies()) { if (std::hypot(o.p->foot[0] - seat[0], o.p->foot[1] - seat[1], o.p->foot[2] - seat[2]) < .1) return false; continue; }
        for (size_t e = 0; e < 2; e++) {
            const Pos f = FootAt(*o.k, *o.p, e), g = FootAt(*o.k, *o.p, 1 - e);
            if (std::hypot(f.at[0] - seat[0], f.at[1] - seat[1], f.at[2] - seat[2]) > .12) continue;
            if (type != "beam" || !way || (g.at[0] - f.at[0]) * way[0] + (g.at[2] - f.at[2]) * way[2] > 0) return false;      // two beams meet on a cap, one from each side
        }
    }
    return true;
}

// ---- where it goes
static bool Reaches(const double off[3]) { return std::hypot(off[0], off[2]) < 1 && off[1] > -.6 && off[1] < .9; }
static bool Close(const double off[3]) { return std::hypot(off[0], off[2]) < 2.2 && off[1] > -1.5 && off[1] < 2.5; }
static bool Lowered(const double off[3]) { return std::hypot(off[0], off[2]) < .6 && off[1] > -.6 && off[1] < .5; }
Goes Across(const Kind& k, const Part& hung, double up, const Ups& all, const std::vector<Span>& spans) {
    struct Near { size_t who; SeatSpot s; bool ahead; double off; };
    Goes g;
    std::vector<Near> n[2];
    std::vector<SeatSpot> others;
    const std::string& type = k.feet[0].type;
    const bool beam = type == "beam";
    const double lng = Long(k);
    bool low = false;
    for (size_t i = 0; i < all.size(); i++) for (size_t q = 0; q < all[i].k->seats.size(); q++) if (all[i].k->seats[q].type == type) {
        const SeatSpot s = SeatAt(*all[i].k, *all[i].p, q);
        if (Flat(s.at, hung.foot) > 2 * lng + 4) continue;
        others.push_back(s);
        for (size_t e = 0; e < 2; e++) {
            const Pos f = FootAt(k, hung, e);
            const double off[3] = { f.at[0] - s.at[0], f.at[1] - s.at[1], f.at[2] - s.at[2] };
            g.close = g.close || Close(off);
            low = low || Lowered(off);
            if (Reaches(off)) n[e].push_back({ i, s, all[i].k->seats[q].ahead, std::hypot(off[0], off[1], off[2]) });
        }
    }
    double best = 1e9, best_no = 1e9;
    const auto No = [&](double off, const std::string& why) { if (off < best_no) { best_no = off; g.why = why; } };
    for (const Near& a : n[0]) for (const Near& b : n[1]) {
        if (a.who == b.who) continue;
        const double d = Flat(a.s.at, b.s.at), yaw = Way(a.s.at, b.s.at), rise = b.s.at[1] - a.s.at[1], off = a.off + b.off;
        if (std::fabs(std::sin(yaw - a.s.yaw)) > .06) { No(off + 3, "It has to lie straight, not from corner to corner"); continue; }
        if (std::fabs(d - lng) > .06) {
            if (beam) No(off, Text("These two are %.2f m apart, and this beam is for %.0f m. Move a footing, or take the other length", d, lng));
            else No(off, "These two deck panels do not lie side by side on the same beams");
            continue;
        }
        if (std::fabs(rise) > GRADE * d) { No(off, Text("One end would lie %.2f m lower than the other. %.2f m is the most", std::fabs(rise), GRADE * d)); continue; }
        const double to_b[3] = { b.s.at[0] - a.s.at[0], 0, b.s.at[2] - a.s.at[2] }, to_a[3] = { -to_b[0], 0, -to_b[2] };
        if ((a.ahead && std::cos(yaw - a.s.yaw) < 0) || (b.ahead && std::cos(yaw - b.s.yaw) > 0)) { No(off, "The abutment stands the wrong way round: its seats have to be on the side of the river"); continue; }
        if (!Free(all, a.s.at, type, to_b) || !Free(all, b.s.at, type, to_a)) { No(off + 1, Text("There is %s in this place already", A(k.name).c_str())); continue; }
        if (!beam) {                                               // two and two, from the end of a span: so none is left over
            const auto [s, i] = Panel(*all[a.who].p, spans); const auto [t, j] = Panel(*all[b.who].p, spans);
            if (s < 0 || s != t) { No(off, "These two deck panels do not lie side by side on the same beams"); continue; }
            if (std::abs(i - j) != 1 || std::min(i, j) % 2) { No(off + .5, "Barriers begin at the end of a span. Hang it one panel further on"); continue; }
        }
        if (up < .96) { No(off, "Hold it level: hook it by its lifting eyes"); continue; }
        if (off >= best) continue;
        best = off;
        g.there = true;
        for (int i = 0; i < 3; i++) g.p.foot[i] = (a.s.at[i] + b.s.at[i]) / 2;
        g.p.yaw = yaw; g.p.pitch = std::atan2(rise, d);
        const std::string &one = all[a.who].k->name, &two = all[b.who].k->name;
        g.on = one == two ? "two " + one + "s" : "the " + one + " and the " + two;
    }
    if (g.there) g.why.clear();
    else if (!low) g.why.clear();                                  // it is still on its way
    else if (g.why.empty()) {
        g.why = beam ? "This beam needs a cap or an abutment at its other end" : "The barrier needs two deck panels, one under each half";
        for (size_t e = 0; beam && e < 2; e++) for (const Near& a : n[e]) for (const SeatSpot& s : others) {      // is there one, only not that far away?
            const Pos f = FootAt(k, hung, e), h = FootAt(k, hung, 1 - e);
            const double d = Flat(a.s.at, s.at);
            if (d > 4 && std::fabs(Turn(Way(a.s.at, s.at) - Way(f.at, h.at))) < .2 && std::fabs(std::sin(Way(a.s.at, s.at) - a.s.yaw)) < .06 && std::fabs(d - lng) > .06 && d < best_no) {
                best_no = d;
                g.why = Text("These two are %.2f m apart, and this beam is for %.0f m. Move a footing, or take the other length", d, lng);
            }
        }
    }
    return g;
}
Goes OnBeams(const Kind& k, const Part& hung, double up, const Ups& all, const std::vector<Span>& spans) {
    Goes g;
    double best = 1e9;
    for (const Span& s : spans) {
        const double lng = Flat(s.a, s.b), c = std::cos(s.yaw), q = std::sin(s.yaw), dx = hung.foot[0] - s.a[0], dz = hung.foot[2] - s.a[2];
        const double side = dx * c - dz * q, along = dx * q + dz * c, high = hung.foot[1] - s.a[1] - (s.b[1] - s.a[1]) * std::clamp(along / lng, 0., 1.);
        if (std::fabs(side) > 2.5 || along < -2 || along > lng + 2 || high < -1.5 || high > 2.5) continue;
        g.close = true;
        if (std::fabs(side) > 1 || along < -1 || along > lng + 1 || high < -.6 || high > .9) continue;
        if (!s.why.empty()) { if (high < .6) g.why = s.why; continue; }
        const double over = std::fabs(std::remainder(std::atan2(std::sin(hung.yaw), std::cos(hung.yaw)) - s.yaw, PI));
        for (int i = 0; i < s.slots; i++) {
            Part p = s.Slot(i);
            const double off[3] = { hung.foot[0] - p.foot[0], hung.foot[1] - p.foot[1], hung.foot[2] - p.foot[2] }, d = std::hypot(off[0], off[1], off[2]);
            if (!Reaches(off) || d >= best) continue;
            if (!Free(all, p.foot, "deck")) { if (!g.there && g.why.empty() && Lowered(off)) g.why = "There is a deck panel in this place already"; continue; }
            if (over > .8) { if (high < .6) g.why = "Turn it a quarter: its long side goes across the beams"; continue; }
            if (up < .96) { g.why = "Hold it level: hook it by its lifting eyes"; continue; }
            best = d;
            if (std::cos(hung.yaw - p.yaw) < 0) { p.yaw = Turn(p.yaw + PI); p.pitch = -p.pitch; }
            g.there = true; g.p = p; g.on = "the beams";
        }
    }
    if (g.there) g.why.clear();
    (void)k;
    return g;
}
Goes Behind(const Kind& k, const Part& hung, double up, const Ups& all, const std::function<double(double, double)>& high) {
    Goes g;
    double best = 1e9;
    const double lng = k.road[2] - k.road[1], in_middle[3] = { 0, k.foot[1], (k.road[1] + k.road[2]) / 2 }, half = k.road[0];
    const Pos m = Placed(k, hung, in_middle);
    for (const Stood& o : all) for (size_t q = 0; q < o.k->seats.size(); q++) if (k.On(o.k->seats[q].type.c_str())) {
        const SeatSpot s = SeatAt(*o.k, *o.p, q);
        const double x = -std::sin(s.yaw), z = -std::cos(s.yaw), goal[3] = { s.at[0] + x * lng / 2, s.at[1], s.at[2] + z * lng / 2 };
        const double off[3] = { m.at[0] - goal[0], m.at[1] - goal[1], m.at[2] - goal[2] }, d = std::hypot(off[0], off[1], off[2]);
        g.close = g.close || Close(off);
        if (!Reaches(off) || d >= best) continue;
        if (!Free(all, s.at, o.k->seats[q].type)) { if (Lowered(off)) g.why = Text("There is %s in this place already", A(k.name).c_str()); continue; }
        if (std::fabs(std::remainder(hung.yaw - s.yaw, PI)) > .8) { if (Lowered(off)) g.why = "Turn it a quarter: its long side goes along the abutment"; continue; }
        if (up < .96) { g.why = "Hold it level: hook it by its lifting eyes"; continue; }
        double least = 1e9, most = -1e9, sum = 0;
        for (int i = -2; i <= 2; i++) {                            // the ground just behind its end
            const double w = i * half * .45, y = high(s.at[0] + x * (lng + .15) + std::cos(s.yaw) * w, s.at[2] + z * (lng + .15) - std::sin(s.yaw) * w);
            if (!std::isfinite(y)) return g;
            least = std::min(least, y); most = std::max(most, y); sum += y / 5;
        }
        const double rise = s.at[1] - sum - TOE;
        if (rise > RAMP * lng) { g.why = Text("The ground behind the abutment is %.0f cm too low. Fill it up to the road and press it down", (rise - .02) * 100); continue; }
        if (rise < -RAMP * lng) { g.why = Text("The ground behind the abutment is %.0f cm too high. Take it down to the road", (-rise - .02) * 100); continue; }
        if (most - least > .15) { g.why = "The ground behind the abutment is not level. Grade it, then set the slab"; continue; }
        best = d;
        g.there = true; g.on = "the " + o.k->name + " and the ground";
        std::copy(s.at, s.at + 3, g.p.foot); g.p.yaw = s.yaw; g.p.pitch = std::asin(rise / lng);
    }
    if (g.there) g.why.clear();
    return g;
}
Goes OnSeat(const Kind& k, const Part& hung, double up, const Ups& all) {
    Goes g;
    double best = 1e9;
    for (const Stood& o : all) for (size_t n = 0; n < o.k->seats.size(); n++) {
        if (!k.On(o.k->seats[n].type.c_str())) continue;
        const SeatSpot s = SeatAt(*o.k, *o.p, n);
        const double off[3] = { hung.foot[0] - s.at[0], hung.foot[1] - s.at[1], hung.foot[2] - s.at[2] }, d = std::hypot(off[0], off[1], off[2]);
        const Fit fit = Fits(off, up);
        if (fit == Fit::AWAY) continue;
        g.close = true;
        if (fit == Fit::NEARBY || d >= best || !Free(all, s.at, o.k->seats[n].type)) continue;
        if (fit == Fit::TILTED) { g.why = "Hold it upright: hook it by its lifting eye"; continue; }
        best = d;
        g.there = true; g.on = "the " + o.k->name;
        std::copy(s.at, s.at + 3, g.p.foot);
        g.p.yaw = Along(k, hung.yaw, s.yaw, s.at, all);
    }
    if (g.there) g.why.clear();
    return g;
}
Goes Over(const Kind& k, const Part& hung, double up, const Ups& all, const std::vector<Span>& spans, const std::function<double(double, double)>& high) {
    return k.Lies() ? Across(k, hung, up, all, spans) : k.On("deck") ? OnBeams(k, hung, up, all, spans) : k.On("approach") ? Behind(k, hung, up, all, high) : OnSeat(k, hung, up, all);
}
static bool Square4(const Stood& o, const double at[3], double* side, double* front) {
    const double dx = o.p->foot[0] - at[0], dz = o.p->foot[2] - at[2], yaw = *side;
    *side = dx * std::cos(yaw) - dz * std::sin(yaw); *front = dx * std::sin(yaw) + dz * std::cos(yaw);
    return o.p->based;
}
double Along(const Kind& k, double yaw, double to, const double column[3], const Ups& all) {
    const double usual = Square(yaw, to);
    if (!Holds(k, "beam")) return usual;
    for (const Stood& o : all) if (Holds(*o.k, "approach") && Holds(k, "approach") && std::fabs(Flat(o.p->foot, column) - PAIR) < PAIR_BY && std::fabs(std::sin(Way(o.p->foot, column) - o.p->yaw)) > .99) return o.p->yaw;      // as its other half
    double best = 9, found = usual;
    for (bool alone : { false, true }) for (int i = 0; i < 4; i++) {      // of the four square ways, those along the pair. Is the other half not there yet, the next pier counts
        if (alone && (best < 9 || !Holds(k, "approach"))) break;
        const double way = Turn(to + i * PI / 2);
        bool pair = false;
        int on = 0, back = 0;
        for (const Stood& o : all) {
            double side = way, front;
            if (!Square4(o, column, &side, &front)) continue;
            if (std::fabs(front) < PAIR_BY && std::fabs(std::fabs(side) - PAIR) < PAIR_BY) pair = true;
            for (double s : SPANS) if (std::fabs(side) < .2 && std::fabs(std::fabs(front) - s) < .2) (front > 0 ? on : back)++;
        }
        if (alone ? on == back : !pair) continue;
        double turn = std::fabs(Turn(yaw - way));
        if (Holds(k, "approach") && on != back) turn = on > back ? 0 : 4;      // the river is where the next footing is
        if (turn < best) { best = turn; found = way; }
    }
    return found;
}
std::string Lines(const Kind& k, double at[3], double* yaw, double ground, const Ups& all, bool* moved) {
    *moved = false;
    if (!k.On("ground") || !Holds(k, "column")) return "";
    double best = .6, goal[3] = {}, high = 0, turned = *yaw;
    bool level = false;
    for (const Stood& o : all) {
        if (!o.p->based || !Holds(*o.k, "column") || Flat(o.p->foot, at) > 17) continue;
        const double square = Square(*yaw, o.p->yaw);
        if (std::fabs(Turn(square - *yaw)) > .35) continue;
        for (int i = 0; i < 4; i++) {
            const double way = o.p->yaw + i * PI / 2, x = std::sin(way), z = std::cos(way);
            bool paired = false;
            for (const Stood& q : all) if (q.p->based && std::fabs((q.p->foot[0] - o.p->foot[0]) * x + (q.p->foot[2] - o.p->foot[2]) * z + PAIR) < PAIR_BY && std::fabs((q.p->foot[0] - o.p->foot[0]) * z - (q.p->foot[2] - o.p->foot[2]) * x) < PAIR_BY) paired = true;
            for (double d : { paired ? NEXT : PAIR, SPANS[0], SPANS[1] }) {
                const double px = o.p->foot[0] + x * d, pz = o.p->foot[2] + z * d, off = std::hypot(px - at[0], pz - at[2]) - (d == PAIR ? .1 : 0);      // in a field of them the one beside it counts
                if (off >= best) continue;
                best = off; goal[0] = px; goal[2] = pz; level = d == PAIR; high = o.p->foot[1]; turned = square; *moved = true;
            }
        }
    }
    if (!*moved) return "";
    if (level && ground - high < -.06) return Text("The ground is %.0f cm lower here than under the footing beside it. Fill it up: the two have to be level", (high + .02 - ground) * 100);
    if (level && ground - high > .25) return Text("The ground is %.0f cm higher here than under the footing beside it. Dig it out: the two have to be level", (ground - high - .02) * 100);
    at[0] = goal[0]; at[2] = goal[2]; *yaw = turned;
    if (level) at[1] = high;
    return "";
}

// ---- the road
bool RoadAt(const Ups& all, double x, double z, double over, double under, Road* out) {
    bool any = false;
    for (size_t i = 0; i < all.size(); i++) {
        const Kind& k = *all[i].k;
        const Part& p = *all[i].p;
        if (!(k.road[0] > 0) || std::hypot(x - p.foot[0], z - p.foot[2]) > 8) continue;
        const double dx = x - p.foot[0], dz = z - p.foot[2], c = std::cos(p.yaw), s = std::sin(p.yaw), up = k.road[3] - k.foot[1];
        const double side = dx * c - dz * s + k.foot[0], on = (dx * s + dz * c + up * std::sin(p.pitch)) / std::cos(p.pitch), front = on + k.foot[2];
        if (std::fabs(side) > k.road[0] + .02 || front < k.road[1] - .02 || front > k.road[2] + .02) continue;      // a joint is no hole
        const double high = p.foot[1] + up * std::cos(p.pitch) + on * std::sin(p.pitch);
        if (high < over || high > under || (any && high <= out->high)) continue;
        any = true;
        *out = { high, { -s * std::sin(p.pitch), std::cos(p.pitch), -c * std::sin(p.pitch) }, i };
    }
    return any;
}
bool Bed(const Stood& slab, const Ups& all, double x, double z, double* most) {
    constexpr double UNDER = .015;                                 // just out of sight. Down to the slab's underside there would be a groove before its end, a cell wide
    Road r;
    if (RoadAt({ slab }, x, z, -1e9, 1e9, &r)) { *most = r.high - UNDER; return true; }
    for (const Stood& o : all) if (Holds(*o.k, "approach") && Flat(o.p->foot, slab.p->foot) < 6 && std::fabs(o.p->foot[1] - slab.p->foot[1]) < 3 && RoadAt({ o }, x, z, -1e9, 1e9, &r)) { *most = r.high - UNDER; return true; }
    return false;
}
std::vector<Whole> Bridges(const Ups& all, const std::vector<Span>& spans, double sets) {
    std::vector<Whole> v;
    std::vector<int> of(spans.size(), -1);
    const auto key = [](const size_t pair[2]) { return std::min(pair[0], pair[1]); };
    for (size_t first = 0; first < spans.size(); first++) {
        if (of[first] >= 0) continue;
        std::vector<size_t> mine{ first };
        of[first] = (int)v.size();
        for (size_t i = 0; i < mine.size(); i++) for (size_t n = 0; n < spans.size(); n++) if (of[n] < 0)
            for (const size_t* a : { spans[mine[i]].from, spans[mine[i]].to }) for (const size_t* b : { spans[n].from, spans[n].to }) if (of[n] < 0 && key(a) == key(b)) { of[n] = of[first]; mine.push_back(n); }
        Whole w;
        w.spans = (int)mine.size();
        std::vector<std::pair<size_t, const double*>> piers;       // each end of each span. One that is there once is an end of the bridge
        for (size_t i : mine) { w.panels_of += spans[i].slots; piers.push_back({ key(spans[i].from), spans[i].a }); piers.push_back({ key(spans[i].to), spans[i].b }); }
        w.barriers_of = w.panels_of;
        double thick = 0;
        for (size_t i = 0; i < all.size(); i++) {
            const Stood& o = all[i];
            if (o.k->On("deck")) { if (const auto [s, n] = Panel(*o.p, spans); s >= 0 && of[(size_t)s] == of[first]) { w.panels++; w.hard += o.k->top[3] <= 0 || (o.p->m3 > o.k->top[3] - .02 && o.p->age >= sets); thick = o.k->road[3]; w.wide = 2 * o.k->road[0]; } }
            else if (o.k->Lies() && !Beam(*o.k)) for (size_t n = 0; n < all.size(); n++) if (all[n].k->On("deck") && SitsOn(*all[n].k, *all[n].p, FootAt(*o.k, *o.p, 0).at)) { const auto [s, at] = Panel(*all[n].p, spans); w.barriers += s >= 0 && of[(size_t)s] == of[first]; }
            if (!Holds(*o.k, "approach")) continue;
            bool ours = false;
            for (size_t s : mine) for (size_t e : { spans[s].from[0], spans[s].from[1], spans[s].to[0], spans[s].to[1] }) ours = ours || e == i;
            if (!ours) continue;
            w.ends++;
            for (const Stood& q : all) w.slabs += q.k->On("approach") && SitsOn(*o.k, *o.p, q.p->foot);
        }
        bool second = false;
        for (const auto& [pier, at] : piers) if (std::count_if(piers.begin(), piers.end(), [&, one = pier](const auto& q) { return q.first == one; }) == 1) {
            std::copy(at, at + 3, second ? w.to : w.from);
            (second ? w.to : w.from)[1] += thick;
            second = true;
        }
        v.push_back(w);
    }
    return v;
}

// ---- drawn up
std::vector<int> Row(int spans, double ends, double middle) {
    std::vector<int> v((size_t)std::clamp(spans, 1, SPANS_MOST), middle > 12.5 ? 15 : 10);
    v.front() = v.back() = ends > 12.5 ? 15 : 10;
    return v;
}
Drawn Draw(const std::vector<int>& spans, const double high[2], const std::function<double(double, double)>& ground, const std::vector<int>& columns) {
    Drawn d;
    d.spans = spans;
    for (int lng : spans) d.length += lng;
    d.high[0] = high[0]; d.high[1] = high[1]; d.slope = (high[1] - high[0]) / d.length;
    const size_t last = spans.size();
    double gone = 0;
    for (size_t i = 0; i <= last; i++) {
        Drawn::Foot f;
        f.along = gone - d.length / 2;
        f.road = high[0] + d.slope * gone;
        if (i < last) gone += spans[i];
        double low = 1e9;
        for (double side : { -PAIR / 2, PAIR / 2 }) if (const double y = ground(side, f.along); std::isfinite(y)) low = std::min(low, y);
        if (low > 1e8) low = f.road - LOW - SEATED - OVER;
        double tall = LOW + SEATED + OVER;
        if (i > 0 && i < last) {                                   // as few columns as reach up from the ground. The rest is dug. Beside a river one rather fills a little than digs under the water
            double best = 1e9;
            for (int a = 0; a <= 8; a++) for (int b = 0; b <= 2; b++) {
                const double h = LOW + a * COLUMNS[0] + b * COLUMNS[1] + CAPPED + OVER;
                if (columns.size() == last + 1 ? a * 10 + b == columns[i] : h >= f.road - low - FILL && h < best - 1e-6) { best = h; f.tall = a; f.small_ = b; }
            }
            if (best > 1e8) best = LOW + 8 * COLUMNS[0] + CAPPED + OVER, f.tall = 8;
            tall = best;
        }
        f.bottom = f.road - tall;
        f.dig = low - f.bottom;
        d.feet.push_back(f);
    }
    return d;
}
std::vector<Slab> Shape(const Drawn& d) {
    std::vector<Slab> v;
    const double pitch = std::atan(d.slope);
    for (size_t i = 0; i < d.feet.size(); i++) {
        const Drawn::Foot& f = d.feet[i];
        const bool first = i == 0, last = i + 1 == d.feet.size();
        for (double side : { -PAIR / 2, PAIR / 2 }) {
            v.push_back({ { side, f.bottom + LOW / 2, f.along }, { .8, LOW / 2, .8 }, 0 });
            if (const double h = f.tall * COLUMNS[0] + f.small_ * COLUMNS[1]; h > 0) v.push_back({ { side, f.bottom + LOW + h / 2, f.along }, { .4, h / 2, .4 }, 0 });
        }
        if (!first && !last) { v.push_back({ { 0, f.road - OVER - CAPPED / 2, f.along }, { 3.8, CAPPED / 2, .4 }, 0 }); continue; }
        const double back = first ? -1 : 1;
        v.push_back({ { 0, f.road - (SEATED + OVER) / 2, f.along + back * .15 }, { 4, (SEATED + OVER) / 2, .15 }, 0 });
        v.push_back({ { 0, f.road - .1, f.along + back * 1.8 }, { 4, .1, 1.5 }, 0 });
    }
    const double mid = (d.high[0] + d.high[1]) / 2, half = d.length / 2 / std::cos(pitch);
    for (double x : { -OUTER, -.65, .65, OUTER }) v.push_back({ { x, mid - .65, 0 }, { .25, .4, half }, pitch });
    v.push_back({ { 0, mid - .125, 0 }, { 4.3, .125, half }, pitch });
    for (double x : { -4.1, 4.1 }) v.push_back({ { x, mid + .425, 0 }, { .15, .425, half }, pitch });
    return v;
}
}
