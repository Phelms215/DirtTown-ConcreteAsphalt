// Hot mix: laid, tipped, pushed about, rolled, gone cold, ground off again. And what lies in the bed of a truck
#include "../src/mix/bed.h"
#include "../src/mix/paving.h"
#include "field.h"
static const int GRAVEL = 2;
static double Bumps(double x, double z) { return .01 * std::sin(x * 3) + .02 * std::sin(z); }
static void Look(Hot& h, double seconds) { for (int i = 0; i < 60; i++) { h.now += seconds / 60; h.Follow(100000); } }
static double Mat(Field& f, Hot& h, Paver& p, double& left, double x, double from, double to) {      // drives it along z
    double used = 0;
    for (double z = from; z < to; z += .03) { const double u = Pave(f, h, p, x, z, 0, left, 0); left -= u; used += u; }
    return used;
}
static Bed Truck(double w = 2.5, double l = 6) {
    Bed b; b.dx = b.dz = .25; b.nx = (int)(w / .25); b.nz = (int)(l / .25); b.cells.resize((size_t)(b.nx * b.nz)); b.dust.resize(17);
    return b;
}
int main() {
    {   // the mat: what leaves the hopper is what lies on the ground, as wide as it was set, and it is not road yet
        Field f(Bumps); f.loose = GRAVEL; Hot h(f); Paver p;
        double left = 4; const double used = Mat(f, h, p, left, 0, -8, 8);
        CHECK(used > 3 && left >= 0 && Near(f.Volume(GRAVEL), used, 1e-4) && Near(h.Volume(), used, 1e-4) && f.Volume(f.asphalt) == 0);
        const int mats[] = { GRAVEL }, road[] = { f.asphalt };
        CHECK(Paved(f, { 0, -4, 0, 1.4, 3 }, mats, 1) > .98 && Paved(f, { 0, -4, 0, 2, 3 }, mats, 1) < .8 && Paved(f, { 9, 0, 0, 1, 1 }, mats, 1) == 0);
        CHECK(Pave(f, h, p, 9, 0, 0, 5, 0) == 0 && Pave(f, h, p, 9, -1, 0, 5, 0) == 0 && Near(f.Volume(GRAVEL), used, 1e-4));      // it was carried off, and it backs up
        Look(h, 5);
        CHECK(Near(h.Volume() + h.Moving(), used, 1e-3) && h.Moving() < 1e-3);
        // one pass is not enough. The roller stands on it: that is one pass, however long
        for (int i = 0; i < 100; i++) { h.now += .1; h.Roll({ 0, 0, 0, 1.5, 9 }); h.Follow(100000); }
        CHECK(f.Volume(f.asphalt) == 0 && h.rolled == 0);
        h.now += 1; h.Roll({ 0, 0, 0, 1.5, 9 }); h.Follow(100000);
        CHECK(f.Volume(f.asphalt) == 0);                           // the drum is still on it
        Look(h, 2);
        CHECK(h.Cells() < 60 && Paved(f, { 0, -4, 0, 1.4, 3 }, road, 1) > .98 && Near(f.Volume(f.asphalt), used * ROLLED, .12));
        double worst = 0;
        for (int z = -28; z < 0; z++) for (int x = -4; x < 3; x++) worst = std::max(worst, std::fabs(High(f, { x, z }) - High(f, { x + 1, z })));
        CHECK(worst < .008);                                       // smooth, though the ground under it is not
        // black, then gray, then the game's own
        CHECK(h.NewCells() > 700);
        auto looks = [&](int look) { int n = 0; for (const Piece& s : h.Surface(0, 0, 50)) n += s.look == look ? s.w * s.l : 0; return n; };
        const unsigned was = h.LookChanges();
        CHECK(looks(Hot::BLACK) > 700 && looks(Hot::GRAY) == 0);
        CHECK(h.Surface(0, 0, 50).size() < 120);                   // large pieces
        h.now += h.grays * .4; CHECK(looks(Hot::DARK) > 700 && h.LookChanges() != was);
        h.now += h.grays * .3; CHECK(looks(Hot::GRAY) > 700);
        h.now += h.grays * .4; h.Cool(1); CHECK(h.NewCells() == 0);
    }
    {   // set wide and deep
        Field f; f.loose = GRAVEL; Hot h(f); Paver p; p.wide = 4.5; p.deep = .12;
        double left = 12; Mat(f, h, p, left, 0, -8, 8);
        const int mats[] = { GRAVEL };
        CHECK(Paved(f, { 0, 0, 0, 2.2, 6 }, mats, 1) > .98 && Near(h.Find({ 0, 0 })->m, .12 / ROLLED, .005));
        h.now = 1; h.Roll({ 0, 0, 0, 3, 9 }); h.now = 2; h.Roll({ 0, 0, 0, 3, 9 }); Look(h, 2);
        double thick; CHECK(On(f, { 0, 0 }, &thick) == f.asphalt && Near(thick, .12, .012));
    }
    {   // on a slope the pieces are still large
        Field f([](double, double z) { return z * .06; }); f.loose = GRAVEL; Hot h(f); Paver p;
        double left = 12; Mat(f, h, p, left, 0, -8, 8);
        CHECK(h.Surface(0, 0, 50).size() < 60);
        for (const Piece& s : h.Surface(0, 0, 50)) CHECK(s.from.z < -28 || std::fabs(s.dz - .06) < .03);      // where it begins it is a ramp
    }
    {   // it goes cold where it lies: hard, rough, and still all there
        Field f; f.loose = GRAVEL; Hot h(f); Paver p;
        double left = 3; const double used = Mat(f, h, p, left, 0, -4, 4);
        for (int i = 0; i < 1200 / 1.2; i++) h.Cool(1);
        Look(h, 1); CHECK(f.Volume(f.asphalt) == 0);
        for (int i = 0; i < 300; i++) h.Cool(1);
        Look(h, 1);
        CHECK(h.Cells() == 0 && h.went_cold > 300 && Near(f.Volume(f.asphalt), used * SETTLED, 1e-3) && Near(f.Volume(GRAVEL), 0, 1e-6));
        CHECK(!h.Surface(0, 0, 50).empty() && h.Surface(0, 0, 50)[0].look == Hot::ROUGH_BLACK);
    }
    {   // tipped off a truck onto gravel. A blade pushes it on. Gravel that was there stays gravel
        Field f; f.loose = GRAVEL; Hot h(f);
        for (int x = -20; x < 20; x++) for (int z = -20; z < 20; z++) Raise(f, { x, z }, .1, GRAVEL);
        const double under = f.Volume(GRAVEL), area = f.cell * f.cell;
        h.Watch(Rect{ 0, 0, 0, 3, 3 });
        h.Drop(1, 60);
        for (int x = -4; x < 4; x++) for (int z = -4; z < 4; z++) Raise(f, { x, z }, 1 / (64 * area), GRAVEL);
        Look(h, 1);
        CHECK(Near(h.Volume(), 1, 1e-4) && h.Cells() == 64 && Near(h.Moving(), 0, 1e-4) && Near(h.Find({ 0, 0 })->age, 60, 1));
        for (int x = -4; x < 4; x++) {                             // two rows are pushed on by two
            for (int z = -4; z < -2; z++) { const double by = High(f, { x, z }) - 100.1; Lower(f, { x, z }, by, GRAVEL); Raise(f, { x, z + 8 }, by, GRAVEL); }
        }
        Look(h, 1);
        CHECK(Near(h.Volume() + h.Moving(), 1, 1e-4) && Near(h.Moving(), 0, 1e-4) && h.Cells() == 64 && h.HotAt({ 0, 5 }) && !h.HotAt({ 0, -4 }));
        Raise(f, { 5, 0 }, .2, GRAVEL); Look(h, 1);                // somebody tips cold gravel beside it
        CHECK(!h.HotAt({ 5, 0 }) && Near(h.Volume(), 1, 1e-4));
        h.now = 100; h.Roll({ 0, 0, 0, 4, 4 }); h.now = 101; h.Roll({ 0, 0, 0, 4, 4 }); Look(h, 2);
        CHECK(h.Cells() == 0 && f.Volume(f.asphalt) > .75 && f.Volume(f.asphalt) < .95 && Near(f.Volume(GRAVEL), under + .2 * area, 1e-3));
        h.Drop(1, 0); h.now += 200; Look(h, 60); Look(h, 60); Look(h, 60);
        CHECK(h.Moving() == 0 && h.Watched() == 0);                // it never came down where we look
    }
    {   // kept and read again
        Field f; f.loose = GRAVEL; Hot h(f), o(f); Paver p;
        double left = 3; Mat(f, h, p, left, 0, -4, 4);
        h.now = 50; h.Roll({ 0, -2, 0, 3, 2 }); h.now = 51; h.Roll({ 0, -2, 0, 3, 2 }); Look(h, 1); h.now += 100;
        o.now = 7; o.Take(h.Keep());
        CHECK(Near(o.Volume(), h.Volume(), 1e-6) && o.NewCells() == h.NewCells() && o.NewCells() > 100 && o.Surface(0, 0, 50).size() == h.Surface(0, 0, 50).size());
        Lower(f, { 0, 8 }, 1, GRAVEL); o.Take(h.Keep());
        CHECK(!o.HotAt({ 0, 8 }));
    }
    {   // the grinder takes a level strip off, and nothing but asphalt
        Field f([](double x, double z) { return .01 * std::sin(x * 2) * std::sin(z * 2); }); f.loose = GRAVEL; Hot h(f); Mill m; m.deep = .06;
        for (int x = -8; x < 8; x++) for (int z = -60; z < 60; z++) Raise(f, { x, z }, .10, f.asphalt);
        const double was = f.Volume(f.asphalt);
        double off = 0;
        for (double z = -10; z < 10; z += .02) off += Grind(f, h, m, 0, z, 0);
        CHECK(Near(was - f.Volume(f.asphalt), off, 1e-3) && Near(off, 20 * 2 * .06, .3));
        double thick; CHECK(On(f, { 0, 0 }, &thick) == f.asphalt && thick < .06 && On(f, { 5, 0 }, &thick) == f.asphalt && Near(thick, .10, 1e-5));
        CHECK(std::fabs(High(f, { -3, 10 }) - High(f, { 3, 10 })) < .003);
        m.rolling = false; m.deep = .20;                           // all of it: the ground below stays
        const double sand = f.Volume(1);
        for (double z = -10; z < 10; z += .02) Grind(f, h, m, 0, z, 0);
        CHECK(On(f, { 0, 0 }) != f.asphalt && Near(f.Volume(1), sand, 1e-6));
        CHECK(Near(Heap(f, 10, 0, .3), .3, 1e-3) && Near(f.Volume(GRAVEL), .3, 1e-3));
        // loose stones on the road come along, a gravel road stays
        Field g([](double, double) { return 0.; }); g.loose = GRAVEL; Hot none(g); Mill n; n.deep = .06;
        for (int x = -8; x < 8; x++) for (int z = -60; z < 60; z++) { if (z < 0) Raise(g, { x, z }, .10, g.asphalt); Raise(g, { x, z }, z < 0 ? .03 : .13, GRAVEL); }
        const double all = g.Volume(g.asphalt) + g.Volume(GRAVEL);
        double got = 0;
        for (double z = -10; z < 10; z += .02) got += Grind(g, none, n, 0, z, 0);
        CHECK(On(g, { 0, -30 }, &thick) == g.asphalt && Near(thick, .07, .005) && On(g, { 0, 30 }, &thick) == GRAVEL && Near(thick, .13, 1e-6));
        CHECK(Near(all - g.Volume(g.asphalt) - g.Volume(GRAVEL), got, 1e-3) && got > 1);
    }
    {   // a bed: it is filled level, up to what it holds, and its load comes out again
        Bed b = Truck();
        CHECK(Hauls(b) && Near(Holds(b), 15 * 2.5 / 3, .01) && !Hauls(Truck(1, 1)) && !Hauls(Truck(3.25, .75)));
        for (int i = 0; i < b.nz; i++) b.cells[(size_t)i].base = 1.2f;      // a side
        b.cells[40].mat[0] = 5; b.cells[40].thick[0] = .2f;
        CHECK(Near(Lade(b, GRAVEL, 4), 4) && Near(Volume(b, GRAVEL), 4, 1e-3) && Near(Volume(b), 4 + .2 / 16, 1e-3) && b.cells[0].thick[0] == 0);
        CHECK(Near(b.cells[40].thick[1] + .2, b.cells[41].thick[0], 1e-4) && b.cells[40].mat[1] == GRAVEL);
        const double more = Lade(b, GRAVEL, 100);
        CHECK(more > 3 && Lade(b, GRAVEL, 1) < 1e-3 && Near(Volume(b), Holds(b), 1e-3));
        CHECK(Near(Take(b, GRAVEL, 1), 1) && Near(Volume(b, GRAVEL), 3 + more, 1e-3));
        CHECK(Near(Take(b, GRAVEL, 100), 3 + more, 1e-3) && Volume(b, GRAVEL) == 0 && Near(Volume(b), .2 / 16, 1e-5) && Take(b, GRAVEL, 1) == 0);
        // where it stands, and what one sees of its load
        Rect r; CHECK(!StandsAt(b, &r));
        b = Truck(); Lade(b, GRAVEL, 4);
        const double yaw = .5, up = .6, s = std::sin(yaw), c = std::cos(yaw);
        b.placed = true; b.from[0] = -1.25; b.from[1] = -2; b.at[0] = 10; b.at[1] = 2; b.at[2] = 20;
        const double z[3] = { s * std::cos(up), std::sin(up), c * std::cos(up) }, x[3] = { c, 0, -s };
        std::copy(x, x + 3, b.x); std::copy(z, z + 3, b.z);
        CHECK(StandsAt(b, &r) && Near(r.yaw, yaw, 1e-9) && Near(r.half_w, 1.25) && Near(r.half_l, 3 * std::cos(up), 1e-9) && Near(Away(r, 10, 20), 0) && Near(r.x, 10 + s * std::cos(up), 1e-9));
        CHECK(Top(b).size() == 240 && Merge(b.dx, Top(b), .03, 24).size() == 1 && Near(Top(b)[0].y, 4 / 15., .01));
    }
    return Done();
}
