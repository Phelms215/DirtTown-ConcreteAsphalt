#include "host.h"
#include "company.h"
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <mutex>
#include <thread>
#include <windows.h>

namespace fs = std::filesystem;
namespace host {
const char* const MOD = "concrete";
const MLApi* ml = nullptr;
const HandToolsApi* hands = nullptr;
const PlannerApi* planner = nullptr;
std::string folder;
uintptr_t site = 0;
unsigned ticks = 0;
double me[3] = {}, ahead[2] = { 0, 1 }, lasts = 1200, grays = 1800;
float look = 0;
bool foot = false, work_pressed = false, work_held = false, turn_pressed = false, smooth_held = false, at_barrow = false;
int carried = -1;
bool timed = false;
mix::Store store;

struct GameLand : mix::Land {
    bool Get(double x, double z, mix::Layer out[4], float* base) override {
        game::Layer l[4];
        if (!game::Cell(site, x, z, l, base)) return false;
        for (int i = 0; i < 4; i++) out[i] = { l[i].material, l[i].extra, l[i].thick };
        return true;
    }
    bool Set(double x, double z, const mix::Layer in[4]) override {
        game::Layer l[4];
        for (int i = 0; i < 4; i++) l[i] = { in[i].material, in[i].extra, in[i].thick };
        return game::SetCell(site, x, z, l);
    }
};
static GameLand game_land;
mix::Land& land = game_land;
mix::Site ground(game_land);

// ---- files are written on a thread of their own: a big site must not hold up the game
static struct Writer {
    std::mutex lock;
    std::condition_variable news;
    std::deque<mix::Store::Job> jobs;
    bool started = false, busy = false;
    void Run() {
        std::unique_lock<std::mutex> l(lock);
        for (;;) {
            news.wait(l, [&] { return !jobs.empty(); });
            const mix::Store::Job job = std::move(jobs.front());
            jobs.pop_front();
            busy = true;
            l.unlock();
            job();
            l.lock();
            busy = false;
            news.notify_all();
        }
    }
    void Add(mix::Store::Job job) {
        const std::lock_guard<std::mutex> l(lock);
        if (!started) { started = true; std::thread([this] { Run(); }).detach(); }
        jobs.push_back(std::move(job));
        news.notify_all();
    }
    void Wait() {
        std::unique_lock<std::mutex> l(lock);
        news.wait(l, [&] { return jobs.empty() && !busy; });
    }
}& writer = *new Writer;                                           // never taken down: the thread may outlive everything else

// ---- where our files are: <the player's folder>/concrete
static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static std::string S(const fs::path& p) { const auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }
static std::string Profile() {                                     // while no save names it: the one played in last
    std::error_code e;
    wchar_t roaming[MAX_PATH] = L"";
    GetEnvironmentVariableW(L"APPDATA", roaming, MAX_PATH);
    std::string best;
    fs::file_time_type last{};
    if (!*roaming) return best;
    for (const auto& d : fs::directory_iterator(fs::path(roaming) / "Dirt Town", e)) {
        const std::string n = S(d.path().filename());
        if (!d.is_directory(e) || n.empty() || n.find_first_not_of("0123456789") != std::string::npos) continue;
        const auto t = fs::last_write_time(d.path(), e);
        if (best.empty() || t > last) { last = t; best = S(d.path() / MOD); }
    }
    return best;
}

bool Join() {
    hands = HandToolsBind();
    planner = PlannerBind();
    company::Join();
    store.later = [](mix::Store::Job job) { writer.Add(std::move(job)); };
    store.wait = [] { writer.Wait(); };
    return hands != nullptr;
}
static double Number(const char* setting, double least, double most, double otherwise) {
    char s[64] = "";
    if (!ml->Setting(MOD, setting, s, sizeof s)) return otherwise;
    char* end = s;
    const double v = strtod(s, &end);
    return end == s || !std::isfinite(v) ? otherwise : std::clamp(v, least, most);
}
void Settings() {
    const double sets = Number("minutes until concrete sets", .1, 1000, 10) * 60;
    if (sets != ground.sets) { ground.sets = sets; ground.changes++; }
    lasts = Number("minutes in the truck", .1, 1000, 20) * 60;
    grays = Number("minutes until new asphalt is gray", .1, 1000, 30) * 60;
    char s[16];
    timed = ml->Setting(MOD, "write how long it takes into the log", s, sizeof s) && s[0] == 'y';
}
mix::State Open(uintptr_t s, const std::string& map, const std::string& save) {
    site = s; ticks = 0;
    const float cell = game::CellSize(site);
    land.cell = cell > 0 ? cell : .25f;
    land.concrete = game::Material(site, "concrete"); land.asphalt = game::Material(site, "asphalt"); land.loose = -1;
    if (land.concrete < 0) ml->Log(MOD, "this map has no concrete in its ground: nothing can be poured here");
    Settings();
    ground.Boards({}); ground.Take({}); ground.now = 0;
    const std::string home = save.empty() ? Profile() : S(P(save).parent_path().parent_path() / MOD);
    if (home.empty()) ml->Log(MOD, "the player's folder was not found: wet concrete and loads are not saved");
    return store.Open(home, map, save);
}

// ---- the player
static bool AtBarrow() {                                           // as Hand Tools has it: pushing one, or standing at its handles
    HandBarrow b[64];
    const int n = std::min(hands->Barrows(b, 64), 64);
    for (int i = 0; i < n; i++) {
        if (b[i].held) return true;
        const double dx = me[0] - b[i].at[0], dz = me[2] - b[i].at[2], s = std::sin(b[i].yaw), c = std::cos(b[i].yaw);
        const double along = dx * s + dz * c, across = dx * c - dz * s;
        if (along < -.45 && along > -2.75 && std::fabs(across) < .85 && std::fabs(me[1] - b[i].at[1]) < 1.45) return true;
    }
    return false;
}
void Look() {
    static bool worked = false, turned = false;
    ml->PlayerPos(site, me);
    float heading, yaw;
    foot = game::Look(site, &heading, &yaw, &look);
    if (foot) { ahead[0] = std::sin(-yaw - mix::PI); ahead[1] = std::cos(-yaw - mix::PI); }
    carried = foot ? game::Carried(site) : -1;
    // KeyHeld, because a press is told only once, and Hand Tools asks for it
    work_held = ml->KeyHeld("dirttown_hand_tools", "work") != 0;
    smooth_held = ml->KeyHeld("dirttown_hand_tools", "smooth") != 0;
    work_pressed = work_held && !worked;
    turn_pressed = smooth_held && !turned;
    worked = work_held; turned = smooth_held;
    at_barrow = foot && carried < 0 && AtBarrow();
    if ((planner && planner->IsOpen()) || company::WindowOpen() || !foot) work_pressed = work_held = turn_pressed = smooth_held = false;
}
double Aim(double most, double* x, double* z) {
    const double away = std::clamp(1.5 / std::tan(std::clamp(-(double)look, .3, 1.3)), .9, most);
    *x = me[0] + ahead[0] * away; *z = me[2] + ahead[1] * away;
    return away;
}

// ---- words
std::string Says(const char* format, ...) {
    char s[256];
    va_list a;
    va_start(a, format);
    vsnprintf(s, sizeof s, format, a);
    va_end(a);
    return s;
}
std::string In(double seconds) {
    const long m = std::lround(seconds / 60);
    return seconds < 50 ? "less than a minute" : m <= 1 ? "about a minute" : Says("about %ld minutes", m);
}
void Card(const char* title, const std::string& state, const char* work, const char* turn, const char* hint) {
    hands->Card(title, state.c_str(), work, turn, hint);
}

// ---- things
int Model(const char* file) {
    const int m = game::LoadModel(site, (folder + "concrete_models/" + file).c_str());
    if (m < 0) ml->Log(MOD, "the model %s did not load", file);
    return m;
}
mix::Rect RockRect(const Pose& p, const game::Half& h, double* low, double* high) {
    const float* axis[3] = { p.x, p.y, p.z };
    const float half[3] = { h.x, h.y, h.z };
    int longest = 0;
    double most = 0, tall = 0;
    for (int k = 0; k < 3; k++) {
        const double flat = std::hypot(axis[k][0], axis[k][2]) * half[k];
        tall += std::fabs(axis[k][1]) * half[k];
        if (flat > most) { most = flat; longest = k; }
    }
    *low = p.at[1] - tall; *high = p.at[1] + tall;
    mix::Rect r{ p.at[0], p.at[2], std::atan2(axis[longest][0], axis[longest][2]), 0, 0 };
    for (int k = 0; k < 3; k++) {
        r.half_l += std::fabs(axis[k][0] * std::sin(r.yaw) + axis[k][2] * std::cos(r.yaw)) * half[k];
        r.half_w += std::fabs(axis[k][0] * std::cos(r.yaw) - axis[k][2] * std::sin(r.yaw)) * half[k];
    }
    return r;
}
bool MachineRect(size_t i, mix::Rect* out, double* low) {
    double p[3]; float yaw, e[4];
    if (!game::Where(game::Machine(site, i), p) || !game::Yaw(site, i, &yaw) || !game::Footprint(site, i, e)) return false;
    if (!std::isfinite(e[0] + e[1] + e[2] + e[3]) || e[1] <= e[0] || e[3] <= e[2]) return false;
    const double mx = (e[0] + e[1]) / 2., mz = (e[2] + e[3]) / 2., s = std::sin(yaw), c = std::cos(yaw);
    *out = { p[0] + mx * c + mz * s, p[2] - mx * s + mz * c, yaw, (e[1] - e[0]) / 2., (e[3] - e[2]) / 2. };
    *low = p[1];
    return true;
}
Pose Upright(double x, double y, double z, double yaw) {
    const float s = (float)std::sin(yaw), c = (float)std::cos(yaw);
    Pose p{};
    p.x[0] = c; p.x[2] = -s; p.y[1] = 1; p.z[0] = s; p.z[2] = c;
    p.at[0] = x; p.at[1] = y; p.at[2] = p.at[3] = z;
    return p;
}
void DrawTri(int model, const mix::Tri& t) {
    Pose p{};
    for (int i = 0; i < 3; i++) { p.x[i] = (float)(t.p[1][i] - t.p[0][i]); p.z[i] = (float)(t.p[2][i] - t.p[0][i]); p.at[i] = t.p[0][i]; }
    p.y[1] = 1; p.at[3] = p.at[2];
    game::Draw(site, model, p);
}
void DrawBar(int model, const double a[3], const double b[3], double wide, double high) {
    const double dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2], flat = std::hypot(dx, dz), l = std::hypot(flat, dy);
    if (l < .001) return;
    const double fx = flat > 1e-6 ? dx / flat : 0, fz = flat > 1e-6 ? dz / flat : 1;
    Pose p{};
    p.x[0] = (float)(fz * wide); p.x[2] = (float)(-fx * wide);
    p.z[0] = (float)dx; p.z[1] = (float)dy; p.z[2] = (float)dz;
    p.y[0] = (float)(-dy * fx / l * high); p.y[1] = (float)(flat / l * high); p.y[2] = (float)(-dy * fz / l * high);
    for (int i = 0; i < 3; i++) p.at[i] = (a[i] + b[i]) / 2;
    p.at[3] = p.at[2];
    game::Draw(site, model, p);
}
}
