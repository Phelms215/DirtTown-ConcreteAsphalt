// Loads in trucks, the towed mixer, and the paver's mat
#include "../src/mix/drum.h"
#include "field.h"
int main() {
    {   // a load
        Drum d;
        CHECK(Fill(d, 5, TRUCK) == 5 && Fill(d, 5, TRUCK) == 2 && Fill(d, 1, TRUCK) == 0 && d.m3 == 7);
        Turn t = Turn::none; int stiff = 0, off = 0;
        for (int i = 0; i < 1300; i++) { t = Age(d, 1, 1200); stiff += t == Turn::stiff; off += t == Turn::off; if (i == 600) CHECK(Near(Poured(d, 1200, 600), 150, 1)); }
        CHECK(stiff == 1 && off == 1 && Off(d, 1200) && Near(Heat(Drum{ 1, 1200, 0, 0, 0 }, 1200), 110, 1));
        CHECK(Out(d, 3) == 3 && Out(d, 30) == 4 && d.m3 == 0 && d.age == 0 && !Off(d, 1200));
        Fill(d, 1, TRUCK); Age(d, 100, 1200); Fill(d, 1, TRUCK);
        CHECK(Near(d.age, 50));                                    // a fresh batch on an old one
    }
    {   // the towed mixer: four bags and 0.35 m3 of gravel
        Drum d;
        CHECK(!Mix(d, 100));
        for (int i = 0; i < 20; i++) Gravel(d, .02);
        CHECK(Near(d.gravel, .35) && !Mix(d, 100));
        for (int i = 0; i < 4; i++) CHECK(Cement(d));
        CHECK(!Cement(d) && !Mix(d, TURNS / 2) && d.m3 == 0 && Mix(d, TURNS / 2 + .1) && Near(d.m3, .35) && d.gravel < 1e-9 && d.cement < 1e-9);
        CHECK(Runs(d, 0) == 0 && Near(Runs(d, .5), .175) && Near(Runs(d, 1), .35));
        Drum e;                                                    // one bag is not enough for all of it
        Gravel(e, .2); Cement(e);
        CHECK(Mix(e, TURNS) && Near(e.m3, BAG) && Near(e.gravel, .2 - BAG) && !Mix(e, TURNS));
    }
    {   // the mat: what leaves the hopper is what lies on the ground
        Field f([](double x, double z) { return .01 * std::sin(x * 3) + .02 * std::sin(z); });
        Paver p;
        double left = 2, used = 0;
        for (double z = -8; z < 8; z += .03) { const double u = Pave(f, p, 0, z, 0, left); left -= u; used += u; }
        CHECK(used > 1.9 && left >= 0 && Near(f.Volume(f.asphalt), used, 1e-4));
        const int mats[] = { f.asphalt };
        CHECK(Paved(f, { 0, -4, 0, 1.4, 3 }, mats, 1) > .98 && Paved(f, { 0, 7.8, 0, 1.4, .1 }, mats, 1) < .1 && Paved(f, { 9, 0, 0, 1, 1 }, mats, 1) == 0);
        const double was = f.Volume(f.asphalt);
        CHECK(Pave(f, p, 9, 0, 0, 5) == 0 && Pave(f, p, 9, -1, 0, 5) == 0 && f.Volume(f.asphalt) == was);      // it was carried off, and it backs up
    }
    return Done();
}
