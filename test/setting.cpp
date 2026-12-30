// Heaps, setting, working the surface, and what counts as a slab
#include "field.h"

static double Tops(Field& f, const Box& b, double* least) {
    double lo = 1e9, hi = -1e9;
    for (int x = b.x0; x < b.x1; x++) for (int z = b.z0; z < b.z1; z++) { const double h = High(f, { x, z }); lo = std::min(lo, h); hi = std::max(hi, h); }
    *least = lo;
    return hi - lo;
}

int main() {
    const Box pad{ 0, 0, 12, 12 };
    double lo = 0;
    {   // a heap on open ground: one in eight, and it hardens there, but is no slab
        Field f; Site s(f);
        double in = 0;
        for (int i = 0; i < 40; i++) in += s.Pour(5.1, 5.1, .05, 0);
        CHECK(Near(in, 2) && Near(s.Volume(), 2));
        const At mid = f.Cell(5.1, 5.1);
        const Wet *a = s.WetAt(mid), *b = s.WetAt({ mid.x + 6, mid.z });
        CHECK(a && b && Near((a->m - b->m) / 1.5, SLOPE, .01));
        CHECK(s.Surface().size() <= s.All().size());
        Wait(s, 601);
        CHECK(s.Volume() == 0 && Near(f.Volume(f.concrete), 2, 1e-4) && s.Slabs().empty());
    }
    {   // on a hillside it does not run off without end
        Field f([](double x, double) { return x * .25; });
        Site s(f);
        s.Pour(0, 0, 1, 0);
        double far_off = 0;
        for (const auto& [k, w] : s.All()) far_off = std::max(far_off, std::hypot(f.X(CellOf(k)), f.Z(CellOf(k))));
        CHECK(Near(s.Volume(), 1) && far_off < 4);
    }
    {   // a heap beside a closed form stays out of it, however big
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        for (int i = 0; i < 30; i++) s.Pour(3.3, 1.5, .1, 0);
        CHECK(Near(s.Volume(), 3) && s.WetAt({ 12, 6 }));
        for (int x = 0; x < 12; x++) for (int z = 0; z < 12; z++) CHECK(!s.WetAt({ x, z }));
    }
    {   // a full pad: rough as it was poured, and not a litre more or less
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        s.Pour(1, 1, 1.35, 0);
        Wait(s, 590);
        CHECK(Near(s.Volume(), 1.35));
        Wait(s, 11);
        const double spread = Tops(f, pad, &lo);
        CHECK(s.Volume() == 0 && Near(f.Volume(f.concrete), 1.35, 1e-4) && spread > .008 && spread <= UNEVEN + 1e-4);
        CHECK(s.Slabs().size() == 1 && s.Slabs()[0].finished && s.Slabs()[0].cells.size() == 144 && Near(s.Slabs()[0].Thick(.25), .15, 1e-6));
        {   // seen as one level block with straight sides: every cell once, its sides down to the ground outside
            const Slab& slab = s.Slabs()[0];
            const auto cells = [&](const std::vector<Block>& v) { int n = 0; for (const Block& b : v) n += b.w * b.l; return n; };
            std::vector<Block> v = Blocks(f, slab);
            double top = 0, low = 1e9;
            for (const Block& b : v) { top = std::max(top, b.top); low = std::min(low, b.low); }
            CHECK(cells(v) == 144 && v.size() <= 9 && top - low > .14 && top - low < .18);
            Layer in[4]; float base;                               // somebody digs into a corner: that is not drawn any more, the rest is, and its new side goes deeper
            const At a = slab.cells[0].at;
            f.Get(f.X(a), f.Z(a), in, &base);
            Layer dug[4]; std::copy(in, in + 4, dug);
            for (Layer& l : dug) if (l.material == f.concrete) l.thick = 0;
            f.Set(f.X(a), f.Z(a), dug);
            CHECK(cells(Blocks(f, slab)) == 143);
            f.Set(f.X(a), f.Z(a), in);
            CHECK(cells(Blocks(f, slab)) == 144);
        }
        CHECK(s.fresh.size() == 1);
        // the same pad again: what is poured on it is no second one
        s.Pour(1, 1, .3, 0);
        Wait(s, 601);
        CHECK(s.Slabs().size() == 1 && Near(f.Volume(f.concrete), 1.65, 1e-4));
        s.Boards(Round(pad, 100.30, 4));
        s.Pour(1, 1, 1.05, 0);
        Wait(s, 601);
        CHECK(s.Slabs().size() == 1 && s.Slabs()[0].cells.size() == 144 && Near(f.Volume(f.concrete), 2.7, 1e-3));
    }
    {   // too thin. Poured up to the brim later on it does count, once
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        s.Pour(1, 1, .4, 0);
        Wait(s, 601);
        CHECK(s.Slabs().size() == 1 && !s.Slabs()[0].finished && s.fresh.empty());
        s.Pour(1, 1, .95, 0);
        Wait(s, 601);
        CHECK(s.Slabs().size() == 1 && s.Slabs()[0].finished && Near(s.Slabs()[0].m3, 1.35, 1e-3) && s.fresh.size() == 1);
    }
    {   // 80 % of a form is no pad either
        Field f; Site s(f);
        s.Boards(Round(pad, 100.30, 4));
        s.Pour(1, 1, 2.16, 0);
        Wait(s, 601);
        CHECK(s.Slabs().size() == 1 && !s.Slabs()[0].finished && s.Slabs()[0].Thick(.25) > .2);
    }
    {   // it sets while one is still pouring: the rest goes on top, and nothing is lost
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        double in = 0;
        for (int i = 0; i < 140; i++) { in += s.Pour(1, 1, .01, 0); s.now += 12; s.Settle(); CHECK(Near(Total(s, f), in, 1e-3)); }
        CHECK(Near(in, 1.4) && f.Volume(f.concrete) > .3);
        Wait(s, 601);
        CHECK(Near(f.Volume(f.concrete), 1.4, 1e-3) && s.Slabs().size() == 1 && s.Slabs()[0].finished);
    }
    {   // stiff concrete stays where it is, the new goes over it
        Field f([](double x, double) { return x > 1.5 ? .05 : 0.; });
        Site s(f);
        s.Boards(Round(pad, 100.15));
        s.Pour(1, 1, .2, 0);
        CHECK(s.All().size() == 72);
        Wait(s, 400);
        const double was = s.WetAt({ 2, 2 })->m;
        s.Pour(2.5, 1, .1, 0);
        CHECK(Near(s.Volume(), .3) && s.WetAt({ 2, 2 })->m >= was - 1e-9 && s.WetAt({ 8, 2 }));
    }
    {   // joining a slab that is there: three sides, and the slab is the fourth
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        s.Pour(1, 1, 1.35, 0);
        Wait(s, 601);
        auto next = Round(Box{ 12, 0, 24, 12 }, 100.15);
        std::erase_if(next, [](const Board& b) { return !AlongX(b) && b.line == 12; });
        CHECK(next.size() == 18);
        s.Boards(next);
        CHECK(s.Forms().size() == 1 && s.Forms()[0].cells.size() == 144);
        s.Pour(4, 1, 1.35, 0);
        Wait(s, 601);
        CHECK(s.Slabs().size() == 2 && s.Slabs()[1].finished && Near(f.Volume(f.concrete), 2.7, 1e-3) && Tops(f, { 0, 0, 24, 12 }, &lo) < .013);
    }
    {   // a board that is gone: wet concrete runs out until it lies one in eight, and not into the form next to it
        Field f; Site s(f);
        auto boards = Round(pad, 100.30, 4);
        const auto other = Round(Box{ 16, 0, 28, 12 }, 100.30, 4);
        boards.insert(boards.end(), other.begin(), other.end());
        s.Boards(boards);
        s.Pour(1, 1, 2.5, 0);
        std::erase_if(boards, [](const Board& b) { return !AlongX(b) && b.line == 12 && b.from == 4; });
        s.Boards(boards);
        CHECK(s.Forms().size() == 1);
        for (int i = 0; i < 1500; i++) { s.now += 1 / 60.; s.Settle(); }
        CHECK(Near(s.Volume(), 2.5, 1e-6) && s.WetAt({ 13, 5 }) && !s.WetAt({ 17, 5 }));
        double worst = 0;
        for (const auto& [k, w] : s.All()) for (int way = 0; way < 4; way++) {
            const At a = CellOf(k), n = Next(a, way);
            if (s.Wall(a, way) || s.FormAt(n) || w.m <= .025) continue;
            const Wet* o = s.WetAt(n);
            worst = std::max(worst, w.ground + w.m - High(f, n) - (o ? o->m : 0));
        }
        CHECK(worst < SLOPE * .25 + .01);
        Wait(s, 700);
        CHECK(Near(f.Volume(f.concrete), 2.5, 1e-3) && s.Slabs().empty());
    }
    {   // taken off when it is hard, the slab stands
        Field f; Site s(f);
        auto boards = Round(pad, 100.15);
        s.Boards(boards);
        s.Pour(1, 1, 1.35, 0);
        CHECK(Near(s.Leans(boards[0]), 600, 1));
        Wait(s, 300);
        CHECK(Near(s.Leans(boards[0]), 300, 1));
        Wait(s, 301);
        CHECK(s.Leans(boards[0]) == 0);
        s.Boards({});
        CHECK(Near(f.Volume(f.concrete), 1.35, 1e-4) && s.Slabs()[0].finished);
    }
    {   // the float: not too early, not too late, and dead level after it
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        CHECK(s.Float(1, 1, .4) == Site::NOTHING);
        s.Pour(1, 1, 1.35, 0);
        CHECK(s.Float(1, 1, .4) == Site::EARLY);
        Wait(s, 100);
        CHECK(s.Float(.75, .75, .4) == Site::DONE && s.WetAt({ 2, 2 })->finish == SMOOTH && s.WetAt({ 8, 8 })->finish == ROUGH);
        for (double x = 0; x < 1.5; x += .2) for (double z = 0; z < 3; z += .2) s.Float(x, z, .4);
        s.Tread(.1, .1);
        CHECK(s.WetAt({ 0, 0 })->finish == ROUGH);
        s.Float(.1, .1, .1);
        Wait(s, 390);
        CHECK(s.Float(2, 2, .4) == Site::LATE);
        Wait(s, 111);
        CHECK(s.Volume() == 0 && Tops(f, { 0, 0, 6, 12 }, &lo) < 1e-4 && Tops(f, { 7, 0, 12, 12 }, &lo) > .006 && Near(f.Volume(f.concrete), 1.35, 1e-4));
        int smooth = 0;
        for (const SlabCell& c : s.Slabs()[0].cells) smooth += c.finish == SMOOTH;
        CHECK(smooth >= 72 && smooth < 100);
    }
    {   // the screed: level with the boards, and the surplus goes over the far side
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        CHECK(Near(s.Pour(.5, 1.5, 1.4, 0), 1.4));
        CHECK(s.WetAt({ 2, 6 })->m > .16 && s.Float(.5, 1.5, .2) == Site::EARLY);
        double done = 0;
        for (double z = .5; z < 3.1; z += 2) for (double x = -.1; x < 3.2; x += .2) done += s.Screed(x, z, x + .2, z, 0, 1.01) == Site::DONE;
        CHECK(done > 20 && Near(s.Volume(), 1.4, 1e-6));
        double worst = 0; int level = 0;
        for (At a : s.Forms()[0].cells) { const Wet* w = s.WetAt(a); worst = std::max(worst, std::fabs(w->ground + w->m - 100.15)); level += w->finish == LEVEL; }
        CHECK(worst < .001 && level == 144);
        Wait(s, 601);
        CHECK(Near(f.Volume(f.concrete), 1.4, 1e-3) && Tops(f, pad, &lo) <= STRUCK + 1e-4);
    }
    {   // the screed on a form that is not full, and over nothing
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        CHECK(s.Screed(1, 1, 1.5, 1, 0, 1) == Site::NOTHING);
        s.Pour(1, 1, .5, 0);
        CHECK(s.Screed(1, 1, 1.5, 1, 0, 1) == Site::LOW && Near(s.Volume(), .5));
        Wait(s, 301);
        CHECK(s.Screed(1, 1, 1.5, 1, 0, 1) == Site::LATE);
    }
    {   // bars
        Field f; Site s(f);
        s.Boards(Round(pad, 100.15));
        Bar b; b.from = { 0, 1 }; b.along_x = true; b.cells = 8;
        CHECK(s.Refuses(b).empty() && s.Lay(b) && !s.Refuses(b).empty() && !s.Lay(b));
        Bar out = b; out.from = { 8, 1 };
        CHECK(!s.Refuses(out).empty());                            // through the boards
        out.from = { 30, 30 };
        CHECK(!s.Refuses(out).empty());
        CHECK(s.BarNear(.4, .4, .5) == 0);
        s.Lift(0);
        CHECK(s.Bars().empty() && s.BarNear(.4, .4, .5) == -1);
        for (int z = 1; z < 12; z += 3) { b.from = { 0, z }; b.cells = 8; CHECK(s.Lay(b)); b.from.x = 8; b.cells = 4; CHECK(s.Lay(b)); }
        s.Pour(1, 1, 1.35, 0);
        b.from = { 0, 2 };
        CHECK(!s.Refuses(b).empty() && s.BarNear(.4, .4, .5) == -1);
        Wait(s, 601);
        int held = 0;
        for (const SlabCell& c : s.Slabs()[0].cells) held += c.bar;
        CHECK(held == 144 && s.Bars().empty());
    }
    {   // a wheel barrow and a boot can ask what is there
        Field f; Site s(f);
        s.Pour(1, 1, .1, 0);
        CHECK(s.Under({ 1, 1, .3, .2, .5 }) && !s.Under({ 9, 9, .3, .2, .5 }));
    }
    return Done();
}
