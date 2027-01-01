#include "jersey.h"
#include "company.h"
#include "game/chain.h"
#include "game/hold.h"
#include "parts.h"
#include "setdown.h"
#include "work.h"
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace host;
namespace row = mix::row;
namespace jersey {
constexpr game::Half HALF = { .3050f, .4050f, 1.4970f };           // no other loose piece of our mods has it: see shared/tools/sizes.sh
constexpr float CROSS[4][2] = { { -1, -1 }, { 1, -1 }, { -.25f, 1 }, { .25f, 1 } };
constexpr double MIDDLE[3] = { 0, .30, 0 }, DAMP = .35;            // of the machine: what its item's file says
constexpr unsigned RESTS = 60, LONELY = 36000;                     // ticks: until one that was set down is a loose piece, and until one that nobody lifts is one again
static const char *const ITEM = "conc_jersey", *const BUNDLE = "conc_jersey_bundle", *const CLAMP = "conc_barrier_clamp", *const KEY = "barrier clamp";
static struct { double eyes[5][3], hooks[3][3], over, pad[3], pitch, timber; bool read; } fig;
static int body = -1, pad = -1, nothing = -1, fits = -1, cut = -1;

struct One {                                                       // on a hook, or ready for one
    uintptr_t m = 0;
    machine::Part b{};
    bool lifted = false, chained = false;
    unsigned since = 0, still = 0;                                 // it came; it began to lie still
    double was[3] = {};
    row::Goes goes;                                                // where it is to go, while it hangs near a row
};
struct Grip { uintptr_t m = 0; machine::Part b{}; uintptr_t holds = 0; float closed = 0; bool hangs = false; };      // a clamp
struct Coming { row::Stood at; int tries = 0; };                   // a loose piece the game had no room for yet
static struct { uintptr_t clamp = 0, barrier = 0; row::Stood at; bool laid = false, turned = false; unsigned from = 0; } closing;      // a clamp that is taking one
static struct { bool on = false; row::Stood at; uintptr_t m = 0; unsigned from = 0; } making;      // a loose one that becomes a machine
static std::vector<One> ones;
static std::vector<Grip> clamps;
static std::vector<Coming> coming;
static std::vector<row::Stood> stand;                              // the loose ones that stand, as of the last look

void Know(const mix::Data& d) {
    game::CallPiece(HALF, "wall");
    const mix::Table* t = d.One("jersey");
    const auto get = [&](const char* key, double* out, size_t n) { const std::vector<double> v = t ? t->Numbers(key) : std::vector<double>{}; if (v.size() != n) return false; std::copy(v.begin(), v.end(), out); return true; };
    double two[2] = {};
    fig.read = get("eyes", fig.eyes[0], 15) && get("clamp_eyes", fig.hooks[0], 9) && get("pad", fig.pad, 3) && get("bundle", two, 2);
    fig.pitch = two[0]; fig.timber = two[1];
    if (t) fig.over = t->Number("clamp_over", .2);
    if (!fig.read) ml->Log(MOD, "concrete_models/figures.toml has no [jersey]: barriers and their clamp do nothing. Unpack the mod again");
}
static row::Stood Of(const machine::Part& b) { return { b.at[0], b.at[1], b.at[2], std::atan2(b.forward[0], b.forward[2]) }; }
static double Floor(double x, double z, double y) {                // what lies under a place that high: a bridge of ours, or the ground
    double high, g = game::Ground(site, x, z);
    if (parts::RoadUnder(x, z, y + .6, &high) && (!std::isfinite(g) || high > g)) g = high;
    return g;
}
static double Foot(const row::Stood& s) {                          // how high the foot of one goes there
    double high = -1e9;
    for (const double along : { -1.3, 0., 1.3 }) for (const double side : { -.2, .2 })
        if (const double g = Floor(s.x + std::sin(s.yaw) * along + std::cos(s.yaw) * side, s.z + std::cos(s.yaw) * along - std::sin(s.yaw) * side, s.y); std::isfinite(g)) high = std::max(high, g);
    return high > -1e8 ? high : s.y;
}
static size_t Nth(uintptr_t m) { for (size_t i = 0, n = machine::Count(site); i < n; i++) if (machine::Get(site, i) == m) return i; return (size_t)-1; }
static bool Stands(size_t rock, row::Stood* s, Pose* p) {
    if (!game::IsPiece(site, rock, HALF) || !game::RockAt(site, rock, p)) return false;
    if (s) *s = { p->at[0] - p->y[0] * HALF.y, p->at[1] - p->y[1] * HALF.y, p->at[2] - p->y[2] * HALF.y, std::atan2(p->z[0], p->z[2]) };
    return p->y[1] > .9f;
}
static void Loose(const row::Stood& at, int tries = 0) {
    for (const double up : { .006, .03, .06 }) {
        const double c[3] = { at.x, at.y + HALF.y + up + .02 * tries, at.z };
        if (game::AddBar(site, HALF, CROSS, (float)row::KG, c, (float)at.yaw)) { stand.push_back(at); return; }
    }
    if (tries == 0) ml->Log(MOD, "barrier: the game has no room for it at %.2f %.2f %.2f yet. It is tried again", at.x, at.y, at.z);
    if (tries < 40) { coming.push_back({ at, tries + 1 }); return; }
    uintptr_t m = 0;                                               // never lose one that was paid for
    const double c[3] = { at.x, at.y + .1, at.z };
    const bool made = game::Make(site, ITEM, c, at.yaw, &m);
    if (made) company::Paid(m);
    ml->Log(MOD, "barrier: no loose piece could be made at %.2f %.2f. %s", at.x, at.z, made ? "It stays one for a hook" : "It is lost");
}
static bool Sent(uintptr_t m) { const size_t i = Nth(m); return i != (size_t)-1 && game::SendBack(site, i); }
static void Settle(One& o, const row::Stood& at, const char* why) {      // the machine goes, and a loose piece stands there
    const uintptr_t m = o.m;
    if (!Sent(m)) { ml->Log(MOD, "barrier: the one at %.2f %.2f cannot be taken off the site, so it stays one for a hook", at.x, at.z); o.since = ticks; o.still = 0; o.lifted = false; return; }
    std::erase_if(ones, [&](const One& q) { return q.m == m; });
    ml->Log(MOD, "barrier: stands at %.2f %.2f %.2f, %s", at.x, at.y, at.z, why);
    Loose(at);
}
static bool Chain(const machine::Part& b, const double eye[3], game::Chain* c) { double at[3]; machine::Place(b, eye, at); return game::ChainAt(site, at, .22, c); }

// ---- a loose one that becomes a machine
static bool Begin(size_t rock) {
    Pose p;
    row::Stood s;
    if (making.on || !Stands(rock, &s, &p)) return false;
    if (!game::RemoveRock(site, rock)) { ml->Log(MOD, "barrier: the loose piece at %.2f %.2f cannot be taken away", s.x, s.z); return false; }
    const double at[3] = { s.x, s.y, s.z };
    uintptr_t m = 0;
    if (!game::Make(site, ITEM, at, s.yaw, &m)) { ml->Log(MOD, "barrier: %s could not be made at %.2f %.2f", ITEM, s.x, s.z); ml->Toast("The barrier cannot be lifted. See the log"); Loose(s); return false; }
    company::Paid(m);
    std::erase_if(stand, [&](const row::Stood& q) { return std::hypot(q.x - s.x, q.z - s.z) < .3; });
    One o; o.m = m; o.since = ticks;
    ones.push_back(o);
    making = { true, s, m, ticks };
    return true;
}
static void Making() {                                             // the game sets a new machine down its own way: it goes back to where the piece stood
    if (!making.on) return;
    setdown::Place to{ { making.at.x, making.at.y, making.at.z }, {} };
    mix::Axes(making.at.yaw, 0, to.axis);
    game::Lying is, goal;
    machine::Part b;
    const bool there = machine::Body(making.m, "thing", &b) && setdown::Goal(making.m, MIDDLE, (float)row::KG, (float)DAMP, to, &is, &goal);
    if (there && std::hypot(b.at[0] - to.at[0], b.at[1] - to.at[1], b.at[2] - to.at[2]) < .03 && std::fabs(std::remainder(Of(b).yaw - making.at.yaw, 2 * mix::PI)) < .02) { making.on = false; return; }
    if (there) game::Lay(site, making.m, is.at, (float)row::KG, (float)DAMP, goal);
    if (ticks - making.from > 90) { making.on = false; ml->Log(MOD, "barrier: %s at %.2f %.2f is not where the loose piece stood (%s)", ITEM, making.at.x, making.at.z, there ? "it moves off" : "its body is not found"); }
}

// ---- which ones there are
static void Find() {
    std::vector<One> now;
    std::vector<Grip> grips;
    for (size_t i = 0, n = machine::Count(site); i < n; i++) {
        const uintptr_t m = machine::Get(site, i);
        if (!m) continue;
        if (machine::Is(m, ITEM)) {
            const auto was = std::find_if(ones.begin(), ones.end(), [&](const One& o) { return o.m == m; });
            One o;
            if (was != ones.end()) o = *was; else { o.m = m; o.since = ticks; }
            if (machine::Body(m, "thing", &o.b)) now.push_back(o); else if (was != ones.end()) now.push_back(*was);
        } else if (machine::Is(m, CLAMP)) {
            const auto was = std::find_if(clamps.begin(), clamps.end(), [&](const Grip& o) { return o.m == m; });
            Grip g;
            if (was != clamps.end()) g = *was; else g.m = m;
            if (machine::Body(m, "thing", &g.b)) grips.push_back(g);
        }
    }
    ones.swap(now); clamps.swap(grips);
}
static void Chains() {
    game::Chain c;
    for (One& o : ones) { o.chained = false; for (const auto& e : fig.eyes) o.chained = o.chained || Chain(o.b, e, &c); }
    for (Grip& g : clamps) {
        g.hangs = Chain(g.b, fig.hooks[0], &c);
        uintptr_t holds = 0;
        for (const int k : { 1, 2 }) if (!holds && Chain(g.b, fig.hooks[k], &c))
            for (const One& o : ones) for (const int e : { 3, 4 }) { double at[3]; machine::Place(o.b, fig.eyes[e], at); if (std::hypot(at[0] - c.other[0], at[1] - c.other[1], at[2] - c.other[2]) < .3) holds = o.m; }
        if (g.holds && !holds && closing.clamp != g.m) ml->Log(MOD, "clamp: it holds nothing any more, at %.2f %.2f", g.b.at[0], g.b.at[2]);
        g.holds = holds;
    }
}

// ---- the clamp
static bool Over(const Grip& g, const row::Stood& s, bool* turned, double* off) {      // it stands astride that one
    const double dx = g.b.at[0] - s.x, dz = g.b.at[2] - s.z, side = dx * std::cos(s.yaw) - dz * std::sin(s.yaw), along = dx * std::sin(s.yaw) + dz * std::cos(s.yaw), up = g.b.at[1] - s.y - fig.over;
    const double turn = std::remainder(Of(g.b).yaw - s.yaw, 2 * mix::PI);
    *turned = std::fabs(turn) > mix::PI / 2;
    *off = std::hypot(side, along);
    return g.b.up[1] > .9f && std::fabs(side) < .25 && std::fabs(along) < .35 && up > -.15 && up < .35 && std::fabs(std::remainder(turn, mix::PI)) < .35;
}
struct Under { size_t rock = (size_t)-1; uintptr_t m = 0; row::Stood at; bool turned = false; explicit operator bool() const { return m || rock != (size_t)-1; } };
static Under Below(const Grip& g) {
    Under u;
    double least = 1e9, off;
    bool turned;
    for (const One& o : ones) if (o.m != closing.barrier && Over(g, Of(o.b), &turned, &off) && off < least) { least = off; u = { (size_t)-1, o.m, Of(o.b), turned }; }
    for (const size_t i : game::Pieces(site)) { Pose p; row::Stood s; if (Stands(i, &s, &p) && Over(g, s, &turned, &off) && off < least) { least = off; u = { i, 0, s, turned }; } }
    return u;
}
static void Take(Grip& g) {
    if (closing.clamp || making.on) return;
    const Under u = Below(g);
    if (!u) { ml->Toast("There is no barrier under it. Lower it over one, with its legs on both sides"); return; }
    closing = {};
    closing.at = u.at; closing.turned = u.turned; closing.from = ticks;
    if (u.m) { closing.barrier = u.m; closing.laid = true; }
    else { if (!Begin(u.rock)) return; closing.barrier = making.m; }
    closing.clamp = g.m;
    ml->Log(MOD, "clamp: takes the barrier at %.2f %.2f, %s", u.at.x, u.at.z, u.m ? "one that was on a hook" : "one that stood loose");
}
static void Closing() {                                            // two chains of the game's own, inside the concrete, hold it
    if (!closing.clamp || making.on) return;
    const auto g = std::find_if(clamps.begin(), clamps.end(), [](const Grip& q) { return q.m == closing.clamp; });
    const auto o = std::find_if(ones.begin(), ones.end(), [](const One& q) { return q.m == closing.barrier; });
    const auto stop = [](const char* why) { ml->Log(MOD, "clamp: it did not take the barrier at %.2f %.2f: %s", closing.at.x, closing.at.z, why); ml->Toast("The clamp did not get hold of it. Set it over the barrier again, then press the key"); closing = {}; };
    if (g == clamps.end() || o == ones.end()) { if (ticks - closing.from > 120) stop("one of the two is gone"); return; }
    if (ticks % 3) return;
    int on = 0;
    for (const int k : { 1, 2 }) {
        game::Chain c;
        if (Chain(g->b, fig.hooks[k], &c)) { on++; continue; }
        const int eye = (k == 1) != closing.turned ? 3 : 4;
        double a[3], b[3];
        machine::Place(g->b, fig.hooks[k], a); machine::Place(o->b, fig.eyes[eye], b);
        const double off = std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
        if (off > 1.2) { stop("it is too far off by now"); return; }
        game::ChainOn(site, Nth(g->m), k, Nth(o->m), eye, std::max(.5, off + .01));
    }
    if (on == 2) { g->holds = o->m; closing = {}; work::Changed(); ml->Toast("The clamp holds the barrier"); return; }
    if (ticks - closing.from > 180) stop(on ? "only one of its two chains went on" : "the game refused both chains");
}
static void LetGo(Grip& g) {
    const auto o = std::find_if(ones.begin(), ones.end(), [&](const One& q) { return q.m == g.holds; });
    if (o != ones.end() && o->b.at[1] > Foot(Of(o->b)) + .15) { ml->Toast("It is still in the air. Set it down first"); return; }
    game::Chain c;
    for (const int k : { 1, 2 }) for (int n = 0; n < 3 && Chain(g.b, fig.hooks[k], &c); n++) if (!game::ChainOff(site, c.id)) { ml->Log(MOD, "clamp: the game keeps chain %u on it", c.id); break; }
    g.holds = 0;
    if (o != ones.end()) o->lifted = true;
    work::Changed();
    ml->Toast("The clamp is open. Lift it off");
}
static void Key() {
    const bool pressed = ml->KeyPressed(MOD, KEY) != 0;            // asked always, or one pressed long ago counts later
    const uintptr_t m = machine::Driven(site);
    double at[3];
    if (!m || !game::Where(m, at)) return;
    Grip* best = nullptr;
    double least = 45;
    for (Grip& g : clamps) if (g.hangs) if (const double d = std::hypot(g.b.at[0] - at[0], g.b.at[2] - at[2]); d < least) { least = d; best = &g; }
    if (!best) return;
    static std::string state, key;                                 // the loader reads them after we are gone
    static bool under = false;
    static unsigned looked = 0;
    if (ticks - looked >= 6 || looked > ticks) { looked = ticks; under = !best->holds && (bool)Below(*best); }
    char k[32] = "";
    ml->KeyName(MOD, KEY, k, sizeof k);
    key = k;
    state = closing.clamp == best->m ? "It closes" : best->holds ? "It holds a barrier, 1.8 t" : under ? "It stands over a barrier" : "Lower it over a barrier, with its legs on both sides";
    MLCard c{};
    c.title = "Barrier clamp"; c.state = state.c_str();
    if (best->holds || under) { c.keys = 1; c.key[0] = key.c_str(); c.what[0] = best->holds ? "Let it go" : "Grip it"; }
    if (best->holds) c.hint = "Near the end of a row it turns into line by itself";
    ml->Card(&c);
    if (pressed) { if (best->holds) LetGo(*best); else Take(*best); }
}

// ---- setting one down
static void Steer(One& o) {                                        // it hangs near the end of a row: a light push brings it into line
    const double at[3] = { MIDDLE[0], MIDDLE[1], MIDDLE[2] };
    double mid[3], v[3], w[3];
    machine::Place(o.b, at, mid);
    if (!game::Speed(site, o.m, mid, (float)row::KG, (float)DAMP, v, w)) return;
    const row::Stood s = Of(o.b);
    const double turn = std::remainder(o.goes.at.yaw - s.yaw, mix::PI);
    double a[3] = { 1.3 * (o.goes.at.x - s.x) - 1.2 * v[0], 0, 1.3 * (o.goes.at.z - s.z) - 1.2 * v[2] };
    if (const double big = std::hypot(a[0], a[2]); big > .7) { a[0] *= .7 / big; a[2] *= .7 / big; }
    const double force[3] = { a[0] * row::KG, 0, a[2] * row::KG };
    game::Push(site, o.m, force, mid, 1400 * std::clamp(1.5 * turn - 1.6 * w[1], -.5, .5));
}
static bool Astride(const One& o) { for (const Grip& g : clamps) { bool t; double d; if (Over(g, Of(o.b), &t, &d) || g.holds == o.m || closing.barrier == o.m) return true; } return false; }
static void Rest(One& o) {                                         // each 6 ticks. o may be gone after it
    const row::Stood s = Of(o.b);
    const double low = Foot(s), moved = std::hypot(o.b.at[0] - o.was[0], o.b.at[1] - o.was[1], o.b.at[2] - o.was[2]);
    memcpy(o.was, o.b.at, sizeof o.was);
    if (moved > .01 || o.chained) o.still = ticks;
    if (o.chained && s.y > low + .25) o.lifted = true;
    o.goes = {};
    if (o.b.up[1] < .9f) return;
    if (o.chained && o.lifted && s.y < low + 2.5) {
        o.goes = row::Next({ s.x, low, s.z, s.yaw }, stand, 1);
        if (o.goes.there) o.goes.at.y = Foot(o.goes.at);
    }
    if (o.chained || ticks - o.still < RESTS || ticks < 300 || std::fabs(s.y - low) > .12 || (!o.lifted && ticks - o.since < LONELY) || Astride(o)) return;
    row::Stood to = s;
    const row::Goes g = row::Next(s, stand, .35);
    if (g.there) { to = g.at; to.y = Foot(to); }
    Settle(o, to, g.there ? Says("in line with the next one, %.0f cm from where it was set down", g.off * 100).c_str() : "by itself");
}
static void Cut(uintptr_t m) {                                     // the bundle
    machine::Part b;
    if (!machine::Body(m, "thing", &b)) return;
    const row::Stood s = Of(b);
    if (!Sent(m)) { ml->Log(MOD, "barrier bundle at %.2f %.2f: the game does not take it away", s.x, s.z); ml->Toast("The straps do not come off. See the log"); return; }
    for (int i = 0; i < 4; i++) {
        row::Stood o = s;
        const double side = (i - 1.5) * fig.pitch;
        o.x += std::cos(s.yaw) * side; o.z -= std::sin(s.yaw) * side;
        o.y = Foot(o);
        Loose(o);
    }
    ml->Log(MOD, "barrier bundle at %.2f %.2f: four barriers stand there", s.x, s.z);
    ml->Toast("Four barriers. Lift them one by one, with the clamp or a chain");
    work::Changed();
}
static void Rows() { stand.clear(); for (const size_t i : game::Pieces(site)) { Pose p; row::Stood s; if (Stands(i, &s, &p)) stand.push_back(s); } }
void Tick() {
    if (!fig.read) return;
    for (One& o : ones) if (machine::Get(site, Nth(o.m)) == o.m) machine::Body(o.m, "thing", &o.b); else o.m = 0;
    std::erase_if(ones, [](const One& o) { return !o.m; });
    for (Grip& g : clamps) if (machine::Get(site, Nth(g.m)) == g.m) machine::Body(g.m, "thing", &g.b); else g.m = 0;
    std::erase_if(clamps, [](const Grip& g) { return !g.m; });
    if (ticks % 6 == 2) { Find(); Chains(); Rows(); }
    Making();
    Closing();
    Key();
    for (One& o : ones) if (o.goes.there && o.chained && o.b.at[1] > o.goes.at.y + .02) Steer(o);
    if (ticks % 6 == 2) for (size_t i = ones.size(); i-- > 0;) if (i < ones.size()) Rest(ones[i]);
    if (ticks % 5 == 0 && !coming.empty()) { std::vector<Coming> now; now.swap(coming); for (const Coming& c : now) Loose(c.at, c.tries); }
    for (Grip& g : clamps) g.closed += std::clamp((g.holds || closing.clamp == g.m ? 1.f : 0.f) - g.closed, -.04f, .04f);
}

// ---- by hand
static double From(const row::Stood& s, double wide, double lng) {      // how far the player is from its side; a lot when they look somewhere else
    const double dx = me[0] - s.x, dz = me[2] - s.z, side = dx * std::cos(s.yaw) - dz * std::sin(s.yaw), along = dx * std::sin(s.yaw) + dz * std::cos(s.yaw);
    const double ox = side - std::clamp(side, -wide, wide), oz = along - std::clamp(along, -lng, lng), off = std::hypot(ox, oz);
    if (std::fabs(me[1] - .95 - s.y) > 1.2) return 1e9;
    const double x = -(ox * std::cos(s.yaw) + oz * std::sin(s.yaw)), z = -(-ox * std::sin(s.yaw) + oz * std::cos(s.yaw));
    return off > .1 && x * ahead[0] + z * ahead[1] < .5 * off ? 1e9 : off;
}
bool Empty(bool can_press) {
    if (!fig.read) return false;
    const bool pressed = work_pressed && can_press;
    for (Grip& g : clamps) if (From(Of(g.b), .35, 1) < .8) {
        const Under u = g.holds ? Under{} : Below(g);
        Card("Barrier clamp", closing.clamp == g.m ? "It closes" : g.holds ? "It holds a barrier" : u ? "It stands over a barrier" : g.hangs ? "Lower it over a barrier, with its legs on both sides" : "It hangs on a hook by the eye on its top", g.holds ? "Let it go" : u ? "Grip it" : nullptr, nullptr, "From the seat of a crane or an excavator a key does the same");
        if (pressed && (g.holds || u)) { if (g.holds) LetGo(g); else Take(g); }
        return true;
    }
    for (size_t i = 0, n = machine::Count(site); i < n; i++) {
        const uintptr_t m = machine::Get(site, i);
        machine::Part b;
        double at[3];
        if (!m || !game::Where(m, at) || std::hypot(at[0] - me[0], at[2] - me[2]) > 4 || !machine::Is(m, BUNDLE) || !machine::Body(m, "thing", &b) || From(Of(b), 1.3, 1.5) > .9) continue;
        const row::Stood s = Of(b);
        game::Chain c;
        const double eye[3] = { 0, fig.timber + row::TALL + .15, 0 };
        const char* const no = b.up[1] < .9f || std::fabs(s.y - Foot(s)) > .25 ? "Set the bundle down on the ground first" : Chain(b, eye, &c) ? "Take the chain off first" : nullptr;
        Card("Jersey barriers", "Four of 3 m, strapped together. 7.3 t", no ? nullptr : "Cut the straps", nullptr, no);
        if (pressed && !no) Cut(m);
        return true;
    }
    for (One& o : ones) if (From(Of(o.b), row::HALF_W, row::LONG / 2) < .8) {
        Card("Jersey barrier", o.chained ? "It is on a chain. 1.8 t" : "Ready for a chain: it has eyes on its top. 1.8 t", nullptr, nullptr, o.chained ? "Set it down and take the chain off, and it stays there" : "Hook it, lift it, and set it down near the end of a row: it goes into line");
        return true;
    }
    if (std::none_of(stand.begin(), stand.end(), [](const row::Stood& s) { return std::hypot(s.x - me[0], s.z - me[2]) < 3; })) return false;
    size_t best = (size_t)-1;
    double least = .7;
    for (const size_t i : game::Pieces(site)) { Pose p; row::Stood s; if (Stands(i, &s, &p)) if (const double d = From(s, row::HALF_W, row::LONG / 2); d < least) { least = d; best = i; } }
    if (best == (size_t)-1) return false;
    Card("Jersey barrier", "3 m, 1.8 t", "Put lifting eyes on it, for a chain", nullptr, "The barrier clamp needs none");
    if (pressed && Begin(best)) { work::Changed(); ml->Toast("Hook the chain to the eyes on its top"); }
    return true;
}
std::vector<std::pair<row::Stood, double>> Standing() {
    std::vector<std::pair<row::Stood, double>> v;
    for (const size_t i : game::Pieces(site)) { Pose p; row::Stood s; if (Stands(i, &s, &p)) v.push_back({ s, row::LONG }); }
    for (const One& o : ones) if (!o.chained && o.b.up[1] > .9f && std::fabs(o.b.at[1] - Foot(Of(o.b))) < .12) v.push_back({ Of(o.b), row::LONG });
    mix::Part p;
    uintptr_t m = 0;
    for (int i = 0, n = parts::Standing(-1, &p, &m); i < n; i++) { parts::Standing(i, &p, &m); if (p.item == "conc_barrier") v.push_back({ { p.foot[0], p.foot[1], p.foot[2], p.yaw }, 5 }); }
    return v;
}
void Open() {
    ones.clear(); clamps.clear(); coming.clear(); stand.clear(); closing = {}; making = {};
    body = Model("jersey.mesh"); pad = Model("clamp_pad.mesh"); nothing = Model("nothing.mesh"); fits = Model("stake_fits.mesh"); cut = Model("stake_cut.mesh");
}

// ---- what one sees
void Draw() {
    for (const size_t i : game::Pieces(site)) {
        Pose p;
        if (!game::IsPiece(site, i, HALF) || !game::RockAt(site, i, &p)) continue;
        game::Wear(site, i, nothing);
        for (int k = 0; k < 3; k++) p.at[k] -= p.y[k] * HALF.y;
        p.at[3] = p.at[2];
        game::Draw(site, body, p);
    }
    for (const Grip& g : clamps) if (std::hypot(g.b.at[0] - me[0], g.b.at[2] - me[2]) < 150) for (const int s : { 1, -1 }) for (const int e : { 1, -1 }) {
        const double at[3] = { s * (fig.pad[0] - .143 * g.closed), fig.pad[1], e * fig.pad[2] };
        double w[3];
        machine::Place(g.b, at, w);
        Pose p{};
        for (int k = 0; k < 3; k++) { p.x[k] = s * g.b.left[k]; p.y[k] = g.b.up[k]; p.z[k] = s * g.b.forward[k]; p.at[k] = w[k]; }
        p.at[3] = p.at[2];
        game::Draw(site, pad, p);
    }
    for (const One& o : ones) if (o.goes.there) {                  // where it goes
        const row::Stood& s = o.goes.at;
        const int model = o.goes.off < .35 && o.goes.turn < .1 ? fits : cut;
        const auto at = [&](double side, double up, double along, double* out) { out[0] = s.x + std::cos(s.yaw) * side + std::sin(s.yaw) * along; out[1] = s.y + up; out[2] = s.z - std::sin(s.yaw) * side + std::cos(s.yaw) * along; };
        static constexpr double P[6][3] = { { row::HALF_W, .03, 1.5 }, { -row::HALF_W, .03, 1.5 }, { -row::HALF_W, .03, -1.5 }, { row::HALF_W, .03, -1.5 }, { 0, row::TALL, 1.5 }, { 0, row::TALL, -1.5 } };
        static constexpr int E[][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 0, 4 }, { 1, 4 }, { 2, 5 }, { 3, 5 }, { 4, 5 } };
        for (const auto& e : E) { double a[3], b[3]; at(P[e[0]][0], P[e[0]][1], P[e[0]][2], a); at(P[e[1]][0], P[e[1]][1], P[e[1]][2], b); DrawBar(model, a, b, .025, .025); }
    }
}
}
