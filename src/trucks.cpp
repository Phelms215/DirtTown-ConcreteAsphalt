#include "trucks.h"
#include "company.h"
#include "pieces.h"
#include "wet.h"
#include "work.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

using namespace host;
namespace trucks {
constexpr double POURS = .05, FILLS = .35, TIPS = .12;             // m3 a second: down the chute, into a truck, out of the towed mixer
constexpr double PLANT = 16;                                       // m from the middle of a batch plant
constexpr double TOO_FAST = 2.5, TOO_FAST_TO_LAY = 6;              // m/s
constexpr double HEARD = 60;                                       // m: from where one is told what a truck says
constexpr unsigned BATCH = 15, CLAIM = 1200;                       // ticks: concrete lands in batches, and how long what a save had waits for its truck
enum Sort { MIXER, TRAILER, PAVER, SORTS };
static const struct { const char* item; double holds; } KNOWN[SORTS] = { { "conc_mixer_truck", mix::TRUCK }, { "conc_mixer_trailer", mix::TOWED }, { "conc_paver", mix::HOPPER } };

// What one sees run out of a truck: pieces of a stream, each let go a moment after the one before it. It has none for when nothing ran
constexpr double RUNS = 1.6, PIECE = .22, DOWN = 1.8;              // m/s down the chute, m along it, and s until the first of it is in the form
constexpr double BEYOND = .2;                                      // m from the end of the chute to where it lands
struct Stream {
    static constexpr long long MANY = 64;
    bool there[MANY] = {};
    long long last = -1;
    double clock = 0, began = 0;
    bool runs = false;
    double from[3] = {}, edge[3] = {}, on[3] = {};                 // the top of the chute, its end, and where it lands
    void Step(bool now) {
        clock += 1 / 60.;
        if (now && !runs) began = clock;
        runs = now;
        for (const long long k = (long long)(clock * RUNS / PIECE); last < k;) there[++last % MANY] = false;
        if (now) there[last % MANY] = true;
    }
    bool Seen() const { return std::any_of(there, there + MANY, [](bool b) { return b; }); }
};
struct Truck {
    uintptr_t m = 0;
    Sort sort = MIXER;
    double at[3] = {};
    mix::Drum load;
    mix::Paver mat;
    machine::Switch out, in;                                       // pour or lay, and fill
    bool matched = false, pour = false, fill = false, worked = false;
    bool pressed = false, heap = false;                            // the lever was pulled a moment ago. heap: on a form that was full already
    double coming = 0, old = 0, was = 0;                           // m3 on its way down, how old it is by the ground's clock and by the drum's
    double owed = 0, swing = 0, lip[3] = {}, mouth[3] = {}, tipped = 0, noted = -1, noted_age = 0;
    Stream stream;
    bool sat = false;                                              // the player sits in it
    unsigned quiet = 0, tip = 0, seen = 0;                         // ticks: nothing more is said before, it is tipped until, and when we first saw it
};
static std::vector<Truck> all;
static std::vector<mix::Rig> saved;
static unsigned changes = 0;

unsigned Changes() { return changes; }
bool Any() { return std::any_of(all.begin(), all.end(), [](const Truck& t) { return t.load.m3 + t.load.gravel + t.load.cement > 0; }); }
static int flow_models[2] = { -1, -1 };
void Open(const std::vector<mix::Rig>& s) {
    all.clear(); saved = s; changes = 0;
    for (int i = 0; i < 2; i++) flow_models[i] = Model(Says("flow_%d.mesh", i).c_str());
}
std::vector<mix::Rig> Keep() {
    std::vector<mix::Rig> v;
    for (const Truck& t : all) {
        mix::Rig r;
        r.item = KNOWN[t.sort].item;
        memcpy(r.at, t.at, sizeof r.at);
        r.load = t.load;
        r.load.m3 = std::min(r.load.m3 + t.coming, KNOWN[t.sort].holds);      // what is on its way down is still in it
        v.push_back(r);
    }
    v.insert(v.end(), saved.begin(), saved.end());                 // those we have not found yet
    return v;
}

// ---- which ones there are
static void Match(Truck& t) {                                      // what the save had in it, or what it brought from another map
    size_t best = saved.size();
    double near_to = 6;
    for (size_t i = 0; i < saved.size(); i++) if (saved[i].item == KNOWN[t.sort].item)
        if (const double d = std::hypot(saved[i].at[0] - t.at[0], saved[i].at[1] - t.at[1], saved[i].at[2] - t.at[2]); d < near_to) { near_to = d; best = i; }
    if (best < saved.size()) {
        t.load = saved[best].load;
        saved.erase(saved.begin() + (ptrdiff_t)best);
        t.matched = true;
    }
}
static void Find() {
    std::vector<Truck> now;
    for (size_t i = 0; i < machine::Count(site); i++) {
        const uintptr_t m = machine::Get(site, i);
        int sort = 0;
        while (sort < SORTS && !machine::Is(m, KNOWN[sort].item)) sort++;
        if (sort == SORTS) continue;
        const auto was = std::find_if(all.begin(), all.end(), [&](const Truck& t) { return t.m == m && t.sort == sort; });
        Truck t;
        if (was != all.end()) t = *was;
        else { t.m = m; t.sort = (Sort)sort; t.seen = ticks; }
        game::Where(m, t.at);
        if (was == all.end()) { Match(t); changes++; }
        now.push_back(t);
    }
    if (now.size() != all.size()) changes++;
    all = std::move(now);
    if (ticks > CLAIM) saved.clear();
    for (Truck& t : all) {                                         // a truck that came from another map, by the company's own haulier
        double m3, age;
        if (!t.matched && ticks - t.seen < CLAIM && t.load.m3 <= 0 && company::Kept(t.m, &m3, &age) && m3 > 0) {
            t.load.m3 = std::min(m3, KNOWN[t.sort].holds); t.load.age = std::max(0., age); t.matched = true;
            changes++;
        }
        if (ticks % 120 == 0 && (std::fabs(t.load.m3 - t.noted) > .01 || (t.load.m3 > 0 && t.load.age > t.noted_age + 30)) && (t.matched || t.load.m3 > 0 || t.noted >= 0)) {
            company::Keep(t.m, t.load.m3, t.load.age);
            t.noted = t.load.m3; t.noted_age = t.load.age;
        }
    }
}
static void Say(const Truck& t, const std::string& what) { if (std::hypot(t.at[0] - me[0], t.at[2] - me[2]) < HEARD) ml->Toast(what.c_str()); }
static const char* Where(const Truck& t) { return t.sort == PAVER ? "in the hopper" : "in the drum"; }
static const char* What(const Truck& t) { return t.sort == PAVER ? "asphalt" : "concrete"; }
static bool Alive(uintptr_t m) {
    for (size_t i = 0, n = machine::Count(site); i < n; i++) if (machine::Get(site, i) == m) return true;
    return false;
}
static double Speed(const Truck& t) { return std::fabs(machine::Speed(t.m)); }
static bool PlantNear(const Truck& t) {
    for (int n = 0;; n++) {
        const uintptr_t p = machine::Find(site, "conc_batch_plant", n);
        double at[3];
        if (!p) return false;
        if (game::Where(p, at) && std::hypot(at[0] - t.at[0], at[2] - t.at[2]) < PLANT) return true;
    }
}

// ---- the levers in the cab. Two that are both on: the one pressed last goes on
static void Stop(Truck& t, const std::string& why) {
    (t.pour ? t.out : t.in).Off();
    Say(t, why);
    t.worked = t.pour = t.fill = false;
}
static void Levers(Truck& t, const char* out) {
    bool pour = t.out.Read(t.m, out), fill = t.in.Read(t.m, "fill");
    if (pour && fill) {
        if (t.pour) { t.out.Off(); pour = false; } else { t.in.Off(); fill = false; }
    }
    if (pour && !t.pour) t.pressed = true;
    const bool stopped = (t.pour || t.fill) && !pour && !fill;
    t.pour = pour; t.fill = fill;
    if (stopped && t.worked) Say(t, Says("%.1f m3 ", t.load.m3 + t.coming) + Where(t));
    if (!pour && !fill) t.worked = false;
}
static void Pay(Truck& t) { if (t.owed > 0) company::Charge(t.sort == PAVER ? company::ASPHALT : company::CONCRETE, t.owed); t.owed = 0; }
static void Fill(Truck& t) {
    const double holds = KNOWN[t.sort].holds;
    if (!t.fill) { Pay(t); return; }
    if (!PlantNear(t)) { Stop(t, "There is no batch plant near. Drive up to one"); Pay(t); return; }
    if (Speed(t) > .5) return;
    if (mix::Off(t.load, lasts)) { t.load = {}; Say(t, Says("The plant cleared the old %s out", What(t))); changes++; }
    const double most = std::min(FILLS / 60, holds - t.load.m3);
    const double can = company::Affords(t.sort == PAVER ? company::ASPHALT : company::CONCRETE, t.owed + most) - t.owed;
    if (can < most - 1e-9) { Pay(t); Stop(t, Says("There is no money for more %s", What(t))); return; }
    t.owed += mix::Fill(t.load, most, holds);
    t.worked = true;
    changes++;
    if (t.owed > 1) Pay(t);
    if (t.load.m3 < holds - 1e-6) return;
    Pay(t);
    Stop(t, Says("Full: %.0f m3 of %s", holds, What(t)));
}
static bool HasSome(Truck& t) {
    if (t.load.m3 <= 0 && t.coming <= 0) { Stop(t, Says("There is no %s %s. Fill up at a batch plant", What(t), Where(t))); return false; }
    if (mix::Off(t.load, lasts)) {
        Stop(t, t.sort == PAVER ? "The asphalt is cold and hard. A batch plant clears it out" : "The concrete is hard in the drum. A batch plant clears it out");
        return false;
    }
    return true;
}
static void Out(Truck& t, double m3) {
    t.was = t.load.age;
    t.old = mix::Off(t.load, lasts) ? ground.sets : mix::Poured(t.load, lasts, ground.sets);
    t.coming += mix::Out(t.load, m3);
}
// What is on its way down lands. What finds no place goes back
static const char* Land(Truck& t) {
    const mix::Form* f = ground.FormAt(land.Cell(t.lip[0], t.lip[2]));
    const bool was_full = f && ground.Room(*f) < 1e-3;
    const wet::Poured p = wet::Pour(t.lip[0], t.lip[2], t.coming, t.old);
    const double left = t.coming - p.took;
    if (left > 1e-9) { if (t.load.m3 <= 0) t.load.age = t.was; t.load.m3 += left; }
    t.coming = 0;
    changes++;
    if (p.full) return p.full;
    if (was_full && !t.heap) return "The form is full";
    if (p.took <= 0) return "Nothing here takes the concrete";
    return nullptr;
}
static void Lands(Truck& t) {                                      // the ground or the concrete under it
    const mix::At a = land.Cell(t.lip[0], t.lip[2]);
    const mix::Wet* w = ground.WetAt(a);
    const double y = w ? w->ground + w->m : mix::High(land, a);
    t.stream.on[0] = t.lip[0]; t.stream.on[1] = std::isfinite(y) ? y : t.stream.edge[1] - 1; t.stream.on[2] = t.lip[2];
}
static std::string InForm(const Truck& t) {                        // each cell of it is asked, so not every tick: only the driver's own truck gets here
    static struct { mix::At at; unsigned changes = 0, when = 0; std::string text; } said;
    const mix::At at = land.Cell(t.lip[0], t.lip[2]);
    const mix::Form* f = ground.FormAt(at);
    if (!f) return "";
    if (said.at == at && said.changes == ground.changes && ticks - said.when < BATCH) return said.text;
    const double in = ground.Holds(*f), room = ground.Room(*f);
    said = { at, ground.changes, ticks, in > 0 && room < .005 ? Says("The form is full, %.2f m3", in) : Says("%.2f of %.2f m3 are in the form", in, in + room) };
    return said.text;
}
static void Tells(Truck& t) {                                      // the driver sees neither into the drum nor, often, into the form
    const bool sat = machine::Driven(site) == t.m, any = t.load.m3 + t.coming > 0;
    const bool off = any && mix::Off(t.load, lasts);
    if (sat && !t.sat) Say(t, off ? "The concrete is hard in the drum. A batch plant clears it out" : any ? Says("%.1f m3 of concrete in the drum, good for ", t.load.m3 + t.coming) + In(lasts - t.load.age) : "The drum is empty. Fill up at a batch plant");
    t.sat = sat;
    if (!sat) return;
    const std::string drum = Says("%.1f m3 in the drum", t.load.m3 + t.coming), form = InForm(t);
    if (t.fill) Card("Filling up", drum, nullptr);
    else if (t.pour) Card("Pouring", form.empty() ? "There is no form under the chute. " + drum : form + ", " + drum, nullptr);
    else if (any && !off && !form.empty() && Speed(t) < .3) Card("The chute is over a form", form, nullptr);
}
static void Mixer(Truck& t) {
    double swing = 0;
    if (machine::Occupied(t.m)) machine::Lever(t.m, "chute", &swing);
    t.swing += std::clamp(swing - t.swing, -1 / 24., 1 / 24.);
    machine::Ram(t.m, "chute_ram", (float)t.swing);
    machine::Part chute;
    if (machine::Body(t.m, "chute", &chute)) {
        const double* lip = pieces::figures.truck_lip;
        const double lands[3] = { lip[0], lip[1], lip[2] - BEYOND };
        machine::Place(chute, pieces::figures.truck_post, t.stream.from);
        machine::Place(chute, lip, t.stream.edge);
        machine::Place(chute, lands, t.lip);
    }

    Levers(t, "pour");
    Fill(t);
    if (t.load.m3 > 0 || t.fill) machine::Ram(t.m, "drum_ram", t.pour ? -1.f : 1.f, t.pour || t.fill ? 1.f : .4f);
    const bool flows = t.pour && HasSome(t);
    Lands(t);
    t.stream.Step(flows && Speed(t) <= TOO_FAST);
    Tells(t);
    if (flows && land.concrete < 0) { Stop(t, "This map has no concrete in its ground"); return; }
    if (flows && Speed(t) > TOO_FAST) Stop(t, "Too fast to pour");
    else if (flows) {
        Out(t, POURS / 60 * (t.load.age > lasts * mix::STIFFENS ? .5 : 1));
        t.worked = true;
    }
    if (t.coming <= 0 || (flows && (ticks % BATCH || t.stream.clock - t.stream.began < DOWN))) return;      // it is still on the chute
    if (t.pressed) {                                               // full already, and they pour all the same: they want more on it
        const mix::Form* f = ground.FormAt(land.Cell(t.lip[0], t.lip[2]));
        t.heap = f && ground.Room(*f) < 1e-3;
        t.pressed = false;
    }
    const char* full = Land(t);
    if (full && t.pour) Stop(t, full);
}
static void Lays(Truck& t) {
    Levers(t, "lay");
    Fill(t);
    if (!t.pour) { t.mat.rolling = false; return; }
    if (!HasSome(t)) return;
    if (land.asphalt < 0) { Stop(t, "This map has no asphalt in its ground"); return; }
    machine::Part body;
    if (!machine::Body(t.m, "chassis", &body)) return;
    const double foot_[3] = { 0, 0, pieces::figures.screed };
    double at[3];
    machine::Place(body, foot_, at);
    const double yaw = std::atan2(body.forward[0], body.forward[2]);
    const char* why = Speed(t) > TOO_FAST_TO_LAY ? "Too fast to lay asphalt. Slow down" : ground.Under({ at[0], at[2], yaw, mix::MAT / 2, .4 }) ? "There is wet concrete under the paver" : nullptr;
    if (why) {
        t.mat.rolling = false;
        if (ticks >= t.quiet) { Say(t, why); t.quiet = ticks + 240; }
        return;
    }
    const double used = mix::Pave(land, t.mat, at[0], at[2], yaw, t.load.m3);
    if (used > 0) { mix::Out(t.load, used); t.worked = true; changes++; }
}

// ---- the towed mixer
static double Away(const Truck& t) { return std::hypot(t.mouth[0] - me[0], t.mouth[2] - me[2]); }
static Truck* Near(double reach) {
    Truck* best = nullptr;
    for (Truck& t : all) if (t.sort == TRAILER && std::fabs(t.at[1] - me[1]) < 3) if (const double d = Away(t); d < reach) { reach = d; best = &t; }
    return best;
}
static void Trailer(Truck& t) {
    machine::Part cradle;
    if (machine::Body(t.m, "cradle", &cradle)) {
        machine::Place(cradle, pieces::figures.trailer_lip, t.lip);
        machine::Place(cradle, pieces::figures.trailer_mouth, t.mouth);
    }
    double deg = 0;
    machine::Joint(t.m, "drum_tip", &deg);
    t.tipped = std::clamp(deg / pieces::figures.trailer_empty, 0., 1.);
    const bool tip = t.tip > ticks;
    if (tip || deg > .4) machine::Ram(t.m, "drum_tip_ram", tip ? 1.f : -1.f);
    const bool hard = mix::Off(t.load, lasts);
    if (!hard && t.load.m3 + t.load.gravel + t.load.cement > 0) machine::Ram(t.m, "drum_ram", 1, 1);
    if (t.tipped < .1 && mix::Mix(t.load, 1 / 60.)) { Say(t, Says("The concrete is mixed: %.2f m3", t.load.m3)); changes++; }

    bool full = false;                                             // a wheelbarrow stands under it. It does not run over one that is full
    const bool barrow = wet::BarrowAt(t.lip[0], t.lip[2], &full);
    if (tip && full) {
        if (ticks >= t.quiet && t.load.m3 > 0) { Say(t, "The wheelbarrow is full"); t.quiet = ticks + 240; }
    } else if (const double runs = std::min(mix::Runs(t.load, t.tipped), TIPS / 60); tip && runs > 1e-9) Out(t, runs);
    memcpy(t.stream.from, t.lip, sizeof t.lip); memcpy(t.stream.edge, t.lip, sizeof t.lip);
    t.stream.Step(tip && !(barrow && full) && t.coming > 0);
    if (!barrow) wet::Over(&t.lip[0], &t.lip[2], .6);              // over the board, into the form beside it
    Lands(t);
    if (barrow) t.stream.on[1] += .45;
    if (t.coming <= 0 || (tip && t.load.m3 > 0 && ticks % 10)) return;
    Land(t);
}
double Gravel(double x, double z, double m3) {
    for (Truck& t : all) if (t.sort == TRAILER && std::hypot(t.mouth[0] - x, t.mouth[2] - z) < 1 && t.tipped < .1) {
        if (mix::Off(t.load, lasts)) continue;
        const double in = mix::Gravel(t.load, m3);
        if (in > 0) changes++;
        return in;
    }
    return 0;
}
static std::string State(const Truck& t) {
    const mix::Drum& d = t.load;
    if (mix::Off(d, lasts)) return "The concrete is hard. Knock it out";
    const int bags = (int)std::lround(d.cement / mix::BAG);
    const std::string in = Says("%.0f%% gravel, %d %s", d.gravel / mix::TOWED * 100, bags, bags == 1 ? "bag of cement" : "bags of cement");
    if (d.gravel > 1e-6 && d.cement > 1e-6) return in + ". It is mixing";
    if (d.m3 > 0) return Says("%.2f m3 of concrete, good for ", d.m3) + In(lasts - d.age);
    if (d.gravel > 1e-6) return in + ". It needs cement";
    if (d.cement > 1e-6) return in + ". It needs gravel";
    return "Empty";
}
static const char* Hint(const Truck& t) {
    return t.load.m3 > 0 ? nullptr : "Throw gravel in with a shovel. One bag of cement is enough for a quarter of the drum";
}
void Bag(HandHeld* h) {
    Truck* t = Near(1.8);
    const bool room = t && !mix::Off(t->load, lasts) && t->tipped < .1 && t->load.cement + mix::BAG <= mix::TOWED - t->load.m3 + mix::BAG / 2;
    Card("Cement, 25 kg", !t ? "Carry it to a towed mixer" : room ? State(*t) : t->load.cement > 1e-6 ? "There is enough cement in it" : "There is no room in it", room ? "Put it in the mixer" : nullptr, nullptr, t ? Hint(*t) : nullptr);
    if (!h->work_pressed || !room || !work::Ready() || !mix::Cement(t->load)) return;
    changes++;
    pieces::UseUp();
    work::Changed();
}
bool Empty(bool can_press) {
    Truck* t = Near(1.8);
    if (!t) return false;
    const bool any = t->load.m3 > 0 || t->coming > 0;
    Card("Towed mixer", State(*t), any ? "Hold to tip it out" : nullptr, nullptr, Hint(*t));
    if (any && work_held && (can_press || t->tip > ticks)) t->tip = ticks + 3;
    return true;
}
bool Under(double x, double z) {
    return std::any_of(all.begin(), all.end(), [&](const Truck& t) { return t.sort != PAVER && (t.lip[0] != 0 || t.lip[2] != 0) && std::hypot(t.lip[0] - x, t.lip[2] - z) < 1.6; });
}

// ---- what one sees of it
using Vec = std::array<double, 3>;
static Vec Cross(const Vec& a, const Vec& b) { return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] }; }
static double Long(const Vec& a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }
static void Lump(long long k, const Vec& at, const Vec& way, const Vec& left, double lng, double wide) {      // way and left are 1 long
    const Vec up = Cross(way, left);
    const double high = wide * (.88 + .06 * (double)(k * 7 % 5));
    Pose p{};
    for (int i = 0; i < 3; i++) { p.x[i] = (float)(left[i] * wide); p.y[i] = (float)(up[i] * high); p.z[i] = (float)(way[i] * lng); p.at[i] = at[i]; }
    p.at[3] = p.at[2];
    game::Draw(site, flow_models[k & 1], p);
}
static void Runs(const Truck& t) {
    const Stream& s = t.stream;
    Vec way, across, left;
    for (int i = 0; i < 3; i++) { way[i] = s.edge[i] - s.from[i]; across[i] = s.on[i] - s.edge[i]; }
    const double chute = Long(way);                                // the towed mixer has none
    Vec flat = chute > .1 ? way : across;
    flat[1] = 0;
    if (Long(flat) < 1e-3) flat = { 0, 0, 1 };
    left = Cross({ 0, 1, 0 }, flat);
    const double l = Long(left);
    for (double& v : left) v /= l;
    if (chute > .1) for (double& v : way) v /= chute; else way = { 0, 0, 0 };
    const double wide = chute > .1 ? 1 : .62, vy = way[1] * RUNS, drop = std::max(.05, s.edge[1] - s.on[1] + .06);
    const double falls = (vy + std::sqrt(vy * vy + 2 * 9.81 * drop)) / 9.81;
    for (long long k = std::max(0ll, s.last - Stream::MANY + 1); k <= s.last; k++) {
        if (!s.there[k % Stream::MANY]) continue;
        const double d = s.clock * RUNS - (double)k * PIECE;
        Vec at;
        if (d < chute) {
            for (int i = 0; i < 3; i++) at[i] = s.from[i] + way[i] * d;
            Lump(k, at, way, left, PIECE * 1.25, wide);
            continue;
        }
        const double u = (d - chute) / RUNS;
        if (u > falls) continue;
        Vec v = { across[0] / falls, vy - 9.81 * u, across[2] / falls };
        at = { s.edge[0] + v[0] * u, s.edge[1] + vy * u - 9.81 / 2 * u * u, s.edge[2] + v[2] * u };
        const double fast = std::max(Long(v), .3);
        for (double& c : v) c /= fast;
        Lump(k, at, v, left, PIECE * 1.25 * std::max(1., fast / RUNS), wide / std::sqrt(std::max(1., fast / RUNS)));
    }
}
void Draw() {
    for (const Truck& t : all) if (t.sort != PAVER && Alive(t.m) && t.stream.Seen() && std::hypot(t.at[0] - me[0], t.at[2] - me[2]) < 120) Runs(t);
}

void Tick() {
    if (ticks % 15 == 0) Find();
    for (Truck& t : all) {
        if (!Alive(t.m)) continue;                                  // sold a moment ago
        switch (mix::Age(t.load, 1 / 60., lasts)) {
        case mix::Turn::stiff: Say(t, t.sort == PAVER ? "The asphalt is getting cold" : Says("The concrete in the drum gets stiff. It is hard in ") + In(lasts - t.load.age)); break;
        case mix::Turn::off: Say(t, t.sort == PAVER ? "The asphalt in the hopper is cold" : "The concrete in the drum is hard"); break;
        default: break;
        }
        if (t.sort == MIXER) Mixer(t); else if (t.sort == PAVER) Lays(t); else Trailer(t);
    }
}
}
