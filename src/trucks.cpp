#include "trucks.h"
#include "asphalt.h"
#include "company.h"
#include "parts.h"
#include "pieces.h"
#include "mix/pump.h"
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
constexpr double TOO_FAST = 2.5, TOO_FAST_TO_LAY = 4, TOO_FAST_TO_GRIND = 4;              // m/s
constexpr double HEARD = 60;                                       // m: from where one is told what a truck says
constexpr unsigned BATCH = 15, CLAIM = 1200;                       // ticks: concrete lands in batches, and how long what a save had waits for its truck
enum Sort { MIXER, TRAILER, PAVER, GRINDER, PUMP, SORTS };
static const struct { const char* item; double holds; } KNOWN[SORTS] = { { "conc_mixer_truck", mix::TRUCK }, { "conc_mixer_trailer", mix::TOWED }, { "conc_paver", mix::HOPPER }, { "conc_grinder", 2 }, { "conc_pump_truck", mix::PUMP_HOLDS } };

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
    mix::Mill mill;
    double busy = 0;                                               // s the grinder's drum has been down
    machine::Switch out, in;                                       // pour or lay, and fill
    bool matched = false, pour = false, fill = false, worked = false;
    bool pressed = false, heap = false;                            // the lever was pulled a moment ago. heap: on a form that was full already
    double coming = 0, old = 0, was = 0;                           // m3 on its way down, how old it is by the ground's clock and by the drum's
    double owed = 0, swing = 0, lip[3] = {}, mouth[3] = {}, tipped = 0, noted = -1, noted_age = 0;
    Stream stream;
    mix::Pump boom;
    mix::PumpRead joints;
    bool lever = false, fed = false;                              // the pump: how its switch in the cab stood, and whether a mixer truck is at its hopper
    double top[3] = {}, sway[2] = {}, sways[2] = {}, was_top[3] = {}, hangs = 0;      // where its hose hangs from, how far the end swings aside and how fast, and how far down it hangs
    bool sat = false;                                              // the player sits in it
    unsigned quiet = 0, tip = 0, seen = 0;                         // ticks: nothing more is said before, it is tipped until, and when we first saw it
};
static std::vector<Truck> all;
static std::vector<mix::Rig> saved;
static unsigned changes = 0;

