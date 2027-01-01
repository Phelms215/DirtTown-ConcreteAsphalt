// Builds whole bridges without the game, out of the parts as figures.toml has them, and drives over them: on the very boxes the game gets
#include "../src/mix/bridge.h"
#include "../src/mix/file.h"
#include "../src/mix/ground.h"
#include "../src/mix/store.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>
using namespace mix;
using namespace mix::bridge;
static bool Near(double a, double b, double by = 1e-6) { return std::fabs(a - b) <= by; }
static const std::string DIR = "build-test/game/";
static std::vector<Kind> kinds;
struct Box { double half[3], at[3]; };
static std::map<std::string, std::vector<Box>> boxes;
static const Kind& Of(const std::string& item) { for (const Kind& k : kinds) if (k.item == item) return k; printf("no %s\n", item.c_str()); exit(1); }

struct Yard {                                                      // a map with a bridge on it
    std::vector<Part> parts;
    double yaw = 0, origin[2] = { 0, 0 };                          // which way the road runs
    std::function<double(double, double)> high;                    // the ground, by side and along
    std::mt19937 dice{ 7 };
    double sloppy = .25;                                           // how badly the crane hangs it
    Ups All() const { Ups v; for (const Part& p : parts) v.push_back({ &Of(p.item), &p }); return v; }
    void World(double side, double along, double out[2]) const { const double c = std::cos(yaw), s = std::sin(yaw); out[0] = origin[0] + side * c + along * s; out[1] = origin[1] - side * s + along * c; }
    double Ground(double x, double z) const { const double dx = x - origin[0], dz = z - origin[1], c = std::cos(yaw), s = std::sin(yaw); return high(dx * c - dz * s, dx * s + dz * c); }
    mutable std::map<std::pair<int, int>, double> cells;
    double Cell(int i, int j) const {                              // the ground as it is when the slabs have bedded themselves in, a cell of 25 cm each
        const auto [it, fresh] = cells.try_emplace({ i, j }, 0);
        if (fresh) { it->second = Ground(i * .25, j * .25); double most; for (const Part& p : parts) if (p.item == "conc_approach" && Bed({ &Of(p.item), &p }, All(), i * .25, j * .25, &most)) it->second = std::min(it->second, most); }
        return it->second;
    }
    double Bedded(double x, double z) const { const double a = x * 4, b = z * 4; const int i = (int)std::floor(a), j = (int)std::floor(b); const double u = a - i, v = b - j; return (Cell(i, j) * (1 - u) + Cell(i + 1, j) * u) * (1 - v) + (Cell(i, j + 1) * (1 - u) + Cell(i + 1, j + 1) * u) * v; }
    double Die(double by) { return std::uniform_real_distribution<double>(-by, by)(dice); }
    Part Hangs(const std::string& item, double side, double y, double along, double turn) {
        Part p;
        double w[2];
        World(side + Die(sloppy), along + Die(sloppy), w);
        p.item = item; p.foot[0] = w[0]; p.foot[1] = y + .2 + Die(.15); p.foot[2] = w[1]; p.yaw = yaw + turn + Die(.08);
        return p;
    }
    std::string Foot(double side, double along) {                  // as parts.cpp sets one on the ground. The first says where the bridge is, so it stands right
        const double was = sloppy;
        if (parts.empty()) sloppy = 0;
        Part p = Hangs("conc_footing", side, 0, along, 0);
        if (parts.empty()) p.yaw = yaw;
        sloppy = was;
        const Ups all = All();
        const double g = Ground(p.foot[0], p.foot[2]);
        p.foot[1] = g - .02;
        bool moved;
        const std::string no = Lines(Of(p.item), p.foot, &p.yaw, g, all, &moved);
        if (!no.empty()) return no;
        p.based = true;
        parts.push_back(p);
        return "";
    }
    std::string Up(const std::string& item, double side, double y, double along, double turn = 0, double up = 1) {      // hangs there on a crane: "" when it went up
        const Ups all = All();
        const Goes g = Over(Of(item), Hangs(item, side, y, along, turn), up, all, Spans(all), [&](double x, double z) { return Ground(x, z); });
        if (!g.there) return g.why.empty() ? g.close ? "close" : "nothing" : g.why;
        Part p = g.p;
        p.item = item;
        parts.push_back(p);
        return "";
    }
    bool Off(const std::string& item, int nth = 0) {               // a crane pulls at it
        for (size_t i = 0; i < parts.size(); i++) if (parts[i].item == item && nth-- == 0) { const Ups all = All(); if (Bears(i, all, Spans(all))) return false; parts.erase(parts.begin() + (long)i); return true; }
        return false;
    }
    size_t Hanging() const { const Ups all = All(); const auto s = Spans(all); size_t n = 0; for (size_t i = 0; i < all.size(); i++) n += !Rests(i, all, s); return n; }
    size_t Count(const std::string& item) const { return (size_t)std::count_if(parts.begin(), parts.end(), [&](const Part& p) { return p.item == item; }); }
};

