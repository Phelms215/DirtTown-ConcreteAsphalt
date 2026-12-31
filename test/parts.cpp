// The parts of a bridge without the game: what goes onto what, where, and square to it
#include "../src/mix/parts.h"
#include "../src/mix/store.h"
#include "check.h"
#include <cmath>
using namespace mix;
static bool Near(double a, double b, double by = 1e-6) { return std::fabs(a - b) <= by; }
int main() {
    Data d;
    std::string why;
    d.Add("part").Set("item", "col").Set("name", "column").Set("onto", Array{ "column", "slab" }).Set("foot", Array{ 0., 0., 0. }).Set("middle", Array{ 0., 1.25, 0. }).Set("eye", Array{ 0., 2.6, 0. }).Set("half", Array{ .4, .4 }).Set("tall", 2.5).Set("kg", 2400.);
    d.Add("part").Set("item", "cap").Set("name", "cap").Set("onto", Array{ "column" }).Set("foot", Array{ 0., 0., 0. }).Set("middle", Array{ 0., .35, 0. }).Set("eye", Array{ 0., 1., 0. }).Set("half", Array{ .4, .4 }).Set("tall", .7).Set("kg", 3900.);
    d.Add("part_seat").Set("part", "col").Set("type", "column").Set("at", Array{ 0., 2.5, 0. });
    d.Add("part_seat").Set("part", "cap").Set("type", "beam").Set("at", Array{ 1.35, .7, 0. });
    std::vector<Kind> k;
    CHECK(Read(d, &k, &why) && k.size() == 2 && k[0].seats.size() == 1 && k[1].seats[0].type == "beam");
    CHECK(k[0].On("slab") && k[0].On("column") && !k[1].On("slab") && !k[1].On("ground"));
    Part p; p.item = "cap"; p.foot[0] = 10; p.foot[1] = 5; p.foot[2] = 20; p.yaw = PI / 2;
    const SeatSpot s = SeatAt(k[1], p, 0);                         // a quarter turn takes +x to -z
    CHECK(Near(s.at[0], 10) && Near(s.at[1], 5.7) && Near(s.at[2], 20 - 1.35) && Near(s.yaw, PI / 2));
    CHECK(SitsOn(k[1], p, s.at) && !SitsOn(k[1], p, p.foot));
    CHECK(Near(std::remainder(Square(.2, 0) - 0, 2 * PI), 0) && Near(std::remainder(Square(PI / 2 + .3, .1) - PI / 2 - .1, 2 * PI), 0));
    const double onto[3] = { .3, .4, 0 }, high[3] = { .3, 2, 0 }, away[3] = { 5, 0, 0 };
    CHECK(Fits(onto, 1) == Fit::ONTO && Fits(onto, .9) == Fit::TILTED && Fits(high, 1) == Fit::NEARBY && Fits(away, 1) == Fit::AWAY);
    Data broken; broken.Add("part").Set("item", "x");
    CHECK(!Read(broken, &k, &why) && !why.empty());
    return Done();
}
