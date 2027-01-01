#include "lines.h"
#include "company.h"
#include "crossing.h"
#include "parts.h"
#include "pieces.h"
#include "work.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <utility>

using namespace host;
namespace paint = mix::paint;
namespace lines {
constexpr double AHEAD = 1.28, NOZZLE = .62, BARS = -.86, BAR_HIGH = 1.0;      // m: from the player to the middle of the striper; on it, the nozzle and the grips
constexpr double SEEN = 220, FULL = 20, FOLLOWS = .7;              // m one sees them; liters a new one comes with, of each color; how far off a line one may be and still follow it
constexpr size_t MOST = 1500;                                      // pieces in one picture
constexpr unsigned LOADS = 900;                                    // ticks until all of a bridge stands again after a map was opened
static const char* const LINE = "concrete.line.";
static const char* const COLOR[] = { "white", "yellow" };
static paint::Paint all;
struct Tank { double at[3]; double l[2]; unsigned seen; bool mine = false; };      // mine: of the one in the hands
static std::vector<Tank> tanks;
static std::vector<paint::Flat> seen;
static std::vector<paint::Paint::Arrow> arrows;                    // near ones
static struct { unsigned at = 0, changes = ~0u; double x = 0, z = 0; bool more = false; } looked;
static int white = -1, yellow = -1, fits = -1, cut = -1, body = -1, arrow[paint::MARKS - paint::LINES];
static unsigned changes = 0;                                       // of the tanks
// what the player is at
static struct {
    int kind = paint::EDGE;
    bool follow = true, locked = false, on = false;
    paint::Guide guide;
    mix::Course of;                                                // the line of the plan whose kind was taken last
    unsigned last = 0, since = 0;
    bool was = false, held = false;                                // the turn key
    double done = 0;                                               // of an arrow, seconds
    bool ok = false, ends = false;                                 // ends: the planned line does, here
    double nozzle[3] = {}, before[2] = {};
    bool first = true;
    Pose pose{};
    paint::Mark mark;
} now;
// the plan
struct Stretch { PlanPiece p; paint::Planned way; };
static std::vector<Stretch> stretches;
static std::vector<paint::Planned> planned;
static std::vector<paint::Road> roads;
static unsigned plan = ~0u, read_at = 0;
static size_t turn = 0;
static bool told = false;

// ---- the road
struct Under { double high = paint::GONE; bool hard = false; };
static Under Deck(double x, double z) {
    static mix::bridge::Ups some;                                  // the parts round here. Good for this tick only
    static unsigned at = ~0u; static double from[2];
    const parts::Roads& now_ = parts::Bridges();
    if (at != ticks || std::hypot(from[0] - x, from[1] - z) > 6) {
        some.clear(); at = ticks; from[0] = x; from[1] = z;
        for (const mix::bridge::Stood& o : now_.ups) if (std::hypot(o.p->foot[0] - x, o.p->foot[2] - z) < 15) some.push_back(o);
    }
    mix::bridge::Road r;
    if (some.empty() || !mix::bridge::RoadAt(some, x, z, -1e9, 1e9, &r)) return { ticks < LOADS || host::Waiting() ? paint::WAIT : paint::GONE, false };
    const mix::bridge::Stood& o = some[r.part];
    return { r.high, o.k->top[3] <= 0 || (o.p->m3 > o.k->top[3] - .02 && o.p->age >= ground.sets) };
}
static double Paved(double x, double z) {                          // the top of the road in this cell, also when dirt lies on it
    mix::Layer in[4];
    float base;
    if (!land.Get(x, z, in, &base)) return paint::GONE;
    double y = base, top = paint::GONE;
    for (const mix::Layer& l : in) { y += l.thick; if (l.thick > .001f && l.material >= 0 && (l.material == land.asphalt || l.material == land.concrete)) top = y; }
    return top;
}
static double High(double x, double z, bool deck) { return deck ? Deck(x, z).high : Paved(x, z); }
static double Even(double x, double z, bool deck) {                // between the middles of four cells, as the ground is drawn
    if (deck) return Deck(x, z).high;
    const double c = land.cell, fx = x / c - .5, fz = z / c - .5, ix = std::floor(fx), iz = std::floor(fz);
    double sum = 0, n = 0;
    for (int i = 0; i < 4; i++) {
        const double w = (i & 1 ? fx - ix : 1 - fx + ix) * (i & 2 ? fz - iz : 1 - fz + iz), y = w > 1e-6 ? Paved((ix + (i & 1) + .5) * c, (iz + (i >> 1) + .5) * c) : paint::GONE;
        if (y > paint::GONE) { sum += w * y; n += w; }
    }
    return n > .2 ? sum / n : paint::GONE;
}
static std::string Refuses(double x, double z, bool* deck) {       // "" when paint holds there
    const Under d = Deck(x, z);
    *deck = std::fabs(d.high - (me[1] - .95)) < 1;
    if (*deck) return d.hard ? "" : "The concrete on the deck is not hard yet";
    const int on = mix::On(land, land.Cell(x, z));
    if (ground.WetAt(ground.CellAt(x, z))) return "The concrete is still wet";
    return on >= 0 && (on == land.asphalt || on == land.concrete) ? "" : "Paint only holds on asphalt and on hard concrete";
}

// ---- the paint in each striper
static Tank& TankAt(const double at[3], bool same) {               // same: it was in the hands a tick ago
    Tank* best = nullptr;
    for (Tank& t : tanks) if (t.mine && same) return t; else t.mine = false;
    double least = 6;
    for (Tank& t : tanks) if (const double d = std::hypot(t.at[0] - at[0], t.at[1] - at[1], t.at[2] - at[2]); d < least) { least = d; best = &t; }
    if (!best) { tanks.push_back({ { at[0], at[1], at[2] }, { FULL, FULL }, ticks }); best = &tanks.back(); changes++; }
    best->mine = true;
    return *best;
}
static void Tanks() {                                              // where they are now. Each striper keeps the one that was nearest
    std::vector<Tank> was;
    was.swap(tanks);
    const int hand = game::Carried(site);
    for (const size_t i : game::Pieces(site)) {
        Pose p;
        if (pieces::KindOf(i) != pieces::STRIPER || !game::RockAt(site, i, &p)) continue;
        auto best = was.end(); double least = 6;
        for (auto t = was.begin(); t != was.end(); ++t) if (const double d = t->mine && (int)i == hand ? -1 : std::hypot(t->at[0] - p.at[0], t->at[1] - p.at[1], t->at[2] - p.at[2]); d < least) { least = d; best = t; }
        Tank t{ { p.at[0], p.at[1], p.at[2] }, { FULL, FULL }, ticks };
        if (best != was.end()) { t.l[0] = best->l[0]; t.l[1] = best->l[1]; t.mine = best->mine; was.erase(best); } else changes++;
        tanks.push_back(t);
    }
    for (const Tank& t : was) if (ticks - t.seen < 1200) tanks.push_back(t);      // not there yet, or gone
}
static Tank* Before() {                                            // the striper the player stands at and looks at
    Tank* best = nullptr;
    double least = 1.9;
    for (Tank& t : tanks) {
        const double dx = t.at[0] - me[0], dz = t.at[2] - me[2], d = std::hypot(dx, dz);
        if (t.seen == ticks - ticks % 6 && d < least && std::fabs(t.at[1] - me[1]) < 2 && dx * ahead[0] + dz * ahead[1] > .3 * d) { least = d; best = &t; }
    }
    return best;
}
void Pail(int kind, HandHeld* h) {
    const int color = kind == pieces::YELLOW_PAINT;
    Tank* t = Before();
    const std::string title = pieces::Title(kind);
    if (!t) { Card(title.c_str(), "For the line striper: put that down and stand next to it", nullptr); return; }
    const bool room = t->l[color] <= paint::TANK - paint::PAIL + .01;
    Card(title.c_str(), Says("%.0f L of %s in the striper", t->l[color], COLOR[color]) + (room ? "" : ". There is no room for a whole pail yet"), room ? "Pour it in" : nullptr);
    if (!room || !h->work_pressed || !work::Ready()) return;
    t->l[color] = std::min(paint::TANK, t->l[color] + paint::PAIL); changes++;
    pieces::UseUp();
    work::Changed();
}

// ---- pushing it
void LetGo() { all.Lift(); now.on = false; now.locked = false; now.guide = {}; now.done = 0; now.last = 0; now.of = {}; }
static std::string Follows() {
    const paint::Guide& g = now.guide;
    if (!now.follow) return "By hand. Hold the turn key to follow a road or a line";
    if (g.what == paint::Guide::PLAN) return g.kind == now.kind ? "Follows the line of the plan" : Says("Follows the plan. It wants: %s", paint::LOOKS[g.kind].title);
    if (g.what == paint::Guide::NOTHING) return "Nothing to follow here: no planned road or line, and no painted one";
    return now.kind == paint::STOP ? "Goes straight across the road" : std::fabs(g.beside) < .01 ? "Follows the middle of the road" : Says("Keeps %.2f m to the %s of it", std::fabs(g.beside), (g.beside > 0) != g.back ? "right" : "left");
}
static void Steer(double* x, double* z, double* yaw, bool key) {             // from where the nozzle is to where it paints
    const bool mark = now.kind >= paint::LINES, wipe = now.kind == paint::WIPE;
    if (!now.follow || wipe) { now.guide = {}; return; }
    mix::Dot to;
    double way;
    bool past = false;
    now.ends = false;
    const bool keeps = now.locked && now.guide.At(*x, *z, FOLLOWS, &to, &way, &past) && std::cos(way - *yaw) > .3 && (key || !past);
    if (!now.on && !keeps && ticks % 4 == 0) {
        now.locked = false;
        now.guide = now.kind == paint::STOP ? paint::Across(*x, *z, *yaw, roads, all) : paint::Find(*x, *z, *yaw, planned, roads, all);
        // the line of the plan says what it is to be, once. The player may take another then
        if (const paint::Guide& g = now.guide; g.what == paint::Guide::PLAN && g.kind != paint::STOP && (now.of.p.empty() || std::hypot(now.of.p[0].x - g.way.p[0].x, now.of.p[0].z - g.way.p[0].z) > .01 || now.of.p.size() != g.way.p.size()) && !mark) { now.of = g.way; now.kind = g.kind; }
    }
    if (now.guide.At(*x, *z, mark ? 9 : FOLLOWS, &to, &way, now.locked ? &past : nullptr) && std::cos(way - *yaw) > .3) { *yaw = way; if (!mark) { *x = to.x; *z = to.z; } now.ends = past && now.guide.what == paint::Guide::PLAN; }
    else if (!now.on) now.guide = {};
}
static void Keys(bool key) {                                       // a tap: the next line. Held: follow or not
    if (key && !now.was) { now.since = ticks; now.held = false; }
    if (key && !now.held && ticks - now.since > 24) { now.held = true; now.follow = !now.follow; now.locked = false; now.guide = {}; ml->Toast(now.follow ? "It follows the plan, a road or a line" : "It goes where you push it"); }
    if (!key && now.was && !now.held && !now.on) { now.kind = (now.kind + 1) % paint::KINDS; now.done = 0; if (now.kind >= paint::STOP) { now.guide = {}; now.locked = false; } }
    now.was = key;
}
static std::string Spray(Tank& t, const std::string& why, bool deck, double x, double z, double yaw, bool key) {      // a line, or taking one off. What to say about it
    const paint::Look& line = paint::LOOKS[now.kind];
    double& left = t.l[line.yellow];
    if (now.kind == paint::WIPE) {
        all.Lift();
        const double d = std::hypot(x - now.before[0], z - now.before[1]);
        if (key && !now.first && d > .03 && d < 2) { if (all.Wipe({ now.before[0], now.before[1] }, { x, z }, .2, 0, true) > 0) now.done = 1; now.before[0] = x; now.before[1] = z; }
        if (!key || now.first || d >= 2) { now.before[0] = x; now.before[1] = z; if (!key) now.done = 0; }
        now.first = false; now.on = key;
        return key ? now.done > 0 ? "The paint comes off" : "Walk along a line, and it comes off" : "Takes off what is painted, where you walk";
    }
    const double per = paint::Liters(now.kind, 1);
    const std::string has = Says("%.1f L of %s, enough for %.0f m", left, COLOR[line.yellow], left / per);
    if (!key || !why.empty() || left <= 0 || now.ends) {
        if (all.Down()) all.Lift();
        now.on = false;
        return !why.empty() ? why : now.ends ? "The line of the plan ends here" : left <= 0 ? Says("The %s paint is used up. Put the striper down and pour a pail in", COLOR[line.yellow]) : has;
    }
    static bool on_deck = false;
    if (all.Down() && on_deck != deck) all.Lift();
    if (!all.Down()) { all.Begin(now.kind, deck, x, z, yaw); on_deck = deck; now.on = now.locked = true; }
    else {
        const double m = all.To(x, z);
        left = std::max(0., left - per * m);
        if (m > 0) changes++;
        const double d = std::hypot(x - now.before[0], z - now.before[1]);
        if (m <= 0 && d > 1) { all.Lift(); ml->Log(MOD, "the striper jumped %.1f m while it painted at %.1f %.1f: the line begins anew", d, x, z); }
        else if (m <= 0) return has;                               // not far enough yet
    }
    now.before[0] = x; now.before[1] = z;
    return has;
}
static std::string Arrow(Tank& t, std::string why, double x, double z, double yaw, bool key, bool* deck) {
    const double s = std::sin(yaw), c = std::cos(yaw), use = paint::Liters(now.kind, 0);
    now.mark = { now.kind, *deck, x + s * 1.7, z + c * 1.7, yaw };
    now.on = false;
    for (const double at : { -.5, 0., .5 }) { bool d; if (const std::string no = Refuses(now.mark.x + s * at * paint::ARROW, now.mark.z + c * at * paint::ARROW, &d); why.empty() && !no.empty()) why = no; else if (d != *deck && why.empty()) why = "It would lie across the end of the bridge"; }
    for (const paint::Paint::Arrow& a : all.marks) if (why.empty() && std::hypot(a.m.x - now.mark.x, a.m.z - now.mark.z) < 1.5) why = "There is an arrow already";
    if (why.empty() && t.l[0] < use) why = "The white paint is used up. Put the striper down and pour a pail in";
    now.ok = why.empty();
    if (!key || !now.ok) { now.done = 0; return now.ok ? Says("%.1f L of white. An arrow takes %.1f", t.l[0], use) : why; }
    if (now.done < 0) return "Done. Let go, and go on to the next one";
    if ((now.done += 1 / 60.) < 1.5) return Says("Painting, %.0f %%", now.done / 1.5 * 100);
    all.Put(now.mark); t.l[0] -= use; changes++;
    now.done = -1;
    return "Done";
}
void Push(HandHeld* h) {
    const bool same = now.last && ticks - now.last <= 2;
    if (!same) { const int kind = now.kind; const bool follow = now.follow; LetGo(); now = {}; now.kind = kind; now.follow = follow; now.was = h->smooth_held != 0; now.held = true; }
    now.last = ticks;
    Keys(h->smooth_held != 0);
    double yaw = std::atan2(ahead[0], ahead[1]), x = me[0] + ahead[0] * (AHEAD + NOZZLE), z = me[2] + ahead[1] * (AHEAD + NOZZLE);
    const bool key = h->work_held && work::Ready();
    Steer(&x, &z, &yaw, key);
    bool deck = false;
    const std::string why = Refuses(x, z, &deck);
    Tank& tank = TankAt(h->at.at, same);
    for (int i = 0; i < 3; i++) tank.at[i] = h->at.at[i];
    tank.seen = ticks;
    const bool mark = now.kind >= paint::LINES && now.kind < paint::MARKS;
    if (mark && all.Down()) all.Lift();
    const std::string state = mark ? Arrow(tank, why, x, z, yaw, key, &deck) : Spray(tank, why, deck, x, z, yaw, key);
    // it stands on the road, as steep as that is
    const double s = std::sin(yaw), c = std::cos(yaw), fx = x - s * NOZZLE, fz = z - c * NOZZLE;
    const auto floor = [&](double at) { const double g = deck ? Deck(fx + s * at, fz + c * at).high : (double)game::Ground(site, fx + s * at, fz + c * at); return std::fabs(g) < 1e8 ? g : me[1] - .95; };
    const double back = floor(-.3), front = floor(.45), pitch = std::atan2(std::clamp(front - back, -.3, .3), .75), y = back + .3 * std::tan(pitch);
    Pose p = Upright(fx, y, fz, yaw);
    p.z[0] = (float)(s * std::cos(pitch)); p.z[1] = (float)std::sin(pitch); p.z[2] = (float)(c * std::cos(pitch));
    p.y[0] = (float)(-s * std::sin(pitch)); p.y[1] = (float)std::cos(pitch); p.y[2] = (float)(-c * std::sin(pitch));
    now.pose = p; now.nozzle[0] = x; now.nozzle[1] = y + NOZZLE * std::sin(pitch); now.nozzle[2] = z;
    const float* axis[3] = { h->at.x, h->at.y, h->at.z };
    for (int e = 0; e < 2; e++) {                                  // the hands go to its bars
        const double side = e ? -.25 : .25;
        double at[3];
        for (int i = 0; i < 3; i++) at[i] = p.at[i] + p.x[i] * side + p.y[i] * BAR_HIGH + p.z[i] * BARS - h->at.at[i];
        for (int k = 0; k < 3; k++) h->grip->hand[e][k] = (float)std::clamp(at[0] * axis[k][0] + at[1] * axis[k][1] + at[2] * axis[k][2], -1.1, 1.1);
    }
    const std::string title = now.kind == paint::WIPE ? "Line striper: take paint off" : std::string("Line striper: ") + paint::LOOKS[now.kind].title, follows = Follows();
    const bool can = why.empty() && (mark ? now.ok : true);
    Card(title.c_str(), state, !can ? nullptr : mark ? "Hold to paint it" : "Hold and walk", "Next line. Hold: follow or not", now.kind == paint::WIPE ? nullptr : now.kind == paint::SOLID_BROKEN ? "The solid line is on your right" : follows.c_str());
}

// ---- the plan
static std::vector<PlanPiece> Of(const char* type) {
    std::vector<PlanPiece> v((size_t)std::max(0, planner->Pieces(type, nullptr, 0)));
    v.resize((size_t)std::clamp(v.empty() ? 0 : planner->Pieces(type, v.data(), (int)v.size()), 0, (int)v.size()));
    return v;
}
static void Read() {
    if (planner->Changes() == plan || (ticks - read_at < 20 && plan != ~0u)) return;
    plan = planner->Changes(); read_at = ticks;
    stretches.clear(); planned.clear(); roads.clear();
    std::map<uint32_t, mix::Dot> at;
    std::map<std::string, std::vector<mix::Link>> links;
    std::map<uint32_t, double> wide;
    for (const char* type : { LINE, "road." }) for (const PlanPiece& p : Of(type)) {
        PlanPiece a, b;
        if (!p.ends[0] || !planner->Piece(p.ends[0], &a) || !planner->Piece(p.ends[1], &b)) continue;
        const mix::Dot from{ a.at[0], a.at[2] }, to{ b.at[0], b.at[2] };
        if (std::hypot(from.x - to.x, from.z - to.z) < .01) continue;
        if (type == LINE) { const int kind = paint::KindOf(p.type + strlen(LINE)); if (kind < 0 || kind >= paint::LINES) continue; stretches.push_back({ p, { kind, { { from, to } } } }); }
        else wide[p.id] = planner->Option(&p, "width");
        at[a.id] = from; at[b.id] = to;
        links[type == LINE ? p.type : "road."].push_back({ p.id, a.id, b.id });
    }
    for (const auto& [type, v] : links) for (const mix::Chain& c : mix::Chains(v, [&](uint32_t id) { return at[id]; })) {
        if (type == "road.") roads.push_back({ c.way, wide[c.ids[0]] });
        else planned.push_back({ paint::KindOf(type.c_str() + strlen(LINE)), c.way });
    }
}
static void Look() {                                               // one planned stretch at a time: is it painted
    if (stretches.empty()) return;
    const Stretch& s = stretches[turn++ % stretches.size()];
    const double done = paint::Done(all, s.way);
    if (s.p.state == PLAN_PLANNED && done >= .9) planner->SetState(s.p.id, PLAN_BUILT);
    else if (s.p.state != PLAN_PLANNED && done < .7) planner->SetState(s.p.id, PLAN_PLANNED);      // gone again: its hologram is there once more
}
static int KindOf(const PlanPiece* p) { return std::max(0, paint::KindOf(p->type + strlen(LINE))); }
static std::string Takes(int kind, double m) { const double l = paint::Liters(kind, m); return Says("%.1f %s of %s", l / paint::PAIL, l / paint::PAIL > .95 && l / paint::PAIL < 1.05 ? "pail" : "pails", COLOR[paint::LOOKS[kind].yellow]); }
static int Route(const PlanPiece* p, const PlanPoint* clicked, int count, PlanPoint* out, int most, char* say, int n) {
    std::vector<mix::Dot> q;
    for (int i = 0; i < count; i++) q.push_back({ clicked[i].x, clicked[i].z });
    Read();
    const mix::Course way{ paint::Way(q, KindOf(p) == paint::STOP ? std::vector<paint::Road>{} : roads) };
    int k = 0;
    for (size_t i = 0; i < way.p.size() && k < most; i++) {
        const mix::Dot b = way.p[i], a = i ? way.p[i - 1] : b;
        const int parts = std::max(1, (int)std::ceil(std::hypot(b.x - a.x, b.z - a.z) / 250));      // Planner shows 32 dashes of one stretch
        for (int j = i ? 1 : parts; j <= parts && k < most; j++) out[k++] = { a.x + (b.x - a.x) * j / parts, NAN, a.z + (b.z - a.z) * j / parts };
    }
    if (say && n > 0) snprintf(say, (size_t)n, "%.0f m, %s", way.Length(), Takes(KindOf(p), way.Length()).c_str());
    return k;
}
static bool Ends(const PlanPiece* p, mix::Course* way) {
    PlanPiece a, b;
    if (!p->ends[0] || !planner->Piece(p->ends[0], &a) || !planner->Piece(p->ends[1], &b)) return false;
    way->p = { { a.at[0], a.at[2] }, { b.at[0], b.at[2] } };
    return true;
}
static int Path(const PlanPiece* p, int strand, PlanPoint* out, int most) {      // the hologram: each dash is a strand of its own
    mix::Course way;
    if (!Ends(p, &way)) return 0;
    const double all_ = way.Length();
    const paint::Look& line = paint::LOOKS[KindOf(p)];
    for (int t = line.tracks - 1; t >= 0; t--) {                   // the solid one first
        const paint::Track& k = line.track[t];
        const int dashes = k.broken ? std::max(1, (int)std::ceil((all_ - paint::DASH / 2) / paint::EVERY)) : 1;
        if (strand >= dashes) { strand -= dashes; continue; }
        const double from = k.broken ? strand * paint::EVERY : 0, to = k.broken ? std::min(all_, from + paint::DASH) : all_;
        const int n = std::clamp((int)std::ceil((to - from) / 5), 1, most - 1);
        for (int i = 0; i <= n; i++) { const mix::Dot d = way.At(from + (to - from) * i / n, k.off); double y = planner->Ground(d.x, d.z); if (const double b = Deck(d.x, d.z).high; std::fabs(b) < 1e8) y = b; out[i] = { d.x, y + .03, d.z }; }
        return n + 1;
    }
    return 0;
}
static int Facts(const PlanPiece* p, PlanFact* out, int most) {
    mix::Course way;
    if (most < 2 || !Ends(p, &way)) return 0;
    snprintf(out[0].title, sizeof out[0].title, "Length"); snprintf(out[0].text, sizeof out[0].text, "%.1f m", way.Length());
    snprintf(out[1].title, sizeof out[1].title, "Paint"); snprintf(out[1].text, sizeof out[1].text, "%s", Takes(KindOf(p), way.Length()).c_str());
    return 2;
}
static int Needs(const PlanPiece* p, PlanNeed* out, int most) {
    mix::Course way;
    if (most < 1 || !Ends(p, &way)) return 0;
    snprintf(out[0].item, sizeof out[0].item, "conc_paint_%s", COLOR[paint::LOOKS[KindOf(p)].yellow]);
    out[0].amount = paint::Liters(KindOf(p), way.Length()) / (6 * paint::PAIL);
    return 1;
}
static void Tell() {
    told = true;
    static const char* const ABOUT[] = { "For the middle of a two-way road where nobody may pass.", "For the middle of a two-way road: both sides may pass.", "For the middle of a two-way road: the side with the broken line may pass. The solid one is on the right as you draw it.",
        "For the outer edge of a road.", "Between two lanes that go the same way.", "Across a lane, where cars have to stop. 45 cm wide." };
    for (int i = 0; i < paint::LINES; i++) {
        const std::string type = LINE + std::string(paint::LOOKS[i].id), about = std::string(ABOUT[i]) + (i == paint::STOP ? "" : " Click along a planned road and it keeps its distance from the middle. Then paint it with the line striper.");
        PlanKind k = {};
        k.type = type.c_str(); k.title = paint::LOOKS[i].title; k.about = about.c_str(); k.section = crossing::SECTION;
        k.shape = PLAN_LINE; k.w = i == paint::STOP ? .15f : (float)paint::LOOKS[i].track[0].wide;
        k.route = Route; k.path = Path; k.facts = Facts; k.needs = Needs;
        if (!planner->Tell(&k)) ml->Log(MOD, "Planner did not take %s: its own lines in this log say why", type.c_str());
    }
}
double Share(const mix::Strip& s) {
    if (!site || ticks < 90 || s.line.p.size() < 2) return -1;
    if (planner && *planner->Map()) Read();
    struct Known { double of[6]; double share; unsigned at, changes, plan; };      // asked each second, for one strip after another. A long one takes a while
    static std::vector<Known> known;
    const double of[6] = { s.line.p[0].x, s.line.p[0].z, s.from, s.to, s.beside, s.wide + 1e-3 * (double)s.line.p.size() };
    std::erase_if(known, [](const Known& k) { return k.at > ticks || ticks - k.at > 1200; });
    for (const Known& k : known) if (!memcmp(k.of, of, sizeof of) && ticks - k.at < 600 && ((k.changes == all.changes && k.plan == plan) || ticks - k.at < 120)) return k.share;
    std::erase_if(known, [&](const Known& k) { return !memcmp(k.of, of, sizeof of); });
    Known k{ {}, paint::Share(all, planned, s), ticks, all.changes, plan };
    memcpy(k.of, of, sizeof of);
    known.push_back(k);
    return k.share;
}

// ---- all of it
void Open(const mix::State& was) {
    all.Take(was.paint); tanks.clear(); seen.clear(); arrows.clear(); looked = {}; now = {}; changes = 0;
    for (const mix::Striper& p : was.stripers) tanks.push_back({ { p.at[0], p.at[1], p.at[2] }, { p.liters[0], p.liters[1] }, 0 });
    stretches.clear(); planned.clear(); roads.clear(); plan = ~0u; turn = 0;
    white = Model("line_white.mesh"); yellow = Model("line_yellow.mesh"); fits = Model("stake_fits.mesh"); cut = Model("stake_cut.mesh"); body = Model("striper.mesh");
    for (int i = paint::LINES; i < paint::MARKS; i++) arrow[i - paint::LINES] = Model((std::string(paint::LOOKS[i].id) + ".mesh").c_str());
}
void Fresh() {
    if (const size_t n = all.lines.size(); all.CheckAll(High)) ml->Log(MOD, "paint: some of it is gone with the road under it. %zu lines before, %zu now", n, all.lines.size());
}
void Keep(mix::State* s) {
    s->paint = all.Keep();
    for (const Tank& t : tanks) s->stripers.push_back({ { t.at[0], t.at[1], t.at[2] }, { t.l[0], t.l[1] } });
}
unsigned Changes() { return changes + all.changes; }
void Tick() {
    if (ticks % 6 == 0) Tanks();
    if (now.last && ticks - now.last > 2) LetGo();
    all.Check(High, 300);
    if (!planner || !*planner->Map()) return;
    if (!told && crossing::Told()) Tell();
    if (ticks % 10 == 7) { Read(); Look(); }
}

// ---- what one sees
static double Lift(double x, double z) { return .014 + .0002 * std::hypot(x - me[0], z - me[2]); }      // over new asphalt, which lies 8 mm over the ground, and more of it far off, or it would flicker
static void DrawFlat(const paint::Flat& f) {
    const double dx = f.b[0] - f.a[0], dz = f.b[2] - f.a[2], m = std::hypot(dx, dz), x = (f.a[0] + f.b[0]) / 2, z = (f.a[2] + f.b[2]) / 2;
    if (m < .01) return;
    Pose p = Upright(x, (f.a[1] + f.b[1]) / 2 + Lift(x, z), z, 0);
    p.x[0] = (float)(dz / m * f.wide); p.x[1] = -f.lean * f.wide; p.x[2] = (float)(-dx / m * f.wide);
    p.z[0] = (float)dx; p.z[1] = (float)(f.b[1] - f.a[1]); p.z[2] = (float)dz;
    game::Draw(site, f.yellow ? yellow : white, p);
}
static void DrawMark(const paint::Mark& m, double up) {            // on the plane through four places, and nowhere under the road
    const double s = std::sin(m.yaw), c = std::cos(m.yaw), l = paint::ARROW * .45, w = .35;
    const auto at = [&](double left, double on) { return Even(m.x + c * left + s * on, m.z - s * left + c * on, m.deck); };
    const double f = at(0, l), b = at(0, -l), q = at(w, 0), r = at(-w, 0), y = at(0, 0);
    if (!(std::fabs(f) < 1e8 && std::fabs(b) < 1e8 && std::fabs(q) < 1e8 && std::fabs(r) < 1e8 && std::fabs(y) < 1e8)) return;
    const double on = (f - b) / (2 * l), left = (q - r) / (2 * w);
    Pose p = Upright(m.x, std::max({ y, (f + b) / 2, (q + r) / 2 }) + Lift(m.x, m.z) + up, m.z, m.yaw);
    p.x[1] = (float)left; p.z[1] = (float)on;
    game::Draw(site, arrow[m.kind - paint::LINES], p);
}
void DrawStriper(const Pose& p, double below, bool held) {
    if (held && now.last && ticks - now.last < 3) { game::Draw(site, body, now.pose); return; }
    Pose q = Upright(p.at[0], p.at[1] - below, p.at[2], std::atan2(p.z[0], p.z[2]));      // it always stands on its wheels
    if (!held && p.y[1] > .9f) for (int i = 0; i < 3; i++) { q.x[i] = p.x[i]; q.y[i] = p.y[i]; q.z[i] = p.z[i]; q.at[i] = p.at[i] - p.y[i] * below; }
    q.at[3] = q.at[2];
    game::Draw(site, body, q);
}
void Draw() {
    if (ticks < LOADS + 30 && ticks % 60 == 0) for (paint::Paint::Line& l : all.lines) if (l.s.deck && !l.flats.empty()) { l.flats.clear(); looked.more = true; }      // the bridge comes back part by part
    const bool walked = std::hypot(looked.x - me[0], looked.z - me[2]) > 8;
    if (walked || looked.more || (all.changes != looked.changes && (ticks - looked.at >= 5 || looked.at > ticks))) {
        static std::vector<const paint::Flat*> v;
        looked.more = all.See(me[0], me[2], SEEN, Even, 12, &v) > 0;
        looked.at = ticks; looked.changes = all.changes; looked.x = me[0]; looked.z = me[2];
        if (v.size() > MOST) {
            const auto off = [](const paint::Flat* f) { return std::hypot(f->a[0] - me[0], f->a[2] - me[2]); };
            std::nth_element(v.begin(), v.begin() + MOST, v.end(), [&](const paint::Flat* a, const paint::Flat* b) { return off(a) < off(b); });
            v.resize(MOST);
        }
        seen.clear();
        for (const paint::Flat* f : v) seen.push_back(*f);
        arrows.clear();
        for (const paint::Paint::Arrow& a : all.marks) if (std::hypot(a.m.x - me[0], a.m.z - me[2]) < SEEN / 2) arrows.push_back(a);
    }
    for (const paint::Flat& f : seen) DrawFlat(f);
    for (const paint::Paint::Arrow& a : arrows) DrawMark(a.m, 0);
    if (!now.last || ticks - now.last > 2) return;
    if (now.on && now.kind < paint::LINES) {                       // the jet
        const double a[3] = { now.nozzle[0], now.nozzle[1] + .12, now.nozzle[2] }, b[3] = { a[0], now.nozzle[1] + .01, a[2] };
        DrawBar(paint::LOOKS[now.kind].yellow ? yellow : white, a, b, .05, .05);
    }
    if (now.kind < paint::LINES || now.kind >= paint::MARKS) return;
    if (now.ok) DrawMark(now.mark, .01);
    const double s = std::sin(now.mark.yaw), c = std::cos(now.mark.yaw), l = paint::ARROW / 2 + .05, w = paint::ARROW_W / 2 + .1, y = now.nozzle[1] + .04;
    const double k[4][3] = { { now.mark.x + c * w + s * l, y, now.mark.z - s * w + c * l }, { now.mark.x - c * w + s * l, y, now.mark.z + s * w + c * l }, { now.mark.x - c * w - s * l, y, now.mark.z + s * w - c * l }, { now.mark.x + c * w - s * l, y, now.mark.z - s * w - c * l } };
    for (int i = 0; i < 4; i++) DrawBar(now.ok ? fits : cut, k[i], k[(i + 1) % 4], .02, .02);
}
}