// What a wheel rolls on there: the highest of the parts' own boxes, or the ground. Each box stands as its part does
static std::map<std::string, double> reach;                        // how far from its foot a part may matter, squared
static double Top(const Yard& y, double x, double z, bool ground = true) {
    double best = ground ? y.Bedded(x, z) : -1e9;
    for (const Part& p : y.parts) {
        const double dx = p.foot[0] - x, dz = p.foot[2] - z, off = dx * dx + dz * dz;
        if (off > 81 || off > reach[p.item]) continue;
        double a[3][3];
        Axes(p.yaw, p.pitch, a);
        const Kind& k = Of(p.item);
        for (const Box& b : boxes[p.item]) {                       // the line straight down at x, z, in the box's own frame
            double from[3], way[3], lo = -1e9, hi = 1e9;
            const Pos o = Placed(k, p, b.at);
            const double w[3] = { x - o.at[0], -o.at[1], z - o.at[2] };
            bool in = true;
            for (int i = 0; i < 3; i++) {
                from[i] = w[0] * a[i][0] + w[1] * a[i][1] + w[2] * a[i][2]; way[i] = a[i][1];
                if (std::fabs(way[i]) < 1e-9) { in = in && std::fabs(from[i]) <= b.half[i]; continue; }
                const double t0 = (-b.half[i] - from[i]) / way[i], t1 = (b.half[i] - from[i]) / way[i];
                lo = std::max(lo, std::min(t0, t1)); hi = std::min(hi, std::max(t0, t1));
            }
            if (in && lo <= hi) best = std::max(best, hi);
        }
    }
    return best;
}
struct Ride { double step = 0, hole = 0, rough = 0; };             // the highest step, 2 mm of road from the last place, the widest hole (a place more than 2 cm under what was before it: a step down is one that does not end), and the most a wheel of 1 m goes up or down in 10 cm more than the road itself
static Ride Drive(const Yard& y, double side, double from, double to) {
    y.cells.clear();
    Ride r;
    std::vector<double> h;
    const double by = .002;
    for (double a = from; a <= to; a += by) { double top = -1e9; for (double tyre : { -.1, 0., .1 }) { double w[2]; y.World(side + tyre, a, w); top = std::max(top, Top(y, w[0], w[1])); } h.push_back(top); }
    std::vector<double> axle;                                      // a wheel of 0.5 m rolls over it
    const int reach = (int)(.5 / by);
    for (int i = 0; i < (int)h.size(); i += 5) { double c = -1e9; for (int k = std::max(0, i - reach); k <= std::min((int)h.size() - 1, i + reach); k++) { const double d = (k - i) * by; c = std::max(c, h[(size_t)k] + std::sqrt(std::max(0., .25 - d * d))); } axle.push_back(c - .5); }
    int hole = 0;
    double edge = h[0];
    for (size_t i = 1; i < h.size(); i++) {
        if (h[i] < edge - .02) { hole++; continue; }
        if (hole) r.hole = std::max(r.hole, (hole + 1) * by);
        hole = 0; edge = h[i];
    }
    const auto Wide = [&](std::vector<double> v, double way) {      // a tyre bridges a joint of under 3 cm. Its width is looked at above, so here it is no step
        const std::vector<double> was = v;
        for (int i = 0; i < (int)v.size(); i++) for (int k = std::max(0, i - 7); k <= std::min((int)v.size() - 1, i + 7); k++) v[(size_t)i] = way * std::max(way * v[(size_t)i], way * was[(size_t)k]);
        return v;
    };
    const std::vector<double> flat = Wide(Wide(h, 1), -1);
    for (size_t i = 1; i < flat.size(); i++) r.step = std::max(r.step, std::fabs(flat[i] - flat[i - 1]));
    for (size_t i = 10; i < axle.size(); i++) r.rough = std::max(r.rough, std::fabs(axle[i] - axle[i - 10]));
    return r;
}

