// A pole in concrete, and a slab in numbers
#include "../src/mix/pole.h"
#include "field.h"
int main() {
    Field f([](double x, double z) { return x > 0 && x < .75 && z > 0 && z < .75 ? -.8 : 0.; });      // a hole for a pole, 0.75 x 0.75 m and 0.8 deep
    Site s(f);
    double deep = -1;
    CHECK(Pole(f, s, .375, .375, .12, &deep) == LOOSE && deep == 0);
    s.Boards(Round(Box{ -1, -1, 4, 4 }, 100.02, 0));
    s.Pour(.375, .375, .05, 0);
    CHECK(Pole(f, s, .375, .375, .12, &deep) == LOOSE && deep > 0 && deep < .15);
    s.Pour(.375, .375, .25, 0);
    CHECK(Pole(f, s, .375, .375, .12, &deep) == SETTING && deep >= .3);
    Wait(s, 601);
    CHECK(Pole(f, s, .375, .375, .12, &deep) == HOLDS && deep >= .3 && Pole(f, s, 3, 3, .12, nullptr) == LOOSE);

    Field g; Site t(g);
    t.Boards(Round(Box{ 0, 0, 12, 8 }, 100.15));
    Bar b; b.from = { 0, 1 }; b.along_x = true; b.cells = 8;
    CHECK(t.Lay(b));
    t.Pour(1, 1, 3 * 2 * .15, 0);
    Wait(t, 120);
    for (double x = 0; x < 1.5; x += .1) for (double z = 0; z < 2; z += .1) t.Float(x, z, .1);
    Wait(t, 481);
    CHECK(t.Slabs().size() == 1);
    const Figures n = Of(t.Slabs()[0], .25);
    CHECK(Near(n.m2, 6) && Near(n.thick, .15, 1e-4) && n.smooth > .45 && n.smooth < .6 && Near(n.reinforced, 24 / 96.));
    CHECK(n.from[0] == 0 && n.from[1] == 0 && n.to[0] == 3 && n.to[1] == 2);
    return Done();
}
