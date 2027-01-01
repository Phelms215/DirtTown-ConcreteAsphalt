#include <thread>
// Plays the whole mod without the game: a flat map, loose pieces that stay where they are put, trucks whose levers the test pulls, and a
// stand-in for Hand Tools. It tries what joins the parts: keys, hands, cards, levers, saving. What things look like only the game can tell
#define FIELD_HALF 320
#include "../field.h"
#include "../../src/asphalt.h"
#include "../../src/forms.h"
#include "../../src/parts.h"
#include "../../src/game/chain.h"
#include "../../src/game/hold.h"
#include "../../src/pieces.h"
#include "../../src/trucks.h"
#include "../../src/work.h"
#include "../../sdk/concrete.h"
#include "../../third_party/economy/economy.h"
#include "../../third_party/scenarios/scenarios.h"
#include "../../src/jersey.h"
#include "../../src/lines.h"
#include "../../src/mix/file.h"
#include <algorithm>
#include <array>
#include <set>
#include <cstdarg>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <windows.h>
namespace fs = std::filesystem;
extern "C" const ConcreteApi* ConcreteGet(int version);
extern "C++" BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID);

// ---- the stand-in
static const uintptr_t SITE = 77;
struct Rock { game::Half h; Pose p; bool ours; };
struct Mach { std::string name; double x, z, yaw; std::map<std::string, double> levers, rams; bool gone = false; double speed = 0, tip = 0; mix::Bed bed{}; double tilt = 0, rolls = 0; std::map<std::string, int> presses{}; double y = 100; bool held = false; std::map<std::string, double> joints{}; std::map<std::string, std::array<double, 3>> shift{}; };
static Mach* hooked = nullptr; static double hook_pull = 0; static int unhooked = 0;      // what hangs on a crane
struct Tied { uint32_t id; Mach* m[2]; double eye[2][3]; };         // a chain between two eyes. The second machine null: a crane's hook, over the first
static std::vector<Tied> links; static std::map<std::string, std::vector<std::array<double, 3>>> eyes; static int pushes = 0; static size_t paid = 0;
static std::set<std::string> held_keys;
static Field* field;
static std::vector<Rock> rocks;
static std::vector<Mach*> machines;
static int arms = -1;
static double px = 0, pz = 0, py = 100.9, facing = 0; static bool key_clamp = false; static float down = -.7f;
static bool key_e = false, key_r = false, key_g = false, seated = false;
static std::string truck_card, truck_state, truck_key;              // the loader's own card
static std::string card, state_, work_, turn_, toast, save_file;
static std::vector<std::string> toasts;
static void (*tick)(uintptr_t); static void (*draw)(uintptr_t);
static int drawn = 0;
static bool thin_ones = false;                                     // whether the game takes the first size of each piece

static Pose PoseAt(double x, double y, double z, double yaw) { return host::Upright(x, y, z, yaw); }
static void Carry() {                                              // what is in the arms goes along, turned as its grip says
    if (arms < 0) return;
    const float* q = game::HeldBy(SITE).turn;
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float m[3][3] = { { 1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w) }, { 2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w) }, { 2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y) } };
    const double s = std::sin(facing), c = std::cos(facing);
    Pose p{};
    float* axis[3] = { p.x, p.y, p.z };
    for (int k = 0; k < 3; k++) { axis[k][0] = (float)(m[k][0] * c + m[k][2] * s); axis[k][1] = m[k][1]; axis[k][2] = (float)(-m[k][0] * s + m[k][2] * c); }
    p.at[0] = px + s * .8; p.at[1] = py - .15; p.at[2] = p.at[3] = pz + c * .8;
    rocks[(size_t)arms].p = p;
}
static bool no_pack = false;                                       // our items are missing: the game does not know them, and leaves them off the map
namespace game {
bool Known(const MLApi*, const char* item) { return !no_pack || strncmp(item, "conc_", 5) != 0; }
bool Init(const MLApi*, const char*, void (*d)(uintptr_t)) { draw = d; return true; }
bool SiteFiles(uintptr_t, std::string* f, std::string* s, std::string* t) { *f = "maps/valley.toml"; *s = save_file; *t = "Valley"; return true; }
bool Look(uintptr_t, float* h, float* yaw, float* pitch) { *h = 0; *yaw = (float)(-facing - PI); *pitch = down; return !seated; }
static std::vector<std::string> loaded; static std::map<std::string, int> drew;       // how often each model was drawn
int LoadModel(uintptr_t, const char* path) { if (!fs::exists(path)) return -1; loaded.push_back(fs::path(path).stem().string()); return (int)loaded.size() - 1; }
void Draw(uintptr_t, int model, const Pose& p) { CHECK(model >= 0 && std::isfinite(p.at[0] + p.at[1] + p.at[2] + p.x[0] + p.y[1] + p.z[2])); drawn++; drew[loaded[(size_t)model]]++; }
void Wear(uintptr_t, size_t rock, int) { CHECK(rock < rocks.size()); }
float CellSize(uintptr_t) { return .25f; }
float Ground(uintptr_t, double x, double z) { return (float)High(*field, field->Cell(x, z)); }
bool Cell(uintptr_t, double x, double z, Layer out[4], float* base) { return field->Get(x, z, (mix::Layer*)out, base); }
bool SetCell(uintptr_t, double x, double z, const Layer in[4]) { return field->Set(x, z, (const mix::Layer*)in); }
size_t Cells(uintptr_t) { return 100; }
size_t Topped(uintptr_t, size_t, size_t, int) { return 16; }
int Material(uintptr_t, const char* n) { return !strcmp(n, "concrete") ? 7 : !strcmp(n, "asphalt") ? 8 : !strcmp(n, "gravel") ? 2 : -1; }
static int tints = 0;
bool Tint(uintptr_t, int material, const Colors&, const Colors&) { CHECK(material == 8); tints++; return true; }
static bool Made(const Half& h, const double at[3], float yaw) {
    if (!thin_ones && std::min({ h.x, h.y, h.z }) < .0545f) return false;
    rocks.push_back({ h, PoseAt(at[0], at[1], at[2], yaw), true });
    return true;
}
bool AddPiece(uintptr_t, const Half& h, float kg, const double at[3], float yaw) {
    CHECK(kg > 0);
    const bool enough = 2 * std::min({ h.x, h.y, h.z }) >= .1f && 8 * h.x * h.y * h.z * .97f >= .0131f;      // as the game wants it
    CHECK(enough);
    return enough && Made(h, at, yaw);
}
bool AddBar(uintptr_t, const Half& h, const float cross[4][2], float kg, const double at[3], float yaw) {
    CHECK(kg > 0 && cross[3][0] > -1 && cross[3][0] <= 1);
    const bool enough = 8 * h.x * h.y * h.z * .97f * (3 + cross[3][0]) / 4 >= .0131f;   // the game makes none under 13 litres
    CHECK(enough);
    return enough && Made(h, at, yaw);
}
bool IsPiece(uintptr_t, size_t i, const Half& h) { const Half& o = rocks[i].h; return rocks[i].ours && std::fabs(o.x - h.x) < 5e-4f && std::fabs(o.y - h.y) < 5e-4f && std::fabs(o.z - h.z) < 5e-4f; }
void CallPiece(const Half&, const char* w) { CHECK(strlen(w) == 4); }
size_t Rocks(uintptr_t) { return rocks.size(); }
std::vector<size_t> Pieces(uintptr_t) { std::vector<size_t> v; for (size_t i = 0; i < rocks.size(); i++) if (rocks[i].ours) v.push_back(i); return v; }
bool RockAt(uintptr_t, size_t i, Pose* out) { if (i >= rocks.size()) return false; *out = rocks[i].p; return true; }
bool RockHalf(uintptr_t, size_t i, Half* out) { if (i >= rocks.size()) return false; *out = rocks[i].h; return true; }
bool RemoveRock(uintptr_t, size_t i) {
    if (i >= rocks.size()) return false;
    if (arms == (int)i) arms = -1; else if (arms == (int)rocks.size() - 1) arms = (int)i;
    rocks[i] = rocks.back(); rocks.pop_back();
    return true;
}
int Carried(uintptr_t) { return arms; }
Grip& HeldBy(uintptr_t) { static Grip g{ { 0, 0, 0, 1 }, {}, {} }; return g; }
size_t Machines(uintptr_t) { return ::machines.size(); }
uintptr_t Machine(uintptr_t, size_t i) { return i < ::machines.size() ? (uintptr_t)::machines[i] : 0; }
bool Where(uintptr_t m, double o[3]) { if (!m) return false; const Mach& a = *(Mach*)m; o[0] = a.x; o[1] = a.y; o[2] = a.z; return true; }
bool Name(uintptr_t m, char* out, int n) { snprintf(out, (size_t)n, "%s_1", ((Mach*)m)->name.c_str()); return true; }
bool Yaw(uintptr_t, size_t i, float* y) { *y = (float)::machines[i]->yaw; return true; }
bool Footprint(uintptr_t, size_t i, float e[4]) { const bool big = ::machines[i]->name.find("truck") != std::string::npos; e[0] = -1; e[1] = 1; e[2] = big ? -6.f : -1.f; e[3] = big ? 5.f : 3.f; return true; }
size_t Beds(uintptr_t) { return ::machines.size(); }
uintptr_t BedOwner(uintptr_t, size_t i) { return Machine(SITE, i); }
bool ReadBed(uintptr_t, size_t i, mix::Bed* out) { *out = ::machines[i]->bed; out->tilt = ::machines[i]->tilt; return out->nx > 0; }
bool LayBed(uintptr_t, size_t i, const mix::Bed& b) { ::machines[i]->bed = b; return true; }
bool SendBack(uintptr_t, size_t i) { std::erase_if(links, [&](const Tied& l) { return l.m[0] == ::machines[i] || l.m[1] == ::machines[i]; }); ::machines.erase(::machines.begin() + (long)i); return true; }
bool Make(uintptr_t, const char* item, const double at[3], double yaw, uintptr_t* m) { static std::vector<std::unique_ptr<Mach>> made; made.push_back(std::make_unique<Mach>(Mach{ item, at[0], at[2], yaw, {}, {} })); ::machines.push_back(made.back().get()); ::machines.back()->y = at[1]; *m = (uintptr_t)::machines.back(); return true; }
// the test has no turned bodies: a body's middle is its machine's origin, moved up by the weight's middle
bool Lies(uintptr_t, uintptr_t m, const double at[3], float kg, float, Lying* l) { CHECK(kg > 0); for (int i = 0; i < 3; i++) l->at[i] = at[i]; const float h = (float)((Mach*)m)->yaw / 2; l->turned[0] = l->turned[2] = 0; l->turned[1] = std::sin(h); l->turned[3] = std::cos(h); return true; }
bool Lay(uintptr_t, uintptr_t m, const double at[3], float, float, const Lying& l) { Mach& a = *(Mach*)m; CHECK(!a.held); a.x += l.at[0] - at[0]; a.y += l.at[1] - at[1]; a.z += l.at[2] - at[2]; a.yaw = 2 * std::atan2(l.turned[1], l.turned[3]); return true; }
bool Hold(uintptr_t, uintptr_t m, const double[3], float, float) { ((Mach*)m)->held = true; return true; }
void LetGo(uintptr_t m) { ((Mach*)m)->held = false; }
bool Held(uintptr_t m) { return ((Mach*)m)->held; }
bool Stir(uintptr_t, uintptr_t, const double[3], float, float) { return false; }
void KeepHeld(uintptr_t) {}
void ForgetHeld() { for (Mach* m : ::machines) m->held = false; }
static void EyeAt(const Tied& l, int e, double out[3]) {
    const Mach* m = l.m[e] ? l.m[e] : l.m[0]; const double* k = l.eye[e], s = std::sin(m->yaw), c = std::cos(m->yaw);
    out[0] = m->x + k[0] * c + k[2] * s; out[1] = m->y + k[1] + (l.m[e] ? 0 : 5); out[2] = m->z - k[0] * s + k[2] * c;
}
bool Speed(uintptr_t, uintptr_t, const double[3], float, float, double v[3], double w[3]) { for (int i = 0; i < 3; i++) v[i] = w[i] = 0; return true; }
bool Push(uintptr_t, uintptr_t m, const double f[3], const double[3], double turn) { Mach& a = *(Mach*)m; CHECK(std::hypot(f[0], f[2]) < 1500 && f[1] == 0 && std::fabs(turn) < 1000); a.x += f[0] * 2e-5; a.z += f[2] * 2e-5; a.yaw += turn * 2e-5; pushes++; return true; }
bool ChainOn(uintptr_t, size_t from, int eye, size_t to, int other, double length) {
    CHECK(from < ::machines.size() && to < ::machines.size() && length >= .5);
    Mach *a = ::machines[from], *b = ::machines[to];
    CHECK(eyes[a->name].size() > (size_t)eye && eyes[b->name].size() > (size_t)other);
    static uint32_t id = 100;
    Tied l{ id++, { a, b }, {} }; for (int k = 0; k < 3; k++) { l.eye[0][k] = eyes[a->name][(size_t)eye][(size_t)k]; l.eye[1][k] = eyes[b->name][(size_t)other][(size_t)k]; }
    double p[3], q[3]; EyeAt(l, 0, p); EyeAt(l, 1, q); CHECK(std::hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]) <= length + 1e-6);      // or the game throws them about
    links.push_back(l); return true;
}
bool ChainAt(uintptr_t, const double eye[3], double within, Chain* c) {
    for (const Tied& l : links) for (int e = 0; e < 2; e++) { double p[3]; EyeAt(l, e, p); if (std::hypot(p[0] - eye[0], p[1] - eye[1], p[2] - eye[2]) < within) { *c = {}; c->id = l.id; EyeAt(l, 1 - e, c->other); return true; } }
    if (!hooked) return false;
    bool at = false;                                               // by the eye it hangs on: the middle one
    for (const mix::Kind& k : parts::Kinds()) if (k.item == hooked->name) { mix::Kind o = k; for (double& f : o.foot) f = 0; mix::Part p; p.foot[0] = hooked->x; p.foot[1] = hooked->y; p.foot[2] = hooked->z; p.yaw = hooked->yaw; const mix::Pos e = mix::Placed(o, p, k.eye); at = std::hypot(eye[0] - e.at[0], eye[1] - e.at[1], eye[2] - e.at[2]) < .3; }
    if (!at) return false;
    *c = {}; c->pull = (float)hook_pull; return true; }
