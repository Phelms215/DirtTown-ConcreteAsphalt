// Lines on the road: painting, going on, milling a stretch off, saving, following, a long highway
#include "../src/mix/paint.h"
#include "../src/mix/store.h"
#include "field.h"
#include <chrono>
using namespace mix::paint;

static double On(const Paint& p, int kind) { double m = 0; for (const auto& l : p.lines) if (l.s.kind == kind) m += l.length; return m; }
static double Walk(Paint& p, int kind, const Course& way, double from, double to, double beside = 0, double shake = 0) {
    double yaw, m = 0;
    Dot at = way.At(from, beside, &yaw);
    if (to < from) yaw += PI;
    p.Begin(kind, false, at.x, at.z, yaw);
    const int n = (int)(std::fabs(to - from) / .03);
    for (int i = 1; i <= n; i++) { at = way.At(from + (to - from) * i / n, beside + shake * std::sin(i * .7)); m += p.To(at.x, at.z); }
    p.Lift();
    return m;
}
static RoadHigh Flat_(double y = 100) { return [y](double, double, bool) { return y; }; }

int main() {
    // the ways
    const Course l{ { { 0, 0 }, { 0, 10 }, { 10, 10 } } };
    CHECK(Near(l.Length(), 20));
    CHECK(Near(l.Near(-2, 5).beside, 2) && Near(l.Near(2, 5).beside, -2) && Near(l.Near(5, 12).beside, 2) && Near(l.Near(5, 12).s, 15));      // looking along z, -x is to the right
    { double yaw; const Dot d = l.At(5, 2, &yaw); CHECK(std::fabs(yaw - PI / 8) < .001 && d.x < -1.8); }      // halfway to a corner it has begun to turn
    CHECK(Near(Course{ { { 0, 0 }, { 0, 10 } } }.At(4, 2).x, -2) && Near(l.Near(0, -3).s, 0) && Near(l.Beyond(0, -3, l.Near(0, -3)), 3) && l.Beyond(1, 5, l.Near(1, 5)) == 0);
    CHECK(Near(l.Part(5, 15).Length(), 10) && l.Part(5, 15).p.size() == 3);
    { std::vector<Dot> v; for (int i = 0; i <= 100; i++) v.push_back({ i * .1, .004 * (i % 2) }); CHECK(Fewer(v, .012).size() == 2); v[50].z = .5; CHECK(Fewer(v, .012).size() == 5); }
    { const std::map<uint32_t, Dot> at{ { 1, { 0, 0 } }, { 2, { 0, 10 } }, { 3, { 0, 20 } }, { 4, { 9, 20 } }, { 5, { -9, 20 } } };
      const auto c = Chains({ { 10, 1, 2 }, { 11, 3, 2 }, { 12, 3, 4 }, { 13, 5, 3 } }, [&](uint32_t i) { return at.at(i); });
      CHECK(c.size() == 3); size_t n = 0; for (const Chain& k : c) { n += k.ids.size(); if (k.ids.size() == 2) CHECK(Near(k.way.Length(), 20)); } CHECK(n == 4);
      CHECK(Chains({ { 1, 1, 2 }, { 2, 2, 4 }, { 3, 4, 1 } }, [&](uint32_t i) { return at.at(i); }).size() == 1); }

    // real sizes, and what they take
    CHECK(LOOKS[DOUBLE].track[0].wide == .10 && LOOKS[EDGE].track[0].wide == .15 && DASH == 3 && EVERY == 12);
    CHECK(std::fabs(Liters(LANE, 1200) - 1200 * .25 * .1 * M2) < 1e-9 && std::fabs(Liters(BROKEN, 2000) - PAIL) < 1e-9 && Liters(LEFT, 0) > .2);
    CHECK(KindOf("white_edge") == EDGE && KindOf("off") == -1 && KindOf("") == -1);

    // a line by hand, with a shaky hand, is a few points, and it goes on where it ended
    Paint p;
    const Course z{ { { 3, -400 }, { 3, 400 } } };
    CHECK(std::fabs(Walk(p, EDGE, z, 0, 60) - 60) < .1 && p.lines.size() == 1 && p.lines[0].s.way.p.size() <= 4);
    Walk(p, EDGE, z, 60.2, 100, 0, .003);
    CHECK(p.lines.size() == 1 && std::fabs(p.lines[0].length - 100) < .2 && p.lines[0].s.way.p.size() < 12);
    Walk(p, LANE, z, 0, 100, 3.6);
    Walk(p, STOP, { { { -5, -340 }, { 10, -340 } } }, 0, 15);      // it crosses both, and they stay
    CHECK(p.lines.size() == 3 && std::fabs(On(p, EDGE) - 100) < .2);
    // over an old one the new one counts, and a broken line keeps its rhythm, also from the other side
    Walk(p, LANE, z, 30, 50, 3.6);
    CHECK(std::fabs(On(p, LANE) - 100) < .5 && p.lines.size() == 5);
    for (const auto& k : p.lines) if (k.s.kind == LANE) CHECK(std::fabs(std::remainder(k.s.phase - (k.s.way.p[0].z + 400), EVERY)) < .1);
    Walk(p, LANE, z, 90, 70, 3.6);
    for (const auto& k : p.lines) if (k.s.kind == LANE && k.s.way.p[0].z > k.s.way.p.back().z) CHECK(std::fabs(std::remainder(DASH - k.s.phase - (k.s.way.p[0].z + 400), EVERY)) < .15);
    Walk(p, DOUBLE, z, 40, 60);                                    // yellow over the white edge
    CHECK(std::fabs(On(p, EDGE) - 80) < .5 && std::fabs(On(p, DOUBLE) - 20) < .2);
    // taken off by hand, arrows too
    p.Put({ LEFT, false, 3, -385, 0 });
    CHECK(p.Wipe({ 3, -386 }, { 3, -384 }, .15, 0, true) > 2 && p.marks.empty() && std::fabs(On(p, EDGE) - 77.7) < .6);

    // what is drawn: a dash is one piece, a solid line has one each 24 m, and both lie on the road
    Paint q;
    Walk(q, LANE, z, 0, 120);
    Walk(q, EDGE, z, 0, 96, 3.5);
    std::vector<const Flat*> see;
    CHECK(q.See(3, -340, 1000, Flat_(), 100, &see) == 0 && see.size() == 10 + 4);
    double dash = 0; for (const Flat* f : see) if (f->wide < .12f) { const double m = std::hypot(f->a[0] - f->b[0], f->a[2] - f->b[2]); CHECK(Near(m, 3, .03)); dash += m; }
    CHECK(Near(dash, 30, .2));
    CHECK(q.See(3, 300, 100, Flat_(), 100, &see) == 0 && see.empty() && q.lines[0].flats.empty());      // far off it is forgotten
    // on a road with a dip, no piece goes through the ground, nor far over it
    const RoadHigh dip = [](double, double z, bool) { return 100 + .4 * std::sin(z / 9) + .004 * std::sin(z * 3); };
    Paint w;
    Walk(w, EDGE, z, 0, 96);
    w.See(3, -350, 1000, dip, 100, &see);
    CHECK(see.size() > 8 && see.size() < 90);
    for (const Flat* f : see) for (int i = 0; i <= 20; i++) { const double k = i / 20., y = f->a[1] + (f->b[1] - f->a[1]) * k - dip(0, f->a[2] + (f->b[2] - f->a[2]) * k, false); CHECK(y > -.004 && y < .03); }
    Paint bar; Walk(bar, STOP, { { { 0, 0 }, { 3, 0 } } }, 0, 3);  // a bar leans with the road it crosses
    bar.See(0, 0, 50, [](double, double z, bool) { return 100 + .05 * z; }, 9, &see);
    CHECK(see.size() == 1 && std::fabs(std::fabs(see[0]->lean) - .05) < .001);

    // milling: 2 m of the road get lower. The rest of the line stays, and a second look finds nothing
    Field f([](double x, double) { return .02 * x; });
    for (int x = 0; x < 30; x++) for (int k = -70; k < 70; k++) Raise(f, { x, k }, .1, f.asphalt);
    const RoadHigh road = [&](double x, double z, bool) { Layer in[4]; float b; if (!f.Get(x, z, in, &b)) return GONE; double y = b; for (const Layer& l : in) y += l.thick; return On(f, f.Cell(x, z)) == f.asphalt ? y : GONE; };
    const Course side{ { { 3, -17 }, { 3, 17 } } };
    Paint m;
    Walk(m, EDGE, side, 0, 34);
    Walk(m, DOUBLE, side, 0, 34, -1);
    m.Put({ STRAIGHT, false, 6, 0, 0 }); m.Put({ STRAIGHT, false, 6, 10, 0 });
    CHECK(!m.CheckAll(road) && m.lines.size() == 2);
    for (int x = 0; x < 30; x++) for (int k = -4; k < 4; k++) Lower(f, { x, k }, .04, f.asphalt);
    CHECK(m.CheckAll(road) && m.lines.size() == 4 && m.marks.size() == 1);
    CHECK(std::fabs(On(m, EDGE) - 32) < .8 && std::fabs(On(m, DOUBLE) - 32) < .8 && !m.CheckAll(road));
    for (const auto& k : m.lines) CHECK(std::fabs(k.s.way.p[0].z) > .9 && std::fabs(k.s.way.p.back().z) > .9);
    for (int x = 0; x < 30; x++) for (int k = 20; k < 24; k++) Raise(f, { x, k }, .05, f.asphalt);      // paved over
    for (int x = 0; x < 30; x++) for (int k = -60; k < -56; k++) { Lower(f, { x, k }, .1, f.asphalt); }      // dug up
    for (int i = 0; i < 40; i++) m.Check(road, 20);                // a little at a time comes to the same
    CHECK(std::fabs(On(m, EDGE) - 30) < 1.6 && m.lines.size() == 8);
    for (int i = 0; i < 40; i++) CHECK(!m.Check(road, 20));
    // a bridge that is not there yet after loading takes nothing away
    Paint d; d.Begin(EDGE, true, 0, 0, 0); for (int i = 1; i < 100; i++) d.To(0, i * .1); d.Lift();
    CHECK(!d.CheckAll([](double, double, bool deck) { return deck ? WAIT : GONE; }) && d.lines.size() == 1);
    CHECK(d.CheckAll(Flat_(GONE)) && d.lines.empty());

    // cut in two while it is being painted
    Paint c; c.Begin(EDGE, false, 0, 0, 0); for (int i = 1; i < 100; i++) c.To(0, i * .1);
    for (int i = -10; i < 10; i++) c.Wipe({ i * .1, 5 }, { (i + 1) * .1, 5 }, .2, 0, true);      // somebody takes some off right across it
    CHECK(c.lines.size() == 2 && c.Down() && c.To(0, 10.1) > .1 && std::fabs(On(c, EDGE) - 9.5) < .3);

    // following
    const Course bent{ { { 0, 0 }, { 0, 50 }, { 5, 100 }, { 20, 150 } } };
    Guide g = Find(-3.7, 20, .1, {}, { { bent, 14.4 } }, p);
    Dot to; double yaw;
    CHECK(g.what == Guide::BESIDE && Near(g.beside, 3.6) && !g.back && g.At(-3.9, 21, .6, &to, &yaw) && std::fabs(to.x + 3.6) < .03 && std::fabs(to.z - 21) < .6 && !g.At(-5, 21, .6, &to, &yaw));
    g = Find(-3.7, 20, PI, {}, { { bent, 7.2 } }, p);              // a narrow road: now that is its edge
    CHECK(g.back && Near(g.beside, 3.45) && g.At(-3.5, 20, .6, &to, &yaw) && std::cos(yaw) < 0);
    g = Find(.4, 20, 0, { { DOUBLE, bent } }, { { bent, 7.2 } }, p);
    CHECK(g.what == Guide::PLAN && g.kind == DOUBLE && g.At(.4, 20, 1, &to, &yaw) && std::fabs(to.x) < .01);
    Paint one; Walk(one, EDGE, z, 0, 50);
    g = Find(6.5, -380, 0, {}, {}, one);
    CHECK(g.what == Guide::BESIDE && Near(g.beside, -3.6) && Find(3, -349.9, 0, {}, {}, one).what == Guide::NOTHING && Find(6.5, -300, 0, {}, {}, one).what == Guide::NOTHING && Find(6.5, -380, PI / 2, {}, {}, one).what == Guide::NOTHING);

    g = Across(1, 20, PI / 2 + .2, { { bent, 14.4 } }, p);        // a stop bar goes straight across
    CHECK(g.At(1.4, 20.1, .6, &to, &yaw) && std::fabs(yaw - PI / 2) < 1e-6 && std::fabs(to.z - 20) < 1e-6 && Across(1, 20, .2, { { bent, 14.4 } }, p).what == Guide::NOTHING);
    // drawn in the plan along a road: two clicks follow all of its bend. Without a road it goes through the clicks
    { const Course w2{ Way({ { -3.5, 2 }, { 16, 148 } }, { { bent, 14.4 } }) };
      CHECK(w2.p.size() > 3 && w2.p.size() < 40); for (const Dot& k : w2.p) CHECK(std::fabs(bent.Near(k.x, k.z).beside - 3.6) < .12);
      const Course w3{ Way({ { 30, 0 }, { 32, 40 }, { 40, 80 } }, {}) };
      CHECK(w3.Near(32, 40).off < .02 && w3.p.size() > 4 && Way({ { 30, 0 }, { 32, 40 } }, { { bent, 7 } }).size() == 2); }

    // how much of a strip is painted
    const double line[] = { 0, 100, 0, 0, NAN, 200 };
    Paint h;
    Walk(h, EDGE, { { { 3.5, 0 }, { 3.5, 200 } } }, 0, 200);
    CHECK(std::fabs(Share(h, {}, { line, 2, 0, 0, 0, 10 }) - 50) < 1.5);
    Walk(h, EDGE, { { { -3.5, 0 }, { -3.5, 200 } } }, 200, 100);
    CHECK(std::fabs(Share(h, {}, { line, 2, 0, 0, 0, 10 }) - 75) < 1.5 && std::fabs(Share(h, {}, { line, 2, 120, 180, 0, 0 }) - 100) < .1);
    Walk(h, DOUBLE, { { { 0, 0 }, { 0, 200 } } }, 0, 200);         // the middle is no edge
    CHECK(std::fabs(Share(h, {}, { line, 2, 0, 0, 0, 10 }) - 75) < 1.5 && Share(h, {}, { line, 2, 0, 0, 30, 10 }) == 0);
    const std::vector<Planned> plan{ { DOUBLE, { { { 0, 0 }, { 0, 200 } } } }, { LANE, { { { 2, 0 }, { 2, 200 } } } } };
    CHECK(std::fabs(Share(h, plan, { line, 2, 0, 0, 0, 10 }) - 50) < .5 && Near(Done(h, plan[0]), 1) && Done(h, plan[1]) == 0);
    CHECK(Share(h, plan, { nullptr, 0, 0, 0, 0, 0 }) == 0);

    // saved and loaded: one row for each line, whatever a newer version wrote stays, and an old file opens
    State s; s.paint = p.Keep(); s.paint.marks.push_back({ RIGHT, true, 1.5, 2.5, .7 }); s.stripers.push_back({ { 1, 2, 3 }, { 12.5, 0 } });
    Book b{ "x", s, {}, 1, {} }, back; std::string why;
    const std::string text = Print(b);
    CHECK(Read(text + "\n[[from_later]]\nwhat = \"kept\"\n\n[[saved_from_later]]\nwhat = \"kept too\"\n", &back, &why));
    CHECK(back.now.paint.lines.size() == s.paint.lines.size() && back.saved.paint.lines.empty() && back.now.stripers.size() == 1 && Near(back.now.stripers[0].liters[0], 12.5));
    CHECK(back.now.paint.marks.size() == 1 && back.now.paint.marks[0].kind == RIGHT && back.now.paint.marks[0].deck && Near(back.now.paint.marks[0].yaw, .7));
    for (size_t i = 0; i < s.paint.lines.size(); i++) CHECK(back.now.paint.lines[i].kind == s.paint.lines[i].kind && std::fabs(back.now.paint.lines[i].way.Length() - s.paint.lines[i].way.Length()) < .01);
    CHECK(Print(back).find("what = \"kept\"") != std::string::npos && Print(back).find("[[saved_from_later]]") != std::string::npos);
    CHECK(Read("format = 1\nstamp = \"a\"\n", &back, &why) && back.now.paint.lines.empty() && back.now.paint.marks.empty());
    CHECK(Read("format = 1\n[[paint]]\nline = \"purple\"\nway = [0, 0, 1, 1]\n[[paint]]\nline = \"white_edge\"\nway = [0, 0, 1]\n[[paint]]\nline = \"white_edge\"\nway = [0, 0, 9, 1]\n", &back, &why) && back.now.paint.lines.size() == 1);
    CHECK(Print(back).find("purple") != std::string::npos);        // a line of a newer version: not shown, not lost

    // a highway of 1 km with four lanes: two edges, a double yellow line, two lane lines, in a long bend
    Course long_; for (int i = 0; i <= 200; i++) long_.p.push_back({ 900 - 900 * std::cos(i * 5 / 900.), 900 * std::sin(i * 5 / 900.) - 300 });
    Paint road4;
    const auto t0 = std::chrono::steady_clock::now();
    Walk(road4, EDGE, long_, 0, 1000, 7.05); Walk(road4, EDGE, long_, 1000, 0, -7.05); Walk(road4, DOUBLE, long_, 0, 1000); Walk(road4, LANE, long_, 0, 1000, 3.6); Walk(road4, LANE, long_, 1000, 0, -3.6);
    const auto ms = [](auto from) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count(); };
    const double painted = ms(t0);
    size_t points = 0; for (const auto& k : road4.lines) points += k.s.way.p.size();
    State st; st.paint = road4.Keep();
    const std::string file = Print({ "", st, st, 1, {} });
    const Dot mid = long_.At(500);
    const auto t1 = std::chrono::steady_clock::now(); road4.See(mid.x, mid.z, 220, Flat_(), 1000, &see); const double first = ms(t1); const size_t pieces = see.size();
    const auto t2 = std::chrono::steady_clock::now(); for (int i = 0; i < 100; i++) road4.See(mid.x, mid.z, 220, Flat_(), 1000, &see); const double again = ms(t2) / 100;
    const auto t3 = std::chrono::steady_clock::now(); for (int i = 0; i < 100; i++) road4.Check(Flat_(), 600); const double check = ms(t3) / 100;
    printf("highway: %zu rows, %zu points, %zu bytes in the save, %zu pieces drawn; painting %.2f ms a tick, first look %.1f ms, each look %.3f ms, each check %.3f ms (slow build)\n", road4.lines.size(), points, file.size(), pieces, painted / 166000, first, again, check);
    CHECK(road4.lines.size() == 5 && points < 1200 && file.size() < 60000 && pieces < 400 && std::fabs(On(road4, EDGE) - 2000) < 30);
    std::vector<double> xyz; for (const Dot& k : long_.p) { xyz.push_back(k.x); xyz.push_back(NAN); xyz.push_back(k.z); }
    CHECK(Share(road4, {}, { xyz.data(), (int)xyz.size() / 3, 10, 990, 0, 15 }) > 99);
    return ::Done();
}
