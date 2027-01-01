#include "parts.h"
#include "crossing.h"
#include "game/chain.h"
#include "game/hold.h"
#include "mix/bridge.h"
#include "setdown.h"
#include "work.h"
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace host;
namespace parts {
constexpr double WEIGHS = 2400;                                    // kg, a m3 of concrete
constexpr unsigned WAITS = 300;                                    // ticks until one that was up has to be found again
struct Piece {
    uintptr_t m = 0;
    int kind = 0;
    bool up = false;
    mix::Part p;                                                   // where it stands, while it is up
    bool lifted = false, left = false;                             // it was off the ground on a hook; it was just taken off, and is not clear of its place yet
    int pulled = 0;                                                // ticks a crane has pulled hard at it
    unsigned quiet = 0;                                            // no hint before this tick
    bool told = false;                                             // that its concrete is hard
};
struct Waiting { mix::Part p; unsigned until; };
static std::vector<mix::Kind> kinds;
static std::vector<Piece> all;
static std::vector<Waiting> waits;
static unsigned changes = 0, fell = ~0u;                            // fell: the changes after which nothing hung in the air
static double was_now = 0;
static int wet_model = -1, stiff_model = -1, hard_model = -1;

const std::vector<mix::Kind>& Kinds() { return kinds; }
bool Add(const mix::Kind& k) {
    if (k.item.empty() || k.onto.empty() || !(k.kg > 0) || !(k.tall > 0) || std::any_of(kinds.begin(), kinds.end(), [&](const mix::Kind& o) { return o.item == k.item; })) return false;
    kinds.push_back(k);
    return true;
}
void Know(const mix::Data& figures) {
    std::vector<mix::Kind> ours;
    std::string why;
    if (!mix::Read(figures, &ours, &why)) ml->Log(MOD, "concrete_models/figures.toml: %s", why.c_str());
    for (const mix::Kind& k : ours) Add(k);
}
static mix::bridge::Ups Ups() { mix::bridge::Ups v; for (const Piece& o : all) if (o.up) v.push_back({ &kinds[(size_t)o.kind], &o.p }); return v; }
static Roads roads;
static unsigned roads_of = ~0u, roads_at = 0;
const Roads& Bridges() {                                           // the list of parts is made anew now and then, so this is not kept for long
    if (roads_of != changes || roads_at != ticks) { roads.ups = Ups(); roads.spans = mix::bridge::Spans(roads.ups); roads_of = changes; roads_at = ticks; }
    return roads;
}
static size_t Nth(const Piece& of) { size_t n = 0; for (const Piece& o : all) { if (&o == &of) break; n += o.up; } return n; }      // its number among those
int Standing(int i, mix::Part* out, uintptr_t* m) {
    int n = 0;
    for (const Piece& o : all) if (o.up && n++ == i) { *out = o.p; *m = o.m; }
    return n;
}
unsigned Changes() { return changes; }
static bool Setting(const Piece& o) { return o.p.m3 > 0 && (kinds[(size_t)o.kind].top[3] <= 0 || o.p.age < ground.sets); }      // a form waits for somebody, a hard deck for nobody
bool Any() { return std::any_of(all.begin(), all.end(), [](const Piece& o) { return o.up && Setting(o); }); }
void Open(const std::vector<mix::Part>& was) {
    all.clear(); waits.clear(); changes = 0; fell = ~0u; was_now = ground.now;
    game::ForgetHeld();
    for (const mix::Part& p : was) waits.push_back({ p, WAITS });
    wet_model = Model("wet_rough.mesh"); stiff_model = Model("wet_stiff.mesh"); hard_model = Model("hard_rough.mesh");
}
void Close() { all.clear(); waits.clear(); game::ForgetHeld(); }
std::vector<mix::Part> Keep() {
    std::vector<mix::Part> v;
    for (const Piece& o : all) if (o.up) v.push_back(o.p);
    for (const Waiting& w : waits) v.push_back(w.p);
    return v;
}

// ---- which ones there are, and holding those that stand
static const mix::Kind& Of(const Piece& o) { return kinds[(size_t)o.kind]; }
static void Say(const double at[3], const std::string& what, double within = 60) { if (std::hypot(at[0] - me[0], at[2] - me[2]) < within) ml->Toast(what.c_str()); }
static void Hint(Piece& o, const double at[3], const std::string& what) { if (ticks >= o.quiet) { Say(at, what); o.quiet = ticks + 300; } }
static bool FootOf(const Piece& o, machine::Part* b, double base[3]) {
    if (!machine::Body(o.m, "thing", b)) return false;
    machine::Place(*b, Of(o).foot, base);
    return true;
}
static setdown::Place Goal(const mix::Kind& k, const mix::Part& at) {
    const double zero[3] = { 0, 0, 0 };
    const mix::Pos o = mix::Placed(k, at, zero);
    setdown::Place p{ { o.at[0], o.at[1], o.at[2] }, {} };
    mix::Axes(at.yaw, at.pitch, p.axis);
    return p;
}
static mix::Part Here(const double base[3], double yaw) { mix::Part p; memcpy(p.foot, base, sizeof p.foot); p.yaw = yaw; return p; }
static bool Put(const Piece& o, const mix::Part& at) { const mix::Kind& k = Of(o); return setdown::Put(o.m, k.middle, (float)k.kg, (float)k.damp, Goal(k, at)); }
static void Find() {
    std::vector<Piece> now;
    for (size_t i = 0, n = machine::Count(site); i < n; i++) {
        const uintptr_t m = machine::Get(site, i);
        if (!m) continue;
        const auto was = std::find_if(all.begin(), all.end(), [&](const Piece& o) { return o.m == m; });
        if (was != all.end() && machine::Is(m, Of(*was).item.c_str())) { now.push_back(*was); continue; }
        for (size_t k = 0; k < kinds.size(); k++) if (machine::Is(m, kinds[k].item.c_str())) { Piece o; o.m = m; o.kind = (int)k; now.push_back(o); break; }
    }
    if (now.size() != all.size()) changes++;
    all = std::move(now);
}
static void Again() {                                              // those that were up when it was saved, and a column that was just cast
    std::erase_if(waits, [](const Waiting& w) {
        Piece* best = nullptr;
        double near_to = 1.5;
        for (Piece& o : all) if (!o.up && Of(o).item == w.p.item) {
            machine::Part b;
            double base[3];
            if (!FootOf(o, &b, base)) continue;
            if (const double d = std::hypot(base[0] - w.p.foot[0], base[1] - w.p.foot[1], base[2] - w.p.foot[2]); d < near_to) { near_to = d; best = &o; }
        }
        if (best && Put(*best, w.p)) { best->up = true; best->p = w.p; best->told = Of(*best).top[3] > 0 && w.p.age >= ground.sets; changes++; return true; }
        if (ticks < w.until) return false;
        ml->Log(MOD, "%s that stood at %.1f %.1f is not there any more", w.p.item.c_str(), w.p.foot[0], w.p.foot[2]);
        return true;
    });
}
static void Down(Piece& o) { game::LetGo(o.m); o.up = false; o.left = true; o.lifted = false; o.pulled = 0; changes++; }
static void Falls() {                                              // what stood on one that was sold does not stand any more
    if (!waits.empty() || fell == changes) return;
    for (bool again = true; again;) {
        again = false;
        const mix::bridge::Ups ups = Ups();
        const auto spans = mix::bridge::Spans(ups);
        std::vector<Piece*> down;
        size_t n = 0;
        for (Piece& o : all) if (o.up && !mix::bridge::Rests(n++, ups, spans)) down.push_back(&o);
        for (Piece* o : down) { Down(*o); again = true; }
    }
    fell = changes;
}
void Early() {
    game::KeepHeld(site);
    if (!all.empty()) {                                            // sold a moment ago: nothing may look at it any more
        std::vector<uintptr_t> there;
        for (size_t i = 0, n = machine::Count(site); i < n; i++) there.push_back(machine::Get(site, i));
        if (std::erase_if(all, [&](const Piece& o) { return std::find(there.begin(), there.end(), o.m) == there.end(); })) { changes++; Falls(); }
    }
    if (ticks % 15 == 0 || ticks < 60 || !waits.empty()) { Find(); if (!waits.empty()) Again(); if (ticks >= 60) Falls(); }
}

// ---- setting them with a crane
// A part has one eye over its middle, and a long one two more: for two chains, or two cranes
static std::vector<mix::Pos> Eyes(const mix::Kind& k) { std::vector<mix::Pos> v{ { { k.eye[0], k.eye[1], k.eye[2] } } }; v.insert(v.end(), k.eyes.begin(), k.eyes.end()); return v; }
static bool Chained(const Piece& o, const machine::Part& b, double* pull) {      // all of them together
    bool any = false;
    *pull = 0;
    for (const mix::Pos& e : Eyes(Of(o))) {
        double eye[3];
        game::Chain c;
        machine::Place(b, e.at, eye);
        if (game::ChainAt(site, eye, .3, &c)) { any = true; *pull += c.pull; }
    }
    return any;
}
static void Unhook(const double eye[3]) { game::Chain c; for (int i = 0; i < 4 && game::ChainAt(site, eye, .3, &c); i++) if (!game::ChainOff(site, c.id)) break; }
static bool Flat(const mix::Kind& k) { return k.Lies() || k.On("deck") || k.On("approach"); }      // it lies. A column stands
static void GoesUp(Piece& o, const mix::Part& to, bool based, const std::string& on) {
    machine::Part b;
    const mix::Kind& k = Of(o);
    if (!Put(o, to)) return;
    if (machine::Body(o.m, "thing", &b)) for (const mix::Pos& e : Eyes(k)) { double eye[3]; machine::Place(b, e.at, eye); Unhook(eye); }
    for (const mix::Pos& e : Eyes(k)) Unhook(mix::Placed(k, to, e.at).at);      // the chain may still be where it hung
    o.up = true; o.lifted = o.left = false; o.pulled = 0; o.told = false;
    o.p = to; o.p.item = k.item; o.p.based = based; o.p.m3 = o.p.age = 0;
    changes++;
    work::Changed();
    Say(to.foot, Says("The %s %s on %s, and the chain is off", k.name.c_str(), Flat(k) ? "lies" : "stands", on.c_str()));
}
static bool Concrete(double x, double z) {
    mix::Layer in[4];
    float base;
    if (land.concrete < 0 || !land.Get(x, z, in, &base)) return false;
    for (int i = 3; i >= 0; i--) if (in[i].thick > .001f) return in[i].material == land.concrete;
    return false;
}
static void OnGround(Piece& o, const machine::Part& b, const double base[3], bool chained, double pull) {
    const mix::Kind& k = Of(o);
    const double g = game::Ground(site, base[0], base[2]);
    if (!std::isfinite(g)) return;
    if (chained && base[1] > g + .4) o.lifted = true;
    if (!o.lifted || base[1] > g + .15 || (chained && pull > .5 * 9.81 * k.kg)) return;      // still in the air, or most of it hangs on the hook yet
    double yaw = std::atan2(b.forward[0], b.forward[2]), low = 0, high = 0, sum = 0, at[3] = { base[0], 0, base[2] };
    bool hard = true;
    const auto Feel = [&] {                                        // the ground under it
        low = 1e9; high = -1e9; sum = 0; hard = true;
        for (int i = 0; i < 5; i++) {
            const double x = i == 4 ? 0 : (i & 1 ? .9 : -.9) * k.half[0], z = i == 4 ? 0 : (i & 2 ? .9 : -.9) * k.half[1], c = std::cos(yaw), s = std::sin(yaw);
            const double px = at[0] + x * c + z * s, pz = at[2] - x * s + z * c, y = game::Ground(site, px, pz);
            if (!std::isfinite(y)) return false;
            low = std::min(low, y); high = std::max(high, y); sum += y;
            hard = hard && Concrete(px, pz);
        }
        return true;
    };
    if (!Feel()) return;
    if (!k.On("ground") && !hard) return;                          // it lies on the dirt: that is no place for it
    if (b.up[1] < .9) { Hint(o, base, "Stand it upright: hook it by its lifting eye"); return; }
    const auto Taken = [&] { return std::any_of(all.begin(), all.end(), [&](const Piece& a) { return a.up && a.p.based && std::hypot(a.p.foot[0] - at[0], a.p.foot[2] - at[2]) < k.half[0] + Of(a).half[0]; }); };
    const bool goes = !hard && k.On("ground");                     // maybe somewhere else than where it hangs
    const auto Even = [&](const char* where) { if (high - low > .25) Hint(o, base, Says("The ground is not level enough %s. Level it, then set it down again", where)); return high - low <= .25; };
    if (Taken() || (!goes && !Even("here"))) return;
    // square to the one that stands nearest, when it nearly is: the caps of a row shall lie the same way
    double near_to = 40;
    for (const Piece& a : all) if (a.up && a.p.based) if (const double d = std::hypot(a.p.foot[0] - base[0], a.p.foot[2] - base[2]); d < near_to) {
        near_to = d;
        if (const double to = mix::Square(yaw, a.p.yaw); std::fabs(std::remainder(to - yaw, 2 * mix::PI)) < .15) yaw = to;
    }
    // a footing that is set down near its place in the plan, or near where the next one of a bridge belongs, goes right there
    bool planned = false, moved = false;
    const double was[3] = { base[0], 0, base[2] }, turned = yaw;
    if (goes) {
        const mix::bridge::Ups ups = Ups();
        planned = crossing::Footing(at, &yaw);
        if (planned && (!Feel() || Taken())) { memcpy(at, was, sizeof at); yaw = turned; planned = false; if (!Feel()) return; }
        if (const std::string no = planned ? crossing::Deeper(at, sum / 5) : ""; !no.empty()) { Hint(o, base, no); return; }
        for (int twice = 0; twice < 2; twice++) {                  // the ground may be another where it goes
            at[1] = hard ? high : sum / 5 - .02;
            const double now[3] = { at[0], at[1], at[2] };
            const std::string no = mix::bridge::Lines(k, at, &yaw, sum / 5, ups, &moved);
            if (!no.empty()) { Hint(o, base, no); return; }
            if (!moved || std::hypot(now[0] - at[0], now[2] - at[2]) < .01) break;
            if (!Feel()) return;
            if (Taken()) { memcpy(at, was, sizeof at); yaw = turned; moved = false; if (!Feel()) return; at[1] = hard ? high : sum / 5 - .02; break; }
        }
        if (!Even(planned || moved ? "where this footing goes" : "here")) return;
    }
    else at[1] = hard ? high : sum / 5 - .02;
    GoesUp(o, Here(at, yaw), true, hard ? "the concrete" : planned ? "its place in the plan" : moved ? "the ground, in line with the next one" : "the ground");
}
static void Beds(const Piece& o) {                                 // the slab behind an abutment lies in the ground, not on it: what would stick out of it goes
    const mix::Kind& k = Of(o);
    const mix::bridge::Ups ups = Ups();
    const double reach = k.road[2] - k.road[1] + k.road[0] + .5;
    for (double x = o.p.foot[0] - reach; x < o.p.foot[0] + reach; x += land.cell) for (double z = o.p.foot[2] - reach; z < o.p.foot[2] + reach; z += land.cell) {
        const mix::At c = land.Cell(x, z);
        mix::Layer in[4];
        float base;
        double most;
        if (!mix::bridge::Bed({ &k, &o.p }, ups, land.X(c), land.Z(c), &most) || !land.Get(land.X(c), land.Z(c), in, &base)) continue;
        double high = base;
        for (const mix::Layer& l : in) high += l.thick;
        double off = std::min(high - most, k.tall + .25);
        if (off <= 0) continue;
        for (int i = 3; i >= 0 && off > 0; i--) { const double t = std::min(off, (double)in[i].thick); in[i].thick -= (float)t; off -= t; }
        land.Set(land.X(c), land.Z(c), in);
    }
}
static bool OnSeat(Piece& o, const machine::Part& b, const double base[3]) {
    const mix::Kind& k = Of(o);
    const mix::bridge::Ups ups = Ups();
    mix::Part hung = Here(base, std::atan2(b.forward[0], b.forward[2]));
    if (Flat(k)) hung.pitch = std::asin(std::clamp((double)b.forward[1], -1., 1.));
    const mix::bridge::Goes g = mix::bridge::Over(k, hung, b.up[1], ups, mix::bridge::Spans(ups), [](double x, double z) { return (double)game::Ground(site, x, z); });
    if (!g.close) { o.left = false; return false; }
    if (o.left) return false;
    if (!g.there) { if (!g.why.empty()) Hint(o, base, g.why); return false; }
    GoesUp(o, g.p, false, g.on);
    if (o.up && k.On("approach")) Beds(o);
    return o.up;
}
static void ComesOff(Piece& o, const machine::Part& b) {           // when a crane pulls harder than it weighs, and nothing stands on it
    double pull;
    if (!Chained(o, b, &pull) || pull < 1.4 * 9.81 * (Of(o).kg + o.p.m3 * WEIGHS)) { o.pulled = 0; return; }
    if ((o.pulled += 6) < 45) return;
    const mix::bridge::Ups ups = Ups();
    const char* const no = mix::bridge::Bears(Nth(o), ups, mix::bridge::Spans(ups)) ? "Something stands on it. Take that off first" : o.p.m3 > 0 && Of(o).top[3] > 0 ? "The concrete holds this panel. It stays" : o.p.m3 > 0 ? "There is concrete in the form. It comes off once that is hard" : nullptr;
    if (no) { Hint(o, o.p.foot, no); return; }
    Say(o.p.foot, Says("The %s comes off", Of(o).name.c_str()));
    Down(o);
}

// ---- concrete in a form
static double Level(const Piece& o) { const mix::Kind& k = Of(o); return o.p.foot[1] + k.floor + (k.tall - k.floor) * std::min(1., o.p.m3 / k.holds); }
static bool Hard(const Piece& o) { return o.p.m3 > 0 && o.p.age >= ground.sets; }
// Concrete on a deck. It runs on to the next panel when one is full
static mix::Pos On(const Piece& o, double x, double y, double z) { const mix::Kind& k = Of(o); const double in[3] = { x, y, z }; return mix::Placed(k, o.p, in); }
static double DeckLevel(const Piece& o) { const mix::Kind& k = Of(o); return k.top[2] + (k.tall - k.top[2]) * std::min(1., o.p.m3 / k.top[3]); }      // in its own frame
static Piece* DeckAt(const double hose[3]) {
    for (Piece& o : all) if (o.up && Of(o).top[3] > 0 && std::hypot(hose[0] - o.p.foot[0], hose[2] - o.p.foot[2]) < 6) {
        const mix::bridge::Ups one{ { &Of(o), &o.p } };
        mix::bridge::Road r;
        const double dx = hose[0] - o.p.foot[0], dz = hose[2] - o.p.foot[2];
        if (std::fabs(dx * std::cos(o.p.yaw) - dz * std::sin(o.p.yaw)) < Of(o).top[0] + .05 && mix::bridge::RoadAt(one, hose[0], hose[2], hose[1] - 4, hose[1] + .5, &r)) return &o;
    }
    return nullptr;
}
bool DeckMouth(const double hose[3], Mouth* out) {
    const Piece* o = DeckAt(hose);
    if (!o) return false;
    const double y = On(*o, 0, DeckLevel(*o), 0).at[1];
    *out = { { hose[0], y, hose[2] }, y };
    return true;
}
bool RoadUnder(double x, double z, double y, double* high) {
    mix::bridge::Road r;
    bool near_to = false;
    for (const Piece& o : all) near_to = near_to || (o.up && Of(o).road[0] > 0 && std::hypot(o.p.foot[0] - x, o.p.foot[2] - z) < 8);
    if (!near_to || !mix::bridge::RoadAt(Ups(), x, z, -1e9, y, &r)) return false;
    *high = r.high;
    return true;
}
double PourDeck(const double hose[3], double m3, double age, const char** full) {
    Piece* at = DeckAt(hose);
    *full = nullptr;
    if (!at || !(m3 > 0)) return 0;
    std::vector<Piece*> to;
    for (Piece& o : all) if (o.up && o.kind == at->kind && std::hypot(o.p.foot[0] - at->p.foot[0], o.p.foot[2] - at->p.foot[2]) < 2 * mix::bridge::PANEL + .2 && std::fabs(o.p.foot[1] - at->p.foot[1]) < .5) to.push_back(&o);
    std::stable_sort(to.begin(), to.end(), [&](const Piece* a, const Piece* b) { return std::hypot(a->p.foot[0] - hose[0], a->p.foot[2] - hose[2]) < std::hypot(b->p.foot[0] - hose[0], b->p.foot[2] - hose[2]); });
    std::stable_partition(to.begin(), to.end(), [&](const Piece* a) { return a == at; });
    double in = 0, room = 0;
    for (Piece* o : to) {
        const double most = Of(*o).top[3], t = std::min(m3 - in, std::max(0., most - o->p.m3));
        if (t > 1e-9) { o->p.age = Hard(*o) ? age : (o->p.age * o->p.m3 + age * t) / (o->p.m3 + t); o->p.m3 = o->p.m3 + t > most - 1e-4 ? most : o->p.m3 + t; o->told = false; in += t; changes++; }
        room += std::max(0., most - o->p.m3);
    }
    if (room < 1e-6) *full = "The deck is full here. Go on further along";
    return in;
}
static Piece* FormAt(const double hose[3]) {
    for (Piece& o : all) if (o.up && Of(o).holds > 0) {
        const double top = o.p.foot[1] + Of(o).tall;
        if (std::hypot(hose[0] - o.p.foot[0], hose[2] - o.p.foot[2]) < .6 && hose[1] > top - 1.5 && hose[1] < top + 2.5) return &o;
    }
    return nullptr;
}
bool MouthAt(const double hose[3], Mouth* out) {
    const Piece* o = FormAt(hose);
    if (!o) return false;
    *out = { { o->p.foot[0], o->p.foot[1] + Of(*o).tall, o->p.foot[2] }, Level(*o) };
    return true;
}
double Pour(const double hose[3], double m3, double age, const char** full) {
    Piece* o = FormAt(hose);
    *full = nullptr;
    if (!o || !(m3 > 0)) return 0;
    const double room = Of(*o).holds - o->p.m3;
    if (Hard(*o)) { *full = room > .01 ? "What is in this form is hard already. Take the form off" : "The form is full, and hard"; return 0; }
    const double in = std::min(m3, std::max(0., room));
    if (in > 0) { o->p.age = (o->p.age * o->p.m3 + age * in) / (o->p.m3 + in); o->p.m3 += in; changes++; }
    if (o->p.m3 > Of(*o).holds - 1e-6) *full = "The column form is full";
    return in;
}
std::string InForm(const double hose[3]) {
    if (const Piece* d = DeckAt(hose)) return d->p.m3 > Of(*d).top[3] - .005 ? "This panel is full" : Says("%.2f of %.2f m3 are on this panel", d->p.m3, Of(*d).top[3]);
    const Piece* o = FormAt(hose);
    return !o ? "" : o->p.m3 > Of(*o).holds - .005 ? Says("The column form is full, %.2f m3", o->p.m3) : Says("%.2f of %.2f m3 are in the column form", o->p.m3, Of(*o).holds);
}
static bool FormGoes(Piece& o) {                                   // the form is set down beside it. false: there is no room
    const mix::Kind& k = Of(o);
    for (const double far_ : { 1.6, 2.2, 3. }) for (int i = 0; i < 8; i++) {
        const double a = o.p.yaw + i * mix::PI / 4, x = o.p.foot[0] + std::sin(a) * far_, z = o.p.foot[2] + std::cos(a) * far_, g = game::Ground(site, x, z);
        if (!std::isfinite(g) || std::fabs(g - (me[1] - .95)) > 1.5 || std::hypot(x - me[0], z - me[2]) < 1.1) continue;
        double low = g, high = g;
        for (int c = 0; c < 4; c++) { const double y = game::Ground(site, x + (c & 1 ? .4 : -.4), z + (c & 2 ? .4 : -.4)); low = std::min(low, y); high = std::max(high, y); }
        if (!(high - low < .2)) continue;
        bool free = true;
        for (size_t n = 0; n < machine::Count(site) && free; n++) {
            double at[3];
            const uintptr_t m = machine::Get(site, n);
            const bool big = std::none_of(all.begin(), all.end(), [&](const Piece& p) { return p.m == m; });      // a machine reaches further than a part
            if (m && m != o.m && game::Where(m, at)) free = std::hypot(at[0] - x, at[2] - z) > (big ? 4 : 1.45);
        }
        if (!free) continue;
        const double base[3] = { x, high + .02, z };
        game::Lying is, to;
        game::LetGo(o.m);
        if (setdown::Goal(o.m, k.middle, (float)k.kg, (float)k.damp, Goal(k, Here(base, o.p.yaw)), &is, &to) && game::Lay(site, o.m, is.at, (float)k.kg, (float)k.damp, to)) return true;
        Put(o, o.p);                                 // it stays where it was
        return false;
    }
    return false;
}
static void Strip(Piece& o) {
    const mix::Kind k = Of(o);
    const mix::Part was = o.p;
    const bool whole = was.m3 > k.holds - .02;
    if (!FormGoes(o)) { ml->Toast("There is no room beside it to set the form down. Clear a spot next to it"); return; }
    o.up = false; o.left = o.lifted = false; o.p = {};
    changes++;
    work::Changed();
    if (!whole) { ml->Toast("The form was not full. What was in it is broken up and gone"); return; }
    uintptr_t m = 0;
    if (!game::Make(site, k.makes.c_str(), was.foot, was.yaw, &m)) { ml->Log(MOD, "%s could not be made", k.makes.c_str()); ml->Toast("The column could not be put there. See the log"); return; }
    mix::Part made;
    made.item = k.makes; memcpy(made.foot, was.foot, sizeof made.foot); made.yaw = was.yaw; made.based = was.based;
    waits.push_back({ made, ticks + WAITS });
    ml->Toast("The form is off, and the column stands");
}

void Tick() {
    const double by = std::clamp(ground.now - was_now, 0., 1e6);
    was_now = ground.now;
    for (Piece& o : all) if (o.up && o.p.m3 > 0) {
        o.p.age += by;
        if (Hard(o) && !o.told && Of(o).top[3] > 0) {              // one word for all of the deck that was poured together
            o.told = true;
            if (std::none_of(all.begin(), all.end(), [&](const Piece& a) { return a.up && Of(a).top[3] > 0 && a.p.m3 > 0 && !a.told && std::hypot(a.p.foot[0] - o.p.foot[0], a.p.foot[2] - o.p.foot[2]) < 40; })) Say(o.p.foot, "The concrete on the deck is hard");
        }
        if (Hard(o) && !o.told) { o.told = true; Say(o.p.foot, "The concrete in the column form is hard. The form can come off"); }
    }
    if (ticks % 6 != 1) return;
    for (size_t i = 0; i < all.size(); i++) {
        Piece& o = all[i];
        machine::Part b;
        double base[3];
        if (!FootOf(o, &b, base)) continue;
        if (o.up) { ComesOff(o, b); continue; }
        double pull;
        const bool chained = Chained(o, b, &pull);
        if (!chained && !o.lifted) continue;                       // only what a crane brings goes anywhere by itself
        if (chained && OnSeat(o, b, base)) continue;
        if (Of(o).On("ground") || Of(o).On("slab")) OnGround(o, b, base, chained, pull);
    }
}

// ---- by hand, and what one sees
static std::string Next(const Piece& o) {                          // what may go on it now
    std::vector<std::string> names;
    const mix::bridge::Ups ups = Ups();
    for (size_t i = 0; i < Of(o).seats.size(); i++) if (mix::bridge::Free(ups, mix::SeatAt(Of(o), o.p, i).at, Of(o).seats[i].type))
        for (const mix::Kind& k : kinds) if ((k.Lies() ? k.feet[0].type == Of(o).seats[i].type : k.On(Of(o).seats[i].type.c_str())) && std::find(names.begin(), names.end(), k.name) == names.end()) names.push_back(k.name);
    std::string s;
    for (size_t i = 0; i < names.size(); i++) s += (i == 0 ? "It takes " : i + 1 == names.size() ? " or " : ", ") + std::string(strchr("aeiou", names[i][0]) ? "an " : "a ") + names[i];
    return s.empty() ? Flat(Of(o)) ? "It lies there" : "It stands" : s;
}
static const char* Hangs(const mix::Kind& k) {
    if (k.On("ground")) return "Lift it with a crane by its eye and set it down where you want it";
    if (k.On("deck")) return "Lift it with a crane and bring it over the beams: it goes on by itself";
    if (k.On("approach")) return "Goes behind an abutment, when the road there is done: it beds itself in, level with both";
    if (k.Lies()) return k.feet[0].type == "beam" ? "Lift it by its middle eye, or by both outer ones, and bring it over two caps" : "Lift it with a crane and bring it over the edge of the deck, across two panels";
    if (k.road[0] > 0) return "Goes on a footing at the bank. The side with the yellow line looks to the river";
    return "Lift it with a crane by its eye and bring it over its place: it goes on by itself";
}
bool Empty(bool can_press) {
    Piece* best = nullptr;
    double near_to = 1.3;
    for (Piece& o : all) {
        machine::Part b;
        double base[3];
        if (!FootOf(o, &b, base) || base[1] > me[1] + (Of(o).holds > 0 ? 6 : 1) || base[1] < me[1] - 3) continue;
        // from its side, not from its middle. A form comes before the column under it
        double d = std::hypot(base[0] - me[0], base[2] - me[2]) - std::max(Of(o).half[0], Of(o).half[1]) - (o.up && o.p.m3 > 0 ? .8 : 0);
        if (Flat(Of(o)) || Of(o).road[0] > 0) {                    // a long one: from its edge. Nobody wants to read about a deck they walk on, once it is done
            const mix::Kind& k = Of(o);
            if (o.up && k.top[3] > 0 ? Hard(o) && o.p.m3 > k.top[3] - .02 : o.up && k.road[0] > 0 && me[1] > base[1] + k.tall - k.foot[1] + .5) continue;
            const double dx = me[0] - b.at[0], dz = me[2] - b.at[2], side = dx * b.left[0] + dz * b.left[2], front = dx * b.forward[0] + dz * b.forward[2], mid = k.On("approach") ? (k.road[1] + k.road[2]) / 2 : 0;
            d = std::hypot(std::max(0., std::fabs(side) - k.half[0]), std::max(0., std::fabs(front - mid) - k.half[1]));
        }
        if (d < near_to) { near_to = d; best = &o; }
    }
    if (!best) return false;
    Piece& o = *best;
    const mix::Kind& k = Of(o);
    std::string title = k.name;
    title[0] = (char)toupper(title[0]);
    if (!o.up) { Card(title.c_str(), Says("It weighs %.1f t", k.kg / 1000), nullptr, nullptr, Hangs(k)); return true; }
    if (k.top[3] > 0) { Card(title.c_str(), o.p.m3 <= 0 ? Says("It takes %.1f m3 of concrete on top", k.top[3]) : Says("%.2f of %.2f m3, ", o.p.m3, k.top[3]) + (Hard(o) ? "hard" : "hard in " + In(ground.sets - o.p.age)), nullptr, nullptr, o.p.m3 > k.top[3] - .02 ? nullptr : "Pour it from the pump's hose or a mixer truck's chute. One can drive on it already"); return true; }
    if (k.holds <= 0) { Card(title.c_str(), Next(o), nullptr); return true; }
    if (o.p.m3 <= 0) { Card(title.c_str(), Says("It takes %.1f m3. Hang the pump's hose over it", k.holds), nullptr, nullptr, "To move it, lift it off with a crane"); return true; }
    const bool hard = Hard(o), whole = o.p.m3 > k.holds - .02;
    Card(title.c_str(), Says("%.2f of %.2f m3, ", o.p.m3, k.holds) + (hard ? "hard" : "hard in " + In(ground.sets - o.p.age)), hard ? "Take the form off" : nullptr, nullptr, hard && !whole ? "It is not full: what is in it will be lost" : nullptr);
    if (hard && work_pressed && can_press) Strip(o);
    return true;
}
void Draw() {
    for (const Piece& o : all) if (o.up && o.p.m3 > 0 && Of(o).top[3] > 0 && std::hypot(o.p.foot[0] - me[0], o.p.foot[2] - me[2]) < 500) {      // the deck: as far as one sees the bridge
        const mix::Kind& k = Of(o);
        double a[3][3];
        Pose p = {};
        mix::Axes(o.p.yaw, o.p.pitch, a);
        const mix::Pos at = On(o, 0, DeckLevel(o) - .004, 0);
        for (int i = 0; i < 3; i++) { p.x[i] = (float)(a[0][i] * 2 * k.top[0]); p.y[i] = (float)(a[1][i] * .4); p.z[i] = (float)(a[2][i] * 2 * k.top[1]); p.at[i] = at.at[i]; }
        game::Draw(site, Hard(o) ? hard_model : o.p.age > ground.sets / 2 ? stiff_model : wet_model, p);
    }
    for (const Piece& o : all) if (o.up && o.p.m3 > 0 && Of(o).top[3] <= 0 && std::hypot(o.p.foot[0] - me[0], o.p.foot[2] - me[2]) < 120) {
        Pose p = Upright(o.p.foot[0], Level(o) - .01, o.p.foot[2], o.p.yaw);
        const float wide = (float)(2 * Of(o).inside);
        for (int i = 0; i < 3; i++) { p.x[i] *= wide; p.z[i] *= wide; }
        game::Draw(site, Hard(o) ? hard_model : o.p.age > ground.sets / 2 ? stiff_model : wet_model, p);
    }
}
}