bool ChainOff(uintptr_t, uint32_t id) { if (std::erase_if(links, [&](const Tied& l) { return l.id == id; })) return true; hooked = nullptr; unhooked++; return true; }
}
namespace machine {
bool Init(const MLApi*, const char*) { return true; }
size_t Count(uintptr_t) { return ::machines.size(); }
uintptr_t Get(uintptr_t, size_t i) { return game::Machine(SITE, i); }
bool Is(uintptr_t m, const char* item) { return m && ((Mach*)m)->name == item; }
uintptr_t Find(uintptr_t, const char* item, int nth) { for (Mach* m : ::machines) if (m->name == item && nth-- == 0) return (uintptr_t)m; return 0; }
bool Joint(uintptr_t m, const char* n, double* out) { Mach& a = *(Mach*)m; const auto j = a.joints.find(n); *out = j != a.joints.end() ? j->second : a.tip; return true; }
bool Body(uintptr_t m, const char* n, Part* o) {
    const Mach& a = *(Mach*)m; const float s = (float)std::sin(a.yaw), c = (float)std::cos(a.yaw);
    std::array<double, 3> by{};
    if (const auto f = a.shift.find(n); f != a.shift.end()) by = f->second;
    *o = { { a.x + by[0], a.y + by[1], a.z + by[2] }, { c, 0, -s }, { 0, 1, 0 }, { s, 0, c } };
    return true;
}
void Place(const Part& p, const double m[3], double out[3]) { for (int i = 0; i < 3; i++) out[i] = p.at[i] + p.left[i] * m[0] + p.up[i] * m[1] + p.forward[i] * m[2]; }
bool Lever(uintptr_t m, const char* n, double* out) { *out = ((Mach*)m)->levers[n]; return true; }
bool Pressed(uintptr_t m, const char* n) { int& p = ((Mach*)m)->presses[n]; return p > 0 && p--; }
bool Occupied(uintptr_t) { return true; }
static uintptr_t sits = 0;
uintptr_t Driven(uintptr_t) { return sits; }
double Speed(uintptr_t m) { return ((Mach*)m)->speed; }
bool Ram(uintptr_t m, const char* n, float ask, float) { Mach& a = *(Mach*)m; a.rams[n] = ask; if (!strcmp(n, "drum_tip_ram")) a.tip = std::clamp(a.tip + ask * 25 / 60., 0., 75.);
    std::string j = n; j.resize(j.size() - 4);                     // "slew_ram" moves "slew"
    if (const auto f = a.joints.find(j); f != a.joints.end()) f->second = std::clamp(f->second + ask * (j[0] == 'l' ? .3 : 10) / 60., j == "slew" ? -175. : 0., j[0] == 'l' ? .88 : j == "arm_a" ? 84. : 178.);
    if (a.name == "conc_pump_truck") a.y = 100 + std::max(0., .937 * std::min({ a.joints["leg_fl"], a.joints["leg_fr"], a.joints["leg_rl"], a.joints["leg_rr"] }) - .47);      // its feet push it up
    return true; }
}

// ---- Hand Tools
struct Tool { std::string id; HandTool t; };
static std::vector<Tool> tools;
static double (*take)(uintptr_t, const char*, double, double, double);
static HandBarrow barrow; static bool has_barrow = false;
static int AddTool(const HandTool* t) {
    CHECK(t->half.x >= .02f && t->half.y >= .02f && t->half.z >= .02f && t->kg > 0 && t->draw && t->held && strlen(t->word) == 4);
    for (const Tool& o : tools) CHECK(std::fabs(o.t.half.x - t->half.x) >= .0015f || std::fabs(o.t.half.y - t->half.y) >= .0015f || std::fabs(o.t.half.z - t->half.z) >= .0015f);
    const float* q = t->grip.turn;
    CHECK(std::fabs(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3] - 1) < .01f);
    tools.push_back({ t->id, *t });
    return 1;
}
static int TakeUp(uintptr_t, const char* id) {
    for (const Tool& o : tools) if (o.id == id && arms < 0) {
        const double at[3] = { px, 101, pz };
        if (!game::AddPiece(SITE, { o.t.half.x, o.t.half.y, o.t.half.z }, o.t.kg, at, 0)) return 0;
        arms = (int)rocks.size() - 1;
        return 1;
    }
    return 0;
}
static void Show(const char* title, const char* state, const char* work, const char* smooth, const char*) { card = title; state_ = state; work_ = work ? work : ""; turn_ = smooth ? smooth : ""; }
static double Spill(uintptr_t s, const char* what, double x, double z, double m3) {
    if (has_barrow && std::hypot(barrow.at[0] - std::sin(barrow.yaw) * .5 - x, barrow.at[2] - std::cos(barrow.yaw) * .5 - z) < .5) {
        const double in = std::min(m3, .12 - barrow.load.m3);
        if (in > 0) { strcpy(barrow.load.material, what); barrow.load.m3 += in; return in; }
        return 0;
    }
    return take(s, what, x, z, m3);
}
static int Takes(double (*t)(uintptr_t, const char*, double, double, double)) { take = t; return 1; }
static int Way(int (*)(uintptr_t, const HandSpot*)) { return 1; }
static double Holds() { return .12; }
static int Barrows(HandBarrow* out, int most) { if (has_barrow && most > 0) *out = barrow; return has_barrow; }
static int SetLoad(uint32_t, const HandLoad* l) { barrow.load = *l; return 1; }
static HandToolsApi hand_api{};
const HandToolsApi* HandToolsBind() {
    hand_api.version = 1; hand_api.AddTool = AddTool; hand_api.TakeUp = TakeUp; hand_api.Card = Show; hand_api.Spill = Spill; hand_api.Takes = Takes; hand_api.Way = Way;
    hand_api.BarrowHolds = Holds; hand_api.Barrows = Barrows; hand_api.SetLoad = SetLoad;
    return &hand_api;
}
static void HandTick() {
    static bool was_e = false;
    if (arms >= 0) for (const Tool& o : tools) if (game::IsPiece(SITE, (size_t)arms, { o.t.half.x, o.t.half.y, o.t.half.z })) {
        HandGrip mine = o.t.grip;
        HandHeld h{};
        h.site = SITE; memcpy(&h.at, &rocks[(size_t)arms].p, sizeof h.at); h.me[0] = px; h.me[1] = py; h.me[2] = pz; h.look = down; h.grip = &mine;
        h.work_pressed = key_e && !was_e; h.work_held = key_e; h.smooth_held = key_r;
        o.t.held(&h);
        for (int i = 0; i < 2; i++) for (int k = 0; k < 3; k++) CHECK(std::isfinite(mine.hand[i][k]) && std::fabs(mine.hand[i][k]) < 1.2f);
        if (arms >= 0) memcpy(&game::HeldBy(SITE), &mine, sizeof mine);
        break;
    }
    was_e = key_e;
}

