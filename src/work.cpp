#include "work.h"
#include "company.h"
#include "forms.h"
#include "jersey.h"
#include "lines.h"
#include "parts.h"
#include "pieces.h"
#include "trucks.h"
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace host;
namespace work {
constexpr unsigned MOMENT = 12;                                    // ticks
constexpr double BLADE = .35, LENGTH = 1;                          // m: how far the float reaches from its middle, and half the screed
static unsigned since = 0, last = 0;
static int kind_held = -1;
static int fits = -1, cut = -1, bars[2] = { -1, -1 };
static struct { double slide = 0, pitch = .4, x = 0, z = 0; bool on = false; mix::Site::Work did = mix::Site::NOTHING; } trowel;
static struct { double lower = 0, out = 0, x = 0, z = 0; bool on = false; mix::Site::Work did = mix::Site::NOTHING; } screed;
static struct { mix::Bar bar; bool ok = false; unsigned at = 0; } ghost;
static Turner turner;

double Turner::Square(double form) {
    if (ticks < last || ticks - last > 3600) keeps = false;
    if (ticks < last || ticks - last > 2) set = false;
    return keeps ? kept : form;
}
void Turner::Step(bool key, double comes) {
    constexpr unsigned HOLD = 15;                                  // ticks: longer is no tap
    if (ticks < last || ticks - last > 2) { was = key; spun = true; }      // it was down already when this came into the arms
    last = ticks;
    if (key && !was) { since = ticks; spun = false; }
    if (!set) yaw = comes;
    if (key && was && ticks - since > HOLD && (set || !spun)) {
        set = spun = keeps = true;
        yaw += (ticks - since < 90 ? 25 : 60) * mix::PI / 180 / 60;      // slowly at first
    }
    if (!key && was && !spun) { set = true; yaw += mix::PI / 2; }
    yaw = std::remainder(yaw, 2 * mix::PI);
    if (keeps) kept = std::remainder(yaw, mix::PI / 2);
    was = key;
}
bool Ready() { return ticks - since >= MOMENT; }
void Changed() { since = ticks; }
void Open() {
    since = last = 0; kind_held = -1; trowel = {}; screed = {}; ghost = {}; turner = {};
    fits = Model("stake_fits.mesh"); cut = Model("stake_cut.mesh");
    bars[0] = Model("rebar_100.mesh"); bars[1] = Model("rebar_200.mesh");
}
void LetGo() { if (site) lines::LetGo(); since = ticks; trowel = {}; screed = {}; ghost.at = 0; }

// ---- how things are held
static void Down(float* q, double pitch) { q[0] = (float)std::sin(pitch / 2); q[1] = q[2] = 0; q[3] = (float)std::cos(pitch / 2); }
HandGrip Grip(int kind) {
    HandGrip g{};
    if (kind == pieces::BAG) return { { 0, .7071068f, 0, .7071068f }, { { .02f, -.06f, .17f, 0 }, { .02f, -.06f, -.17f, 0 } }, { { 0, 1, 0, 0 }, { 0, 1, 0, 0 } } };
    if (kind == pieces::FLOAT) {
        g = { {}, { { .02f, -.01f, -.38f, 0 }, { 0, .01f, -.75f, 0 } }, { { -.7f, .7f, 0, 0 }, { 0, -1, 0, 0 } } };
        Down(g.turn, .4);
        return g;
    }
    if (kind == pieces::SCREED) return { { 0, .7071068f, 0, .7071068f }, { { 0, .15f, .5f, 0 }, { 0, .15f, -.5f, 0 } }, { { 0, -1, 0, 0 }, { 0, -1, 0, 0 } } };
    if (kind == pieces::REMOTE) return { { 0, 0, 0, 1 }, { { .175f, .0f, .0f, 0 }, { -.175f, .0f, .0f, 0 } }, { { -1, 0, 0, 0 }, { 1, 0, 0, 0 } } };
    if (kind == pieces::STRIPER) return { { 0, 0, 0, 1 }, { { .25f, .2f, -.3f, 0 }, { -.25f, .2f, -.3f, 0 } }, { { 0, -1, 0, 0 }, { 0, -1, 0, 0 } } };
    if (kind == pieces::WHITE_PAINT || kind == pieces::YELLOW_PAINT) return { { 0, 0, 0, 1 }, { { .155f, -.05f, 0, 0 }, { -.155f, -.05f, 0, 0 } }, { { -1, 0, 0, 0 }, { 1, 0, 0, 0 } } };
    // boards and bars lie across the arms
    const bool board = kind < mix::SIZE_COUNT;
    const float half = board ? (float)mix::SIZES[kind].lng / 200 : kind == pieces::REBAR_100 ? .5f : 1.f;
    const float z = std::min(.36f, half - .07f), x = board && mix::SIZES[kind].high == 60 ? .15f : 0, y = board ? -.02f : -.01f;
    return { { 0, .7071068f, 0, .7071068f }, { { x, y, z, 0 }, { x, y, -z, 0 } }, { { 0, 1, 0, 0 }, { 0, 1, 0, 0 } } };
}
void Shift(int kind, Pose* p) {
    if (kind == pieces::FLOAT) for (int i = 0; i < 3; i++) p->at[i] += p->z[i] * trowel.slide;
    if (kind == pieces::SCREED) { p->at[1] -= screed.lower; for (int i : { 0, 2, 3 }) p->at[i] -= p->x[i == 3 ? 2 : i] * screed.out; }      // -x is ahead
}

// ---- the float
static double Top(double x, double z) {                            // of what lies there, wet or not
    const mix::Wet* w = ground.WetAt(ground.CellAt(x, z));
    return w ? w->ground + w->m : (double)game::Ground(site, x, z);
}
static std::string Says(mix::Site::Work did, const mix::Wet* w) {
    const double left = w ? ground.sets * mix::FLOAT_FROM - ground.Age(*w) : 0;
    switch (did) {
    case mix::Site::DONE: return "The concrete gets smooth";
    case mix::Site::EARLY: return "Too wet yet. Come back in " + In(left);
    case mix::Site::LATE: return "Too hard to smooth";
    case mix::Site::HIGH: return "It stands over the boards. Level it with the screed first";
    default: return "It smooths wet concrete";
    }
}
static void Trowel(HandHeld* h) {
    const double reach = pieces::figures.blade[2], flat = pieces::figures.pitch * mix::PI / 180, sole = -pieces::figures.blade[1];
    double fx = h->at.z[0], fz = h->at.z[2];
    const double l = std::max(.05, std::hypot(fx, fz)), out = (trowel.slide + reach) * l;
    fx /= l; fz /= l;
    const double x = h->at.at[0] + fx * out, z = h->at.at[2] + fz * out, top = Top(x, z);
    const bool down = h->smooth_held && std::isfinite(top);
    // turned so that its blade lies flat, and pushed out until that lies on the concrete. Where that is too low or too high it is tilted
    double pitch = .4, slide = 0;
    if (down) {
        const double drop = h->at.at[1] - top - sole;
        slide = std::clamp(drop / std::sin(flat) - reach, -.12, .30);
        pitch = std::asin(std::clamp(drop / (slide + reach), .2, .9));
    }
    trowel.pitch += (pitch - trowel.pitch) * .12; trowel.slide += (slide - trowel.slide) * .12;
    Down(h->grip->turn, trowel.pitch);
    h->grip->hand[1][2] = (float)std::max(trowel.slide - .90, -.75);
    h->grip->hand[0][2] = h->grip->hand[1][2] + .37f;

    const mix::Wet* w = ground.WetAt(ground.CellAt(x, z));
    if (!down) trowel.on = false;
    else if (!trowel.on) {
        trowel.on = true; trowel.x = x; trowel.z = z;
        trowel.did = ground.Float(x, z, BLADE);
    } else if (std::hypot(x - trowel.x, z - trowel.z) > .08) {
        trowel.x = x; trowel.z = z;
        trowel.did = ground.Float(x, z, BLADE);
    }
    std::string state = trowel.on ? Says(trowel.did, w) : "It smooths wet concrete";
    if (!trowel.on && w) {
        const double share = ground.Share(*w);
        state = share < mix::FLOAT_FROM ? Says(mix::Site::EARLY, w) : share > mix::FLOAT_TO ? Says(mix::Site::LATE, w)
            : w->finish == mix::SMOOTH ? "Smooth" : "Ready to smooth, for " + In(ground.sets * mix::FLOAT_TO - ground.Age(*w));
    }
    Card("Float", state, nullptr, "Hold and move it over the concrete", "Work from the edge: your boots leave marks");
}

// ---- the screed
constexpr double REACH = .45;                                        // how far out one reaches with it, over the boards
static void Straighten(HandHeld* h) {
    const double x = h->at.at[0] - h->at.x[0] * REACH, z = h->at.at[2] - h->at.x[2] * REACH, ax = h->at.z[0], az = h->at.z[2], yaw = std::atan2(ax, az);
    const mix::Form* f = nullptr;
    for (double on : { 0., .5, -.5, .9, -.9 }) if (!f) f = ground.FormAt(ground.CellAt(x + ax * on, z + az * on));
    const bool down = h->work_held && f && Ready();
    const double lower = down ? std::clamp(h->at.at[1] + pieces::figures.sole - f->brim, -.3, 1.4) : 0;
    screed.lower += (lower - screed.lower) * .15; screed.out += ((down ? REACH : 0) - screed.out) * .15;
    for (int i : { 0, 1 }) { h->grip->hand[i][0] = (float)-screed.out; h->grip->hand[i][1] = (float)(.15 - screed.lower); }

    if (!down) { screed.on = false; screed.did = mix::Site::NOTHING; }
    else if (!screed.on) { screed.on = true; screed.x = x; screed.z = z; }
    else if (const double d = std::hypot(x - screed.x, z - screed.z); d > .13) {
        if (d < 1) screed.did = ground.Screed(screed.x, screed.z, x, z, yaw, LENGTH);
        screed.x = x; screed.z = z;
    }
    const char* state = !f ? "It levels wet concrete in a form" : !down ? "Lay it on the boards" : screed.did == mix::Site::DONE ? "Level with the boards"
        : screed.did == mix::Site::LOW ? "The form is not full here" : screed.did == mix::Site::LATE ? "The concrete is too stiff to level" : "Walk, and it levels the concrete";
    Card("Screed", state, f ? "Hold and walk" : nullptr, nullptr, f ? "Walk backwards: then it goes over your own steps" : nullptr);
}

// ---- bars
double Lies(double x, double z, double* bx, double* bz) {    // the way the form there lies: that of the nearest board. bx, bz: a place on it
    double least = 4, yaw = 0;
    *bx = *bz = 0;
    for (const mix::Board& b : forms::All()) {
        double mx, mz;
        mix::Middle(b, land.cell, &mx, &mz);
        const double s = std::sin(mix::Yaw(b)), c = std::cos(mix::Yaw(b)), half = mix::Cells(b) * land.cell / 2, dx = x - mx, dz = z - mz;
        const double d = std::hypot(dx * c - dz * s, std::max(0., std::fabs(dx * s + dz * c) - half));
        if (d < least) { least = d; yaw = b.askew ? b.yaw : 0; *bx = b.askew ? mx - s * half : 0; *bz = b.askew ? mz - c * half : 0; }
    }
    return yaw;
}
static mix::Bar Where(int kind, bool key, double x, double z) {
    mix::Bar b;
    double ox, oz;
    b.cells = (int)std::lround((kind == pieces::REBAR_200 ? 2 : 1) / land.cell);
    const double lies = Lies(x, z, &ox, &oz), looks = std::atan2(ahead[0], ahead[1]);
    const double square = turner.Square(lies);
    turner.Step(key, square + std::round((looks - square) / (mix::PI / 2)) * mix::PI / 2);      // along the form's boards, whichever is nearer to where one looks
    b.yaw = turner.yaw;
    if (const double off = std::remainder(b.yaw - lies, mix::PI / 2); std::fabs(off) < .06) b.yaw -= off;
    if (std::fabs(std::remainder(b.yaw, mix::PI / 2)) < 1e-6) {
        b.along_x = std::lround(b.yaw / (mix::PI / 2)) & 1;
        b.from = land.Cell(x, z);
        int& on = b.along_x ? b.from.x : b.from.z;
        on = (int)std::lround((b.along_x ? x : z) / land.cell - b.cells / 2.);
        b.yaw = 0;
        return b;
    }
    b.askew = true; b.x = x; b.z = z;
    if (std::fabs(std::remainder(b.yaw - lies, mix::PI / 2)) < 1e-6) {      // as far apart as on the ground's cells, counted from the board
        const double s = std::sin(b.yaw), c = std::cos(b.yaw), dx = x - ox, dz = z - oz;
        const double across = (std::floor((dx * c - dz * s) / land.cell) + .5) * land.cell, along = std::round((dx * s + dz * c) / land.cell) * land.cell;
        b.x = ox + c * across + s * along; b.z = oz - s * across + c * along;
    }
    return b;
}
static void Bar(int kind, HandHeld* h) {
    double x, z;
    Aim(2.6, &x, &z);
    ghost.bar = Where(kind, h->smooth_held && !company::WindowOpen(), x, z);
    const std::string why = ground.Refuses(ghost.bar);
    ghost.ok = why.empty(); ghost.at = ticks;
    Card(pieces::Title(kind).c_str(), ghost.ok ? "It strengthens the concrete round it" : why, ghost.ok ? "Lay it there" : nullptr, "Turn it. Hold to turn it slowly");
    if (!h->work_pressed || !Ready()) return;
    if (!ground.Lay(ghost.bar)) { ml->Toast(why.c_str()); return; }
    ghost.at = 0;
    pieces::UseUp();
    Changed();
}
static bool EmptyAtBar(bool can_press) {
    double x, z;
    Aim(2.4, &x, &z);
    const int i = ground.BarNear(x, z, .3);
    if (i < 0) return false;
    const int kind = ground.Bars()[(size_t)i].cells * land.cell > 1.5 ? pieces::REBAR_200 : pieces::REBAR_100;
    Card(pieces::Title(kind).c_str(), "It lies in the form", "Pick it up");
    if (work_pressed && can_press && pieces::TakeUp(kind)) { ground.Lift((size_t)i); Changed(); }
    return true;
}

void Held(int kind, HandHeld* h) {
    if (!site || !ticks) return;
    if (ticks - last > 2 || kind != kind_held) { since = ticks; trowel = {}; screed = {}; }
    last = ticks; kind_held = kind;
    if (company::WindowOpen()) h->work_pressed = h->work_held = h->smooth_held = 0;
    if (kind < mix::SIZE_COUNT) forms::Held(kind, h);
    else if (kind == pieces::FLOAT) Trowel(h);
    else if (kind == pieces::SCREED) Straighten(h);
    else if (kind == pieces::BAG) { if (!pieces::PutBack(h->work_pressed && Ready())) trucks::Bag(h); }
    else if (kind == pieces::REMOTE) trucks::Remote(h);
    else if (kind == pieces::STRIPER) lines::Push(h);
    else if (kind == pieces::WHITE_PAINT || kind == pieces::YELLOW_PAINT) lines::Pail(kind, h);
    else Bar(kind, h);
}
void Tick() {
    static int was = -1;
    if ((carried >= 0) != (was >= 0)) since = ticks;
    was = carried;
    if (!foot || carried >= 0 || at_barrow || (planner && planner->IsOpen()) || company::WindowOpen()) return;
    if (!pieces::Empty(Ready()) && !trucks::Empty(Ready()) && !trucks::TakeRemote(Ready()) && !jersey::Empty(Ready()) && !EmptyAtBar(Ready()) && !forms::Empty(Ready())) parts::Empty(Ready());
}
static void DrawBars(const mix::Bar& b, int model, bool plain) {
    double x, z, yaw = b.yaw;
    if (b.askew) { x = b.x; z = b.z; }
    else {
        const mix::At a = mix::BarCell(b, 0), e = mix::BarCell(b, b.cells - 1);
        x = (land.X(a) + land.X(e)) / 2; z = (land.Z(a) + land.Z(e)) / 2; yaw = b.along_x ? mix::PI / 2 : 0;
    }
    const double y = game::Ground(site, x, z) + .05;
    if (!std::isfinite(y) || std::hypot(x - me[0], z - me[2]) > 80) return;
    if (plain) { game::Draw(site, model, Upright(x, y, z, yaw)); return; }
    const double half = b.cells * land.cell / 2, s = std::sin(yaw) * half, c = std::cos(yaw) * half, p[3] = { x - s, y, z - c }, q[3] = { x + s, y, z + c };
    DrawBar(model, p, q, .03, .03);
}
void Draw() {
    for (const mix::Bar& b : ground.Bars()) DrawBars(b, bars[b.cells * land.cell > 1.5], true);
    if (ghost.at && ticks - ghost.at < 3) DrawBars(ghost.bar, ghost.ok ? fits : cut, false);
}
}
