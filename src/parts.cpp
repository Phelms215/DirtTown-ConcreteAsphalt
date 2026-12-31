#include "parts.h"
#include "game/chain.h"
#include "game/hold.h"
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
static unsigned changes = 0;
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
int Standing(int i, mix::Part* out, uintptr_t* m) {
    int n = 0;
    for (const Piece& o : all) if (o.up && n++ == i) { *out = o.p; *m = o.m; }
    return n;
}
unsigned Changes() { return changes; }
bool Any() { return std::any_of(all.begin(), all.end(), [](const Piece& o) { return o.up && o.p.m3 > 0; }); }
void Open(const std::vector<mix::Part>& was) {
    all.clear(); waits.clear(); changes = 0; was_now = ground.now;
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
static void Hint(Piece& o, const double at[3], const char* what) { if (ticks >= o.quiet) { Say(at, what); o.quiet = ticks + 300; } }
static bool FootOf(const Piece& o, machine::Part* b, double base[3]) {
    if (!machine::Body(o.m, "thing", b)) return false;
    machine::Place(*b, Of(o).foot, base);
    return true;
}
static setdown::Place Goal(const mix::Kind& k, const double base[3], double yaw) {
    const double c = std::cos(yaw), s = std::sin(yaw);
    setdown::Place p{ {}, { { c, 0, -s }, { 0, 1, 0 }, { s, 0, c } } };
    for (int i = 0; i < 3; i++) p.at[i] = base[i] - p.axis[0][i] * k.foot[0] - p.axis[1][i] * k.foot[1] - p.axis[2][i] * k.foot[2];
    return p;
}
static bool Put(const Piece& o, const double base[3], double yaw) { const mix::Kind& k = Of(o); return setdown::Put(o.m, k.middle, (float)k.kg, (float)k.damp, Goal(k, base, yaw)); }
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
        if (best && Put(*best, w.p.foot, w.p.yaw)) { best->up = true; best->p = w.p; changes++; return true; }
        if (ticks < w.until) return false;
        ml->Log(MOD, "%s that stood at %.1f %.1f is not there any more", w.p.item.c_str(), w.p.foot[0], w.p.foot[2]);
        return true;
    });
}
static bool Free(const double seat[3]) { return std::none_of(all.begin(), all.end(), [&](const Piece& o) { return o.up && std::hypot(o.p.foot[0] - seat[0], o.p.foot[1] - seat[1], o.p.foot[2] - seat[2]) < .1; }); }
static bool Bears(const Piece& o) { return std::any_of(all.begin(), all.end(), [&](const Piece& a) { return &a != &o && a.up && !a.p.based && mix::SitsOn(Of(o), o.p, a.p.foot); }); }
static void Down(Piece& o) { game::LetGo(o.m); o.up = false; o.left = true; o.lifted = false; o.pulled = 0; changes++; }
static void Falls() {                                              // what stood on one that was sold does not stand any more
    if (!waits.empty()) return;
    for (bool again = true; again;) {
        again = false;
        for (Piece& o : all) if (o.up && !o.p.based && std::none_of(all.begin(), all.end(), [&](const Piece& a) { return a.up && &a != &o && mix::SitsOn(Of(a), a.p, o.p.foot); })) { Down(o); again = true; }
    }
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
static bool Chained(const Piece& o, const machine::Part& b, game::Chain* c) {
    double eye[3];
    machine::Place(b, Of(o).eye, eye);
    return game::ChainAt(site, eye, .3, c);
}
static void GoesUp(Piece& o, const double base[3], double yaw, bool based, const char* on) {
    machine::Part b;
    game::Chain c;
    if (!Put(o, base, yaw)) return;
    double eye[3];
    if (machine::Body(o.m, "thing", &b)) for (int i = 0; i < 4 && Chained(o, b, &c); i++) if (!game::ChainOff(site, c.id)) break;
    const setdown::Place at = Goal(Of(o), base, yaw);              // the chain may still be where it hung
    for (int i = 0; i < 3; i++) eye[i] = at.at[i] + at.axis[0][i] * Of(o).eye[0] + at.axis[1][i] * Of(o).eye[1] + at.axis[2][i] * Of(o).eye[2];
    for (int i = 0; i < 4 && game::ChainAt(site, eye, .3, &c); i++) if (!game::ChainOff(site, c.id)) break;
    o.up = true; o.lifted = o.left = false; o.pulled = 0; o.told = false;
    o.p = {}; o.p.item = Of(o).item; memcpy(o.p.foot, base, sizeof o.p.foot); o.p.yaw = yaw; o.p.based = based;
    changes++;
    work::Changed();
    Say(base, Says("The %s stands %s, and the chain is off", Of(o).name.c_str(), on));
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
    double yaw = std::atan2(b.forward[0], b.forward[2]), low = 1e9, high = -1e9, sum = 0;
    bool hard = true;
    for (int i = 0; i < 5; i++) {
        const double x = i == 4 ? 0 : (i & 1 ? .9 : -.9) * k.half[0], z = i == 4 ? 0 : (i & 2 ? .9 : -.9) * k.half[1], c = std::cos(yaw), s = std::sin(yaw);
        const double px = base[0] + x * c + z * s, pz = base[2] - x * s + z * c, y = game::Ground(site, px, pz);
        if (!std::isfinite(y)) return;
        low = std::min(low, y); high = std::max(high, y); sum += y;
        hard = hard && Concrete(px, pz);
    }
    if (!k.On("ground") && !hard) return;                          // it lies on the dirt: that is no place for it
    if (b.up[1] < .9) { Hint(o, base, "Stand it upright: hook it by its lifting eye"); return; }
    if (high - low > .25) { Hint(o, base, "The ground is not level enough here. Level it, then set it down again"); return; }
    for (const Piece& a : all) if (a.up && a.p.based && std::hypot(a.p.foot[0] - base[0], a.p.foot[2] - base[2]) < k.half[0] + Of(a).half[0]) return;
    // square to the one that stands nearest, when it nearly is: the caps of a row shall lie the same way
    double near_to = 40;
    for (const Piece& a : all) if (a.up && a.p.based) if (const double d = std::hypot(a.p.foot[0] - base[0], a.p.foot[2] - base[2]); d < near_to) {
        near_to = d;
        if (const double to = mix::Square(yaw, a.p.yaw); std::fabs(std::remainder(to - yaw, 2 * mix::PI)) < .15) yaw = to;
    }
    const double at[3] = { base[0], hard ? high : sum / 5 - .02, base[2] };
    GoesUp(o, at, yaw, true, hard ? "on the concrete" : "on the ground");
}
static bool OnSeat(Piece& o, const machine::Part& b, const double base[3]) {
    const mix::Kind& k = Of(o);
    bool clear = true;
    for (size_t i = 0; i < all.size(); i++) {
        const Piece& a = all[i];
        if (!a.up) continue;
        for (size_t n = 0; n < Of(a).seats.size(); n++) {
            if (!k.On(Of(a).seats[n].type.c_str())) continue;
            const mix::SeatSpot s = mix::SeatAt(Of(a), a.p, n);
            const double off[3] = { base[0] - s.at[0], base[1] - s.at[1], base[2] - s.at[2] };
            const mix::Fit fit = mix::Fits(off, b.up[1]);
            if (fit == mix::Fit::AWAY) continue;
            clear = false;
            if (o.left || fit == mix::Fit::NEARBY || !Free(s.at)) continue;
            if (fit == mix::Fit::TILTED) { Hint(o, base, "Hold it upright: hook it by its lifting eye"); continue; }
            GoesUp(o, s.at, mix::Square(std::atan2(b.forward[0], b.forward[2]), s.yaw), false, Says("on the %s", Of(a).name.c_str()).c_str());
            return true;
        }
    }
    if (clear) o.left = false;
    return false;
}
static void ComesOff(Piece& o, const machine::Part& b) {           // when a crane pulls harder than it weighs, and nothing stands on it
    game::Chain c;
    if (!Chained(o, b, &c) || c.pull < 1.4 * 9.81 * (Of(o).kg + o.p.m3 * WEIGHS)) { o.pulled = 0; return; }
    if ((o.pulled += 6) < 45) return;
    const char* const no = Bears(o) ? "Something stands on it. Take that off first" : o.p.m3 > 0 ? "There is concrete in the form. It comes off once that is hard" : nullptr;
    if (no) { Hint(o, o.p.foot, no); return; }
    Say(o.p.foot, Says("The %s comes off", Of(o).name.c_str()));
    Down(o);
}

// ---- concrete in a form
static double Level(const Piece& o) { const mix::Kind& k = Of(o); return o.p.foot[1] + k.floor + (k.tall - k.floor) * std::min(1., o.p.m3 / k.holds); }
static bool Hard(const Piece& o) { return o.p.m3 > 0 && o.p.age >= ground.sets; }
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
std::string InForm(const double hose[3]) { const Piece* o = FormAt(hose); return !o ? "" : o->p.m3 > Of(*o).holds - .005 ? Says("The column form is full, %.2f m3", o->p.m3) : Says("%.2f of %.2f m3 are in the column form", o->p.m3, Of(*o).holds); }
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
        if (setdown::Goal(o.m, k.middle, (float)k.kg, (float)k.damp, Goal(k, base, o.p.yaw), &is, &to) && game::Lay(site, o.m, is.at, (float)k.kg, (float)k.damp, to)) return true;
        Put(o, o.p.foot, o.p.yaw);                                 // it stays where it was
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
        if (Hard(o) && !o.told) { o.told = true; Say(o.p.foot, "The concrete in the column form is hard. The form can come off"); }
    }
    if (ticks % 6 != 1) return;
    for (size_t i = 0; i < all.size(); i++) {
        Piece& o = all[i];
        machine::Part b;
        double base[3];
        if (!FootOf(o, &b, base)) continue;
        if (o.up) { ComesOff(o, b); continue; }
        game::Chain c;
        const bool chained = Chained(o, b, &c);
        if (!chained && !o.lifted) continue;                       // only what a crane brings goes anywhere by itself
        if (chained && OnSeat(o, b, base)) continue;
        if (Of(o).On("ground") || Of(o).On("slab")) OnGround(o, b, base, chained, c.pull);
    }
}