// ---- the loader, Planner and Economy
static MLApi ml_api{};
static void Log(const char*, const char* f, ...) { va_list a; va_start(a, f); char s[512]; vsnprintf(s, sizeof s, f, a); va_end(a); if (strcmp(s, "ready")) printf("log: %s\n", s); }
const MLApi* MLBind() {
    ml_api.version = 5; ml_api.Log = Log;
    ml_api.Subscribe = [](const char*, int, void* f) { tick = (void (*)(uintptr_t))f; return 1; };
    ml_api.KeyHeld = [](const char* mod, const char* n) { if (!strcmp(mod, "concrete")) return (int)held_keys.count(n); CHECK(!strcmp(mod, "dirttown_hand_tools")); return (int)(strcmp(n, "work") ? key_r : key_e); };
    ml_api.KeyPressed = [](const char* mod, const char* n) { CHECK(!strcmp(mod, "concrete") && (!strcmp(n, "load at the plant") || !strcmp(n, "barrier clamp"))); bool& down_ = n[0] == 'b' ? key_clamp : key_g; const bool k = down_; down_ = false; return (int)k; };
    ml_api.KeyName = [](const char*, const char*, char* out, int n) { snprintf(out, (size_t)n, "G"); return 1; };
    ml_api.Card = [](const MLCard* c) { truck_card = c->title; truck_state = c->state; truck_key = c->keys ? c->what[0] : ""; };
    ml_api.Setting = [](const char*, const char*, char*, int) { return 0; };
    ml_api.Toast = [](const char* t) { toast = t; toasts.push_back(t); };
    ml_api.PlayerPos = [](uintptr_t, double* o) { o[0] = px; o[1] = py; o[2] = pz; return 1; };
    ml_api.Session = [](int*) { return 0; };
    return &ml_api;
}
static std::vector<PlanPiece> plan;
static unsigned plan_changes = 1;
static double plan_fill = 0;
static PlannerApi plan_api{};
static PlanSection section{}; static PlanKind kind{}; static std::map<std::string, PlanKind> line_kinds; static int (*form_faces)(const PlanPiece*, PlanFace*, int) = nullptr; static std::string warned; static std::map<std::string, std::string> notes;
const PlannerApi* PlannerBind() {
    plan_api.IsOpen = [] { return 0; };
    plan_api.Map = [] { return "valley"; };
    plan_api.Changes = [] { return plan_changes; };
    plan_api.version = PLANNER_API;
    plan_api.Option = [](const PlanPiece*, const char* k) { return !strcmp(k, "spans") ? 1. : !strcmp(k, "ends") || !strcmp(k, "middle") ? 10. : !strcmp(k, "first") || !strcmp(k, "last") ? plan_fill : 3.; };
    plan_api.Section = [](const PlanSection* x) { section = *x; return 1; };
    plan_api.Tell = [](const PlanKind* k) { if (!strncmp(k->type, "concrete.line.", 14)) { CHECK(strlen(k->title) && strlen(k->about) > 20 && !strcmp(k->section, "concrete")); line_kinds[k->type + 14] = *k; } else kind = *k; return 1; };
    plan_api.Form = [](const PlanForm* f) { form_faces = f->faces; return 1; };
    plan_api.Ground = [](double x, double z) { return (double)game::Ground(SITE, x, z); };
    plan_api.Warn = [](uint32_t, const char* t) { warned = t; };
    plan_api.Note = [](uint32_t id, const char* k, char* out, int n) { const std::string& t = notes[std::to_string(id) + k]; snprintf(out, (size_t)n, "%s", t.c_str()); return (int)t.size(); };
    plan_api.SetNote = [](uint32_t id, const char* k, const char* t) { notes[std::to_string(id) + k] = t; plan_changes++; };
    plan_api.Pieces = [](const char* type, PlanPiece* out, int most) { int n = 0; for (const PlanPiece& p : plan) if (!strncmp(p.type, type, strlen(type))) { if (out && n < most) out[n] = p; n++; } return n; };
    plan_api.Piece = [](uint32_t id, PlanPiece* out) { for (const PlanPiece& p : plan) if (p.id == id) { *out = p; return 1; } return 0; };
    plan_api.SetState = [](uint32_t id, int s) { for (PlanPiece& p : plan) if (p.id == id) p.state = s; plan_changes++; return 1; };
    return &plan_api;
}
static double money = 2000; static std::map<std::string, double> measured;
static EconomyApi eco{};
const EconomyApi* EconomyBind() {
    eco.Founded = [] { return 1; }; eco.IsOpen = [] { return 0; }; eco.Money = [] { return money; };
    eco.Price = [](const char* i) { return !strcmp(i, "ready_mix") ? 160. : 220.; };
    eco.Charge = [](const char* i, double n, const char*) { const double d = n * eco.Price(i); if (d > money + 1e-6) return 0; money -= d; return 1; };
    eco.Item = [](const EconomyItem*) { return 1; }; eco.Counts = [](const char*) {}; eco.Measure = [](const char* m, double v) { measured[m] = v; };
    eco.Tag = [](uintptr_t) { return 0u; }; eco.Paid = [](uintptr_t m) { CHECK(m); paid++; };
    return &eco;
}

static std::map<std::string, double (*)(uintptr_t, const ScenarioAsk*)> counts;
const ScenariosApi* ScenariosBind() { static ScenariosApi a{ 1, [](const char*, const char* m, double (*c)(uintptr_t, const ScenarioAsk*)) { counts[m] = c; return 1; }, nullptr }; return &a; }

static void Step(int n = 1) { while (n--) { Carry(); HandTick(); tick(SITE); draw(SITE); } }
static void PressE() { key_e = true; Step(3); key_e = false; Step(3); }
static void PressR() { key_r = true; Step(3); key_r = false; Step(3); }
static void Stand(double x, double z, double yaw) { px = x; pz = z; facing = yaw; Step(20); }
static void Press(Mach& m, const char* toggle) { m.levers[toggle] = 1 - m.levers[toggle]; }      // the game's latch turns over with each press, and nothing of ours moves it
static auto Times(const char* what) { return std::count_if(toasts.begin(), toasts.end(), [&](const std::string& t) { return t.find(what) != std::string::npos; }); }
static bool Said(const char* what) { return std::any_of(toasts.begin(), toasts.end(), [&](const std::string& t) { return t.find(what) != std::string::npos; }); }
static void Later(double seconds) { host::ground.now += seconds; Step(30); }

