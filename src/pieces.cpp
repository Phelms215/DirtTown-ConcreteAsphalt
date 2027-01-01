#include "pieces.h"
#include "clock.h"
#include "forms.h"
#include "jersey.h"
#include "lines.h"
#include "mix/data.h"
#include "mix/file.h"
#include "parts.h"
#include "work.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

using namespace host;
namespace pieces {
static_assert(sizeof(HandPose) == sizeof(Pose));
Figures figures;
struct Pile { std::string item; int kind = 0, count = 0; };
static std::vector<Pile> piles;
struct Waiting { int kind; double at[3]; float yaw; int tries; };
static std::vector<Waiting> waiting;

// The game makes a loose piece only if it is 10 cm thick and has 13 litres. The first size of each kind is just that, the other two are
// there for when the game wants more. The model is drawn where its size is
constexpr int SIZES_EACH = 3;
static HandHalf Half(int kind, int nth) {
    if (kind < mix::SIZE_COUNT) {
        const mix::Size s = mix::SIZES[kind];
        const float l = (float)s.lng / 200;
        if (s.high == 15 && s.lng == 50) return nth == 0 ? HandHalf{ .0803f, .0703f, .3003f } : nth == 1 ? HandHalf{ .0917f, .0817f, .3017f } : HandHalf{ .0957f, .0927f, .3037f };
        const float wide = (float)s.high / 200, thick[3] = { .0517f, .0757f, .0917f }, more[3] = { .0027f, .0067f, .0097f };
        return { wide + more[nth], thick[nth], l - .0013f + more[nth] };
    }
    static const HandHalf OTHERS[][SIZES_EACH] = {
        { { .0513f, .0513f, .9513f }, { .0607f, .0607f, .9817f }, { .0713f, .0713f, 1.0017f } },
        { { .0613f, .0613f, .5013f }, { .0713f, .0713f, .5037f }, { .0817f, .0817f, .5113f } },
        { { .1757f, .0617f, .2513f }, { .1777f, .0817f, .2533f }, { .1797f, .0957f, .2717f } },
        { { .1063f, .0531f, .7167f }, { .1157f, .0627f, .7253f }, { .1213f, .0757f, .8017f } },
        { { .0507f, .0507f, .9013f }, { .0557f, .0557f, .9213f }, { .0657f, .0657f, .9907f } },
        { { .1873f, .0887f, .1067f }, { .1893f, .0967f, .1097f }, { .1937f, .1033f, .1153f } },
        { { .2063f, .2163f, .3023f }, { .2083f, .2183f, .3053f }, { .2113f, .2213f, .3093f } },
        { { .1517f, .1907f, .1497f }, { .1577f, .1967f, .1557f }, { .1637f, .2027f, .1617f } },
        { { .1547f, .1937f, .1527f }, { .1607f, .1997f, .1587f }, { .1667f, .2057f, .1647f } } };
    return OTHERS[kind - mix::SIZE_COUNT][nth];
}
static game::Half Size(int kind, int nth) { const HandHalf h = Half(kind, nth); return { h.x, h.y, h.z }; }
static void Real(int kind, float out[3]) {                         // of the model
    static const float OTHERS[][3] = { { .0102f, .0102f, 1 }, { .0102f, .0102f, .5f }, { .175f, .06f, .25f }, { .30f, .09f, .94f }, { .022f, .049f, 1 }, { .175f, .055f, .10f }, { .2063f, .2163f, .3023f }, { .15f, .19f, .15f }, { .15f, .19f, .15f } };
    if (kind >= mix::SIZE_COUNT) { memcpy(out, OTHERS[kind - mix::SIZE_COUNT], 3 * sizeof(float)); return; }
    out[0] = (float)mix::SIZES[kind].high / 200; out[1] = (float)mix::Thick(kind) / 2; out[2] = (float)mix::SIZES[kind].lng / 200;
}
static float Kg(int kind) {
    if (kind < mix::SIZE_COUNT) return (float)mix::SIZES[kind].lng / 100 * (mix::SIZES[kind].high == 60 ? 5.7f : (float)mix::SIZES[kind].high * .2f);
    static const float OTHERS[] = { 3.2f, 1.6f, 25, 4, 7, 3, 32, 28, 28 };
    return OTHERS[kind - mix::SIZE_COUNT];
}
static std::string Id(int kind) {
    static const char* const OTHERS[] = { "rebar_200", "rebar_100", "cement_bag", "float", "screed", "remote", "striper", "paint_white", "paint_yellow" };
    return kind < mix::SIZE_COUNT ? Says("board_%d_%d", mix::SIZES[kind].high, mix::SIZES[kind].lng) : OTHERS[kind - mix::SIZE_COUNT];
}
std::string Title(int kind) {
    static const char* const OTHERS[] = { "Rebar, 2 m", "Rebar, 1 m", "Cement, 25 kg", "Float", "Screed", "Pump remote", "Line striper", "White road paint, 20 L", "Yellow road paint, 20 L" };
    if (kind >= mix::SIZE_COUNT) return OTHERS[kind - mix::SIZE_COUNT];
    const mix::Size s = mix::SIZES[kind];
    return Says("%s, %d cm high, %g m", s.high == 60 ? "Plywood" : "Form board", s.high, s.lng / 100.);
}

// ---- telling Hand Tools of them
static int made[KINDS];                                            // which of its sizes the game took last
static int models[KINDS], form_models[mix::SIZE_COUNT], nothing = -1;

static void Draw(int kind, int nth, const HandPose* at, int held) {
    Pose p;
    memcpy(&p, at, sizeof p);
    if (kind == STRIPER) { lines::DrawStriper(p, Half(kind, nth).y, held != 0); return; }
    float real[3];
    Real(kind, real);
    const HandHalf h = Half(kind, nth);
    const float size[3] = { h.x, h.y, h.z };
    const float* axis[3] = { p.x, p.y, p.z };
    if (!held) {                                                   // the model lies where the underside of the piece is
        int k = 0;
        for (int i = 1; i < 3; i++) if (std::fabs(axis[i][1]) > std::fabs(axis[k][1])) k = i;
        const double by = (axis[k][1] > 0 ? -1 : 1) * (double)(size[k] - real[k]);
        for (int i = 0; i < 3; i++) p.at[i] += axis[k][i] * by;
    } else work::Shift(kind, &p);
    p.at[3] = p.at[2];
    game::Draw(site, models[kind], p);
}
static Clock held_clock{ "in the arms" };                          // it runs in Hand Tools' tick, not in ours
template <int I> static void HeldOne(HandHeld* h) { held_clock.Start(); work::Held(I / SIZES_EACH, h); held_clock.Stop(); }
template <int I> static void DrawOne(uintptr_t s, const HandPose* at, int held) { if (s == site && ticks) Draw(I / SIZES_EACH, I % SIZES_EACH, at, held); }
static void LetGo(uintptr_t) { work::LetGo(); }
template <int... I> static void Tell(int nth, std::integer_sequence<int, I...>) {
    static void (*const held[])(HandHeld*) = { HeldOne<I>... };
    static void (*const draw[])(uintptr_t, const HandPose*, int) = { DrawOne<I>... };
    for (int kind = 0; kind < KINDS; kind++) {
        const std::string id = "concrete." + Id(kind) + (nth ? "." + std::to_string(nth + 1) : "");
        HandTool t{};
        t.id = id.c_str();
        t.word = kind < mix::SIZE_COUNT ? "wood" : kind == BAG ? "sack" : kind >= WHITE_PAINT ? "pail" : kind < BAG ? "iron" : "tool";
        t.half = Half(kind, nth); t.kg = Kg(kind);
        t.grip = work::Grip(kind);
        t.held = held[kind * SIZES_EACH + nth]; t.draw = draw[kind * SIZES_EACH + nth]; t.let_go = LetGo;
        if (!hands->AddTool(&t)) ml->Log(MOD, "Hand Tools did not take %s", id.c_str());
    }
}
static void Three(const mix::Table* t, const char* key, double out[3]) {
    const std::vector<double> v = t ? t->Numbers(key) : std::vector<double>();
    for (size_t i = 0; i < 3; i++) out[i] = i < v.size() ? v[i] : 0;
}
static void ReadFigures() {
    std::string text, why;
    mix::Data d;
    if (!mix::ReadFile(folder + "concrete_models/figures.toml", &text) || !mix::Parse(text, &d, &why)) {
        ml->Log(MOD, "concrete_models/figures.toml could not be read. Unpack the mod again. %s", why.c_str());
        return;
    }
    Three(d.One("mixer"), "lip", figures.truck_lip);
    Three(d.One("mixer"), "post", figures.truck_post);
    Three(d.One("trailer"), "lip", figures.trailer_lip);
    Three(d.One("trailer"), "mouth", figures.trailer_mouth);
    Three(d.One("float"), "blade", figures.blade);
    Three(d.One("screed"), "grip", figures.grip);
    if (const mix::Table* t = d.One("paver")) figures.screed = t->Number("screed");
    Three(d.One("paver"), "hopper", figures.hopper);
    Three(d.One("paver"), "heap", figures.heap);
    Three(d.One("grinder"), "belt", figures.belt);
    Three(d.One("grinder"), "post", figures.belt_post);
    if (const mix::Table* t = d.One("grinder")) figures.drum = t->Number("drum");
    if (const mix::Table* t = d.One("trailer")) figures.trailer_empty = std::max(1., t->Number("pours_deg", 70));
    if (const mix::Table* t = d.One("float")) figures.pitch = t->Number("pitch_deg", 35);
    if (const mix::Table* t = d.One("screed")) figures.sole = t->Number("sole", -.045);
    const auto two = [](const mix::Table* t, const char* key, double out[2]) { if (const std::vector<double> v = t->Numbers(key); v.size() == 2) std::copy(v.begin(), v.end(), out); };
    if (const mix::Table* t = d.One("pump")) {
        two(t, "pivot", figures.boom.pivot); Three(t, "arm", figures.boom.arm); figures.boom.step = t->Number("step", .21);
        Three(t, "tip", figures.pump_tip); Three(t, "hopper", figures.pump_hopper); Three(t, "remote", figures.pump_remote);
        two(t, "foot", figures.pump_foot); two(t, "foot_z", figures.pump_foot_z); two(t, "lean", figures.pump_lean);
    }
    parts::Know(d);
    jersey::Know(d);
    for (const mix::Table* t : d.All("pile")) {
        Pile p;
        const std::string what = t->Text("board");
        p.item = t->Text("item"); p.count = (int)std::clamp(t->Number("count"), 0., 100.);
        p.kind = mix::SizeNamed(what);
        for (int k = mix::SIZE_COUNT; k < KINDS; k++) if (what == Id(k)) p.kind = k;
        if (p.kind >= 0 && !p.item.empty()) piles.push_back(p);
    }
}
void Join() {
    ReadFigures();
    using All = std::make_integer_sequence<int, KINDS * SIZES_EACH>;
    for (int nth : { 1, 0, 2 }) Tell(nth, All{});                  // the sizes that are made most likely come first
    for (int cuts : { 0, 1, 2 }) for (int size = 0; size < mix::SIZE_COUNT; size++) if (mix::HalfLength(size, cuts) > 0) game::CallPiece(HalfOf(size, cuts), "form");
}
// ---- a pallet of cement stays what the shop sent, so a truck or a crane can move it. One takes the bags off. Laid out loose, all sixteen in a
// stack, they were seen to dig a hole in soft ground
struct Pallet { uintptr_t machine; size_t index; double at[3]; float yaw, covers[4]; int left; };
static std::vector<Pallet> pallets;
static std::vector<mix::Pallet> kept;                              // from the save, not found on the map yet
static unsigned changes = 0;
unsigned Changes() { return changes; }
static const Pile* Cement() { for (const Pile& p : piles) if (p.kind == BAG) return &p; return nullptr; }
static void Look() {
    const Pile* pile = Cement();
    std::vector<Pallet> now;
    for (size_t i = 0; pile && i < game::Machines(site); i++) {
        Pallet p{ game::Machine(site, i), i, {}, 0, { -.41f, .41f, -.53f, .53f }, pile->count };
        if (!p.machine || !machine::Is(p.machine, pile->item.c_str()) || !game::Where(p.machine, p.at)) continue;
        game::Yaw(site, i, &p.yaw); game::Footprint(site, i, p.covers);
        const auto was = std::find_if(pallets.begin(), pallets.end(), [&](const Pallet& o) { return o.machine == p.machine; });
        if (was != pallets.end()) p.left = was->left;
        else {
            auto best = kept.end(); double least = 3;
            for (auto k = kept.begin(); k != kept.end(); ++k) if (const double d = std::hypot(k->at[0] - p.at[0], k->at[1] - p.at[1], k->at[2] - p.at[2]); d < least) { least = d; best = k; }
            if (best != kept.end()) { p.left = std::min(best->left, pile->count); kept.erase(best); }
        }
        now.push_back(p);
    }
    pallets = now;
    if (ticks > 1200) kept.clear();                                // gone from this save
}
std::vector<mix::Pallet> Keep() {
    std::vector<mix::Pallet> v = kept;
    const Pile* pile = Cement();
    for (const Pallet& p : pallets) if (pile && p.left < pile->count) v.push_back({ { p.at[0], p.at[1], p.at[2] }, p.left });
    return v;
}
static Pallet* Before() {                                          // the one the player stands before and looks at
    Pallet* best = nullptr;
    double least = 1.2;
    for (Pallet& p : pallets) {
        const double dx = me[0] - p.at[0], dz = me[2] - p.at[2], s = std::sin(p.yaw), c = std::cos(p.yaw), x = dx * c - dz * s, z = dx * s + dz * c, far_ = std::hypot(dx, dz);
        const double d = std::hypot(x - std::clamp(x, (double)p.covers[0], (double)p.covers[1]), z - std::clamp(z, (double)p.covers[2], (double)p.covers[3]));
        if (d >= least || std::fabs(me[1] - p.at[1]) > 2.4 || (far_ > .3 && -(dx * ahead[0] + dz * ahead[1]) < .4 * far_)) continue;
        least = d; best = &p;
    }
    return best && game::Machine(site, best->index) == best->machine ? best : nullptr;
}
bool Empty(bool can_press) {
    Pallet* p = Before();
    if (!p) return false;
    Card("Pallet of cement", Says("%d %s of 25 kg", p->left, p->left == 1 ? "bag" : "bags"), "Take a bag");
    if (!work_pressed || !can_press || !TakeUp(BAG)) return true;
    changes++;
    if (--p->left <= 0) { game::SendBack(site, p->index); pallets.erase(pallets.begin() + (p - pallets.data())); }      // the empty pallet goes too
    return true;
}
bool PutBack(bool pressed) {
    Pallet* p = Before();
    const Pile* pile = Cement();
    if (!p || !pile || p->left >= pile->count) return false;
    Card("Cement, 25 kg", Says("%d %s on the pallet", p->left, p->left == 1 ? "bag" : "bags"), "Put it back");
    if (pressed) { p->left++; changes++; UseUp(); }
    return true;
}

void Open(const std::vector<mix::Pallet>& was) {
    kept = was; pallets.clear();
    waiting.clear();
    for (int k = 0; k < KINDS; k++) models[k] = Model((Id(k) + ".mesh").c_str());
    for (int k = 0; k < mix::SIZE_COUNT; k++) form_models[k] = Model(Says("form_%d_%d.mesh", mix::SIZES[k].high, mix::SIZES[k].lng).c_str());
    nothing = Model("nothing.mesh");
}

int KindOf(size_t rock) {
    for (int k = 0; k < KINDS; k++) for (int n = 0; n < SIZES_EACH; n++) if (game::IsPiece(site, rock, Size(k, n))) return k;
    return -1;
}
bool TakeUp(int kind) {
    for (int i = 0; i < SIZES_EACH; i++) {
        const int n = (made[kind] + i) % SIZES_EACH;
        const std::string id = "concrete." + Id(kind) + (n ? "." + std::to_string(n + 1) : "");
        if (hands->TakeUp(site, id.c_str())) { made[kind] = n; return true; }
    }
    return false;
}
void UseUp() { if (const int c = game::Carried(site); c >= 0) game::RemoveRock(site, (size_t)c); }

// ---- laying them down
static bool Try(Waiting& w) {
    for (int i = 0; i < SIZES_EACH; i++) {
        const int n = (made[w.kind] + i) % SIZES_EACH;
        const game::Half h = Size(w.kind, n);
        const double at[3] = { w.at[0], w.at[1] + h.y + .05 * w.tries, w.at[2] };
        if (game::AddPiece(site, h, Kg(w.kind), at, w.yaw)) { made[w.kind] = n; return true; }
    }
    w.tries = std::min(w.tries + 1, 40);
    return false;
}
void Put(int kind, const double at[3], double yaw) {
    Waiting w{ kind, { at[0], at[1], at[2] }, (float)yaw, 0 };
    if (!Try(w)) waiting.push_back(w);
}
static void Stack(const char* item, const double at[3], double yaw) {      // side by side in layers, the longest at the bottom, short ones end to end
    std::vector<int> all;
    for (const Pile& p : piles) if (p.item == item) all.insert(all.end(), (size_t)p.count, p.kind);
    if (all.empty()) return;
    std::stable_sort(all.begin(), all.end(), [](int a, int b) { return Half(a, 0).z > Half(b, 0).z; });
    const auto of = [](int kind) { return Half(kind, made[kind]); };
    const int beside = all[0] == REBAR_200 ? 8 : all[0] < mix::SIZE_COUNT && mix::SIZES[all[0]].high == 60 ? 1 : 2;
    const double lng = 2 * of(all[0]).z * (all[0] == BAG ? 2 : all[0] >= WHITE_PAINT ? 3 : 1) + .06, wide = 2 * of(all[0]).x + .02, s = std::sin(yaw), c = std::cos(yaw);
    double along = 0, up = .01, tall = 0;
    int slot = 0;
    for (int kind : all) {
        const HandHalf h = of(kind);
        if (along + 2 * h.z > lng) { along = 0; if (++slot == beside) { slot = 0; up += tall + .01; tall = 0; } }
        const double x = (slot - (beside - 1) / 2.) * wide, z = along + h.z - lng / 2;
        const double put[3] = { at[0] + x * c + z * s, at[1] + up, at[2] - x * s + z * c };
        Put(kind, put, yaw);
        along += 2 * h.z + .02;
        tall = std::max(tall, 2. * Half(kind, made[kind]).y);
    }
}
static void Unpack() {                                             // what was bought comes to rest first
    static uintptr_t was = 0;
    static double p0[3];
    static int still = 0;
    for (size_t i = 0; i < game::Machines(site); i++) {
        const uintptr_t m = game::Machine(site, i);
        double at[3];
        const Pile* pile = nullptr;
        for (const Pile& p : piles) if (p.kind != BAG && machine::Is(m, p.item.c_str())) { pile = &p; break; }
        if (!pile || !game::Where(m, at)) continue;
        const double moved = std::fabs(at[0] - p0[0]) + std::fabs(at[1] - p0[1]) + std::fabs(at[2] - p0[2]);
        if (m != was || !(moved <= .02)) { was = m; memcpy(p0, at, sizeof p0); still = 0; return; }
        if (++still < 4) return;
        was = 0;
        float yaw = 0;
        game::Yaw(site, i, &yaw);
        const std::string item = pile->item;
        if (!game::SendBack(site, i)) return;
        const double g = game::Ground(site, at[0], at[2]);         // it may lie on a truck
        const double put[3] = { at[0], std::isfinite(g) ? std::max(g, at[1]) : at[1], at[2] };
        Stack(item.c_str(), put, yaw);
        return;
    }
    was = 0;
}
void Tick() {
    if (ticks % 15) return;
    Unpack();
    Look();
    std::erase_if(waiting, Try);
}

// ---- boards that stand
game::Half HalfOf(int size, int cuts) {
    return { (float)mix::Wide(size) / 2, (float)mix::SIZES[size].high / 200, (float)mix::HalfLength(size, cuts) };
}
bool PutBoard(const mix::Board& b, double high) {
    const mix::Body o = mix::BodyOf(b, land.cell);
    const int cuts = (b.cut & 1) + (b.cut >> 1);
    // the plank and the slope of its braces. A small one is filled up between them, or the game makes no body of it: see LITRES
    const double box = 8 * o.half_x * o.half_y * o.half_z * mix::SOLID, slope = .5 + mix::Thick(b.size) / mix::Wide(b.size) / 2;
    const float in = (float)(4 * std::clamp(std::max(slope, mix::LITRES / 1000 / box), 0., 1.) - 3), cross[4][2] = { { -1, -1 }, { 1, -1 }, { -1, 1 }, { in, 1 } };
    constexpr float kg = 350;                                      // its stakes hold it: who walks into it, or bumps it with a board in the arms, does not move it. A truck does
    for (double up = .005; up < .07; up += .02) {
        const double at[3] = { o.x, high + o.half_y + up, o.z };
        if (game::AddBar(site, HalfOf(b.size, cuts), cross, kg, at, (float)o.yaw)) return true;
    }
    return false;
}
bool Variant(size_t rock, int* size, int* cuts) {
    game::Half h;
    if (!game::RockHalf(site, rock, &h)) return false;
    for (int s = 0; s < mix::SIZE_COUNT; s++) {
        if (std::fabs(h.y - (float)mix::SIZES[s].high / 200) > 5e-4f) continue;
        for (int c = 0; c < 3; c++) if (mix::HalfLength(s, c) > 0 && game::IsPiece(site, rock, HalfOf(s, c))) { *size = s; *cuts = c; return true; }
    }
    return false;
}
void DrawForm(int size, const Pose& p) { game::Draw(site, form_models[size], p); }
}
