#include "hold.h"
#include "inside.h"
#include <cmath>
#include <vector>

// The game's physics is Jolt, in doubles. A body is taken for the right one only when its place, its weight and its damping all fit. It
// then has no inverse mass, no inverse inertia and no gravity, so nothing can push or turn it. What it had is kept, and put back.
namespace game {
constexpr size_t MOTION = 0x58, NUMBERS = 12, FORCE = 0x40 / 4, HEAVY = 0x58 / 4, DAMP = 0x60 / 4, GRAVITY = 0x6C / 4;      // two speeds and the inverse inertia come first
struct Fixed { uintptr_t site, machine, body; uint64_t i; double at[3]; float was[NUMBERS], heavy, gravity; };
static std::vector<Fixed> fixed;

static const uintptr_t* Bodies(uintptr_t site, uint64_t* n) {
    const uintptr_t sys = At<uintptr_t>(At<uintptr_t>(site + B->physics + 0x28) + 0x38);
    *n = At<uint64_t>(sys + 0x10);
    return At<uintptr_t*>(sys + 0x20);
}
static float* Motion(uintptr_t body) { const uintptr_t m = At<uintptr_t>(body + MOTION); return m ? &At<float>(m) : nullptr; }
static void Fix(float* v) {
    for (size_t k = 0; k < NUMBERS; k++) v[k] = 0;
    v[HEAVY] = 0; v[GRAVITY] = 0;
}
static bool Find(uintptr_t site, const double at[3], float kg, float damp, Fixed* f) {
    __try {
        uint64_t n;
        const uintptr_t* list = Bodies(site, &n);
        if (n > 200000) return false;
        double best = 1.5;
        for (uint64_t i = 0; i < n; i++) {
            const uintptr_t b = list[i];
            if (!b || (b & 1)) continue;
            const double* p = &At<double>(b);
            const double d = std::sqrt((p[0] - at[0]) * (p[0] - at[0]) + (p[1] - at[1]) * (p[1] - at[1]) + (p[2] - at[2]) * (p[2] - at[2]));
            if (!(d < best)) continue;
            const float* v = Motion(b);
            if (!v || std::fabs(v[HEAVY] * kg - 1) > .01f || std::fabs(v[DAMP] - damp) > 1e-3f) continue;
            best = d;
            f->i = i; f->body = b;
        }
        return best < 1.5;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool Nail(Fixed* f) {
    __try {
        float* v = Motion(f->body);
        memcpy(f->at, (const void*)f->body, sizeof f->at);
        memcpy(f->was, v, sizeof f->was);
        f->heavy = v[HEAVY]; f->gravity = v[GRAVITY];
        for (int k = 0; k < 6; k++) f->was[k] = 0;                 // let go again it does not fly off with a speed it once had
        Fix(v);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Held(uintptr_t m) { for (const Fixed& f : fixed) if (f.machine == m) return true; return false; }
bool Hold(uintptr_t site, uintptr_t m, const double at[3], float kg, float damp) {
    if (!B || !m || Held(m)) return B && m;
    Fixed f{};
    f.site = site; f.machine = m;
    if (!Find(site, at, kg, damp, &f) || !Nail(&f)) return false;
    fixed.push_back(f);
    return true;
}
static bool Still(const Fixed& f) {                                // that body is there yet
    uint64_t n;
    const uintptr_t* list = Bodies(f.site, &n);
    return f.i < n && list[f.i] == f.body && Motion(f.body);
}
static void Release(const Fixed& f) {
    __try {
        if (!Still(f)) return;
        float* v = Motion(f.body);
        memcpy(v, f.was, sizeof f.was);
        v[HEAVY] = f.heavy; v[GRAVITY] = f.gravity > 0 ? f.gravity : 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void LetGo(uintptr_t m) {
    for (size_t k = 0; k < fixed.size(); k++) if (fixed[k].machine == m) {
        const Fixed f = fixed[k];
        fixed.erase(fixed.begin() + (ptrdiff_t)k);
        Release(f);
        return;
    }
}
static bool Keep(Fixed& f) {
    __try {
        if (!Still(f)) return false;
        float* v = Motion(f.body);
        if (v[HEAVY] == 0 && v[GRAVITY] == 0) return true;
        if (v[GRAVITY] != 0) f.gravity = v[GRAVITY];
        Fix(v);
        memcpy((void*)f.body, f.at, sizeof f.at);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void KeepHeld(uintptr_t site) {
    if (!B) return;
    for (size_t k = fixed.size(); k-- > 0;) if (fixed[k].site != site || !Keep(fixed[k])) fixed.erase(fixed.begin() + (ptrdiff_t)k);
}
static Fixed hand;                                                 // the one that is pushed
bool Speed(uintptr_t site, uintptr_t m, const double at[3], float kg, float damp, double speed[3], double spin[3]) {
    if (!B || !m) return false;
    __try {
        if (hand.machine != m || hand.site != site || !Still(hand)) {
            hand = {};
            Fixed f{};
            if (!Find(site, at, kg, damp, &f)) return false;
            f.site = site; f.machine = m; hand = f;
        }
        const double* p = &At<double>(hand.body);
        const float* v = Motion(hand.body);
        if (std::fabs(p[0] - at[0]) + std::fabs(p[1] - at[1]) + std::fabs(p[2] - at[2]) > 1 || std::fabs(v[HEAVY] * kg - 1) > .01f) { hand = {}; return false; }
        for (int k = 0; k < 3; k++) { speed[k] = v[k]; spin[k] = v[4 + k]; }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { hand = {}; return false; }
}
bool Push(uintptr_t site, uintptr_t m, const double force[3], const double place[3], double turn) {
    if (!B || !m || hand.machine != m || hand.site != site || !std::isfinite(force[0] + force[1] + force[2] + turn)) return false;
    __try {
        if (!Still(hand)) return false;
        const double* p = &At<double>(hand.body);
        float* v = Motion(hand.body);
        const double r[3] = { place[0] - p[0], place[1] - p[1], place[2] - p[2] };
        const double t[3] = { r[1] * force[2] - r[2] * force[1], r[2] * force[0] - r[0] * force[2] + turn, r[0] * force[1] - r[1] * force[0] };
        for (int k = 0; k < 3; k++) { v[FORCE + k] += (float)force[k]; v[FORCE + 3 + k] += (float)t[k]; }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Lies(uintptr_t site, uintptr_t m, const double at[3], float kg, float damp, Lying* l) {
    double v[3], w[3];
    if (!Speed(site, m, at, kg, damp, v, w)) return false;
    __try {
        memcpy(l->at, (const void*)hand.body, sizeof l->at);
        memcpy(l->turned, (const void*)(hand.body + 0x20), sizeof l->turned);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool Asleep(const float* motion) { return *(const uint32_t*)&motion[0x70 / 4] == 0xFFFFFFFF; }      // its place among those that are awake
// What has lain still for a while the physics leaves out. The game's own routine that gives a body a speed wakes it. It wants the body's
// number: the lower 23 bits of that are its place in the list, so a number that is none is noticed
static bool Wake(uintptr_t site, const Fixed& f) {
    const uint32_t id = At<uint32_t>(f.body + 0x80);
    if ((id & 0x7FFFFF) != f.i || !Still(f)) return false;
    alignas(16) const float v[4] = { 0, .02f, 0, 0 };
    Fn<void (*)(uintptr_t, uint32_t, const float*)>(B->body_speed)(site + B->physics, id, v);
    return !Asleep(Motion(f.body));
}
bool Stir(uintptr_t site, uintptr_t m, const double at[3], float kg, float damp) {
    double v[3], w[3];
    if (!Speed(site, m, at, kg, damp, v, w)) return false;
    __try { return Asleep(Motion(hand.body)) && Wake(site, hand); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Lay(uintptr_t site, uintptr_t m, const double at[3], float kg, float damp, const Lying& l) {
    double v[3], w[3];
    const float* q = l.turned;
    if (std::fabs(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3] - 1) > .01f || !std::isfinite(l.at[0] + l.at[1] + l.at[2]) || !Speed(site, m, at, kg, damp, v, w)) return false;
    __try {
        float* n = Motion(hand.body);
        if (Asleep(n) && !Wake(site, hand)) return false;           // asleep the physics would not notice
        memcpy((void*)hand.body, l.at, sizeof l.at);
        memcpy((void*)(hand.body + 0x20), l.turned, sizeof l.turned);
        for (int k = 0; k < 3; k++) n[k] = n[4 + k] = 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void ForgetHeld() { fixed.clear(); hand = {}; }
}