// ---- by hand, and what one sees
static std::string Next(const Piece& o) {                          // what may go on it now
    std::string s;
    for (size_t i = 0; i < Of(o).seats.size(); i++) if (Free(mix::SeatAt(Of(o), o.p, i).at))
        for (const mix::Kind& k : kinds) if (k.On(Of(o).seats[i].type.c_str()) && s.find(k.name) == std::string::npos) s += (s.empty() ? "It takes a " : " or a ") + k.name;
    return s.empty() ? "It stands" : s;
}
bool Empty(bool can_press) {
    Piece* best = nullptr;
    double near_to = 1.3;
    for (Piece& o : all) {
        machine::Part b;
        double base[3];
        if (!FootOf(o, &b, base) || base[1] > me[1] + (Of(o).holds > 0 ? 6 : 1) || base[1] < me[1] - 3) continue;
        // from its side, not from its middle. A form comes before the column under it
        const double d = std::hypot(base[0] - me[0], base[2] - me[2]) - std::max(Of(o).half[0], Of(o).half[1]) - (o.up && o.p.m3 > 0 ? .8 : 0);
        if (d < near_to) { near_to = d; best = &o; }
    }
    if (!best) return false;
    Piece& o = *best;
    const mix::Kind& k = Of(o);
    std::string title = k.name;
    title[0] = (char)toupper(title[0]);
    if (!o.up) { Card(title.c_str(), Says("It weighs %.1f t", k.kg / 1000), nullptr, nullptr, k.On("ground") ? "Lift it with a crane by its eye and set it down where you want it" : "Lift it with a crane by its eye and bring it over its place: it goes on by itself"); return true; }
    if (k.holds <= 0) { Card(title.c_str(), Next(o), nullptr); return true; }
    if (o.p.m3 <= 0) { Card(title.c_str(), Says("It takes %.1f m3. Hang the pump's hose over it", k.holds), nullptr, nullptr, "To move it, lift it off with a crane"); return true; }
    const bool hard = Hard(o), whole = o.p.m3 > k.holds - .02;
    Card(title.c_str(), Says("%.2f of %.2f m3, ", o.p.m3, k.holds) + (hard ? "hard" : "hard in " + In(ground.sets - o.p.age)), hard ? "Take the form off" : nullptr, nullptr, hard && !whole ? "It is not full: what is in it will be lost" : nullptr);
    if (hard && work_pressed && can_press) Strip(o);
    return true;
}
void Draw() {
    for (const Piece& o : all) if (o.up && o.p.m3 > 0 && std::hypot(o.p.foot[0] - me[0], o.p.foot[2] - me[2]) < 120) {
        Pose p = Upright(o.p.foot[0], Level(o) - .01, o.p.foot[2], o.p.yaw);
        const float wide = (float)(2 * Of(o).inside);
        for (int i = 0; i < 3; i++) { p.x[i] *= wide; p.z[i] *= wide; }
        game::Draw(site, Hard(o) ? hard_model : o.p.age > ground.sets / 2 ? stiff_model : wet_model, p);
    }
}
}
