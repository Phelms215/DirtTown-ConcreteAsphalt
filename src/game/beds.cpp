// A bed is a small ground of its own: 0x108 its size in cells, 0x118 how large one is, 0x128 the cells, as the ground's; 0x190 the m3 of
// each material that lies in no cell; 0x20, 0x30 and 0x40 its three axes, 0x60 where
// it is, 0x110 where its first cell begins. When a bed is tipped far enough its load becomes rolling rock, which
// is in no cell, in about a second. What is still in it when it is let down lies in the cells again
#include "inside.h"
#include <algorithm>
#include <cmath>

namespace game {
constexpr size_t BED = 0x340, CELL = 32;
static bool Ready() {
    static const bool ready = B && Matches(ml->game, B->bed_owner) && Matches(ml->game, B->bed_lay);
    static bool said = false;
    if (!ready && !said) { said = true; ml->Log(mod, "the beds of trucks cannot be reached: hot asphalt goes straight into the paver"); }
    return ready;
}
size_t Beds(uintptr_t site) {
    if (!Ready()) return 0;
    const uint64_t n = At<uint64_t>(site + B->beds + 8);
    return n < 10000 ? (size_t)n : 0;
}
uintptr_t BedOwner(uintptr_t site, size_t bed) {
    if (bed >= Beds(site)) return 0;
    __try { return Fn<uintptr_t (*)(uintptr_t, uint32_t)>(B->bed_owner)(site, (uint32_t)bed); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
struct Raw { double at[3]; float x[3], y[3], z[3], from[2]; int nx, nz; float d[2]; const uint8_t* cells; const double* dust; size_t dusts; };
static bool Find(uintptr_t site, size_t bed, Raw* r) {
    if (bed >= Beds(site)) return false;
    __try {
        const uintptr_t b = At<uintptr_t>(site + B->beds) + bed * BED;
        if (!At<uint8_t>(b)) return false;
        *r = { { At<double>(b + 0x60), At<double>(b + 0x68), At<double>(b + 0x70) }, { At<float>(b + 0x20), At<float>(b + 0x24), At<float>(b + 0x28) }, { At<float>(b + 0x30), At<float>(b + 0x34), At<float>(b + 0x38) },
            { At<float>(b + 0x40), At<float>(b + 0x44), At<float>(b + 0x48) }, { At<float>(b + 0x110), At<float>(b + 0x114) }, At<int>(b + 0x108), At<int>(b + 0x10C), { At<float>(b + 0x118), At<float>(b + 0x11C) }, At<const uint8_t*>(b + 0x128), At<const double*>(b + 0x190), (size_t)At<uint64_t>(b + 0x198) };
        return r->nx > 0 && r->nz > 0 && r->nx <= 512 && r->nz <= 512 && r->cells && At<uint64_t>(b + 0x130) == (uint64_t)r->nx * (uint64_t)r->nz
            && r->d[0] > .001f && r->d[0] < 5 && r->d[1] > .001f && r->d[1] < 5 && r->dusts <= 64;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool Copy(void* to, const void* from, size_t n) { __try { memcpy(to, from, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
bool ReadBed(uintptr_t site, size_t bed, mix::Bed* out) {
    Raw r{};
    *out = {};
    if (!Find(site, bed, &r)) return false;
    std::vector<uint8_t> raw((size_t)r.nx * (size_t)r.nz * CELL);
    if (!Copy(raw.data(), r.cells, raw.size())) return false;
    out->nx = r.nx; out->nz = r.nz; out->dx = r.d[0]; out->dz = r.d[1];
    const auto One = [](const float* a) { return std::fabs((double)a[0] * a[0] + (double)a[1] * a[1] + (double)a[2] * a[2] - 1) < .01; };
    out->placed = One(r.x) && One(r.y) && One(r.z) && std::isfinite(r.at[0] + r.at[1] + r.at[2]) && std::fabs(r.from[0]) < 50 && std::fabs(r.from[1]) < 50;
    if (out->placed) {
        for (int i = 0; i < 3; i++) { out->at[i] = r.at[i]; out->x[i] = r.x[i]; out->y[i] = r.y[i]; out->z[i] = r.z[i]; }
        out->from[0] = r.from[0]; out->from[1] = r.from[1];
        out->tilt = std::acos(std::min(std::max((double)r.y[1], -1.), 1.)) * 57.29578;
    }
    out->cells.resize(raw.size() / CELL);
    for (size_t i = 0; i < out->cells.size(); i++) {
        mix::BedCell& c = out->cells[i];
        memcpy(&c.base, &raw[i * CELL], 4); memcpy(c.mat, &raw[i * CELL + 0xC], 4); memcpy(c.thick, &raw[i * CELL + 0x10], 16);
        for (float t : c.thick) if (!(t >= 0 && t < 100)) return false;
    }
    if (r.dusts && r.dust) { out->dust.resize(r.dusts); if (!Copy(out->dust.data(), r.dust, r.dusts * 8)) out->dust.clear(); }
    return true;
}
static bool Lay(uintptr_t site, uint32_t bed, const void* record) {
    __try { return Fn<bool (*)(uintptr_t, uint32_t, const void*)>(B->bed_lay)(site, bed, record); } __except (EXCEPTION_EXECUTE_HANDLER) { ml->Log(mod, "laying a load in a bed failed"); return false; }
}
bool LayBed(uintptr_t site, size_t bed, const mix::Bed& load) {
    Raw now{};
    if (!Find(site, bed, &now) || now.nx != load.nx || now.nz != load.nz || load.cells.size() != (size_t)now.nx * (size_t)now.nz) return false;
    const size_t kinds = (size_t)At<uint64_t>(site + B->materials + 8);
    if (!kinds || kinds > 64) return false;
    std::vector<uint8_t> raw(load.cells.size() * CELL);
    for (size_t i = 0; i < load.cells.size(); i++) {
        memcpy(&raw[i * CELL + 0xC], load.cells[i].mat, 4); memcpy(&raw[i * CELL + 0x10], load.cells[i].thick, 16);
        for (uint8_t m : load.cells[i].mat) if ((m & 31) >= kinds) return false;
    }
    std::vector<double> dust(load.dust);
    dust.resize(kinds);
    alignas(32) uint8_t record[0x140] = {};                        // as the reader of saves fills it
    const auto Set = [&](size_t at, uint64_t v) { memcpy(record + at, &v, 8); };
    const int none = -1;
    memcpy(record, &load.nx, 4); memcpy(record + 4, &load.nz, 4); memcpy(record + 0x58, &none, 4);
    Set(0x20, (uint64_t)raw.data()); Set(0x28, load.cells.size()); Set(0x30, load.cells.size());
    Set(0x88, (uint64_t)dust.data()); Set(0x90, kinds); Set(0x98, kinds);
    return Lay(site, (uint32_t)bed, record);
}
}
