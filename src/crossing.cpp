#include "crossing.h"
#include "host.h"
#include "parts.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

using namespace host;
namespace bridge = mix::bridge;
namespace crossing {
constexpr const char *TYPE = "concrete.bridge", *ROAD = "concrete.road";      // the last: our note on a piece, how high its road is
constexpr double BEHIND = 3.6, REACH = 1;                          // from the middle of an abutment's footing to where the road begins; how near a footing has to be to its place, m
static bool told = false;
static std::vector<PlanPiece> all;                                 // those of the plan that are not built
static unsigned plan = ~0u;

static double Side(const PlanPiece& p, double side, double along, bool x) { const double c = std::cos(p.yaw), s = std::sin(p.yaw); return x ? p.at[0] + side * c + along * s : p.at[2] - side * s + along * c; }
static double Ground(const PlanPiece& p, double side, double along) { return planner->Ground(Side(p, side, along, true), Side(p, side, along, false)); }
static std::string Where(const PlanPiece& p) { return Says("%.2f %.2f %.3f %.0f %.0f %.0f %.2f %.2f", p.at[0], p.at[2], p.yaw, planner->Option(&p, "spans"), planner->Option(&p, "ends"), planner->Option(&p, "middle"), planner->Option(&p, "first"), planner->Option(&p, "last")); }
// The road keeps the height the banks had when it was planned, and each pier its columns: the player digs there afterwards
static bool Kept(const PlanPiece& p, double high[2], std::vector<int>* columns = nullptr) {
    char s[256] = "";
    if (!p.id || !planner->Note(p.id, ROAD, s, sizeof s)) return false;
    const std::string note = s, place = Where(p);
    if (note.rfind(place + " ", 0) != 0) return false;             // it was moved since
    const char* at = note.c_str() + place.size();
    char* end = nullptr;
    for (int i = 0; i < 2; i++) { high[i] = strtod(at, &end); if (end == at || !std::isfinite(high[i])) return false; at = end; }
    for (long v = strtol(at, &end, 10); columns && end != at; v = strtol(at, &end, 10)) { columns->push_back((int)v); at = end; }
    return true;
}
static bridge::Drawn Drawn(const PlanPiece& p) {
    const std::vector<int> spans = bridge::Row((int)std::lround(planner->Option(&p, "spans")), planner->Option(&p, "ends"), planner->Option(&p, "middle"));
    const double half = std::accumulate(spans.begin(), spans.end(), 0) / 2.;
    double high[2] = {};
    std::vector<int> columns;
    if (!Kept(p, high, &columns)) for (int e = 0; e < 2; e++) {
        double sum = 0;
        int n = 0;
        for (double side : { -2., 0., 2. }) if (const double y = Ground(p, side, (e ? 1 : -1) * (half + BEHIND)); std::isfinite(y)) { sum += y; n++; }
        high[e] = (n ? sum / n : p.at[1]) + planner->Option(&p, e ? "last" : "first");
    }
    return bridge::Draw(spans, high, [&](double side, double along) { return Ground(p, side, along); }, columns);
}
static std::string Steep(const bridge::Drawn& d) {
    const double rise = std::fabs(d.high[1] - d.high[0]);
    return std::fabs(d.slope) > bridge::GRADE ? Says("One bank is %.1f m higher than the other. Over %.0f m it may be %.1f m", rise, d.length, d.length * bridge::GRADE) : "";
}

// ---- what Planner asks
static int Faces(const PlanPiece* p, PlanFace* out, int most) {
    int n = 0;
    for (const bridge::Slab& b : bridge::Shape(Drawn(*p))) {
        const double c = std::cos(b.pitch), s = std::sin(b.pitch);
        const auto at = [&](int x, int y, int z) { const double v = y * b.half[1], w = z * b.half[2]; return PlanPoint{ b.at[0] + x * b.half[0], b.at[1] - p->at[1] + v * c + w * s, b.at[2] - v * s + w * c }; };
        static constexpr int SIDES[6][4][3] = { { { -1, 1, -1 }, { -1, 1, 1 }, { 1, 1, 1 }, { 1, 1, -1 } }, { { -1, -1, -1 }, { -1, -1, 1 }, { -1, 1, 1 }, { -1, 1, -1 } }, { { 1, -1, -1 }, { 1, -1, 1 }, { 1, 1, 1 }, { 1, 1, -1 } },
            { { -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, -1 }, { -1, 1, -1 } }, { { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 } }, { { -1, -1, -1 }, { -1, -1, 1 }, { 1, -1, 1 }, { 1, -1, -1 } } };
        const int sides = b.half[2] > 4 && b.half[0] < 1 ? 3 : b.half[0] < .9 ? 5 : 6;      // Planner takes 256: a beam shows its sides and its top, and nobody sees under a footing
        for (int i = 0; i < sides && n < most; i++, n++) for (int k = 0; k < 4; k++) out[n].p[k] = at(SIDES[i][k][0], SIDES[i][k][1], SIDES[i][k][2]);
    }
    return n;
}
static std::string Columns(const bridge::Drawn::Foot& f) {
    std::string s;
    if (f.tall) s = Says("%d of 2.5 m", f.tall);
    if (f.small_) s += std::string(s.empty() ? "" : " and ") + Says("%d of 1 m", f.small_);
    return s.empty() ? "no column" : s;
}
static int Facts(const PlanPiece* p, PlanFact* out, int most) {
    const bridge::Drawn d = Drawn(*p);
    int n = 0;
    const auto Add = [&](const std::string& title, const std::string& text) { if (n < most) { snprintf(out[n].title, sizeof out[n].title, "%s", title.c_str()); snprintf(out[n].text, sizeof out[n].text, "%s", text.c_str()); n++; } };
    Add("Bank to bank", Says("%.0f m", d.length));
    Add("Road", std::fabs(d.slope) < .002 ? "level" : Says("%.1f %% %s", std::fabs(d.slope) * 100, d.slope > 0 ? "up" : "down"));
    std::string row;
    for (int lng : d.spans) row += Says(row.empty() ? "%d" : " + %d", lng);
    if (d.spans.size() > 1) Add("Spans", row + " m");
    for (size_t i = 0; i < d.feet.size(); i++) {
        const bridge::Drawn::Foot& f = d.feet[i];
        const bool end = i == 0 || i + 1 == d.feet.size();
        const std::string deep = f.dig > .05 ? Says("dig %.1f m", f.dig) : f.dig < -.05 ? Says("fill %.1f m", -f.dig) : "on the ground";
        Add(i == 0 ? "First abutment" : end ? "Last abutment" : Says("Pier %d", (int)i), end ? deep : Columns(f) + ", " + deep);
    }
    return n;
}
static int Needs(const PlanPiece* p, PlanNeed* out, int most) {
    const bridge::Drawn d = Drawn(*p);
    int n = 0, tall = 0, small_ = 0;
    const auto Add = [&](const char* item, double amount) { if (amount > 0 && n < most) { snprintf(out[n].item, sizeof out[n].item, "%s", item); out[n++].amount = amount; } };
    for (const bridge::Drawn::Foot& f : d.feet) { tall += 2 * f.tall; small_ += 2 * f.small_; }
    const int panels = (int)std::lround(d.length / bridge::PANEL);
    Add("conc_footing", 2. * (double)d.feet.size()); Add("conc_abutment", 4); Add("conc_column", tall); Add("conc_column_short", small_); Add("conc_cap", 2. * (double)(d.spans.size() - 1));
    for (int lng : { 10, 15 }) Add(lng == 15 ? "conc_beam_15m" : "conc_beam_10m", 4. * (double)std::count(d.spans.begin(), d.spans.end(), lng));
    Add("conc_deck_panel", panels); Add("conc_barrier", panels); Add("conc_approach", 4);
    for (const mix::Kind& k : parts::Kinds()) if (k.item == "conc_deck_panel") Add("concrete_m3", panels * k.top[3]);
    return n;
}
static void Check() {
    std::vector<PlanPiece> v((size_t)std::max(0, planner->Pieces(TYPE, nullptr, 0)));
    v.resize((size_t)std::clamp(planner->Pieces(TYPE, v.data(), (int)v.size()), 0, (int)v.size()));
    for (const PlanPiece& p : v) if (const std::string no = Steep(Drawn(p)); !no.empty()) planner->Warn(p.id, no.c_str());
}
static void Tell() {
    told = true;
    const PlanSection section = { SECTION, "Concrete & Asphalt", 0xC8C4B8, Check };
    static const PlanOption SET[] = { { "spans", "Spans", "", 1, bridge::SPANS_MOST, 1, 2 }, { "ends", "First and last span", "m", 10, 15, 5, 10 }, { "middle", "Spans between", "m", 10, 15, 5, 10 },
        { "first", "First bank: still to fill", "m", 0, 6, .05, 0 }, { "last", "Last bank: still to fill", "m", 0, 6, .05, 0 } };
    PlanKind k = {};
    k.type = TYPE; k.title = "Bridge, 2 lanes"; k.about = "From bank to bank. Lay it along the road: its ends go where the ground is as high as the road, or say how much you will fill there. Then set the footings where it shows them, and the rest goes on top with a crane.";
    k.section = SECTION; k.shape = PLAN_THING; k.flags = PLAN_FREE; k.w = 8.6f; k.l = 27.2f; k.h = 2; k.options = SET; k.option_count = 5; k.facts = Facts; k.needs = Needs;
    if (!planner->Section(&section) || !planner->Tell(&k)) { ml->Log(MOD, "Planner did not take the bridge: its own lines in this log say why"); return; }
    if (planner->version < 3) return;                              // an older Planner shows it as a box
    PlanForm f = {};
    f.size = sizeof f; f.type = TYPE; f.color = 0xC8C4B8; f.faces = Faces;
    planner->Form(&f);
}

// ---- what the plan has to do with the ground
void Open() { all.clear(); plan = ~0u; }
static void Read() {
    if (plan == planner->Changes()) return;
    all.resize((size_t)std::max(0, planner->Pieces(TYPE, nullptr, 0)));
    all.resize((size_t)std::clamp(planner->Pieces(TYPE, all.data(), (int)all.size()), 0, (int)all.size()));
    std::erase_if(all, [](const PlanPiece& p) { return p.state == PLAN_BUILT; });
    for (const PlanPiece& p : all) if (double high[2]; !Kept(p, high)) {
        const bridge::Drawn d = Drawn(p);
        std::string note = Where(p) + Says(" %.3f %.3f", d.high[0], d.high[1]);
        for (const bridge::Drawn::Foot& f : d.feet) note += Says(" %d", f.tall * 10 + f.small_);
        planner->SetNote(p.id, ROAD, note.c_str());
    }
    plan = planner->Changes();
}
bool Told() { return told; }
static bool Ready() { return planner && told && *planner->Map(); }
void Tick() {
    if (!planner) return;
    if (!told) Tell();
    if (ticks % 60 != 31 || !Ready()) return;
    Read();
    if (all.empty()) return;
    const parts::Roads& now = parts::Bridges();
    for (const bridge::Whole& w : bridge::Bridges(now.ups, now.spans, ground.sets)) if (w.Open() && w.barriers == w.barriers_of) for (const PlanPiece& p : all) {
        const double half = Drawn(p).length / 2, ax = Side(p, 0, -half, true), az = Side(p, 0, -half, false), bx = Side(p, 0, half, true), bz = Side(p, 0, half, false);
        const auto Is = [&](const double* from, const double* to) { return std::hypot(from[0] - ax, from[2] - az) < 2 && std::hypot(to[0] - bx, to[2] - bz) < 2; };
        if (Is(w.from, w.to) || Is(w.to, w.from)) planner->SetState(p.id, PLAN_BUILT);
    }
}
struct Spot { const PlanPiece* p = nullptr; double x = 0, z = 0, bottom = 0; };
static Spot Near(double x, double z) {
    Spot best;
    double off = REACH;
    if (!Ready()) return best;
    Read();
    for (const PlanPiece& p : all) if (std::hypot(p.at[0] - x, p.at[2] - z) < 60) for (const bridge::Drawn::Foot& f : Drawn(p).feet) for (double side : { -bridge::PAIR / 2, bridge::PAIR / 2 }) {
        const double px = Side(p, side, f.along, true), pz = Side(p, side, f.along, false);
        if (const double d = std::hypot(px - x, pz - z); d < off) { off = d; best = { &p, px, pz, f.bottom }; }
    }
    return best;
}
bool Footing(double at[3], double* yaw) {
    const Spot s = Near(at[0], at[2]);
    if (!s.p) return false;
    at[0] = s.x; at[2] = s.z; *yaw = mix::Square(*yaw, s.p->yaw);
    return true;
}
std::string Deeper(const double at[3], double ground_) {
    const Spot s = Near(at[0], at[2]);
    const double off = s.p ? ground_ - s.bottom : 0;
    return off > .25 ? Says("The plan has this footing %.1f m deeper. Dig, then set it down again", off) : off < -.25 ? Says("The plan has this footing %.1f m higher. Fill it up, then set it down again", -off) : "";
}
}
