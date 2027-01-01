// Jersey barriers end to end: straight, in a bend, from either end, and how many meters of them stand in a strip
#include "../src/mix/row.h"
#include "field.h"
using namespace mix::row;
static double Overlap(const Stood& a, const Stood& b) { return Depth({ a.x, a.z, a.yaw, HALF_W, LONG / 2 }, { b.x, b.z, b.yaw, HALF_W, LONG / 2 }); }
int main() {
    for (const double yaw : { 0., PI / 6, 2.5, -1.2 }) {
        const Stood first{ 4, 100, -2, yaw };
        const auto by = [&](double along, double right, double turn) { return Stood{ 4 + std::sin(yaw) * along - std::cos(yaw) * right, 100.1, -2 + std::cos(yaw) * along + std::sin(yaw) * right, yaw + turn }; };
        // brought near either end, turned either way round: in line, its groove on the other's tongue
        for (const double end : { 1., -1. }) for (const double round : { 0., PI }) {
            const Goes g = Next(by(end * 3.2, .3, round + .01), { first }, .8);
            CHECK(g.there && std::fabs(std::hypot(g.at.x - 4, g.at.z + 2) - LONG - .006) < 1e-6 && std::fabs(std::remainder(g.at.yaw - yaw, 2 * PI)) < 1e-6 && g.off < .4);
        }
        // in a bend: as far as it was turned, 10 degrees at most, and never into each other
        for (const double turn : { .05, -.1, .17, -.4 }) {
            const Goes g = Next(by(3.1, 0, turn), { first }, .8);
            const double is = std::remainder(g.at.yaw - yaw, 2 * PI);
            CHECK(g.there && std::fabs(is - std::clamp(turn, -BEND, BEND)) < 1e-6 && Overlap(first, g.at) < .003 && Overlap(first, g.at) > -.02);
        }
        CHECK(!Next(by(3.1, 0, PI / 2), { first }, .8).there && !Next(by(4.5, 0, 0), { first }, .8).there && !Next(by(0, 1, 0), { first }, .8).there);
        CHECK(!Next(by(3.1, 0, 0), { first, by(3, 0, 0) }, .8).there);      // there is one already
    }
    // a whole bend of 60 pieces, each from the one before, and the row stays closed
    std::vector<Stood> row{ { 0, 100, 0, 0 } };
    for (int i = 0; i < 60; i++) { const Stood& l = row.back(); const Goes g = Next({ l.x + 3 * std::sin(l.yaw + .03), 100, l.z + 3 * std::cos(l.yaw + .03), l.yaw + .06 }, row, .8); CHECK(g.there); row.push_back(g.at); }
    for (size_t i = 1; i < row.size(); i++) { CHECK(Overlap(row[i - 1], row[i]) < .003); CHECK(std::hypot(row[i].x - row[i - 1].x, row[i].z - row[i - 1].z) < 3.04); }

    const double line[] = { 0, 100, 0, 0, 100, 200 };
    std::vector<std::pair<Stood, double>> all;
    for (int i = 0; i < 20; i++) all.push_back({ { -8, 100, 30 + i * 3.006, 0 }, LONG });
    CHECK(std::fabs(Meters(all, { line, 2, 0, 0, 8, 7 }) - 60) < .6 && Meters(all, { line, 2, 0, 0, -8, 7 }) == 0 && std::fabs(Meters(all, { line, 2, 0, 40, 8, 7 }) - 11.5) < .3);
    const size_t one = all.size(); for (size_t i = 0; i < one; i++) { auto b = all[i]; b.first.x -= .7; all.push_back(b); }
    CHECK(std::fabs(Meters(all, { line, 2, 0, 0, 8, 7 }) - 60) < .6);      // a second row beside it is no more meters
    CHECK(Meters({ { { -8, 100, 50, PI / 2 }, LONG } }, { line, 2, 0, 0, 8, 7 }) < .3);      // one that stands across the road closes nothing along it
    CHECK(Meters(all, { nullptr, 0, 0, 0, 0, 0 }) == 0);
    return ::Done();
}