// From bank to bank: footings, abutments, piers with this many columns, beams, deck, barriers, the slabs behind. In the order one builds it
struct Plan { std::vector<double> spans; double slope = 0; int inner = 2; };
static double Length(const Plan& p) { double l = 0; for (double s : p.spans) l += s; return l; }
static constexpr double DEEP = .45 + .75 + .80 + .25, PIER = .45 + 2.5 + .766 + .80 + .25;      // the road over the bottom of the footings
static void Ground(Yard& y, const Plan& p) {                       // the road's own height is 0 at the first bank. The player dug pits for the footings, filled up behind the abutments, and left the river
    const double l = Length(p), slope = p.slope;
    std::vector<double> piers;
    double a = 0;
    for (size_t i = 0; i + 1 < p.spans.size(); i++) piers.push_back(a += p.spans[i]);
    y.high = [=](double, double at) {
        if (at < -.25) return at * slope;                          // the fill
        if (at > l + .25) return at * slope;
        for (double q : { 0., l }) if (std::fabs(at - q) < 1.2) return q * slope - DEEP + .02;
        for (double q : piers) if (std::fabs(at - q) < 1.5) return q * slope - PIER + .02;
        return -PIER - 1 + .02 + at * slope;
    };
}
static bool Build(Yard& y, const Plan& p) {
    const double l = Length(p);
    bool ok = true;
    const auto Must = [&](const std::string& no, const char* what) { if (!no.empty()) { printf("  %s: %s\n", what, no.c_str()); ok = false; } };
    std::vector<double> at{ 0 };
    for (double s : p.spans) at.push_back(at.back() + s);
    const auto Road = [&](double a) { return a * p.slope; };
    for (double a : at) for (double side : { -2., 2. }) Must(y.Foot(side, a), "footing");
    for (size_t i = 0; i < at.size(); i++) for (double side : { -2., 2. }) {
        const double a = at[i];
        if (i == 0 || i + 1 == at.size()) { Must(y.Up("conc_abutment", side, Road(a) - 1.8, a, side < 0 ? .5 : 2.9), "abutment"); continue; }      // it hangs turned anyhow
        Must(y.Up("conc_column", side, Road(a) - PIER + .45, a, .4), "column");
        Must(y.Up("conc_cap", side, Road(a) - PIER + 2.95, a, .5), "cap");
    }
    for (size_t i = 0; i < p.spans.size(); i++) {
        const double mid = (at[i] + at[i + 1]) / 2;
        for (double side : { -3.35, 3.35, -.65, .65 }) Must(y.Up(p.spans[i] == 10 ? "conc_beam_10m" : "conc_beam_15m", side, Road(mid) - 1.05, mid, i % 2 ? PI : 0), "beam");
        for (double q = at[i] + 1.25; q < at[i + 1]; q += 2.5) Must(y.Up("conc_deck_panel", 0, Road(q) - .25, q, 0), "panel");
        for (double q = at[i] + 2.5; q < at[i + 1]; q += 5) for (double side : { -4.1, 4.1 }) Must(y.Up("conc_barrier", side, Road(q), q), "barrier");
    }
    for (double side : { -2., 2. }) { Must(y.Up("conc_approach", side, Road(-.3), -.3), "approach"); Must(y.Up("conc_approach", side, Road(l + .3), l + .3, PI), "approach"); }
    return ok;
}
static void Try(const char* name, const Plan& p, double turn) {
    Yard y;
    y.yaw = turn; y.origin[0] = 31; y.origin[1] = -12;
    Ground(y, p);
    const double l = Length(p);
    CHECK(Build(y, p));
    const Ups all = y.All();
    const auto spans = Spans(all);
    CHECK(spans.size() == p.spans.size() && y.Hanging() == 0);
    for (const Span& s : spans) CHECK(s.why.empty());
    auto whole = Bridges(all, spans, 600);
    CHECK(whole.size() == 1 && whole[0].spans == (int)p.spans.size() && whole[0].panels == whole[0].panels_of && whole[0].panels_of == (int)std::lround(l / 2.5) && whole[0].ends == 4 && whole[0].slabs == 4);
    CHECK(whole[0].barriers == whole[0].barriers_of && !whole[0].Open() && Near(std::hypot(whole[0].to[0] - whole[0].from[0], whole[0].to[2] - whole[0].from[2]), l, .1));
    for (Part& q : y.parts) if (q.item == "conc_deck_panel") { q.m3 = Of(q.item).top[3]; q.age = 700; }
    whole = Bridges(all, spans, 600);
    CHECK(whole[0].Open() && whole[0].hard == whole[0].panels);
    Ride worst;
    for (double side : { -3.6, -2.9, -1.1, -.2, 0., .2, 1.1, 2.9, 3.6 }) {
        const Ride r = Drive(y, side, -6, l + 6);
        worst = { std::max(worst.step, r.step), std::max(worst.hole, r.hole), std::max(worst.rough, r.rough) };
    }
    CHECK(worst.step < .02 && worst.hole < .03 && worst.rough < .02 + .1 * std::fabs(p.slope));
    size_t same = 0, of = 0;                                       // and what the SDK says is what one drives on
    for (double a = -3; a <= l + 3; a += .17) for (double side : { -3.1, .9 }) {
        double w[2];
        Road r;
        y.World(side, a, w);
        const double top = Top(y, w[0], w[1], false);
        if (top < a * p.slope - .2) continue;                      // in a joint
        of++;
        CHECK(RoadAt(all, w[0], w[1], -1e9, 1e9, &r));
        same += RoadAt(all, w[0], w[1], -1e9, 1e9, &r) && Near(r.high, top, .001) && r.normal[1] > .99;
    }
    CHECK(of > 50 && same >= of - of / 40);                       // but in the joints, a centimeter wide
    printf("  %s: %.0f m, highest step %.1f mm, widest joint %.0f mm, a wheel moves %.1f mm in 10 cm\n", name, l, worst.step * 1000, worst.hole * 1000, worst.rough * 1000);
}

