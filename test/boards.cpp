// Where a board stands, and how it comes to meet others
#include "../src/mix/boards.h"
#include "field.h"

static std::vector<Board> Put(Field& f, std::vector<Board> all, int size, int side, double x, double z, std::string* why = nullptr) {
    const Spot s = Stand(f, all, size, side, x, z);
    if (why) *why = s.why;
    if (s.why.empty()) all.push_back(s.board);
    return all;
}
int main() {
    CHECK(SizeNamed("15x200") == 2 && SizeNamed("60x200") == 9 && SizeNamed("rebar_200") == -1);
    {   // on the lines, and its top over the ground
        Field f;
        const Spot s = Stand(f, {}, SizeNamed("15x200"), 0, 1.07, 2.1);
        CHECK(s.why.empty() && s.board.line == 4 && s.board.from == 4 && Near(s.board.top, 100.15) && !AlongX(s.board));
        CHECK(Face(s.board, 0) == (At{ 3, 4 }) && Brace(s.board, 7) == (At{ 4, 11 }));
        const Spot t = Stand(f, {}, SizeNamed("15x200"), 1, 1.07, 2.1);
        CHECK(AlongX(t.board) && Face(t.board, 0) == (At{ 0, 8 }) && Brace(t.board, 0) == (At{ 0, 7 }));
        CHECK(!Stand(f, {}, 0, 0, 500, 0).why.empty());
    }
    {   // a rectangle by hand, each a little off: the ends meet, and it closes
        Field f;
        const int m2 = SizeNamed("15x200");
        std::vector<Board> all = Put(f, {}, m2, 0, 2, 1);          // braces away from the middle: +x
        all = Put(f, all, m2, 3, 1.2, 2.3);
        all = Put(f, all, m2, 2, .2, 1.3);
        all = Put(f, all, m2, 1, 1.1, -.2);
        CHECK(all.size() == 4);
        Site s(f);
        s.Boards(all);
        CHECK(s.Forms().size() == 1 && s.Forms()[0].cells.size() == 64);
        for (const Board& b : all) CHECK(b.cut == 0);              // round an outer corner nothing meets
        std::string why;
        Put(f, all, m2, 0, 2, 1, &why);
        CHECK(!why.empty() || Stand(f, all, m2, 0, 2, 1).board.from != all[0].from);
    }
    {   // round an inner corner the second body stops short of the first
        Field f;
        std::vector<Board> all = Put(f, {}, 1, 0, 0, .5);          // braces +x, from the corner at 0, 0 on
        const Spot s = Stand(f, all, 1, 3, .5, 0);                 // braces +z, from the same corner
        CHECK(s.why.empty() && s.board.cut != 0 && End(s.board, 0) == (At{ 0, 0 }));
        const Body made = BodyOf(s.board, .25);
        CHECK(8000 * made.half_x * made.half_y * made.half_z * SOLID >= LITRES);
        CHECK(Depth(RectOf(BodyOf(s.board, .25)), RectOf(BodyOf(all[0], .25))) <= .004);
    }
    {   // its top is level with its neighbour's when that is not too far off
        Field f([](double, double z) { return z > 2 ? .04 : 0.; });
        std::vector<Board> all = Put(f, {}, 1, 0, 0, 1.5);
        const Spot s = Stand(f, all, 1, 0, 0, 2.5);
        CHECK(s.why.empty() && Near(s.board.top, all[0].top) && Near(s.high, 100.04, 1e-5));
        Field g([](double, double z) { return z > 2 ? .12 : 0.; });
        all = Put(g, {}, 1, 0, 0, 1.5);
        CHECK(Stand(g, all, 1, 0, 0, 2.5).board.top > all[0].top + .1);
    }
    {   // level with a slab it joins
        Field f;
        for (int x = 0; x < 8; x++) for (int z = 0; z < 8; z++) Raise(f, { x, z }, .13, f.concrete);
        const Spot s = Stand(f, {}, 1, 1, 2.5, 0);
        CHECK(s.why.empty() && s.board.from == 8 && Near(s.board.top, 100.13, 1e-5));
    }
    {   // ground out of level
        Field f([](double, double z) { return z * .1; });
        CHECK(!Stand(f, {}, SizeNamed("15x200"), 0, 0, 0).why.empty() && Stand(f, {}, SizeNamed("15x100"), 0, 0, 0).why.empty());
        CHECK(Stand(f, {}, SizeNamed("60x100"), 0, 0, 0).why.empty() && Stand(f, {}, SizeNamed("15x50"), 0, 0, 0).why.empty());
    }
    {   // a board too short to give way at an inner corner: the one that stands there does, unless it is as short
        Field f;
        const int l = SizeNamed("30x100"), k = SizeNamed("30x50");
        std::vector<Board> all = Put(f, {}, l, 0, 0, .5);
        Spot s = Stand(f, all, k, 3, .25, 0);
        CHECK(s.why.empty() && s.board.cut == 0 && s.gives == 0 && s.gives_cut == 1 && End(s.board, 0) == (At{ 0, 0 }));
        all[0].cut = s.gives_cut;
        CHECK(Depth(RectOf(BodyOf(all[0], .25)), RectOf(BodyOf(s.board, .25))) <= .004);
        all = Put(f, {}, k, 0, 0, .25);
        s = Stand(f, all, k, 3, .25, 0);
        CHECK(!s.why.empty() && s.gives < 0);
        all = Put(f, {}, k, 0, 0, .25);                            // the long one second gives way itself
        s = Stand(f, all, l, 3, .5, 0);
        CHECK(s.why.empty() && s.gives < 0 && s.board.cut != 0);
    }
    {   // told from its body alone, also where one end is cut
        for (int size = 0; size < SIZE_COUNT; size++) for (int side = 0; side < 4; side++) for (int cut = 0; cut < 4; cut++) {
            Board b;
            b.size = size; b.side = side; b.line = -7; b.from = 13; b.top = 100.4; b.cut = cut;
            const int cuts = (cut & 1) + (cut >> 1);
            if (HalfLength(size, cuts) < .08) continue;
            const Body o = BodyOf(b, .25);
            Board r;
            CHECK(FromBody(size, cuts, o.x + .01, 100.4 - o.half_y, o.z - .01, o.yaw - 2 * PI + .02, .25, &r));
            CHECK(r.side == side && r.line == b.line && r.from == b.from && Near(r.top, 100.4) && r.cut == cut);
            CHECK(!FromBody(size, cuts, o.x, 100, o.z, o.yaw + .5, .25, &r) && !FromBody(size, cuts, o.x + .12, 100, o.z + .12, o.yaw, .25, &r));
        }
        for (int size = 0; size < SIZE_COUNT; size++) CHECK(HalfLength(size, 0) > .2);
    }
    return Done();
}
