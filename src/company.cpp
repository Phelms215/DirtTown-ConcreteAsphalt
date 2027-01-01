#include "company.h"
#include "host.h"
#include "../third_party/economy/economy.h"
#include <algorithm>
#include <cstdio>

namespace company {
static const EconomyApi* economy = nullptr;
static const char* const PADS = "pad_m2";
static const char* const ROADS = "road_m";
static const char* const CURBS = "curb_m";
static const char* const LOTS = "asphalt_m2";
bool Playing() { return economy && economy->Founded(); }
void Paid(uintptr_t machine) { if (economy && machine) economy->Paid(machine); }

void Join() {
    economy = EconomyBind();
    if (!economy) return;
    const EconomyItem items[] = {
        { CONCRETE, "Concrete, m3", "Filled into the mixer truck at a batch plant.", nullptr, "mix", 160 },
        { ASPHALT, "Hot asphalt, m3", "Loaded into any dump truck, or into the paver, at a batch plant.", nullptr, "mix", 220 } };
    for (EconomyItem i : items) {
        if (economy->Price(i.id) >= 0) i.price = -1;               // a file of prices, or the player's own, goes before ours
        economy->Item(&i);
    }
    economy->Counts(PADS);
    economy->Counts(ROADS);
    economy->Counts(CURBS);
    economy->Counts(LOTS);
}
bool WindowOpen() { return economy && economy->IsOpen(); }
double Affords(const char* what, double most) {
    if (!Playing()) return most;
    const double price = economy->Price(what);
    return price > 0 ? std::clamp(economy->Money() / price, 0., most) : most;
}
void Charge(const char* what, double m3) {
    if (!Playing() || !(m3 > 1e-6) || !(economy->Price(what) > 0)) return;
    const std::string why = host::Says("%.1f m3 of %s", m3, what == CONCRETE ? "concrete" : "hot asphalt");
    if (!economy->Charge(what, m3, why.c_str())) host::ml->Log(host::MOD, "could not charge %s", why.c_str());
}
void Slabs(double m2) { if (economy) economy->Measure(PADS, m2); }
void Curbs(double m) { if (economy) economy->Measure(CURBS, m); }
void Asphalt(double m2) { if (economy) economy->Measure(LOTS, m2); }
void Roads(double m) { if (economy) economy->Measure(ROADS, m); }

void Keep(uintptr_t machine, double m3, double age) {
    const uint32_t tag = economy ? economy->Tag(machine) : 0;
    if (tag) economy->SetNote(tag, "concrete", m3 > 0 ? host::Says("%.4f %.0f", m3, age).c_str() : "");
}
bool Kept(uintptr_t machine, double* m3, double* age) {
    char s[64] = "";
    const uint32_t tag = economy ? economy->Tag(machine) : 0;
    return tag && economy->Note(tag, "concrete", s, sizeof s) && sscanf_s(s, "%lf %lf", m3, age) == 2;
}
void KeepMix(uintptr_t machine, double m3, double age, bool back) {
    const uint32_t tag = economy ? economy->Tag(machine) : 0;
    if (tag) economy->SetNote(tag, "hot_mix", m3 > 0 ? host::Says("%.4f %.0f %d", m3, age, back).c_str() : "");
}
bool KeptMix(uintptr_t machine, double* m3, double* age, bool* back) {
    char s[64] = "";
    int b = 0;
    const uint32_t tag = economy ? economy->Tag(machine) : 0;
    const bool ok = tag && economy->Note(tag, "hot_mix", s, sizeof s) && sscanf_s(s, "%lf %lf %d", m3, age, &b) == 3;
    *back = b != 0;
    return ok;
}
}