static void Words() {                                              // what is missing, one thing at a time
    Yard y;
    y.sloppy = .1;
    const Plan p{ { 10, 15 } };
    Ground(y, p);
    CHECK(y.Up("conc_beam_10m", 0, -1, 5) == "nothing");
    CHECK(y.Foot(-2, 0).empty() && y.Foot(-2, 10).empty());
    CHECK(y.Up("conc_cap", -2, -PIER + .45, 10) == "");            // a cap right on a footing, for a low bridge
    CHECK(y.Off("conc_cap") && y.Count("conc_cap") == 0);
    CHECK(y.Up("conc_abutment", -2, -1.8, 0, PI / 2).empty() && Near(std::remainder(y.parts.back().yaw, 2 * PI), 0, .1));      // the next footing says where the river is
    CHECK(y.Up("conc_beam_10m", -3.35, -1.05, 5) == "This beam needs a cap or an abutment at its other end");
    CHECK(y.Up("conc_deck_panel", -2, -.25, 1.25) == "nothing");
    CHECK(y.Up("conc_column", -2, -PIER + .45, 10).empty() && !y.Off("conc_footing", 1));
    CHECK(y.Up("conc_cap", -2, -PIER + 2.95, 10, .2).empty());
    CHECK(y.Up("conc_beam_15m", -3.35, -1.05, 7.5) == "These two are 10.00 m apart, and this beam is for 15 m. Move a footing, or take the other length");
    CHECK(y.Up("conc_beam_10m", -3.35, -1.05, 5).empty() && y.Up("conc_beam_10m", -3.35, -1.05, 5) == "There is a beam in this place already");
    CHECK(y.Up("conc_deck_panel", -2, -.25, 1.25) == "The deck is as wide as two caps side by side, 4 m from middle to middle. One end of these beams has only one");
    CHECK(y.Foot(2, 0).empty() && y.Foot(2, 10).empty() && y.Up("conc_abutment", 2, -1.8, 0, 3).empty() && Near(std::remainder(y.parts.back().yaw, 2 * PI), 0, .1));
    CHECK(y.Up("conc_column", 2, -PIER + .45, 10).empty() && y.Up("conc_cap", 2, -PIER + 2.95, 10, PI / 2).empty() && Near(std::fabs(std::cos(y.parts.back().yaw)), 1, .01));
    CHECK(y.Up("conc_deck_panel", 0, -.25, 1.25) == "The deck needs a beam on the outer seat on each side");
    CHECK(y.Up("conc_beam_10m", 3.35, -1.05, 5, PI).empty());
    CHECK(y.Up("conc_deck_panel", 0, -.25, 1.25) == "There are 6.7 m between two of these beams. Lay one more between them");
    CHECK(y.Up("conc_beam_10m", .65, -1.05, 5).empty());
    CHECK(y.Up("conc_deck_panel", 0, -.25, 1.25).find("There are 4.0 m") == 0);
    CHECK(y.Up("conc_beam_10m", -.65, -1.05, 5).empty());
    CHECK(y.Up("conc_deck_panel", 0, -.25, 1.25, PI / 2) == "Turn it a quarter: its long side goes across the beams");
    CHECK(y.Up("conc_deck_panel", 0, -.25, 1.25, 0, .9) == "Hold it level: hook it by its lifting eyes");
    CHECK(y.Up("conc_deck_panel", 0, -.25, 1.25, PI).empty() && y.Up("conc_deck_panel", 0, -.25, 1.25) == "There is a deck panel in this place already");
    CHECK(y.Up("conc_barrier", 4.1, 0, 2.5) == "The barrier needs two deck panels, one under each half");
    CHECK(y.Up("conc_deck_panel", 0, -.25, 3.75).empty() && y.Up("conc_deck_panel", 0, -.25, 6.25).empty());
    CHECK(y.Up("conc_barrier", 4.1, 0, 5) == "Barriers begin at the end of a span. Hang it one panel further on");
    CHECK(y.Up("conc_barrier", 4.1, 0, 2.5).empty() && y.Up("conc_barrier", 4.1, 0, 2.5) == "There is a barrier in this place already");
    CHECK(!y.Off("conc_deck_panel", 0) && y.Off("conc_deck_panel", 2) && !y.Off("conc_beam_10m", 1) && !y.Off("conc_abutment") && !y.Off("conc_cap"));
    CHECK(y.Off("conc_barrier") && y.Off("conc_deck_panel") && y.Off("conc_deck_panel") && y.Off("conc_beam_10m", 1) && y.Hanging() == 0);      // one beam off again
    CHECK(y.Up("conc_deck_panel", 0, -.25, 1.25) == "The deck needs a beam on the outer seat on each side" && y.Up("conc_beam_10m", 3.35, -1.05, 5).empty() && y.Up("conc_deck_panel", 0, -.25, 1.25).empty());
    // a beam that is sold from under the deck: the panel falls, and nothing else
    y.parts.erase(std::find_if(y.parts.begin(), y.parts.end(), [](const Part& q) { return q.item == "conc_beam_10m"; }));
    CHECK(y.Hanging() == 1);
    // the slab behind
    CHECK(y.Up("conc_approach", -2, 0, -.3).empty() && !y.Off("conc_abutment", 0));
    const auto was = y.high;
    y.high = [&](double s, double a) { return a < -.25 ? -.5 : was(s, a); };
    CHECK(y.Up("conc_approach", 2, 0, -.3) == "The ground behind the abutment is 47 cm too low. Fill it up to the road and press it down");
    y.high = [&](double s, double a) { return a < -.25 ? .5 : was(s, a); };
    CHECK(y.Up("conc_approach", 2, 0, -.3).find("too high") != std::string::npos);
    y.high = [&](double s, double a) { return a < -.25 ? s * .1 : was(s, a); };
    CHECK(y.Up("conc_approach", 2, 0, -.3).find("is not level") != std::string::npos);
    // footings
    y.high = was;
    Yard f;
    f.sloppy = 0;
    f.high = [](double s, double a) { return s > 3 ? -.3 : s < -3 ? .5 : a > 5 ? -.1 : 0; };
    CHECK(f.Foot(0, 0).empty() && f.Foot(4.2, 0).find("30 cm lower") != std::string::npos && f.Foot(-4.2, .1).find("50 cm higher") != std::string::npos);
    CHECK(f.Foot(.2, 10.4).empty() && Near(std::hypot(f.parts.back().foot[0] - f.parts[0].foot[0], f.parts.back().foot[2] - f.parts[0].foot[2]), 10) && Near(f.parts.back().foot[1], -.12, 1e-6));
    CHECK(f.Foot(0, 7).empty() && Near(f.parts.back().foot[2], 7, .01));      // nowhere near a place of a bridge: where it was set down
    f.parts.pop_back();
    f.high = [](double, double) { return 0; };
    CHECK(f.Foot(4.2, 0).empty() && Near(std::hypot(f.parts.back().foot[0] - f.parts[0].foot[0], f.parts.back().foot[2] - f.parts[0].foot[2]), 4));
    CHECK(f.Foot(8.5, 0).empty() && Near(std::hypot(f.parts.back().foot[0] - f.parts[0].foot[0], f.parts.back().foot[2] - f.parts[0].foot[2]), 8.7));      // the next bridge, beside it
}
static void Kept() {                                               // saved and read again, it is the same to the millimeter. A save of an older version has no pitch
    Yard y;
    const Plan p{ { 10, 10 }, .03 };
    y.yaw = .5;
    Ground(y, p);
    CHECK(Build(y, p));
    Book b;
    b.now.parts = y.parts;
    Book back;
    std::string why;
    CHECK(Read(Print(b), &back, &why) && back.now.parts.size() == y.parts.size());
    double off = 0;
    for (size_t i = 0; i < y.parts.size() && i < back.now.parts.size(); i++) { const Part &a = y.parts[i], &c = back.now.parts[i]; off = std::max({ off, std::fabs(a.foot[0] - c.foot[0]), std::fabs(a.foot[1] - c.foot[1]), std::fabs(a.foot[2] - c.foot[2]), 5 * std::fabs(a.yaw - c.yaw), 5 * std::fabs(a.pitch - c.pitch) }); }
    CHECK(off < .0005);
    y.parts = back.now.parts;
    CHECK(y.Hanging() == 0 && Bridges(y.All(), Spans(y.All()), 600).size() == 1);
    Part old; old.item = "conc_cap";
    b.now.parts = { old };
    CHECK(Print(b).find("pitch") == std::string::npos);
}
static void Two() {                                                // side by side, for four lanes: two bridges, not one
    Yard y;
    const Plan p{ { 10 } };
    Ground(y, p);
    CHECK(Build(y, p));
    const size_t one = y.parts.size();
    y.origin[0] += 8.7;
    CHECK(Build(y, p));
    y.origin[0] -= 8.7;
    const auto w = Bridges(y.All(), Spans(y.All()), 600);
    CHECK(y.parts.size() == 2 * one && w.size() == 2 && w[0].panels == 4 && w[1].panels == 4 && w[0].ends == 4 && w[1].slabs == 4 && y.Hanging() == 0);
    double least = 1e9;
    for (const Part& a : y.parts) for (const Part& b : y.parts) if (&a < &b && a.item == "conc_deck_panel" && b.item == a.item && std::fabs(a.foot[2] - b.foot[2]) < .5) least = std::min(least, std::fabs(a.foot[0] - b.foot[0]));
    CHECK(least > 8.6);
}
static void Plans() {                                              // drawn up, and then built as it says
    const double high[2] = { 0, .6 };
    const auto ground = [](double, double a) { return std::fabs(a) > 11 ? (a > 0 ? .6 : 0.) : -4.4 - .02 * a; };      // a river of 20 m, 4.4 m deep
    const std::vector<int> two = Row(2, 10, 10);
    const Drawn d = Draw(two, high, ground);
    CHECK(d.length == 20 && d.feet.size() == 3 && Near(d.slope, .03, 1e-9) && d.feet[1].tall == 1 && d.feet[1].small_ == 0 && Near(d.feet[1].road - d.feet[1].bottom, PIER, .002) && Near(d.feet[0].bottom, -2.25, .002) && Near(d.feet[1].dig, PIER - .3 - 4.4, .002));
    const auto deeper = [&](double s, double a) { return ground(s, a) - (std::fabs(a) < 2 ? .8 : 0); };      // somebody dug there
    CHECK(Draw(two, high, deeper).feet[1].small_ == 1);
    const Drawn kept = Draw(two, high, deeper, { 0, 10, 0 });
    CHECK(kept.feet[1].tall == 1 && kept.feet[1].small_ == 0 && Near(kept.feet[1].dig, d.feet[1].dig - .8, 1e-6));
    CHECK((Row(9, 10, 15).size() == SPANS_MOST && Row(3, 10, 15) == std::vector<int>{ 10, 15, 10 } && Row(1, 15, 10) == std::vector<int>{ 15 } && Row(2, 10, 15) == std::vector<int>{ 10, 10 }));
    CHECK(Draw(two, high, [](double, double) { return NAN; }).feet.size() == 3);
    const Drawn low = Draw(Row(3, 10, 10), high, [](double, double) { return -2.; });
    CHECK(low.feet[1].tall == 0 && low.feet[1].small_ == 0 && bridge::Shape(low).size() > 10);
    size_t faces = 0;
    for (const bridge::Slab& b : bridge::Shape(Draw(Row(6, 15, 15), high, ground))) faces += b.half[2] > 4 && b.half[0] < 1 ? 3 : b.half[0] < .9 ? 5 : 6;      // as crossing.cpp draws it. Planner takes 256
    CHECK(faces < 250);
}
// The new bridge on the map Barlow Fork: [new_bridge] in its job.toml, and the map's ground under the eight footings, left and right
static void Barlow() {
    const double deck = 23.5, high[2] = { deck, deck }, ACROSS[4][2] = { { 21.29, 21.33 }, { 18.48, 18.47 }, { 18.70, 18.70 }, { 21.38, 21.41 } };
    const std::vector<int> row = Row(3, 10, 15);
    const Drawn d = Draw(row, high, [&](double side, double a) { return ACROSS[a < -10 ? 0 : a < 0 ? 1 : a < 10 ? 2 : 3][side > 0]; });
    CHECK(d.length == 35 && Near(d.feet[1].along, -7.5, 1e-9) && Near(d.feet[2].along, 7.5, 1e-9));
    for (size_t i : { 1, 2 }) CHECK(d.feet[i].tall == 1 && d.feet[i].small_ == 0 && d.feet[i].bottom > 18.3 + .4);      // one long column, and no digging under the water at 18.3 m
    CHECK(d.feet[1].dig < -.2 && d.feet[1].dig > -FILL && std::fabs(d.feet[2].dig) < .05 && d.feet[0].dig > 0 && d.feet[0].dig < .2 && d.feet[3].dig > 0 && d.feet[3].dig < .2);
    printf("  Barlow Fork: footings %.2f %.2f %.2f %.2f m, dig %.2f %.2f %.2f %.2f m\n", d.feet[0].bottom, d.feet[1].bottom, d.feet[2].bottom, d.feet[3].bottom, d.feet[0].dig, d.feet[1].dig, d.feet[2].dig, d.feet[3].dig);
    // leveled as a player would, some centimeters off at each place
    const double OFF[2][4] = { { 0, 0, 0, 0 }, { .05, -.06, .07, -.05 } };
    for (const double* off : OFF) {
        Yard y;
        y.yaw = std::atan2(483.66 - 449.42, 327.74 - 335.02); y.origin[0] = 449.42; y.origin[1] = 335.02;
        y.high = [&, off](double, double a) { if (a < -.25 || a > 35.25) return 0.; for (int i = 0; i < 4; i++) if (std::fabs(a - d.feet[(size_t)i].along - 17.5) < 1.5) return d.feet[(size_t)i].bottom + .02 + off[i] - deck; return -5.2; };
        CHECK(Build(y, { { 10, 15, 10 } }));
        const auto w = Bridges(y.All(), Spans(y.All()), 600);
        CHECK(w.size() == 1 && w[0].panels == 14 && w[0].barriers == 14 && w[0].ends == 4 && w[0].slabs == 4 && y.Hanging() == 0);
        const auto to = [&](const double* p) { return std::min(std::hypot(p[0] - 449.42, p[2] - 335.02), std::hypot(p[0] - 483.66, p[2] - 327.74)); };
        CHECK(to(w[0].from) < .5 && to(w[0].to) < .5 && Near(w[0].from[1], 0, .1) && Near(w[0].to[1], 0, .1));
        Ride worst;
        for (double side : { -3.6, -1.8, 0., 1.8, 3.6 }) { const Ride r = Drive(y, side, -6, 41); worst = { std::max(worst.step, r.step), std::max(worst.hole, r.hole), std::max(worst.rough, r.rough) }; }
        CHECK(worst.step < .02 && worst.hole < .035 && worst.rough < .02);
        printf("  Barlow Fork%s: highest step %.1f mm, widest joint %.0f mm, a wheel moves %.1f mm in 10 cm\n", off[1] ? ", footings some centimeters off" : "", worst.step * 1000, worst.hole * 1000, worst.rough * 1000);
    }
}
int main() {
    std::string text, why;
    Data d;
    CHECK(ReadFile(DIR + "concrete_models/figures.toml", &text) && Parse(text, &d, &why) && Read(d, &kinds, &why));
    for (const Kind& k : kinds) {                                  // its item's own boxes, and that both files say the same
        CHECK(ReadFile(DIR + "items/" + k.item + ".toml", &text));
        for (size_t at = 0; (at = text.find("{ box = [", at)) != std::string::npos; at++) { Box b; if (sscanf(text.c_str() + at, "{ box = [%lf, %lf, %lf], at = [%lf, %lf, %lf] }", b.half, b.half + 1, b.half + 2, b.at, b.at + 1, b.at + 2) == 6) boxes[k.item].push_back(b); }
        double kg = 0, m[3] = {};
        sscanf(text.c_str() + text.find("\nmass = "), "\nmass = %lf\ncenter_of_mass = [%lf, %lf, %lf]", &kg, m, m + 1, m + 2);
        size_t eyes = 0;
        for (size_t at = 0; (at = text.find("[[recovery]]", at)) != std::string::npos; at++) eyes++;
        CHECK(!boxes[k.item].empty() && kg == k.kg && Near(m[0], k.middle[0], 1e-3) && Near(m[1], k.middle[1], 1e-3) && Near(m[2], k.middle[2], 1e-3) && eyes == 1 + k.eyes.size());
        for (const Box& b : boxes[k.item]) reach[k.item] = std::max(reach[k.item], std::pow(std::hypot(std::fabs(b.at[0]) + b.half[0], std::fabs(b.at[2]) + b.half[2]) + std::hypot(k.foot[0], k.foot[2]) + .5, 2));
        for (const Box& b : boxes[k.item]) CHECK(b.half[0] >= .03 && b.half[1] >= .03 && b.half[2] >= .03);
    }
    std::string prices, planner;
    Data d1, d2;
    CHECK(ReadFile("mod/concrete.prices.toml", &prices) && Parse(prices, &d1, &why) && ReadFile("mod/concrete.planner.toml", &planner) && Parse(planner, &d2, &why));
    for (const auto& [item, v] : d2.One("items")->keys) { const Array& a = std::get<Array>(v.v); CHECK(std::get<std::string>(a[0].v) == d1.One("names")->Text(item) && std::get<double>(a[1].v) == d1.One("goods")->Number(item)); }
    for (const Kind& k : kinds) for (const char* part : { "goods", "names", "about", "needs" }) CHECK(d1.One(part)->Find(k.item));
    Try("flat, 10 m", { { 10 } }, 0);
    Try("flat, 15 m, 30 degrees", { { 15 } }, PI / 6);
    Try("10 + 15 + 10 m", { { 10, 15, 10 } }, 2);
    Try("3 percent up", { { 10, 10 }, .03 }, 0);
    Try("3 percent down, 30 degrees", { { 15, 10, 15 }, -.03 }, PI / 6);
    Words();
    Kept();
    Two();
    Plans();
    Barlow();
    return Done();
}
