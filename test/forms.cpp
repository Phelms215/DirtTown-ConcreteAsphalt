// Forms of any shape, and what is poured into them
#include "field.h"

static double Level(const Site& s, At a) { const Wet* w = s.WetAt(a); return w ? w->ground + w->m : 0; }

static Slab Strip(int w, int l, bool bent = false) {
    Slab s; s.finished = true;
    for (int x = 0; x < w; x++) for (int z = 0; z < l; z++) s.cells.push_back({ { x, z } });
    if (bent) for (int x = w; x < l; x++) for (int z = 0; z < w; z++) s.cells.push_back({ { x, z } });
    return s;
}
int main() {
    CHECK(Near(Curb(Strip(2, 36), .25), 9, 1e-6) && Near(Curb(Strip(36, 1), .25), 9, 1e-6));      // a curb, along and across
    CHECK(Curb(Strip(12, 12), .25) == 0 && Curb(Strip(2, 2), .25) == 0 && Curb(Strip(4, 40), .25) == 0);      // a pad, a footing, a walk
    CHECK(std::fabs(Curb(Strip(2, 20, true), .25) - 9.6) < .3);   // round a corner
    const Box pad{ 0, 0, 12, 12 };                                 // 3 x 3 m
    {   // a rectangle
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        CHECK(s.Forms().size() == 1 && s.Forms()[0].cells.size() == 144 && Near(s.Forms()[0].brim, 100.15));
        CHECK(Near(s.Room(s.Forms()[0]), 1.35) && s.FormAt({ 5, 5 }) && !s.FormAt({ 12, 5 }) && !s.FormAt({ -1, 5 }));
        CHECK(Near(s.Pour(1.5, 1.5, .5, 0), .5) && Near(s.Volume(), .5));
        CHECK(s.All().size() == 144 && Near(Level(s, { 0, 0 }), 100 + .5 / 9, 1e-5) && Near(Level(s, { 0, 0 }), Level(s, { 11, 11 }), 1e-9));
        CHECK(Near(s.Pour(.2, 2.8, .85, 0), .85) && Near(s.Room(s.Forms()[0]), 0, 1e-4) && Near(Level(s, { 5, 5 }), 100.15, 1e-5));
        CHECK(s.Surface().size() == 4);                            // 12 x 12 cells in pieces of at most 8 x 8
    }
    {   // an L, and lips over the corner that is not in it
        Field f; Site s(f);
        const auto l = [](int x, int z) { return Box{ 0, 0, 12, 12 }(x, z) && !(x >= 6 && z >= 6); };
        s.Boards(Round(l, 100.15));
        CHECK(s.Forms().size() == 1 && s.Forms()[0].cells.size() == 108);
        s.Pour(.5, 2.5, 1, 0);
        CHECK(Near(s.Volume(), 1) && !s.WetAt({ 8, 8 }) && Near(Level(s, { 2, 10 }), Level(s, { 10, 2 }), 1e-9));
    }
    {   // a form inside a form: a ring, and what is in the middle stays apart
        Field f; Site s(f);
        auto boards = Round(pad, 100.30, 0);
        for (Board b : Round(Box{ 4, 4, 8, 8 }, 100.30)) { b.side = (b.side + 2) % 4; boards.push_back(b); }
        s.Boards(boards);
        CHECK(s.Forms().size() == 2 && s.FormAt({ 1, 1 }) != s.FormAt({ 5, 5 }));
        CHECK(s.FormAt({ 1, 1 })->cells.size() == 128 && s.FormAt({ 5, 5 })->cells.size() == 16);
        s.Pour(.1, .1, 1, 0);
        CHECK(s.WetAt({ 10, 10 }) && !s.WetAt({ 5, 5 }) && Near(s.Volume(), 1));
        s.Pour(1.5, 1.5, .1, 0);
        CHECK(Near(Level(s, { 5, 5 }), 100.1, 1e-4) && Near(s.Volume(), 1.1));
    }
    {   // a gap in the boards: open ground, and it runs out of it
        Field f; Site s(f);
        auto boards = Round(pad, 100.15);
        boards.erase(boards.begin() + 7);
        s.Boards(boards);
        CHECK(s.Forms().empty());
        CHECK(Near(s.Pour(1.5, 1.5, 1, 0), 1) && Near(s.Volume(), 1));
        CHECK(!s.WetAt({ 0, 0 }) || Level(s, { 6, 6 }) > Level(s, { 0, 0 }) + .05);      // a heap, not level
    }
    {   // the lowest board sets the brim
        Field f; Site s(f);
        auto boards = Round(pad, 100.15);
        boards[3].top = 100.12;
        for (size_t i = 6; i < 9; i++) { boards[i].size = 4; boards[i].top = 100.30; }
        s.Boards(boards);
        CHECK(s.Forms().size() == 1 && Near(s.Forms()[0].brim, 100.12) && Near(s.Room(s.Forms()[0]), 9 * .12, 1e-6));
    }
    {   // uneven ground: level on top, thicker where the ground is lower
        Field f([](double x, double z) { return .03 * std::sin(x * 2) + .02 * z / 3; });
        Site s(f);
        s.Boards(Round(pad, 100.2));
        CHECK(s.Forms().size() == 1 && s.Forms()[0].cells.size() == 144);
        double holds = 0;
        for (At a : s.Forms()[0].cells) holds += (100.2 - High(f, a)) / 16;
        CHECK(Near(s.Room(s.Forms()[0]), holds, 1e-6));
        s.Pour(1, 1, .6, 0);
        double lo = 1e9, hi = 0;
        for (const auto& [k, w] : s.All()) { lo = std::min(lo, (double)w.ground + w.m); hi = std::max(hi, (double)w.ground + w.m); }
        CHECK(hi - lo < 1e-4 && Near(s.Volume(), .6));
        const double was = Total(s, f);
        s.Pour(1, 1, holds - .6, 0);
        Wait(s, 601);
        CHECK(s.Volume() == 0 && Near(Total(s, f) - was, holds - .6, 1e-4) && s.Slabs().size() == 1 && s.Slabs()[0].finished);
    }
    {   // ground higher than the boards closes a form as well: a trench with a board at each end
        Field f([](double x, double z) { (void)z; return x > 0 && x < 1 ? -.4 : 0.; });
        Site s(f);
        Board b; b.size = 1; b.top = 99.85; b.side = 1; b.line = 0; b.from = 0;
        Board c = b; c.side = 3; c.line = 12;
        s.Boards({ b, c });
        CHECK(s.FormAt({ 1, 5 }) && s.FormAt({ 1, 5 })->cells.size() == 48);
        s.Pour(.5, 1.5, .3, 0);
        CHECK(s.All().size() == 48);
    }
    {   // far-off sides: what is not closed within 60 m is open. The end of the map is no side
        Field f; Site s(f);
        Board b; b.size = 3; b.top = 100.15; b.side = 0; b.line = 0; b.from = 0;
        s.Boards({ b });
        CHECK(s.Forms().empty());
    }
    {   // more than it holds: a mound, then over the boards. Nothing is lost, and nothing gets into the closed form beside it
        Field f; Site s(f);
        auto boards = Round(pad, 100.15);
        for (const Board& b : Round(Box{ 14, 0, 26, 12 }, 100.15)) boards.push_back(b);
        s.Boards(boards);
        CHECK(s.Forms().size() == 2);
        double in = 0;
        for (int i = 0; i < 50; i++) in += s.Pour(2.6, 1.5, .1, 0);
        CHECK(Near(in, 5) && Near(s.Volume(), 5, 1e-6));
        CHECK(Level(s, { 10, 6 }) > 100.16 && Level(s, { 10, 6 }) < 100.4 && !s.WetAt({ 16, 6 }) && s.WetAt({ 12, 6 }));
    }
    {   // two trucks at one form
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        for (int i = 0; i < 20; i++) { s.Pour(.3, .3, .0125, 100); s.Pour(2.7, 2.7, .0125, 0); s.now += .25; s.Settle(); }
        double age = 0;
        CHECK(Near(s.Holds(s.Forms()[0], &age), .5) && age > 45 && age < 58 && Near(Level(s, { 1, 1 }), Level(s, { 10, 10 }), 1e-9));
    }
    {   // off the map, nonsense, and a map without concrete
        Field f; Site s(f);
        CHECK(s.Pour(500, 0, 1, 0) == 0 && s.Pour(0, 0, NAN, 0) == 0 && s.Pour(0, 0, -1, 0) == 0 && s.All().empty());
        f.concrete = -1;
        CHECK(s.Pour(0, 0, 1, 0) == 0);
    }
    return Done();
}