int main(int n, char**) {
    thin_ones = n > 1;
    const fs::path root = fs::temp_directory_path() / "concrete_play";
    fs::remove_all(root);
    fs::create_directories(root / "saves");
    Field f; field = &f;
    save_file = (root / "saves/valley.save").string();
    std::ofstream(save_file) << "game";
    DllMain(nullptr, DLL_PROCESS_ATTACH, nullptr);
    Step(90);
    CHECK(tools.size() == 57 && rocks.empty());

    // a pile comes to rest and comes apart
    Mach pile{ "conc_boards_15cm", 12, 12, .3, {}, {} };
    machines.push_back(&pile);
    Step(120);
    CHECK(machines.empty() && rocks.size() == 20);
    for (const Rock& r : rocks) CHECK(r.p.at[1] - r.h.y > 100);
    rocks.clear();
    Mach steel{ "conc_rebar", 12, 12, 0, {}, {} };
    machines.push_back(&steel);
    Step(120);
    CHECK(machines.empty() && rocks.size() == 36);
    rocks.clear();

    // four boards of 2 m, each from outside, make a form. The player looks at the spot 2.2 m ahead of them
    const int m2 = SizeNamed("15x200");
    const double look_ahead = std::clamp(1.5 / std::tan(.7), .9, 3.);
    const struct { double x, z, yaw; } from[4] = { { 1, -look_ahead, 0 }, { 1, 2 + look_ahead, PI }, { -look_ahead, 1, PI / 2 }, { 2 + look_ahead, 1, -PI / 2 } };
    for (int i = 0; i < 4; i++) {
        Stand(from[i].x, from[i].z, from[i].yaw);
        CHECK(pieces::TakeUp(m2) && arms >= 0);
        Step(20);
        CHECK(card == "Form board, 15 cm high, 2 m" && work_ == "Stand it there");
        PressE();
        CHECK(arms < 0 && (int)rocks.size() == i + 1 && (int)forms::All().size() == i + 1);
    }
    CHECK(host::ground.Forms().size() == 1 && host::ground.Forms()[0].cells.size() == 64);
    Step(20);
    CHECK(state_.find("It takes 0.60 m3") != std::string::npos && work_ == "Take it down");
    // one is taken down, turned all the way round, and stood up again
    PressE();
    CHECK(arms >= 0 && forms::All().size() == 3 && host::ground.Forms().empty());
    Step(20);
    for (int i = 0; i < 4; i++) PressR();
    PressE();
    CHECK(arms < 0 && forms::All().size() == 4 && host::ground.Forms().size() == 1);
    // where one stands there is no room for another
    Stand(from[0].x, from[0].z, from[0].yaw);
    CHECK(pieces::TakeUp(m2));
    Step(20);
    CHECK(work_.empty() && !state_.empty());
    PressE();
    CHECK(arms >= 0 && !toast.empty() && forms::All().size() == 4);
    game::RemoveRock(SITE, (size_t)arms);
    // a rock lies in the way. One that rolled there a moment ago is seen at the latest when E is pressed
    Stand(1, -4 - look_ahead, 0);
    CHECK(pieces::TakeUp(m2));
    for (int i = 0; i < 400; i++) rocks.push_back({ { .1f, .1f, .1f }, PoseAt(30 + i % 20, 100.1, 30 + i / 20, 0), false });
    Step(50);
    CHECK(work_ == "Stand it there");
    rocks.push_back({ { .3f, .3f, .3f }, PoseAt(1, 100.3, -4, 0), false });
    Step(1);
    CHECK(work_ == "Stand it there");
    toast.clear();
    PressE();
    CHECK(arms >= 0 && toast == "Something loose lies in the way" && forms::All().size() == 4);
    Step(25);
    CHECK(work_.empty() && state_ == "Something loose lies in the way");
    std::swap(rocks[5], rocks.back());
    rocks.erase(rocks.begin() + 6, rocks.end());
    game::RemoveRock(SITE, (size_t)arms);
    rocks.erase(rocks.end() - 1);
    CHECK(rocks.size() == 4);
    // a nudge does not open the form: the board goes back on its stakes. While something is where it belongs it waits
    const auto closed = [] { return forms::All().size() == 4 && host::ground.Forms().size() == 1; };
    const Pose stood = rocks[1].p;
    const auto home = [&] { return std::any_of(rocks.begin(), rocks.end(), [&](const Rock& r) { return Near(r.p.at[0], stood.at[0], .02) && Near(r.p.at[2], stood.at[2], .02); }); };
    rocks[1].p.at[0] += .06; rocks[1].p.at[2] += .07;
    Stand(stood.at[0], stood.at[2], 0);
    CHECK(closed() && !home() && rocks.size() == 4);
    Stand(30, 30, 0);
    CHECK(closed() && home() && rocks.size() == 4);
    const auto moved = std::find_if(rocks.begin(), rocks.end(), [&](const Rock& r) { return Near(r.p.at[0], stood.at[0], .02) && Near(r.p.at[2], stood.at[2], .02); });
    moved->p.at[0] += .08;                                         // pushed out again at once: it stays there, and holds
    Step(20);
    CHECK(closed() && !home());
    Step(700);
    CHECK(closed() && home());
    const Pose hit = rocks.back().p;                               // a real knock
    rocks.back().p.at[0] += .4; rocks.back().p.at[2] += .4;
    Step(20);
    CHECK(forms::All().size() == 3 && host::ground.Forms().empty());
    rocks.back().p = hit;
    Step(20);
    CHECK(closed());
    rocks.back().p.at[0] += .4; rocks.back().p.at[2] += .4;        // and it lies there: after a moment it is a loose board like any other
    rocks.back().p.y[1] = 0; rocks.back().p.y[0] = 1;
    Step(60);
    int fs, fc;
    CHECK(rocks.size() == 4 && pieces::Variant(3, &fs, &fc));
    Step(200);
    CHECK(rocks.size() == 4 && !pieces::Variant(3, &fs, &fc) && pieces::KindOf(3) == m2 && forms::All().size() == 3);
    game::RemoveRock(SITE, 3);
    const size_t gap = hit.at[2] < .5 ? 0 : hit.at[2] > 1.5 ? 1 : hit.at[0] < .5 ? 2 : 3;
    Stand(from[gap].x, from[gap].z, from[gap].yaw);
    CHECK(pieces::TakeUp(m2));
    Step(20);
    PressE();
    CHECK(closed());

    // a bar
    Stand(1, -1.6, 0);
    CHECK(pieces::TakeUp(pieces::REBAR_200));
    Step(20);
    if (work_ != "Lay it there") PressR();
    Stand(1, 1 - 1.78, 0);
    PressE();
    CHECK(arms < 0 && host::ground.Bars().size() == 1);

    // a wheelbarrow is tipped outside against the braces: it goes over the board
    CHECK(Near(take(SITE, "wet_concrete", -.3, 1, .05), .05) && host::ground.WetAt({ 7, 7 }) && !host::ground.WetAt({ -2, 4 }));

    // the truck: fills at a plant for money, and its lever goes back when the form is full
    Mach plant{ "conc_batch_plant", 0, 40, 0, {}, {} }, truck{ "conc_mixer_truck", 1, 9.5, 0, {}, {} };
    machines.push_back(&plant); machines.push_back(&truck);
    Stand(-8, -8, 0);
    Press(truck, "fill");
    Step(40);
    CHECK(Times("no batch plant near") == 1);                      // once, though its latch in the game is still over
    plant.z = 20;
    Press(truck, "fill");
    Step(60 * 21);
    CHECK(Said("Full: 7 m3") && Near(money, 2000 - 7 * 160, .5) && truck.rams["drum_ram"] != 0);
    machine::sits = (uintptr_t)&truck;
    Step(2);
    CHECK(Said("7.0 m3 of concrete in the drum, good for") && state_.find("0.05 of 0.6") != std::string::npos);     // it stands over the form
    const auto lumps = [] { drawn = 0; trucks::Draw(); return drawn; };
    CHECK(lumps() == 0);
    Press(truck, "pour");
    Step(30);
    CHECK(lumps() > 2 && lumps() < 6 && Near(host::ground.Volume(), .05, 1e-6));       // on its way down the chute
    Step(120);
    CHECK(lumps() > 10 && lumps() < 25 && host::ground.Volume() > .06 && state_.find("of 0.6") != std::string::npos && state_.find("in the drum") != std::string::npos);
    Step(60 * 14);
    CHECK(Said("The form is full"));
    Step(180);
    CHECK(lumps() == 0);                                           // the last of it has run out
    machine::sits = 0;
    Step(2);
    drawn = 1;
    const double in = host::ground.Volume();
    CHECK(in >= .6 - 1e-6 && in < .62);
    CHECK(Near(trucks::Keep()[0].load.m3 + in, 7.05, 1e-6) && drawn > 0);
    Press(truck, "pour");                                      // again: a mound
    Step(150);
    CHECK(host::ground.Volume() > in);
    Press(truck, "pour"); Step(10);
    truck.speed = 5; Press(truck, "pour"); Step(12);
    CHECK(Said("Too fast to pour"));
    truck.speed = 0;

    // the board does not come off now, neither with E nor lifted
    Stand(from[2].x, from[2].z, from[2].yaw);
    CHECK(work_.empty() && state_.find("hard in") != std::string::npos);
    PressE();
    CHECK(arms < 0 && forms::All().size() == 4 && Said("still wet"));
    for (size_t i = 0; i < rocks.size(); i++) if (rocks[i].p.at[0] < 0) { arms = (int)i; break; }
    Step(30);
    CHECK(arms < 0 && forms::All().size() == 4 && host::ground.Forms().size() == 1);

    // the screed, walked backwards over the form
    Stand(1, .4, 0);
    CHECK(pieces::TakeUp(pieces::SCREED));
    Stand(1, 2.1 - .8, 0);
    key_e = true;
    for (int i = 0; i < 260; i++) { pz -= .01; Step(); }
    key_e = false; Step(5);
    double worst = 0;
    for (At a : host::ground.Forms()[0].cells) worst = std::max(worst, std::fabs(High(f, a) + host::ground.WetAt(a)->m - 100.15));
    CHECK(worst < .003);
    game::RemoveRock(SITE, (size_t)arms);

    // the float: too early, then right
    Stand(1, -1.3, 0);
    CHECK(pieces::TakeUp(pieces::FLOAT));
    Step(30);
    CHECK(card == "Float" && state_.find("Too wet yet") != std::string::npos);
    Later(120);
    key_r = true;
    Step(60);
    for (double x = 0; x <= 2; x += .3) for (int i = 0; i < 40; i++) { px = x; pz = -1.6 + i * .05; Step(); }
    key_r = false; Step(3);
    int smooth = 0;
    for (At a : host::ground.Forms()[0].cells) smooth += host::ground.WetAt(a)->finish == SMOOTH;
    CHECK(smooth > 40);
    game::RemoveRock(SITE, (size_t)arms);

    // the game saves, the map is left and opened again: the same boards, the same concrete, the same load
    const double wet_was = host::ground.Volume(), load_was = trucks::Keep()[0].load.m3;
    fs::last_write_time(save_file, fs::file_time_type::clock::now() + std::chrono::minutes(1));
    Step(70);
    const std::string other = save_file;
    tick(SITE + 1);                                                // another map for a moment
    CHECK(host::site == SITE + 1);
    Step(200);
    CHECK(host::site == SITE && Near(host::ground.Volume(), wet_was, 1e-5) && Near(trucks::Keep()[0].load.m3, load_was, 1e-6) && forms::All().size() == 4);

    // hard: it is ground, it counts, and the boards come off
    Later(600);
    Step(400);
    CHECK(host::ground.Volume() == 0 && host::ground.Slabs().size() == 1 && Said("The slab is hard: 4.0 m2, 15 cm") && Near(measured["pad_m2"], 4));
    CHECK(host::ground.Slabs()[0].cells[0].finish <= 2 && std::any_of(host::ground.Slabs()[0].cells.begin(), host::ground.Slabs()[0].cells.end(), [](const SlabCell& c) { return c.bar; }));
    Stand(from[2].x, from[2].z, from[2].yaw);
    CHECK(work_ == "Take it down");
    PressE();
    CHECK(arms >= 0 && forms::All().size() == 3);
    game::RemoveRock(SITE, (size_t)arms);
    machines.clear();

    // the towed mixer: gravel, four bags, 40 seconds, and out into a wheelbarrow and on the ground
    Mach mixer{ "conc_mixer_trailer", -10, -10, 0, {}, {} };
    machines.push_back(&mixer);
    Step(40);
    for (int i = 0; i < 20; i++) take(SITE, "gravel", -10, -11.2, .02);
    for (int i = 0; i < 4; i++) {
        Stand(-10, -12.2, 0);
        CHECK(pieces::TakeUp(pieces::BAG));
        Step(20);
        CHECK(work_ == "Put it in the mixer");
        PressE();
        CHECK(arms < 0);
    }
    Step(60 * 42);
    CHECK(Said("The concrete is mixed: 0.35 m3") && work_ == "Hold to tip it out");
    has_barrow = true; barrow = {}; barrow.id = 1; barrow.at[0] = -10; barrow.at[1] = 100.2; barrow.at[2] = -10.6;
    key_e = true; Step(100); key_e = false; Step(5);                // behind the wheelbarrow E takes its handles, and nothing else
    CHECK(mixer.tip < 1 && barrow.load.m3 == 0);
    Stand(-11.3, -11.1, PI / 2);
    key_e = true; Step(400); key_e = false; Step(5);
    CHECK(Near(barrow.load.m3, .12, 1e-6) && Said("The wheelbarrow is full") && mixer.tip > 50 && Near(host::ground.Volume(), 0));
    has_barrow = false;
    Step(300);
    CHECK(mixer.tip < 1);
    key_e = true; Step(500); key_e = false; Step(20);
    CHECK(Near(host::ground.Volume(), .23, 1e-4));
    game::drew.clear(); Step(1);                                   // it looks stiff when it is, though nobody touches it
    CHECK(game::drew["wet_rough"] > 0 && !game::drew["wet_stiff"]);
    Later(400); Step(600);
    game::drew.clear(); Step(1);
    CHECK(!game::drew["wet_rough"] && game::drew["wet_stiff"] > 0);
    machines.clear();

    // hot asphalt: any truck with a bed gets it at the plant
    money = 1e6;
    const auto point = [](uint32_t id, double z) { PlanPiece p{}; p.id = id; strcpy(p.type, "plan.point"); p.at[0] = 10; p.at[1] = 100; p.at[2] = z; return p; };
    plan = { point(1, -12), point(2, -4) };
    PlanPiece way{}; way.id = 3; strcpy(way.type, "road.asphalt.3"); way.ends[0] = 1; way.ends[1] = 2;
    plan.push_back(way); plan_changes++;
    const double gravel_was = f.Volume(2);
    Mach near_plant{ "conc_batch_plant", -30, -30, 0, {}, {} }, paver{ "conc_paver", 10, -9, 0, {}, {} }, hauler{ "dump_truck", -34, -30, 0, {}, {} };
    hauler.bed.nx = 10; hauler.bed.nz = 24; hauler.bed.dx = hauler.bed.dz = .25; hauler.bed.cells.resize(240); hauler.bed.dust.resize(17);
    machines = { &paver, &near_plant, &hauler };
    machine::sits = (uintptr_t)&hauler;
    Step(60);
    CHECK(truck_card == "Batch plant" && truck_key == "Load hot asphalt" && truck_state == "The bed holds 12.5 m3");
    key_g = true; Step(60 * 5);
    CHECK(truck_card == "Loading hot asphalt" && mix::Volume(hauler.bed, 2) > 2 && mix::Volume(hauler.bed, 2) < 4);
    Step(60 * 18);
    CHECK(Said("Full: 12.5 m3 of hot asphalt, good for") && Near(money, 1e6 - 12.5 * 220, 1) && Near(mix::Volume(hauler.bed, 2), 12.5, 1e-3));
    // As the game does it: above 30 degrees the whole load leaves the cells within a second, and rolls. It is out of the bed some seconds later. What is
    // still in the bed when that comes down lies in the cells again
    const auto tips = [&](double to, double seconds, double x, double z) {
        for (int i = 0; i < 60 * seconds; i++) {
            hauler.tilt += std::clamp(to - hauler.tilt, -.25, .25);
            if (hauler.tilt > 30) {
                hauler.rolls += mix::Take(hauler.bed, 2, .2);
                if (const double out = std::min(hauler.rolls, 1.5 / 60); out > 0) { hauler.rolls -= out; Raise(f, f.Cell(x + .25 * (i % 12), z + .25 * (i / 12 % 12)), out / (.25 * .25), 2); }
            } else if (hauler.tilt < 5 && hauler.rolls > 0) hauler.rolls -= mix::Lade(hauler.bed, 2, hauler.rolls);
            Step();
        }
    };
    const auto in_hopper = [] { double m3 = 0; for (const mix::Rig& r : trucks::Keep()) if (r.item == "conc_paver") m3 = r.load.m3; return m3; };
    const auto hot_ones = [] { return asphalt::hot.Volume() + asphalt::hot.Moving(); };
    hauler.x = 10; hauler.z = -9 + 3.75 + 6 + 1; Step(40);
    CHECK(truck_card == "Hot asphalt" && truck_state.find("12.5 m3 in the bed, 0.0 m3 in the hopper") == 0);
    // into the hopper: nothing beside it, though the bed goes all the way up. What does not fit stays in the bed
    tips(60, 5, 12.5, -1);
    CHECK(in_hopper() > 1 && in_hopper() < 6 && mix::Volume(hauler.bed, 2) < 1e-6 && Near(f.Volume(2), gravel_was, 1e-6));
    fs::last_write_time(save_file, fs::file_time_type::clock::now() + std::chrono::minutes(2)); Step(70);      // saved with the bed up
    { mix::State k; asphalt::Keep(&k); CHECK(k.hauls.size() == 1 && Near(k.hauls[0].m3 + in_hopper(), 12.5, .01) && Near(k.hauls[0].held, k.hauls[0].m3, 1e-3)); }
    tips(60, 12, 12.5, -1);
    CHECK(Near(in_hopper(), 12, .01) && Said("The hopper is full. 0.5 m3 stay in the bed") && Near(f.Volume(2), gravel_was, 1e-6));
    tips(0, 6, 12.5, -1);
    CHECK(Near(mix::Volume(hauler.bed, 2), .5, .01) && Near(f.Volume(2), gravel_was, 1e-6) && Near(in_hopper(), 12, .01));
    // the rest is tipped on the ground beside it, and is hot there
    hauler.z = 0; hauler.x = -12; Step(40);
    tips(60, 12, -12, -7);
    CHECK(mix::Volume(hauler.bed, 2) < 1e-6 && Near(f.Volume(2) - gravel_was, .5, .01) && Near(hot_ones(), .5, .01) && asphalt::hot.Cells() >= 20);
    tips(0, 20, -12, -7);
    // a new load, let down halfway: what is still in the bed is hot asphalt as before
    hauler.x = -34; hauler.z = -30; Step(60); key_g = true; Step(60 * 23);
    CHECK(Near(mix::Volume(hauler.bed, 2), 12.5, 1e-2));
    hauler.z = 0; hauler.x = -12; Step(40);
    tips(60, 5, -12, -7); tips(0, 20, -12, -7);
    { mix::State k; asphalt::Keep(&k); const double out = f.Volume(2) - gravel_was; CHECK(out > 2 && out < 9 && k.hauls.size() == 1 && Near(k.hauls[0].m3 + out, 13, .02) && Near(hot_ones(), out, .02)); }
    // the truck leaves the paver with the bed up: it falls where the truck is
    tips(60, 25, -12, -7); tips(0, 20, -12, -7);
    CHECK(Near(f.Volume(2) - gravel_was, 13, .02) && Near(hot_ones(), 13, .02));
    // it is kept: the map is left and opened again
    fs::last_write_time(save_file, fs::file_time_type::clock::now() + std::chrono::minutes(4));
    Step(70);
    const size_t lay = asphalt::hot.Cells();
    tick(SITE + 1); Step(200);
    mix::State kept; asphalt::Keep(&kept);
    CHECK(lay && asphalt::hot.Cells() == lay && kept.hauls.empty() && Near(in_hopper(), 12, .01));
    const double tipped = f.Volume(2) - gravel_was;
    hauler.x = 60; Step(5);
    // wider, deeper, laid, and rolled twice
    machine::sits = (uintptr_t)&paver;
    paver.presses["wider"] = 2; paver.presses["deeper"] = 1; Step(5);
    CHECK(card == "Paver" && state_.find("3.50 m wide, 7 cm deep") == 0);
    paver.z = -9; Press(paver, "lay"); paver.speed = 1.5;
    game::drew.clear();
    for (int i = 0; i < 600; i++) { paver.z += .018; Step(); }
    CHECK(card == "Laying asphalt" && game::drew["mix_hot"] > 0 && game::drew["mix_heap"] > 0 && !game::drew["road_black"]);
    Press(paver, "lay"); Step(40);
    CHECK(f.Volume(2) - gravel_was > tipped + 1.5 && f.Volume(8) == 0 && plan[2].state != PLAN_BUILT);
    Mach roller{ "compactor", 10, -16, 0, {}, {} };
    machines = { &roller };
    paver.speed = 0;
    for (double at = -3; at < 3.5; at += 1) for (int way = 1; way >= -1; way -= 2) for (int i = 0; i < 400; i++) { roller.x = 10 + at; roller.z = way * (-16 + i * .04) + (way < 0 ? -16 : 0); Step(); }
    Step(300);
    CHECK(f.Volume(8) > 1.3 && plan[2].state == PLAN_BUILT && Said("The road is finished") && Near(measured["road_m"], 8));
    game::drew.clear(); Step(30);
    CHECK(game::drew["road_black"] > 0);

    // ground off again, into the truck, and back to the plant. New asphalt costs less then
    Mach grinder{ "conc_grinder", 10, -16, 0, {}, {} };
    hauler.bed = {}; hauler.bed.nx = 10; hauler.bed.nz = 24; hauler.bed.dx = hauler.bed.dz = .25; hauler.bed.cells.resize(240); hauler.bed.dust.resize(17);
    machines = { &grinder, &hauler, &near_plant };
    machine::sits = (uintptr_t)&grinder;
    hauler.x = 10; hauler.z = -16 + 8.6 + 1; Step(60);
    CHECK(card == "Grinder" && state_ == "6 cm deep. There is a truck under the belt");
    const double road = f.Volume(8);
    grinder.presses["deeper"] = 1; Press(grinder, "cut"); grinder.speed = .6;
    for (int i = 0; i < 1100; i++) { grinder.z += .01; hauler.z += .01; Step(); }
    Press(grinder, "cut"); Step(40);
    const double off = road - f.Volume(8), ground_up = mix::Volume(hauler.bed, 2);
    CHECK(off > .5 && Near(ground_up, off * mix::LUMPS, .02) && grinder.rams["mill_ram"] == -1);
    machine::sits = (uintptr_t)&hauler; hauler.x = -34; hauler.z = -30; Step(40);
    CHECK(truck_key == "Give it back");
    key_g = true; Step(60 * 5);
    CHECK(Said("m3 of grindings") && mix::Volume(hauler.bed, 2) < 1e-6);
    const double before = money;
    key_g = true; Step(60 * 25);
    CHECK(before - money < 12.5 * 220 - 20 && before - money > 12.5 * 220 * .7);
    // it goes cold in the bed
    Step(60 * 60 * 21);
    CHECK(Said("getting cold") && Said("The asphalt in the bed is cold") && truck_key == "Give it back");
    machine::sits = 0;
    // the grinder without a truck: a heap
    machines = { &grinder }; grinder.z = -16; grinder.x = 11; grinder.speed = .6; Step(30);
    const double loose = f.Volume(2);
    Press(grinder, "cut");
    for (int i = 0; i < 1000; i++) { grinder.z += .01; Step(); }
    Press(grinder, "cut"); Step(40);
    CHECK(f.Volume(2) > loose + .1);

    // the other mod that changes the game's asphalt. What Vortex leaves behind of it does not count, nor when it is switched off
    machines.clear();
    const fs::path tex = "build-test/paving_native";
    fs::remove_all(tex);
    for (int k = 0; k < 3; k++) {
        fs::create_directories(tex);
        std::ofstream(tex / "README.md") << "asphalt\n";
        if (k) std::ofstream(tex / "mod.toml") << "# a mod\nname = \"Paving: native asphalt edition\"\nenabled = " << (k == 1 ? "false" : "true") << "\n\n[[site_edit]]\nname = \"asphalt\"\n";
        toasts.clear();
        const int was = game::tints;
        tick(SITE + 1); Step(450);
        CHECK(Said("Native Asphalt is in as well") == (k == 2) && (game::tints == was) == (k == 2));
    }
    fs::remove_all(tex);

    // the pump truck: legs, boom, a mixer truck at its hopper, and the hose over a column form that a crane set on a footing
    machines.clear(); money = 1e6; Step(60); toasts.clear();
    Mach footing{ "conc_footing", 40, 40, .1, {}, {} }, form{ "conc_column_form", 44, 40, 1.7, {}, {} };
    machines = { &footing, &form };
    Stand(40, 36, 0);
    Step(60);
    CHECK(!footing.held && !form.held && parts::Keep().empty());   // from the station they lie loose
    const auto hang = [&](Mach& m, double x, double y, double z, double pull) { hooked = &m; hook_pull = pull * 9.81; m.held = false; m.x = x; m.y = y; m.z = z; Step(12); };
    hang(form, 40.2, 100.5, 40, 420);
    CHECK(!form.held);                                             // the footing does not stand yet
    form.x = 44; form.y = 100; Step(12);
    hang(footing, 40, 101.5, 40, 2750); CHECK(!footing.held);
    hang(footing, 40, 100.05, 40, 200);
    CHECK(footing.held && !hooked && Said("The footing stands on the ground") && parts::Keep().size() == 1 && Near(footing.y, 99.98, .01));
    hang(form, 40.3, 101.2, 40.2, 420);
    CHECK(form.held && Near(form.x, 40, 1e-3) && Near(form.z, 40, 1e-3) && Near(form.y, 100.43, .01) && Near(std::remainder(form.yaw - footing.yaw, PI / 2), 0, 1e-3));
    Mach pump{ "conc_pump_truck", 40, 60, 0, {}, {} }, feeder{ "conc_mixer_truck", 40, 60, 0, {}, {} };
    pump.joints = { { "leg_fl", 0 }, { "leg_fr", 0 }, { "leg_rl", 0 }, { "leg_rr", 0 }, { "slew", 0 }, { "arm_a", 0 }, { "arm_b", 0 }, { "arm_c", 0 } };
    machines.push_back(&pump); Step(60);
    machine::sits = (uintptr_t)&pump; Step(2);
    CHECK(card == "Concrete pump" && state_.find("The hopper is empty. Back a mixer truck up to it") != std::string::npos);
    Press(pump, "pump"); Step(5);
    CHECK(Said("Put the legs down and unfold the boom first"));
    Press(pump, "pump"); Step(5);
    pump.levers["arm_a"] = 1; Step(10); CHECK(pump.joints["arm_a"] == 0 && Said("Put the legs down first")); pump.levers["arm_a"] = 0;
    pump.levers["legs"] = 1; Step(400); pump.levers["legs"] = 0;
    CHECK(mix::Pump::Stands({ 0, {}, { pump.joints["leg_fl"], pump.joints["leg_fr"], pump.joints["leg_rl"], pump.joints["leg_rr"] }, { -.02, -.02, -.02, -.02 }, 0 }));
    machine::sits = 0;
    // on foot, with the remote control
    double at[3]; { machine::Part b; machine::Body((uintptr_t)&pump, "chassis", &b); machine::Place(b, pieces::figures.pump_remote, at); }
    CHECK(Near(at[1], 101.4, .3));
    Stand(at[0] + 1, at[2], -PI / 2);
    CHECK(work_ == "Take the remote");
    PressE(); Step(20);
    CHECK(arms >= 0 && card == "Pump remote" && work_ == "Hang it back on the truck");
    Stand(44, 44, PI);
    // the stand-in's cab is never empty, so the levers are pulled there
    pump.levers["arm_a"] = 1; Step(200); pump.levers["arm_a"] = 0;
    CHECK(pump.joints["arm_a"] > 20);
    { const double* tip = pieces::figures.pump_tip; pump.shift["arm_c"] = { 40.2 - pump.x - tip[0], 105 - 100 - tip[1], 40.1 - pump.z - tip[2] }; }      // the end of the boom is over the form
    Step(200);
    CHECK(work_ == "Start the pump" && state_.find("It takes 1.6") == std::string::npos && state_.find("0.00 of 1.60 m3 are in the column form") != std::string::npos);
    PressE(); Step(20);
    CHECK(Said("The hopper is empty. Back a mixer truck up to it"));
    // a mixer truck backs up to it: its lip over the hopper
    machines.push_back(&feeder); Step(5);
    { const double* lip = pieces::figures.truck_lip; const double* h = pieces::figures.pump_hopper; feeder.x = pump.x + h[0] - lip[0]; feeder.z = pump.z + h[2] - lip[2] + .1; }
    near_plant.x = feeder.x; near_plant.z = feeder.z; machines.push_back(&near_plant); Press(feeder, "fill"); Step(60 * 21); machines.pop_back(); Step(10);
    const auto drum = [&](const char* what) { double m3 = 0; for (const mix::Rig& g : trucks::Keep()) if (g.item == what) m3 = g.load.m3; return m3; };
    CHECK(Near(drum("conc_mixer_truck"), 7, 1e-3) && drum("conc_pump_truck") == 0);
    PressE(); Step(60 * 5);
    CHECK(card == "Pumping" && work_ == "Stop the pump" && drum("conc_pump_truck") > .1 && state_.find("of 1.60 m3 are in the column form") != std::string::npos);
    game::drew.clear(); Step(1); CHECK(game::drew["hose"] == 10);
    PressE(); Step(60);
    const double part_way = parts::Keep()[1].m3;
    CHECK(card == "Pump remote" && part_way > .05 && part_way < .4 && Near(drum("conc_mixer_truck") + drum("conc_pump_truck") + part_way, 7, 1e-6));
    PressE(); Step(60 * 45);
    CHECK(Said("The column form is full") && Near(parts::Keep()[1].m3, 1.6, 1e-6) && card == "Pump remote" && Near(drum("conc_mixer_truck") + drum("conc_pump_truck") + 1.6, 7, .01));
    game::RemoveRock(SITE, (size_t)arms);
    // wet, it does not come off, not even with a crane
    Stand(40, 40 - 1.4, 0);
    CHECK(card == "Column form" && work_.empty() && state_.find("hard in") != std::string::npos);
    hooked = &form; hook_pull = 9.81 * 9000; Step(120);
    CHECK(form.held && Said("There is concrete in the form")); hooked = nullptr;
    // it is kept
    fs::last_write_time(save_file, fs::file_time_type::clock::now() + std::chrono::minutes(8)); Step(70);
    tick(SITE + 1); form.held = footing.held = false; form.y += .3; Step(200);
    CHECK(form.held && footing.held && Near(form.y, 100.43, .01) && parts::Keep().size() == 2 && Near(parts::Keep()[1].m3, 1.6, 1e-6));
    Later(700); Stand(40, 40 - 1.4, 0);
    CHECK(Said("The form can come off") && work_ == "Take the form off");
    PressE(); Step(60);
    const auto column = std::find_if(machines.begin(), machines.end(), [](const Mach* m) { return m->name == "conc_column"; });
    CHECK(column != machines.end() && !form.held && std::hypot(form.x - 40, form.z - 40) > 1.4 && parts::Keep().size() == 2);
    if (column != machines.end()) {
        CHECK((*column)->held && Near((*column)->x, 40, 1e-3) && Near((*column)->y, 100.43, .01));
        Mach cap{ "conc_cap", 50, 50, 0, {}, {} }; machines.push_back(&cap); Step(30);
        hang(cap, 40.1, 103.2, 40, 3900);
        CHECK(cap.held && Near(cap.y, 102.93, .01) && parts::Keep().size() == 3);
        hooked = *column; hook_pull = 9.81 * 5000; Step(120); hooked = nullptr;
        CHECK((*column)->held && Said("Something stands on it"));
        hooked = &cap; hook_pull = 9.81 * 6000; Step(120);
        CHECK(!cap.held && parts::Keep().size() == 2);
        cap.y += .3; Step(30); CHECK(!cap.held);                   // not on again until it was away
        cap.x += 4; cap.y += .3; Step(30); cap.x -= 4; Step(30);
        CHECK(cap.held);
        std::erase(machines, &footing); Step(60);                  // the footing is sold: nothing stands on air
        CHECK(!cap.held && !(*column)->held && parts::Keep().empty());
        hooked = nullptr;
        std::erase(machines, &cap);
    }
    // washed out
    pump.presses["wash"] = 1; Step(5);
    CHECK(drum("conc_pump_truck") == 0);
    // boards at an angle: R held turns the board, and four of them close
    machines.clear(); Step(30);
    const size_t forms_was = host::ground.Forms().size(), boards_was = forms::All().size();
    Stand(70, 70 - look_ahead, 0);
    CHECK(pieces::TakeUp(m2)); Step(20);
    CHECK(work_ == "Stand it there" && state_ == "Look where it is to stand");
    key_r = true; Step(100); key_r = false; Step(3);
    CHECK(state_.find("Turned to ") == 0 && work_ == "Stand it there");
    Stand(70, 70 - look_ahead, .3);                                // it stays as it was turned, whichever way the player looks
    PressE();
    CHECK(forms::All().size() == boards_was + 1 && forms::All().back().askew);
    const mix::Board first = forms::All().back();
    const double in_x = -std::cos(first.yaw), in_z = std::sin(first.yaw), mid_x = first.x + in_x, mid_z = first.z + in_z;
    for (int i = 1; i < 4; i++) {                                  // the others come out square to it by themselves
        const double a = std::atan2(in_x, in_z) + i * PI / 2;
        Stand(mid_x - std::sin(a) * (1 + look_ahead), mid_z - std::cos(a) * (1 + look_ahead), a);
        CHECK(pieces::TakeUp(m2)); Step(20);
        CHECK(work_ == "Stand it there");
        PressE();
    }
    CHECK(forms::All().size() == boards_was + 4 && host::ground.Forms().size() == forms_was + 1);
    CHECK(Near(take(SITE, "wet_concrete", mid_x, mid_z, .3), .3) && Near(host::ground.Volume(), .3, 1e-6));
    fs::last_write_time(save_file, fs::file_time_type::clock::now() + std::chrono::minutes(12)); Step(70);
    tick(SITE + 1); Step(200);                                     // and they are kept as they stand
    CHECK(forms::All().size() == boards_was + 4 && host::ground.Forms().size() == forms_was + 1 && Near(host::ground.Volume(), .3, 1e-5));
    Later(700); Step(400);
    CHECK(host::ground.Volume() == 0 && !host::ground.Slabs().empty());

    // a whole bridge, from bank to bank: drawn up in Planner, and then set with a crane, part by part
    {
        CHECK(!strcmp(kind.type, "concrete.bridge") && kind.option_count == 5 && form_faces);
        machines.clear(); money = 1e6; near_plant.x = -50; near_plant.z = 20; Step(60); toasts.clear();
        const double cx = -50.3, cz = -44.9;                       // its middle. It runs along z
        for (double x = cx - 7; x < cx + 7; x += .25) for (double z = cz - 14; z < cz + 14; z += .25) if (std::fabs(z - cz) > 5.9) mix::Raise(host::land, host::land.Cell(x, z), 2.25, 1);      // the banks, 2.25 m over the river
        PlanPiece p{}; p.id = 900; strcpy(p.type, "concrete.bridge"); p.at[0] = cx; p.at[1] = 100; p.at[2] = cz; plan.push_back(p); plan_changes++; Step(120);
        PlanFact facts[12]; PlanNeed needs[16]; static PlanFace faces[256];
        const int nf = kind.facts(&p, facts, 12), nn = kind.needs(&p, needs, 16), nq = form_faces(&p, faces, 256);
        CHECK(nf == 4 && !strcmp(facts[0].text, "10 m") && !strcmp(facts[1].text, "level") && !strcmp(facts[2].text, "on the ground"));
        CHECK(nn == 7 && !strcmp(needs[0].item, "conc_footing") && needs[0].amount == 4 && nq > 40 && nq < 256);
        section.check(); CHECK(warned.empty());
        plan_fill = .45;                                           // the road is still to be filled up at both banks. A piece in the hand, its height is not kept yet
        PlanPiece hand = p; hand.id = 0; kind.facts(&hand, facts, 12); CHECK(!strcmp(facts[1].text, "level") && !strcmp(facts[2].text, "fill 0.5 m"));
        plan_fill = 0;
        std::vector<std::unique_ptr<Mach>> parts_;
        const auto bring = [&](const char* item, double side, double y, double along, double yaw, double kg) -> Mach& {
            parts_.push_back(std::make_unique<Mach>(Mach{ item, cx + side, cz + along, yaw, {}, {} }));
            Mach& m = *parts_.back(); m.y = y + 3; machines.push_back(&m); Step(20);
            hang(m, cx + side, y + 1.5, cz + along, kg); CHECK(!m.held);      // it comes down in two steps
            hang(m, cx + side, y, cz + along, kg); hooked = nullptr; Step(6);
            if (!m.held) printf("  %s did not go up: %s\n", item, toasts.empty() ? "" : toasts.back().c_str());
            return m;
        };
        Stand(cx - 8, cz, PI / 2);
        for (double side : { -2., 2. }) for (double z : { -5., 5. }) { Mach& m = bring("conc_footing", side + .4, 100.05, z - .5, .1, 200); CHECK(m.held && Near(m.x, cx + side, 1e-3) && Near(m.z, cz + z, 1e-3) && Near(m.y, 99.98, .01)); }
        CHECK(Said("The footing stands on its place in the plan"));
        for (double side : { -2., 2. }) for (double z : { -5., 5. }) CHECK(bring("conc_abutment", side + .2, 100.6, z, z < 0 ? .2 : 2.9, 7000).held);
        Mach& lone = bring("conc_deck_panel", 0, 102.1, -3.75, 0, 6800); CHECK(!lone.held);      // no beams yet: nothing to lie on
        std::erase(machines, &lone);
        for (double x : { -3.35, -.65, .65, 3.35 }) { Mach& m = bring("conc_beam_10m", x + .3, 101.4, .2, .03, 5200); CHECK(m.held && Near(m.x, cx + x, 2e-3) && Near(m.z, cz, 2e-3) && Near(m.y, 101.18, .01)); }
        CHECK(Said("The beam lies on two abutments, and the chain is off"));
        for (double z : { -3.75, -1.25, 1.25, 3.75 }) { Mach& m = bring("conc_deck_panel", .3, 102.2, z + .2, .05, 6800); CHECK(m.held && Near(m.y, 101.98, .01) && Near(m.z, cz + z, 2e-3)); }
        for (double x : { -4.1, 4.1 }) for (double z : { -2.5, 2.5 }) CHECK(bring("conc_barrier", x, 102.4, z, 0, 2200).held);
        const ConcreteApi* api = ConcreteGet(3);
        ConcreteBridge b{}; ConcreteRoad road{};
        CHECK(api && ConcreteGet(2) && ConcreteGet(4) == api && !ConcreteGet(5) && api->Bridges(SITE, &b, 1) == 1 && b.spans == 1 && b.panels == 4 && b.panels_of == 4 && b.hard == 0 && b.barriers == 4 && b.abutments == 4 && b.slabs == 0 && !b.open);
        CHECK(api->Road(SITE, cx + 1, cz, 1e9, &road) && Near(road.high, 102.23, .01) && road.normal[1] > .999 && !road.surface && road.machine && !api->Road(SITE, cx + 1, cz, 101, &road) && !api->Road(SITE, cx + 6, cz, 1e9, nullptr));
        // the slabs behind: they bed themselves in
        const float was = game::Ground(SITE, cx, cz - 7);
        for (double side : { -2., 2. }) for (double z : { -5.3, 5.3 }) { Mach& m = bring("conc_approach", side, 102.2, z, z < 0 ? 0 : PI, 5700); CHECK(m.held && Near(m.y + .2, 102.24, .02)); }
        CHECK(Near(was, 102.25, .01) && game::Ground(SITE, cx, cz - 7) < 102.24 && game::Ground(SITE, cx, cz - 7) > 102.2 && Near(game::Ground(SITE, cx, cz - 8.6), 102.25, .01) && Near(game::Ground(SITE, cx + 4.3, cz - 7), 102.25, .01));
        // concrete on top, out of a mixer truck that stands on the bank. What one panel does not hold runs on
        Mach mixer{ "conc_mixer_truck", cx, 20, 0, {}, {} }; machines.push_back(&near_plant); machines.push_back(&mixer); Step(20);
        Press(mixer, "fill"); Step(60 * 21); CHECK(Near(drum("conc_mixer_truck"), 7, 1e-3));
        { const double* lip = pieces::figures.truck_lip; mixer.x = cx - lip[0]; mixer.z = cz - 3.2 - lip[2]; mixer.y = 102.3; }
        const double in_ground = host::ground.Volume();
        Press(mixer, "pour"); Step(60 * 100);
        double on = 0; for (const mix::Part& q : parts::Keep()) if (q.item == "conc_deck_panel") on += q.m3;
        CHECK(Near(on + drum("conc_mixer_truck"), 7, .01) && on > 3.5 && Near(host::ground.Volume(), in_ground, 1e-9) && Said("The deck is full here"));
        mixer.z = cz + 2.5 - pieces::figures.truck_lip[2]; Press(mixer, "pour"); Step(60 * 60);
        on = 0; for (const mix::Part& q : parts::Keep()) if (q.item == "conc_deck_panel") on += q.m3;
        CHECK(Near(on, 4 * 1.3595, .01) && parts::Any());
        machines.pop_back(); machines.pop_back(); game::drew.clear(); Step(1); CHECK(game::drew["wet_rough"] >= 4);
        CHECK(plan.back().state == PLAN_PLANNED);
        // it is kept as it is, and nothing falls before everything is in its place again
        fs::last_write_time(save_file, fs::file_time_type::clock::now() + std::chrono::minutes(14)); Step(70);
        const size_t stood = parts::Keep().size();
        tick(SITE + 1); for (const auto& m : parts_) { m->held = false; m->y += .2; } Step(200);
        size_t held = 0; for (const auto& m : parts_) held += m->held;
        CHECK(stood == 24 && parts::Keep().size() == stood && held == stood && Near(parts_[9]->y, 101.18, .01));
        toasts.clear(); Later(700); Step(120);
        CHECK(std::count_if(toasts.begin(), toasts.end(), [](const std::string& t) { return t.find("concrete on the deck is hard") != std::string::npos; }) == 1 && !parts::Any());
        CHECK(api->Bridges(SITE, &b, 1) == 1 && b.open && b.hard == 4 && b.slabs == 4 && api->Road(SITE, cx, cz + 7, 1e9, &road) && road.surface && plan.back().state == PLAN_BUILT);
        // a line across the deck, and a jersey barrier on it
        {
            py = 102.24 + .95; Stand(cx, cz - 4.5, 0); CHECK(pieces::TakeUp(pieces::STRIPER)); Step(5);
            CHECK(card.find("Line striper") == 0 && work_ == "Hold and walk");
            key_e = true; for (int i = 0; i < 250; i++) { pz += .02; Step(); } key_e = false; Step(3);
            mix::State s; lines::Keep(&s); CHECK(s.paint.lines.size() == 1 && s.paint.lines[0].deck && s.paint.lines[0].way.Length() > 4.5);
            game::drew.clear(); Step(1); CHECK(game::drew["line_white"] >= 1);
            game::RemoveRock(SITE, (size_t)arms); py = 100.9;
            const double l3[] = { cx, 102, cz - 5, cx, 102, cz + 5 }; const ConcreteStrip at{ l3, 2, 0, 0, 4.1, 1 };
            CHECK(Near(api->Barriers(SITE, &at), 10, .3) && ConcreteGet(4)->Painted(SITE, &at) == 0);
        }
        px = cx; pz = cz; Step(30); CHECK(card != "Deck panel");   // nobody wants to read about it on every step
        // a beam that lies under the deck does not come off. Sold, the deck falls and the rest stays
        Mach* const beam = parts_[9].get(); CHECK(beam->name == "conc_beam_10m");
        hooked = beam; hook_pull = 9.81 * 9000; Step(120); hooked = nullptr;
        CHECK(beam->held && Said("Something stands on it"));
        std::erase(machines, beam); Step(60);
        held = 0; for (const auto& m : parts_) held += m->held && m.get() != beam;
        CHECK(held == 4 + 4 + 3 + 4 && parts::Keep().size() == held && api->Bridges(SITE, &b, 1) == 1 && !b.open && b.panels == 0);
        plan.clear(); plan_changes++; machines.clear(); Step(60);
    }

    // ---- jersey barriers: a bundle comes apart, the clamp and a chain set them in a row, and they are kept
    {
        std::string text, why; mix::Data d; CHECK(mix::ReadFile(host::folder + "concrete_models/figures.toml", &text) && mix::Parse(text, &d, &why));
        const mix::Table* t = d.One("jersey"); CHECK(t);
        for (const auto& [key, item] : { std::pair{ "eyes", "conc_jersey" }, { "clamp_eyes", "conc_barrier_clamp" } }) { const std::vector<double> v = t->Numbers(key); for (size_t i = 0; i + 2 < v.size(); i += 3) eyes[item].push_back({ v[i], v[i + 1], v[i + 2] }); }
        CHECK(eyes["conc_jersey"].size() == 5 && eyes["conc_barrier_clamp"].size() == 3);
        const double over = t->Number("clamp_over");
        rocks.clear(); machines.clear(); links.clear(); toasts.clear(); paid = 0; hooked = nullptr;
        const double bx = 50, bz = -45;
        Mach bundle{ "conc_jersey_bundle", bx, bz, .5, {}, {} }; machines.push_back(&bundle);
        bundle.y = 100.8; Stand(bx - 2, bz, PI / 2); CHECK(card == "Jersey barriers" && work_.empty());      // it still hangs
        bundle.y = 100; Step(10); CHECK(work_ == "Cut the straps");
        PressE(); Step(10);
        CHECK(machines.empty() && rocks.size() == 4 && jersey::Standing().size() == 4);
        for (const Rock& r : rocks) CHECK(Near(r.p.at[1], 100.411, .01) && Near(std::atan2(r.p.z[0], r.p.z[2]), .5, 1e-6));
        game::drew.clear(); Step(1); CHECK(game::drew["jersey"] == 4);
        CHECK(Near(std::hypot(rocks[0].p.at[0] - rocks[1].p.at[0], rocks[0].p.at[2] - rocks[1].p.at[2]), .64, 1e-3));

        // one stands where the row begins
        rocks.resize(2); rocks[0].p = host::Upright(bx, 100.405, bz - 20, 0); Step(10);
        // the clamp on a crane's hook, over the other one
        Mach crane{ "crane_truck", bx - 12, bz, 0, {}, {} }, clamp{ "conc_barrier_clamp", 0, 0, 0, {}, {} };
        clamp.x = rocks[1].p.at[0]; clamp.z = rocks[1].p.at[2]; clamp.yaw = .5 + PI + .06; clamp.y = 101.5;      // the other way round, and not quite straight
        machines = { &crane, &clamp };
        links.push_back({ 1, { &clamp, nullptr }, { { eyes["conc_barrier_clamp"][0][0], eyes["conc_barrier_clamp"][0][1], eyes["conc_barrier_clamp"][0][2] }, {} } });
        seated = true; machine::sits = (uintptr_t)&crane; Step(20);
        CHECK(truck_card == "Barrier clamp" && truck_key.empty() && truck_state.find("Lower it over") == 0);
        key_clamp = true; Step(3); CHECK(Said("There is no barrier under it") && rocks.size() == 2);
        clamp.y = 100 + over; Step(10); CHECK(truck_key == "Grip it");
        key_clamp = true; Step(40);
        CHECK(Said("The clamp holds the barrier") && links.size() == 3 && rocks.size() == 1 && machines.size() == 3 && paid == 1);
        Mach& b = *machines.back(); CHECK(b.name == "conc_jersey" && Near(b.y, 100, .01));
        CHECK(truck_key == "Let it go" && truck_state.find("1.8 t") != std::string::npos);
        game::drew.clear(); Step(1); CHECK(game::drew["clamp_pad"] == 4);
        const auto both = [&](double x, double y, double z, double yaw) { b.x = clamp.x = x; b.z = clamp.z = z; b.yaw = yaw; clamp.yaw = yaw + PI; b.y = y; clamp.y = y + over + .05; Step(12); };
        both(bx + .3, 101.2, bz - 16.8, .02);
        key_clamp = true; Step(3); CHECK(Said("It is still in the air") && links.size() == 3);
        // near the end of the row: it is shown where it goes, and a light push brings it there
        game::drew.clear(); pushes = 0; Step(1); CHECK(game::drew["stake_cut"] + game::drew["stake_fits"] == 9 && pushes > 0);
        for (int i = 0; i < 900; i++) { clamp.x = b.x; clamp.z = b.z; clamp.yaw = b.yaw + PI; Step(1); }
        CHECK(std::hypot(b.x - bx, b.z - (bz - 20 + 3.006)) < .05 && std::fabs(b.yaw) < .18 && game::drew["stake_fits"] > 0);
        both(bx + .08, 100.01, bz - 16.95, .01);
        key_clamp = true; Step(200);
        CHECK(Said("The clamp is open") && links.size() == 1 && rocks.size() == 1);      // it waits until the clamp is off
        clamp.y = 103; Step(120);
        CHECK(rocks.size() == 2 && machines.size() == 2 && Near(rocks[1].p.at[0], bx, 1e-3) && Near(rocks[1].p.at[2], bz - 20 + 3.006, 1e-3) && Near(rocks[1].p.at[1], 100.411, .01));
        // with a chain: eyes on it first
        machines.pop_back(); links.clear(); seated = false; machine::sits = 0;
        rocks.push_back({ rocks[0].h, host::Upright(bx + 8, 100.405, bz, .3), true });
        Stand(bx + 7, bz, PI / 2); CHECK(card == "Jersey barrier" && work_ == "Put lifting eyes on it, for a chain");
        PressE(); Step(30); CHECK(machines.size() == 2 && rocks.size() == 2 && state_.find("Ready for a chain") == 0 && paid == 2);
        Mach& c = *machines.back();
        Step(400); CHECK(rocks.size() == 2);                       // nobody took it yet: it waits for the chain
        links.push_back({ 2, { &c, nullptr }, { { 0, eyes["conc_jersey"][0][1], 0 }, {} } });
        c.y = 102; Step(30); c.x = bx + .1; c.z = bz - 20 - 3.2; c.yaw = PI + .02; c.y = 100; Step(30);      // to the other end of the row, turned round
        links.clear(); Step(120);
        CHECK(rocks.size() == 3 && machines.size() == 1 && Near(rocks[2].p.at[2], bz - 23.006, 1e-3) && Near(rocks[2].p.at[0], bx, 1e-3));
        // set down far from the others it stays just there
        const ConcreteApi* api = ConcreteGet(4);
        const double l[] = { bx - 4, 100, bz - 40, bx - 4, 100, bz + 40 }; const ConcreteStrip strip{ l, 2, 0, 0, -4, 1 };
        CHECK(Near(api->Barriers(SITE, &strip), 9, .25));
        ScenarioAsk ask{}; ask.size = sizeof ask; ask.metric = "concrete.barriers"; ask.contract = "test"; ask.line = l; ask.points = 2; ask.beside = -4;
        CHECK(counts.size() == 2 && Near(counts["concrete.barriers"](SITE, &ask), 9, .25));
        ask.beside = 4; CHECK(counts["concrete.barriers"](SITE, &ask) == 0);
        ask.line = nullptr; CHECK(counts["concrete.barriers"](SITE, &ask) < 0 && counts["concrete.paint"](SITE, &ask) < 0 && api->Barriers(SITE + 1, &strip) < 0 && api->Painted(SITE, nullptr) < 0);
        rocks.clear(); machines.clear(); Step(30);
    }

    // ---- lines: a road 60 m long, a planned center line, painted by hand, milled, and kept
    {
        const double x0 = -60.1, z0 = 16;
        for (double x = x0 - 5; x < x0 + 5; x += .25) for (double z = z0; z < z0 + 60; z += .25) mix::Raise(host::land, host::land.Cell(x, z), .10, 8);
        CHECK(line_kinds.size() == 6);
        plan.clear();
        const auto point = [&](uint32_t id, const char* type, double x, double z) { PlanPiece p{}; p.id = id; strcpy(p.type, type); p.at[0] = x; p.at[1] = 100; p.at[2] = z; plan.push_back(p); };
        const auto stretch = [&](uint32_t id, const char* type, uint32_t a, uint32_t b) { PlanPiece p{}; p.id = id; strcpy(p.type, type); p.ends[0] = a; p.ends[1] = b; plan.push_back(p); };
        point(1, "road.point", x0, z0 - 5); point(2, "road.point", x0, z0 + 65); stretch(3, "road.stretch", 1, 2); plan_changes++; Step(60);
        // two clicks somewhere on the road: the line of the plan keeps its distance from the middle
        PlanPiece in_hand{}; strcpy(in_hand.type, "concrete.line.double_yellow");
        PlanPoint clicks[2] = { { x0 + .06, 0, z0 + 5 }, { x0 - .07, 0, z0 + 35 } }, way[64]; char say[96] = "";
        const int n_way = line_kinds["double_yellow"].route(&in_hand, clicks, 2, way, 64, say, sizeof say);
        CHECK(n_way == 2 && Near(way[0].x, x0, 1e-6) && Near(way[1].x, x0, 1e-6) && Near(way[1].z, z0 + 35, .01) && !strcmp(say, "30 m, 0.1 pails of yellow"));
        point(11, "concrete.line.double_yellow", way[0].x, way[0].z); point(12, "concrete.line.double_yellow", way[1].x, way[1].z); stretch(13, "concrete.line.double_yellow", 11, 12); plan_changes++; Step(60);
        PlanPiece p = plan.back(); PlanPoint path[256]; PlanNeed need[2]; PlanFact fact[4];
        CHECK(line_kinds["double_yellow"].path(&p, 0, path, 256) > 2 && line_kinds["double_yellow"].path(&p, 1, path, 256) > 2 && line_kinds["double_yellow"].path(&p, 2, path, 256) == 0);
        CHECK(line_kinds["double_yellow"].needs(&p, need, 2) == 1 && !strcmp(need[0].item, "conc_paint_yellow") && Near(need[0].amount, 30 * .2 * .4 / 120, 1e-3) && line_kinds["double_yellow"].facts(&p, fact, 4) == 2);
        strcpy(p.type, "concrete.line.broken_white"); CHECK(line_kinds["broken_white"].path(&p, 2, path, 256) == 2 && line_kinds["broken_white"].path(&p, 3, path, 256) == 0);      // three dashes in 30 m
        // the striper: next to the planned line it takes its kind, and follows it
        const double l[] = { x0, 100, z0 + 5, x0, 100, z0 + 35 }; const ConcreteStrip strip{ l, 2, 0, 0, 0, 8 };
        Stand(x0 + .2, z0 + 3.15, .05); CHECK(pieces::TakeUp(pieces::STRIPER)); Step(10);
        CHECK(card == "Line striper: Yellow, double" && work_ == "Hold and walk" && state_.find("20.0 L of yellow") == 0);
        key_e = true; for (int i = 0; i < 1500; i++) { pz += .02; px = x0 + .2 * std::cos(i * .01); Step(); } key_e = false; Step(3);
        mix::State s; lines::Keep(&s);
        const mix::paint::Stroke* mine = nullptr; for (const auto& o : s.paint.lines) if (!o.deck) mine = &o;
        CHECK(mine && mine->kind == mix::paint::DOUBLE && mine->way.p.size() == 2 && Near(mine->way.Length(), 30, .6) && Near(mine->way.p[1].x, x0, .01));
        Step(60); CHECK(plan.back().state == PLAN_BUILT && Near(ConcreteGet(4)->Painted(SITE, &strip), 100, 4));
        game::drew.clear(); Step(1); CHECK(game::drew["line_yellow"] >= 2 && game::drew["line_yellow"] < 12);
        for (const Tool& o : tools) if (o.id == "concrete.striper") { HandPose at; memcpy(&at, &rocks[(size_t)arms].p, sizeof at); game::drew.clear(); o.t.draw(SITE, &at, 1); o.t.draw(SITE, &at, 0); CHECK(game::drew["striper"] == 2); }
        // R: the next one. Held: it does not follow any more
        for (int i = 0; i < 3; i++) PressR();
        CHECK(card == "Line striper: White edge line"); key_r = true; Step(40); key_r = false; Step(3); CHECK(Said("It goes where you push it") && card == "Line striper: White edge line");
        Stand(x0 + 20, z0 + 3.5, 0); CHECK(work_.empty() && state_.find("Paint only holds on") == 0);
        // an arrow
        Stand(x0 - 2, z0 + 10, 0); for (int i = 0; i < 3; i++) PressR();
        CHECK(card == "Line striper: Arrow, straight on" && work_ == "Hold to paint it");
        key_e = true; Step(100); key_e = false; Step(3); s = {}; lines::Keep(&s); CHECK(s.paint.marks.size() == 1 && state_.find("There is an arrow already") == 0 && Near(s.paint.marks[0].z, z0 + 10 + 1.9 + 1.7, .02));
        // put down, and a pail poured in
        rocks.back().p = host::Upright(x0 - 2, 100.1 + .2163, z0 + 12, 0); arms = -1; Step(30);
        const double had = [&] { mix::State q; lines::Keep(&q); return q.stripers.empty() ? -1. : q.stripers[0].liters[0]; }();
        CHECK(Near(had, 20 - .3, .2));
        Stand(x0 - 2, z0 + 10.6, 0); CHECK(pieces::TakeUp(pieces::WHITE_PAINT)); Step(20);
        CHECK(card == "White road paint, 20 L" && work_ == "Pour it in"); PressE();
        s = {}; lines::Keep(&s); CHECK(arms < 0 && s.stripers.size() == 1 && Near(s.stripers[0].liters[0], had + 20, 1e-6));
        // milled across: the line is gone there, and the plan shows it again
        for (double x = x0 - 2; x < x0 + 2; x += .25) for (double z = z0 + 15; z < z0 + 30; z += .25) mix::Lower(host::land, host::land.Cell(x, z), .05, 8);
        Step(120); s = {}; lines::Keep(&s);
        double left = 0; for (const auto& o : s.paint.lines) if (!o.deck) left += o.way.Length();
        CHECK(Near(left, 15, 1) && plan.back().state == PLAN_PLANNED && Near(ConcreteGet(4)->Painted(SITE, &strip), 50, 5));
        // kept
        fs::last_write_time(save_file, fs::file_time_type::clock::now() + std::chrono::minutes(16)); Step(70);
        tick(SITE + 1); Step(200);
        mix::State again; lines::Keep(&again);
        CHECK(again.paint.lines.size() == s.paint.lines.size() && again.paint.marks.size() == 1 && again.stripers.size() == 1 && Near(again.stripers[0].liters[0], had + 20, .01) && Near(again.stripers[0].liters[1], s.stripers[0].liters[1], .01));
        rocks.clear(); plan.clear(); plan_changes++; Step(60);
    }

    {   // sessions in which the item pack is missing. What is in the drum waits, it does not pile up, and it is there again with the pack. What was sold is gone
        Mach mixer{ "conc_mixer_truck", 30, 30, 0, {}, {} }, second{ "conc_mixer_truck", 60, 30, 0, {}, {} }; machines = { &mixer, &second }; Stand(0, -9, 0); int at = 30;
        const auto saves = [&] { std::ofstream(save_file) << "save " << ++at; fs::last_write_time(save_file, fs::file_time_type::clock::now() + std::chrono::minutes(at)); Step(70); };
        tick(SITE + 1); Step(60); { std::vector<mix::Rig> v(2); for (int i = 0; i < 2; i++) { v[i].item = "conc_mixer_truck"; v[i].at[0] = 30 + 30 * i; v[i].at[1] = 100; v[i].at[2] = 30; v[i].load.m3 = 2.5 - i; v[i].load.age = 60; } trucks::Open(v); } Step(130); saves();
        const auto loads = [&] { std::vector<double> v; for (const mix::Rig& r : trucks::Keep()) v.push_back(std::round(r.load.m3 * 100) / 100); std::sort(v.begin(), v.end()); return v; };
        const auto waits = [&] { std::ifstream f(root / "concrete/sites/valley.toml"); const std::string t{ std::istreambuf_iterator<char>(f), {} }; size_t n = 0; for (size_t i = 0; (i = t.find("\n[[truck]]", i)) != std::string::npos; i++) n++; return n; };
        tick(SITE + 2); Step(200); CHECK(loads() == std::vector<double>({ 1.5, 2.5 }));
        no_pack = true; machines.clear(); for (int i = 0; i < 4; i++) { toasts.clear(); tick(SITE + 3 + i); Step(1500); CHECK(Said("They are kept") || Said("are kept for you")); CHECK(loads().empty()); saves(); CHECK(waits() == 2); }
        no_pack = false; machines = { &mixer, &second }; tick(SITE + 7); Step(200); CHECK(loads() == std::vector<double>({ 1.5, 2.5 }));
        machines = { &mixer }; tick(SITE + 8); Step(1500); saves(); CHECK(loads() == std::vector<double>({ 2.5 }) && waits() == 1);      // the pack is there and the truck is not
        machines = { &mixer, &second }; tick(SITE + 9); Step(200); CHECK(loads().size() <= 2 && loads().back() == 2.5 && (loads().size() == 1 || loads()[0] == 0));
        machines.clear(); Step(20);
    }

    // no money, no concrete
    money = 100; Stand(0, -9, 0);
    Mach poor{ "conc_mixer_truck", 0, 0, 0, {}, {} };
    near_plant.x = 0; near_plant.z = -5; machines = { &near_plant, &poor };
    Step(20);
    Press(poor, "fill");
    Step(300);
    CHECK(Said("no money") && money >= 0 && money < 5);
    for (int i = 0; i < 100 && fs::exists(root); i++) {            // the last save may still be on its way to the disk
        std::error_code e;
        fs::remove_all(root, e);
        if (e) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return Done();
}
