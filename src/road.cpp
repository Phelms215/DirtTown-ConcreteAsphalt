#include "road.h"
#include "company.h"
#include "host.h"
#include "mix/paving.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

using namespace host;
namespace road {
constexpr double DONE = .85, BROKEN = .70, NEAR_BY = 80;           // shares of a stretch that are covered; m from the player
static const char* const PAVED = "road.asphalt.";
struct Stretch { PlanPiece p, a, b; double wide, m; };
static std::vector<Stretch> all;
static unsigned plan = ~0u;
static size_t turn = 0;
static int gravel = -1;
constexpr size_t STRIP = 10000;                                    // cells: .05 ms, and round a map of a kilometre in half a minute
static size_t scanned = 0, black = 0;

void Open() {
    all.clear(); plan = ~0u; turn = 0; scanned = black = 0;
    gravel = game::Material(site, "gravel");
}
static void Read() {
    if (planner->Changes() == plan) return;
    plan = planner->Changes();
    std::vector<PlanPiece> v((size_t)std::max(0, planner->Pieces("road.", nullptr, 0)));
    const int n = v.empty() ? 0 : planner->Pieces("road.", v.data(), (int)v.size());
    v.resize((size_t)std::clamp(n, 0, (int)v.size()));
    all.clear();
    double built = 0;
    for (const PlanPiece& p : v) {
        Stretch s{ p, {}, {}, planner->Option(&p, "width"), 0 };
        if (!p.ends[0] || !planner->Piece(p.ends[0], &s.a) || !planner->Piece(p.ends[1], &s.b) || !(s.wide > 0)) continue;
        s.m = std::hypot(s.a.at[0] - s.b.at[0], s.a.at[2] - s.b.at[2]);
        if (s.m < .05) continue;
        if (p.state == PLAN_BUILT) built += s.m;
        all.push_back(s);
    }
    company::Roads(built);
}
static void Lots() {                                               // a strip of the map each tick: any paver's asphalt counts, not only ours
    if (land.asphalt < 0 || !company::Playing()) return;
    const size_t all_cells = game::Cells(site);
    black += game::Topped(site, scanned, STRIP, land.asphalt);
    scanned += STRIP;
    if (scanned < all_cells) return;
    company::Asphalt((double)black * land.cell * land.cell);
    scanned = black = 0;
}
void Tick() {                                                      // one stretch at a time
    Lots();
    if (!planner || ticks % 10 || !*planner->Map()) return;
    Read();
    for (size_t looked = 0; looked < all.size(); looked++) {
        const Stretch& s = all[turn++ % all.size()];
        const double x = (s.a.at[0] + s.b.at[0]) / 2, z = (s.a.at[2] + s.b.at[2]) / 2;
        if (std::hypot(x - me[0], z - me[2]) > NEAR_BY + s.m / 2) continue;
        const int paved[] = { land.asphalt, land.concrete }, any[] = { gravel, land.asphalt, land.concrete };
        const bool top = !strncmp(s.p.type, PAVED, strlen(PAVED));
        const double yaw = std::atan2(s.b.at[0] - s.a.at[0], s.b.at[2] - s.a.at[2]);
        const double done = mix::Paved(land, { x, z, yaw, s.wide * .45, s.m / 2 }, top ? paved : any, top ? 2 : 3);
        if (s.p.state != PLAN_BUILT && done > DONE) {
            planner->SetState(s.p.id, PLAN_BUILT);
            if (std::none_of(all.begin(), all.end(), [&](const Stretch& o) { return o.p.id != s.p.id && o.p.state != PLAN_BUILT; })) ml->Toast("The road is finished");
        } else if (s.p.state == PLAN_BUILT && done < BROKEN) {
            planner->SetState(s.p.id, PLAN_DAMAGED);
            ml->Toast("The road is broken up here");
        }
        return;
    }
}
}