unsigned Changes() { return changes; }
bool Any() { return std::any_of(all.begin(), all.end(), [](const Truck& t) { return t.load.m3 + t.load.gravel + t.load.cement > 0; }); }
static int flow_models[2] = { -1, -1 }, lump_models[2] = { -1, -1 }, heap_model = -1, hose_model = -1;
void Open(const std::vector<mix::Rig>& s) {
    all.clear(); saved = s; changes = 0;
    for (int i = 0; i < 2; i++) { flow_models[i] = Model(Says("flow_%d.mesh", i).c_str()); lump_models[i] = Model(Says("crumbs_%d.mesh", i).c_str()); }
    heap_model = Model("mix_heap.mesh"); hose_model = Model("hose.mesh");
}
std::vector<mix::Rig> Keep() {
    std::vector<mix::Rig> v;
    for (const Truck& t : all) {
        mix::Rig r;
        r.item = KNOWN[t.sort].item;
        memcpy(r.at, t.at, sizeof r.at);
        r.load = t.load;
        r.load.m3 = std::min(r.load.m3 + t.coming, KNOWN[t.sort].holds);      // what is on its way down is still in it
        if (t.sort == PAVER) { r.wide = t.mat.wide; r.deep = t.mat.deep; }
        if (t.sort == GRINDER) r.deep = t.mill.deep;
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
        if (saved[best].wide > 0) t.mat.wide = std::clamp(saved[best].wide, mix::WIDTH_LEAST, mix::WIDTH_MOST);
        if (saved[best].deep > 0) {
            t.mat.deep = std::clamp(saved[best].deep, mix::DEPTH_LEAST, mix::DEPTH_MOST);
            t.mill.deep = std::clamp(saved[best].deep, mix::GRIND_LEAST, mix::GRIND_MOST);
        }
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
        if (t.sort == GRINDER) continue;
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
static const char* Where(const Truck& t) { return t.sort == PAVER || t.sort == PUMP ? "in the hopper" : "in the drum"; }
static const char* What(const Truck& t) { return t.sort == PAVER ? "asphalt" : "concrete"; }
static bool Alive(uintptr_t m) {
    for (size_t i = 0, n = machine::Count(site); i < n; i++) if (machine::Get(site, i) == m) return true;
    return false;
}
static double Speed(const Truck& t) { return std::fabs(machine::Speed(t.m)); }
bool PlantAt(const double here[3]) {
    for (int n = 0;; n++) {
        const uintptr_t p = machine::Find(site, "conc_batch_plant", n);
        double at[3];
        if (!p) return false;
        if (game::Where(p, at) && std::hypot(at[0] - here[0], at[2] - here[2]) < PLANT) return true;
    }
}
static bool PlantNear(const Truck& t) { return PlantAt(t.at); }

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
    if (stopped && t.worked && t.sort != GRINDER) Say(t, Says("%.1f m3 ", t.load.m3 + t.coming) + Where(t));
    if (!pour && !fill) t.worked = false;
}
static void Pay(Truck& t) { if (t.owed > 0) company::Charge(t.sort == PAVER ? company::ASPHALT : company::CONCRETE, t.sort == PAVER ? asphalt::Charged(t.owed) : t.owed); t.owed = 0; }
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
    if (t.load.m3 <= 0 && t.coming <= 0) {
        Stop(t, t.sort == PAVER ? "There is no asphalt in the hopper. Tip some in from a truck, or fill up at a batch plant" : Says("There is no %s %s. Fill up at a batch plant", What(t), Where(t)));
        return false;
    }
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
static bool OnDeck(const Truck& t, parts::Mouth* mouth) { return (t.sort == MIXER || t.sort == PUMP) && parts::DeckMouth(t.lip, mouth); }      // of a bridge, under the hose or the chute
// What is on its way down lands. What finds no place goes back
static const char* Land(Truck& t) {
    if (parts::Mouth deck; OnDeck(t, &deck)) {
        const char* full;
        const double left = t.coming - parts::PourDeck(t.lip, t.coming, t.old, &full);
        if (left > 1e-9) { if (t.load.m3 <= 0) t.load.age = t.was; t.load.m3 += left; }
        t.coming = 0;
        changes++;
        return full;
    }
    if (parts::Mouth mouth; t.sort == PUMP && parts::MouthAt(t.stream.edge, &mouth)) {
        const char* full;
        t.load.m3 += t.coming - parts::Pour(t.stream.edge, t.coming, t.old, &full);
        t.coming = 0;
        changes++;
        return full;
    }
    const mix::Form* f = ground.FormAt(ground.CellAt(t.lip[0], t.lip[2]));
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
    const mix::At a = ground.CellAt(t.lip[0], t.lip[2]);
    const mix::Wet* w = ground.WetAt(a);
    const double y = w ? w->ground + w->m : mix::High(land, a);
    if (parts::Mouth deck; OnDeck(t, &deck)) { memcpy(t.stream.on, deck.middle, sizeof t.stream.on); return; }
    if (parts::Mouth mouth; t.sort == PUMP && parts::MouthAt(t.stream.edge, &mouth)) { memcpy(t.stream.on, mouth.middle, sizeof t.stream.on); t.stream.on[1] = mouth.level; return; }
    t.stream.on[0] = t.lip[0]; t.stream.on[1] = std::isfinite(y) ? y : t.stream.edge[1] - 1; t.stream.on[2] = t.lip[2];
}
static std::string InForm(const Truck& t) {                        // each cell of it is asked, so not every tick: only the driver's own truck gets here
    static struct { mix::At at; unsigned changes = 0, when = 0; std::string text; } said;
    const mix::At at = ground.CellAt(t.lip[0], t.lip[2]);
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
    const std::string drum = Says("%.1f m3 in the drum", t.load.m3 + t.coming), deck = parts::InForm(t.lip), form = deck.empty() ? InForm(t) : deck;
    if (t.fill) Card("Filling up", drum, nullptr);
    else if (t.pour) Card("Pouring", form.empty() ? "There is no form under the chute. " + drum : form + ", " + drum, nullptr);
    else if (any && !off && !form.empty() && Speed(t) < .3) Card(deck.empty() ? "The chute is over a form" : "The chute is over the deck", form, nullptr);
}
static void Falls(Truck& t, bool flows, double takes) {            // what came out lands. takes: s until the first of it is down
    if (t.coming <= 0 || (flows && (ticks % BATCH || t.stream.clock - t.stream.began < takes))) return;
    if (t.pressed) {                                               // full already, and they pour all the same: they want more on it
        const mix::Form* f = ground.FormAt(ground.CellAt(t.lip[0], t.lip[2]));
        t.heap = f && ground.Room(*f) < 1e-3;
        t.pressed = false;
    }
    const char* full = Land(t);
    if (full && t.pour) Stop(t, full);
}
// ---- a mixer truck at the hopper of a pump
static bool HopperUp(const Truck& t, double out[3]) {
    machine::Part body;
    if (t.sort != PUMP || !Alive(t.m) || !machine::Body(t.m, "chassis", &body)) return false;
    machine::Place(body, pieces::figures.pump_hopper, out);
    return true;
}
static Truck* PumpUnder(const double lip[3]) {
    double at[3];
    for (Truck& t : all) if (HopperUp(t, at) && std::hypot(at[0] - lip[0], at[2] - lip[2]) < .85 && lip[1] > at[1] - .1 && lip[1] < at[1] + 1.2) return &t;
    return nullptr;
}
// While its chute hangs over the hopper it keeps that full: with its own lever, and by itself while the pump runs. Nobody can sit in both
static bool Feeds(Truck& t) {
    Truck* p = PumpUnder(t.lip);
    if (!p) return false;
    p->fed = true;
    double at[3];
    HopperUp(*p, at);
    const bool wants = (t.pour || p->pour) && !t.fill && Speed(t) < .5;
    const bool hard = mix::Off(t.load, lasts), old = mix::Off(p->load, lasts);
    if (wants && hard && ticks >= t.quiet) { Say(t, "The concrete is hard in the drum. A batch plant clears it out"); t.quiet = ticks + 600; }
    double got = 0;
    if (wants && !hard && !old && t.load.m3 > 0) {
        const double age = t.load.age, much = std::min({ POURS * 1.4 / 60, mix::PUMP_HOLDS - p->load.m3, t.load.m3 });
        if (much > 1e-9 && (got = mix::Out(t.load, much)) > 0) {
            p->load.age = (p->load.age * p->load.m3 + age * got) / (p->load.m3 + got);
            p->load.m3 += got;
            t.worked = true;
            changes++;
            if (t.load.m3 <= 1e-6) Say(t, "The mixer truck is empty");
        }
    }
    memcpy(t.stream.on, at, sizeof at); t.stream.on[1] -= .2;
    t.stream.Step(got > 0);
    if (t.load.m3 > 0) machine::Ram(t.m, "drum_ram", wants && !hard ? -1.f : 1.f, wants && !hard ? 1.f : .4f);
    const std::string drum = Says("%.1f m3 in the drum", t.load.m3 + t.coming), hopper = Says("%.2f of %.2f m3 in the pump's hopper", p->load.m3, mix::PUMP_HOLDS);
    if (machine::Driven(site) == t.m && !t.fill) Card(wants ? "Feeding the pump" : "The chute is over the pump's hopper", hopper + ", " + drum, nullptr, nullptr, p->pour ? nullptr : "While the pump runs it feeds by itself");
    return true;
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
    if (t.coming <= 0 && Feeds(t)) return;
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
    Falls(t, flows, DOWN);
}
// ---- the paver
static bool Turns(Truck& t, const char* more, const char* less, double* v, double step, double least, double most) {      // two buttons that set a number
    const int by = (int)machine::Pressed(t.m, more) - (int)machine::Pressed(t.m, less);
    if (!by) return false;
    *v = std::clamp(std::round((*v + by * step) / step) * step, least, most);
    changes++;
    return true;
}
static void Lays(Truck& t) {
    Levers(t, "lay");
    Fill(t);
    Turns(t, "wider", "narrower", &t.mat.wide, mix::WIDTH_STEP, mix::WIDTH_LEAST, mix::WIDTH_MOST);
    Turns(t, "deeper", "thinner", &t.mat.deep, mix::DEPTH_STEP, mix::DEPTH_LEAST, mix::DEPTH_MOST);
    for (const char* side : { "wing_l", "wing_r" }) {              // the screed's two ends slide out
        double out = 0;
        const double by = (t.mat.wide - mix::WIDTH_LEAST) / 2;
        if (machine::Joint(t.m, side, &out)) machine::Ram(t.m, Says("%s_ram", side).c_str(), (float)std::clamp((by - out) * 12, -1., 1.));
    }
    if (machine::Driven(site) == t.m) {
        const std::string how = Says("%.2f m wide, %.0f cm deep when rolled. ", t.mat.wide, t.mat.deep * 100);
        const bool cold = mix::Off(t.load, lasts);
        Card(t.fill ? "Filling the hopper" : t.pour ? "Laying asphalt" : "Paver", how + (t.load.m3 <= 0 ? "The hopper is empty" : cold ? "What is in the hopper is cold" : Says("%.1f m3 in the hopper, %.0f C", t.load.m3, mix::Heat(t.load, lasts))), nullptr);
    }
    if (!t.pour) { t.mat.rolling = false; return; }
    if (!HasSome(t)) return;
    if (land.asphalt < 0 || land.loose < 0) { Stop(t, "This map has no asphalt or no gravel in its ground"); return; }
    machine::Part body;
    if (!machine::Body(t.m, "chassis", &body)) return;
    const double foot_[3] = { 0, 0, pieces::figures.screed };
    double at[3];
    machine::Place(body, foot_, at);
    const double yaw = std::atan2(body.forward[0], body.forward[2]);
    double deck;                                                   // the ground under a bridge is the river's, not the road's
    const char* why = parts::RoadUnder(at[0], at[2], at[1] + .6, &deck) && deck > at[1] - 1 ? "The bridge has its own road surface. The asphalt ends where its slab begins" : Speed(t) > TOO_FAST_TO_LAY ? "Too fast to lay asphalt. Slow down" : ground.Under({ at[0], at[2], yaw, t.mat.wide / 2, .4 }) ? "There is wet concrete under the paver" : nullptr;
    if (why) {
        t.mat.rolling = false;
        if (ticks >= t.quiet) { Say(t, why); t.quiet = ticks + 240; }
        return;
    }
    const double used = mix::Pave(land, asphalt::hot, t.mat, at[0], at[2], yaw, t.load.m3, t.load.age);
    if (used > 0) { mix::Out(t.load, used); t.worked = true; changes++; }
}
static bool HopperOf(const Truck& t, double out[3]) {
    machine::Part body;
    if (t.sort != PAVER || !Alive(t.m) || !machine::Body(t.m, "chassis", &body)) return false;
    machine::Place(body, pieces::figures.hopper, out);
    return true;
}
int HopperNear(const mix::Rect& r, double reach) {
    int best = -1;
    double at[3];
    for (size_t i = 0; i < all.size(); i++) if (HopperOf(all[i], at)) if (const double d = mix::Away(r, at[0], at[2]); d < reach) { reach = d; best = (int)i; }
    return best;
}
double HopperRoom(int i) { const Truck& t = all[(size_t)i]; return mix::Off(t.load, lasts) ? 0 : std::max(0., mix::HOPPER - t.load.m3); }
double HopperHas(int i) { return all[(size_t)i].load.m3; }
void Feed(int i, double m3, double age) {
    mix::Drum& d = all[(size_t)i].load;
    const double was = d.m3 * d.age;
    d.m3 = std::min(d.m3 + m3, mix::HOPPER);
    d.age = (was + m3 * age) / d.m3;
    changes++;
}

// ---- the grinder: takes the top off a road and throws it into the truck ahead
static void Grinds(Truck& t) {
    Levers(t, "cut");
    Turns(t, "deeper", "thinner", &t.mill.deep, mix::GRIND_STEP, mix::GRIND_LEAST, mix::GRIND_MOST);
    double swing = 0;
    if (machine::Occupied(t.m)) machine::Lever(t.m, "belt", &swing);
    t.swing += std::clamp(swing - t.swing, -1 / 24., 1 / 24.);
    machine::Ram(t.m, "belt_ram", (float)t.swing);
    machine::Ram(t.m, "mill_ram", t.pour ? 1.f : -1.f);
    if (t.pour) machine::Ram(t.m, "drum_ram", 1, 1);
    machine::Part body, belt;
    if (!machine::Body(t.m, "chassis", &body)) return;
    if (machine::Body(t.m, "belt", &belt)) {
        machine::Place(belt, pieces::figures.belt_post, t.stream.from);
        machine::Place(belt, pieces::figures.belt, t.stream.edge);
        memcpy(t.lip, t.stream.edge, sizeof t.lip);
        t.stream.on[0] = t.lip[0] + belt.forward[0] * .3; t.stream.on[1] = t.lip[1] - 1; t.stream.on[2] = t.lip[2] + belt.forward[2] * .3;
    }
    const bool truck = asphalt::Under(t.stream.on);
    if (machine::Driven(site) == t.m) Card(t.pour ? "Grinding" : "Grinder", Says("%.0f cm deep. ", t.mill.deep * 100) + (truck ? "There is a truck under the belt" : "No truck under the belt: it falls on the ground"), nullptr);
    t.busy = t.pour ? t.busy + 1 / 60. : 0;
    const bool fast = Speed(t) > TOO_FAST_TO_GRIND;
    if (t.pour && fast && ticks >= t.quiet) { Say(t, "Too fast to grind. Slow down"); t.quiet = ticks + 240; }
    double off = 0;
    if (!t.pour || fast || t.busy < 1.2) t.mill.rolling = false;   // the drum takes a moment to come down
    else {
        const double foot_[3] = { 0, 0, pieces::figures.drum };
        double at[3];
        machine::Place(body, foot_, at);
        double deck;
        if (!parts::RoadUnder(at[0], at[2], at[1] + .6, &deck) || deck < at[1] - 1) off = mix::Grind(land, asphalt::hot, t.mill, at[0], at[2], std::atan2(body.forward[0], body.forward[2])) * mix::LUMPS;
        t.load.m3 += off;
        if (off > 0) { t.worked = true; changes++; }
    }
    t.stream.Step(t.load.m3 > 0);
    if (ticks % BATCH || t.load.m3 <= 0) return;
    t.load.m3 -= std::min(t.load.m3, asphalt::Load(t.stream.on, t.load.m3));
    if (t.load.m3 < 1e-4) { t.load = {}; return; }
    if (truck) {                                                   // the rest waits on the belt for the next one
        if (t.pour) Stop(t, "The truck is full. Bring another one, and go on with E");
        if (t.load.m3 < KNOWN[GRINDER].holds) return;
    }
    if (mix::Heap(land, t.stream.on[0], t.stream.on[2], t.load.m3) > 0) t.load = {};
}

// ---- the pump truck. Its levers are in the cab, and the same on the remote control
static struct { unsigned at = 0; uintptr_t m = 0; mix::PumpWish wish; bool press = false; } remote;
static bool KeyDown(const char* name) { return !company::WindowOpen() && !(planner && planner->IsOpen()) && ml->KeyHeld(MOD, name) != 0; }
static mix::PumpWish Levers(const Truck& t) {
    mix::PumpWish w;
    if (!machine::Occupied(t.m)) return remote.m == t.m && ticks - remote.at < 3 ? remote.wish : w;
    const auto lever = [&](const char* name) { double v; return machine::Lever(t.m, name, &v) ? v : 0; };
    w.legs = lever("legs"); w.slew = lever("slew"); w.arm[0] = lever("arm_a"); w.arm[1] = lever("arm_b"); w.arm[2] = lever("arm_c");
    w.fold = machine::Pressed(t.m, "fold");
    return w;
}
static const char* const LEGS[4] = { "leg_fl", "leg_fr", "leg_rl", "leg_rr" };
static void Moves(Truck& t, const machine::Part& body) {
    const pieces::Figures& f = pieces::figures;
    const auto joint = [&](const char* name) { double v; return machine::Joint(t.m, name, &v) ? v : 0; };
    mix::PumpRead& r = t.joints;
    r.slew = joint("slew"); r.arm[0] = joint("arm_a"); r.arm[1] = joint("arm_b"); r.arm[2] = joint("arm_c"); r.speed = machine::Speed(t.m);
    for (int i = 0; i < 4; i++) {
        r.leg[i] = joint(LEGS[i]);
        const double side = f.pump_foot[0] + f.pump_lean[0] * r.leg[i], pad[3] = { i & 1 ? -side : side, f.pump_foot[1] - f.pump_lean[1] * r.leg[i], f.pump_foot_z[i >> 1] };
        double w[3];
        machine::Place(body, pad, w);
        double g = game::Ground(site, w[0], w[2]);
        if (double deck; parts::RoadUnder(w[0], w[2], w[1] + .5, &deck) && !(g > deck)) g = deck;      // it stands on a bridge
        r.gap[i] = std::isfinite(g) ? w[1] - g : 9;
    }
    const auto floor = [&](double x, double z) {
        const double p[3] = { x, 0, z };
        double w[3];
        machine::Place(body, p, w);
        double g = game::Ground(site, w[0], w[2]);
        if (double deck; parts::RoadUnder(w[0], w[2], w[1] + 2, &deck) && !(g > deck)) g = deck;
        return std::isfinite(g) ? g - w[1] : -50;
    };
    const mix::PumpAsk a = t.boom.Step(f.boom, r, Levers(t), floor, 1 / 60.);
    if (a.says) Say(t, a.says);
    static const char* const RAMS[4] = { "leg_fl_ram", "leg_fr_ram", "leg_rl_ram", "leg_rr_ram" };
    for (int i = 0; i < 4; i++) machine::Ram(t.m, RAMS[i], (float)a.legs[i]);
    machine::Ram(t.m, "slew_ram", (float)a.slew);
    machine::Ram(t.m, "arm_a_ram", (float)a.arm[0]); machine::Ram(t.m, "arm_b_ram", (float)a.arm[1]); machine::Ram(t.m, "arm_c_ram", (float)a.arm[2]);
}
static void Hangs(Truck& t) {                                      // where the end of the hose is: it swings a little when the boom moves, and somebody guides it into a form it hangs over
    machine::Part arm;
    if (!machine::Body(t.m, "arm_c", &arm)) return;
    machine::Place(arm, pieces::figures.pump_tip, t.top);
    if (std::hypot(t.was_top[0] - t.top[0], t.was_top[1] - t.top[1], t.was_top[2] - t.top[2]) > 2) { memcpy(t.was_top, t.top, sizeof t.top); t.sway[0] = t.sway[1] = t.sways[0] = t.sways[1] = 0; }
    for (int k = 0; k < 2; k++) {
        t.sway[k] -= t.top[k * 2] - t.was_top[k * 2];              // the end stays behind, and comes after
        t.sways[k] += (-9.81 / mix::HOSE * t.sway[k] - 1.6 * t.sways[k]) / 60;
        t.sway[k] = std::clamp(t.sway[k] + t.sways[k] / 60, -.9, .9);
    }
    memcpy(t.was_top, t.top, sizeof t.top);
    double x = t.top[0] + t.sway[0], z = t.top[2] + t.sway[1], down = mix::HOSE;
    const bool folded = mix::Pump::Folded(t.joints);
    if (folded) { x = t.top[0]; z = t.top[2]; down = .9; }         // tied up for the road
    double g = game::Ground(site, x, z);
    if (const mix::Wet* w = ground.WetAt(ground.CellAt(x, z))) g = w->ground + w->m;
    if (double deck; parts::RoadUnder(x, z, t.top[1], &deck) && !(g > deck)) g = deck;
    if (std::isfinite(g)) down = std::clamp(t.top[1] - g - .12, .3, down);
    parts::Mouth mouth;
    for (const double by : { 0., .4, .8, 1.2, 1.6, 2., 2.4 }) {    // is the edge of a column form anywhere along it
        const double end[3] = { x, t.top[1] - down + by, z };
        if (folded || by > down || !parts::MouthAt(end, &mouth)) continue;
        x = mouth.middle[0]; z = mouth.middle[2];
        down = std::min(down, t.top[1] - std::max(mouth.level + .1, mouth.middle[1] - .4));
        break;
    }
    t.hangs += std::clamp(down - t.hangs, -.05, .05);
    if (t.hangs <= .05) t.hangs = down;
    t.stream.edge[0] = x; t.stream.edge[1] = t.top[1] - t.hangs; t.stream.edge[2] = z;
    memcpy(t.stream.from, t.stream.edge, sizeof t.stream.edge);
    memcpy(t.lip, t.stream.edge, sizeof t.lip);
}
static std::string OnTheEnd(const Truck& t) { const std::string in = parts::InForm(t.stream.edge); return in.empty() ? InForm(t) : in; }
static std::string Hopper(const Truck& t) { return t.load.m3 <= 0 ? (t.fed ? "The hopper is empty" : "The hopper is empty. Back a mixer truck up to it") : mix::Off(t.load, lasts) ? "The concrete in the hopper is hard. Wash it out" : Says("%.2f m3 in the hopper", t.load.m3); }
static std::string How(const Truck& t) {
    if (!mix::Pump::Stands(t.joints)) return mix::Pump::LegsUp(t.joints) ? "The legs are up. " : "It does not stand on its legs yet. ";
    return t.boom.Folding() ? "It folds up. " : "";
}
static void Pumps(Truck& t) {
    machine::Part body;
    if (!machine::Body(t.m, "chassis", &body)) return;
    Moves(t, body);
    Hangs(t);
    const bool lever = t.out.Read(t.m, "pump");
    if (lever != t.lever) { if (lever && !t.pour) t.pressed = true; if (lever || t.pour) t.pour = lever; }
    if (remote.m == t.m && remote.press) { remote.press = false; t.pour = !t.pour; if (t.pour) t.pressed = true; else t.out.Off(); }
    if (!t.pour) t.worked = false;
    if (machine::Pressed(t.m, "wash") && t.load.m3 > 0) { t.load = {}; changes++; Say(t, "The hopper is washed out"); }
    bool flows = false;
    const bool full_ = mix::Off(t.load, lasts);
    if (t.pour) {
        if (!mix::Pump::Stands(t.joints)) Stop(t, "Put the legs down and unfold the boom first");
        else if (mix::Pump::Folded(t.joints)) Stop(t, "Unfold the boom first");
        else if (full_) Stop(t, "The concrete in the hopper is hard. Wash it out with R in the cab");
        else if (land.concrete < 0) Stop(t, "This map has no concrete in its ground");
        else if (t.load.m3 > 1e-6) flows = true;
        else if (!t.fed && t.coming <= 0) Stop(t, "The hopper is empty. Back a mixer truck up to it, its chute over the hopper");
    }
    Lands(t);
    t.stream.Step(flows);
    if (flows) { Out(t, mix::PUMPS / 60 * (t.load.age > lasts * mix::STIFFENS ? .5 : 1)); t.worked = true; }
    t.lever = t.out.on;
    Falls(t, flows, .5);
    t.lever = t.out.on;
    if (machine::Driven(site) == t.m) {
        const std::string form = OnTheEnd(t);
        Card(t.pour ? "Pumping" : "Concrete pump", How(t) + (form.empty() ? "" : form + ". ") + Hopper(t), nullptr);
    }
    t.fed = false;                                                 // the mixer trucks say so again each tick
}
static double Beside(const Truck& t) {                             // m from the place the remote control hangs
    machine::Part body;
    double at[3];
    if (t.sort != PUMP || !Alive(t.m) || !machine::Body(t.m, "chassis", &body)) return 99;
    machine::Place(body, pieces::figures.pump_remote, at);
    return std::hypot(at[0] - me[0], at[2] - me[2]);
}
constexpr double REACHES = 45;                                     // m
static std::string Keys() {
    const auto key = [](const char* n) { char s[24] = ""; ml->KeyName(MOD, n, s, sizeof s); return std::string(s); };
    const auto two = [&](const char* a, const char* b, const char* what) { return key(a) + " " + key(b) + what; };
    return two("pump legs down", "pump legs up", " legs, ") + two("pump boom left", "pump boom right", " turn, ") + two("pump first arm up", "pump first arm down", " first arm, ") + two("pump second arm out", "pump second arm in", " second, ") + two("pump third arm out", "pump third arm in", " third, ") + key("pump fold") + " folds";
}
void Remote(HandHeld* h) {
    Truck* t = nullptr;
    double best = REACHES;
    for (Truck& o : all) if (o.sort == PUMP && Alive(o.m)) if (const double d = std::hypot(o.at[0] - me[0], o.at[2] - me[2]); d < best) { best = d; t = &o; }
    if (!t) { Card("Pump remote", "There is no pump truck within 45 m", nullptr); return; }
    const bool home = Beside(*t) < 1.6;
    if (home && h->work_pressed && work::Ready()) { pieces::UseUp(); work::Changed(); return; }
    mix::PumpWish& w = remote.wish;
    const auto axis = [](const char* more, const char* less) { return (double)(KeyDown(more) - KeyDown(less)); };
    static bool fold_was = false;
    const bool fold = KeyDown("pump fold");
    w = {};
    w.legs = axis("pump legs down", "pump legs up"); w.slew = axis("pump boom left", "pump boom right");
    w.arm[0] = axis("pump first arm up", "pump first arm down"); w.arm[1] = axis("pump second arm out", "pump second arm in"); w.arm[2] = axis("pump third arm out", "pump third arm in");
    w.fold = fold && !fold_was;
    fold_was = fold;
    if (ticks - remote.at > 2) remote.press = false;
    remote.m = t->m; remote.at = ticks;
    if (h->work_pressed && !home && work::Ready()) remote.press = true;
    const std::string form = OnTheEnd(*t);
    Card(t->pour ? "Pumping" : "Pump remote", How(*t) + (form.empty() ? "" : form + ". ") + Hopper(*t), home ? "Hang it back on the truck" : t->pour ? "Stop the pump" : "Start the pump", nullptr, Keys().c_str());
}
bool TakeRemote(bool can_press) {
    for (const Truck& t : all) if (Beside(t) < 1.6) {
        Card("Concrete pump", "Its remote control hangs here", "Take the remote");
        if (work_pressed && can_press && pieces::TakeUp(pieces::REMOTE)) work::Changed();
        return true;
    }
    return false;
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
    return std::any_of(all.begin(), all.end(), [&](const Truck& t) { return (t.sort == MIXER || t.sort == TRAILER || t.sort == PUMP) && (t.lip[0] != 0 || t.lip[2] != 0) && std::hypot(t.lip[0] - x, t.lip[2] - z) < 1.6; });
}

// ---- what one sees of it
using Vec = std::array<double, 3>;
static Vec Cross(const Vec& a, const Vec& b) { return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] }; }
static double Long(const Vec& a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }
static void Lump(long long k, const Vec& at, const Vec& way, const Vec& left, double lng, double wide, const int* models) {      // way and left are 1 long
    const Vec up = Cross(way, left);
    const double high = wide * (.88 + .06 * (double)(k * 7 % 5));
    Pose p{};
    for (int i = 0; i < 3; i++) { p.x[i] = (float)(left[i] * wide); p.y[i] = (float)(up[i] * high); p.z[i] = (float)(way[i] * lng); p.at[i] = at[i]; }
    p.at[3] = p.at[2];
    game::Draw(site, models[k & 1], p);
}
static void Runs(const Truck& t) {
    const Stream& s = t.stream;
    const int* models = t.sort == GRINDER ? lump_models : flow_models;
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
            Lump(k, at, way, left, PIECE * 1.25, wide, models);
            continue;
        }
        const double u = (d - chute) / RUNS;
        if (u > falls) continue;
        Vec v = { across[0] / falls, vy - 9.81 * u, across[2] / falls };
        at = { s.edge[0] + v[0] * u, s.edge[1] + vy * u - 9.81 / 2 * u * u, s.edge[2] + v[2] * u };
        const double fast = std::max(Long(v), .3);
        for (double& c : v) c /= fast;
        Lump(k, at, v, left, PIECE * 1.25 * std::max(1., fast / RUNS), wide / std::sqrt(std::max(1., fast / RUNS)), models);
    }
}
static void Hose(const Truck& t) {                                 // as long as it always is: where there is less room it bends out
    constexpr int MANY = 10;
    const double* const a = t.top; const double* const b = t.stream.edge;
    const double straight = std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]), spare = std::clamp(mix::HOSE - straight, 0., mix::HOSE);
    double dx = b[0] - a[0], dz = b[2] - a[2], l = std::hypot(dx, dz);
    if (l < .05) { machine::Part arm; if (!machine::Body(t.m, "arm_c", &arm)) return; dx = -arm.forward[0]; dz = -arm.forward[2]; l = std::max(.01, std::hypot(dx, dz)); }
    const double bow = straight < .05 ? 0 : std::sqrt(spare * straight) * .62;      // a half wave so high makes up for about that much
    double was[3] = { a[0], a[1], a[2] };
    for (int i = 1; i <= MANY; i++) {
        const double u = (double)i / MANY, out = bow * std::sin(u * mix::PI) / l;
        const double p[3] = { a[0] + (b[0] - a[0]) * u + dx * out, a[1] + (b[1] - a[1]) * u, a[2] + (b[2] - a[2]) * u + dz * out };
        DrawBar(hose_model, was, p, .15, .15);
        memcpy(was, p, sizeof was);
    }
}
static void Heap(const Truck& t) {                                 // what lies in the hopper
    machine::Part body;
    if (t.load.m3 < .05 || !machine::Body(t.m, "chassis", &body)) return;
    const double full = std::min(1., t.load.m3 / mix::HOPPER), wide = .55 + .45 * full;
    Pose p{};
    double at[3];
    machine::Place(body, pieces::figures.hopper, at);
    for (int i = 0; i < 3; i++) {
        p.x[i] = (float)(body.left[i] * 2 * pieces::figures.heap[0] * wide); p.y[i] = (float)(body.up[i] * pieces::figures.heap[1] * std::max(full, .08)); p.z[i] = (float)(body.forward[i] * 2 * pieces::figures.heap[2] * wide);
        p.at[i] = at[i];
    }
    p.at[3] = p.at[2];
    game::Draw(site, heap_model, p);
}
void Draw() {
    for (const Truck& t : all) if (t.sort == PUMP && t.hangs > 0 && Alive(t.m) && std::hypot(t.at[0] - me[0], t.at[2] - me[2]) < 200) Hose(t);
    for (const Truck& t : all) if (t.sort == PAVER && Alive(t.m) && std::hypot(t.at[0] - me[0], t.at[2] - me[2]) < 120) Heap(t);
    for (const Truck& t : all) if (t.sort != PAVER && Alive(t.m) && t.stream.Seen() && std::hypot(t.at[0] - me[0], t.at[2] - me[2]) < 120) Runs(t);
}

void Tick() {
    if (ticks % 15 == 0) Find();
    for (Truck& t : all) {
        if (!Alive(t.m)) continue;                                  // sold a moment ago
        if (t.sort == GRINDER) { Grinds(t); continue; }
        switch (mix::Age(t.load, 1 / 60., lasts)) {
        case mix::Turn::stiff: Say(t, t.sort == PAVER ? "The asphalt is getting cold" : Says(t.sort == PUMP ? "The concrete in the pump gets stiff. It is hard in " : "The concrete in the drum gets stiff. It is hard in ") + In(lasts - t.load.age)); break;
        case mix::Turn::off: Say(t, t.sort == PAVER ? "The asphalt in the hopper is cold" : t.sort == PUMP ? "The concrete in the pump's hopper is hard. Wash it out" : "The concrete in the drum is hard"); break;
        default: break;
        }
        if (t.sort == MIXER) Mixer(t); else if (t.sort == PAVER) Lays(t); else if (t.sort == TRAILER) Trailer(t);
    }
    for (Truck& t : all) if (t.sort == PUMP && Alive(t.m)) Pumps(t);      // after the mixer trucks that feed them
}
}
