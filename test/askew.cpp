// Boards at any angle: how they come to meet, and that the concrete against them is as much as the form's true shape holds
#include "../src/mix/store.h"
#include "field.h"
#include <random>

static double Of_(const std::vector<Tri>& all) {                   // m2 seen from above
    double v = 0;
    for (const Tri& t : all) v += ((t.p[1][2] - t.p[0][2]) * (t.p[2][0] - t.p[0][0]) - (t.p[1][0] - t.p[0][0]) * (t.p[2][2] - t.p[0][2])) / 2;
    return v;
}
static Board At_(int size, double x, double z, double yaw, double top) { Board b; b.size = size; b.askew = true; b.x = x; b.z = z; b.yaw = std::remainder(yaw, 2 * PI); b.top = top; return b; }
// A rectangle of a x b boards of 2 m, turned, with the braces outside
static std::vector<Board> Turned(double x, double z, double yaw, int a, int b, double top, int size = 2) {
    std::vector<Board> all;
    const double m = SIZES[size].lng / 100., s = std::sin(yaw), c = std::cos(yaw);
    const auto at = [&](double left, double on, double turn) { all.push_back(At_(size, x + c * left + s * on, z - s * left + c * on, yaw + turn, top)); };
    for (int i = 0; i < b; i++) { const double on = (i + .5 - b / 2.) * m; at(a * m / 2, on, 0); at(-a * m / 2, on, PI); }
    for (int i = 0; i < a; i++) { const double on = (i + .5 - a / 2.) * m; at(on, b * m / 2, -PI / 2); at(on, -b * m / 2, PI / 2); }
    return all;
}
int main() {
    {   // the shape itself, at many angles and places: it closes, holds what it should, and nothing is lost on the way into the ground
        std::mt19937 any(5);
        std::uniform_real_distribution<double> u(-1, 1);
        double worst = 0; size_t most = 0;
        for (int i = 0; i < 120; i++) {
            Field f; Site s(f);
            const double yaw = i < 10 ? i * PI / 20 : u(any) * PI, x = i < 10 ? 0 : u(any) * 5, z = i < 10 ? 0 : u(any) * 5;
            s.Boards(Turned(x, z, yaw, 2, 1, 100.15));
            CHECK(s.Forms().size() == 1);
            if (s.Forms().size() != 1) { printf("yaw %.3f at %.3f %.3f: %zu forms\n", yaw, x, z, s.Forms().size()); continue; }
            const double room = s.Room(s.Forms()[0]);
            worst = std::max(worst, std::fabs(room - 1.2));
            CHECK(Near(s.Pour(x + .3, z + .2, .7, 0), .7) && Near(s.Volume(), .7, 1e-6));
            CHECK(Near(s.Pour(x, z, .3, 0), .3) && Near(s.Volume(), 1, 1e-6));
            std::vector<Tri> cut;
            double m2 = 0;
            for (const Piece& p : s.Surface(&cut)) m2 += p.w * p.l / 16.;
            CHECK(Near(m2 + Of_(cut), 8, 2e-3));                   // drawn to the edge, and nothing twice
            if (!Near(m2 + Of_(cut), 8, 2e-3)) printf("wet: yaw %.4f at %.3f %.3f: %.4f + %.4f\n", yaw, x, z, m2, Of_(cut));
            most = std::max(most, cut.size());
            s.Pour(x, z, .2, 0);
            Wait(s, 700);
            CHECK(Near(f.Volume(f.concrete), 1.2, 1e-4) && s.All().empty() && s.Slabs().size() == 1);
            const Slab& b = s.Slabs()[0];
            CHECK(b.finished && Near(b.M2(.25), 8, 1e-3) && Near(b.m3, 1.2, 1e-4) && Near(b.Thick(.25), .15, 1e-4));
            double tops = 0;
            for (const Block& k : Blocks(f, b)) tops += k.w * k.l / 16.;
            const Edge e = EdgeOf(f, b);
            double sides = 0;
            for (const Line& l : e.sides) sides += std::hypot(l.x1 - l.x0, l.z1 - l.z0);
            CHECK(Near(tops + Of_(e.tops), 8, 2e-3) && Near(e.top, 100.15, .02));
            CHECK(std::fabs(std::remainder(yaw, PI / 2)) < 1e-6 || Near(sides, 12, .1));
            if (!Near(tops + Of_(e.tops), 8, 2e-3) || !Near(sides, 12, .1)) printf("yaw %.3f at %.2f %.2f: tops %.3f + %.3f, sides %.3f in %zu\n", yaw, x, z, tops, Of_(e.tops), sides, e.sides.size());
        }
        CHECK(worst < 1e-3);
        printf("the room is out by %.6f m3 at most, %zu triangles for 12 m of edge at most\n", worst, most);
    }
    {   // one after the other round the form, as one does
        std::mt19937 any(4);
        std::uniform_real_distribution<double> u(-1, 1);
        int closed = 0;
        for (int i = 0; i < 300; i++) {
            Field f;
            const double yaw = i == 0 ? PI / 4 : u(any) * PI;
            const std::vector<Board> to = Turned(1, 2, yaw, 1, 1, 0);
            std::vector<Board> all;
            for (int k : { 0, 2, 1, 3 }) {
                double x = to[0].x, z = to[0].z, by = 0;           // the form has shifted and turned with what drew the first ones
                if (!all.empty()) { Middle(all[0], .25, &x, &z); by = Yaw(all[0]) - to[0].yaw; }
                const double dx = to[(size_t)k].x - to[0].x, dz = to[(size_t)k].z - to[0].z, sn = std::sin(by), cs = std::cos(by);
                const Spot s = StandAt(f, all, 2, to[(size_t)k].yaw + by + u(any) * .04, x + dx * cs + dz * sn + u(any) * .12, z - dx * sn + dz * cs + u(any) * .12);
                CHECK(s.why.empty());
                if (!s.why.empty()) { printf("yaw %.3f, board %d: %s\n", yaw, k, s.why.c_str()); for (const Board& b : all) printf("   %d %.3f %.3f %.3f %d %d\n", b.askew, b.x, b.z, b.yaw, b.line, b.from); printf("   now %d %.3f %.3f %.3f\n", s.board.askew, s.board.x, s.board.z, s.board.yaw); }
                all.push_back(s.board);
            }
            Site s(f);
            s.Boards(all);
            closed += s.Forms().size() == 1;
        }
        printf("%d of 300 closed when stood up one after the other\n", closed);
        CHECK(closed >= 297);
    }
    {   // a triangle of 1, 1 and .5 m, which no square to the map can make
        Field f;
        std::vector<Board> all;
        const auto put = [&](int size, double yaw, double x, double z) { const Spot s = StandAt(f, all, size, yaw, x, z); CHECK(s.why.empty()); if (!s.why.empty()) puts(s.why.c_str()); all.push_back(s.board); };
        const double lean = std::asin(.25);
        put(1, .5 - lean, 0, 0);
        const Line a = LineOf(all[0], .25);
        put(1, .5 + lean - PI, a.x1 + std::sin(.5 + lean - PI) * .5, a.z1 + std::cos(.5 + lean - PI) * .5);
        const Line b = LineOf(all[1], .25);
        put(0, std::atan2(a.x0 - b.x1, a.z0 - b.z1), (a.x0 + b.x1) / 2, (a.z0 + b.z1) / 2);
        Site s(f);
        s.Boards(all);
        CHECK(s.Forms().size() == 1);
        if (!s.Forms().empty()) printf("triangle holds %.4f m3\n", s.Room(s.Forms()[0]));
        if (!s.Forms().empty()) CHECK(Near(s.Room(s.Forms()[0]), .15 * .5 * std::sqrt(1 - .0625) / 2, 2e-3));
    }
    {   // a slanted end on a form that is square to the map: the two kinds close one form
        Field f; Site s(f);
        std::vector<Board> all;
        const auto grid = [&](int size, int side, int line, int from) { Board b; b.size = size; b.side = side; b.line = line; b.from = from; b.top = 100.15; all.push_back(b); };
        grid(2, 2, 0, 0); grid(1, 0, 4, 0); grid(1, 1, 0, 0);      // 1 m wide, 2 m long on one side, 1 m on the other: the end goes up at 45 degrees
        const Spot e = StandAt(f, all, SizeNamed("15x100"), -PI / 4 + .02, .5, 1.5);
        CHECK(e.board.askew && e.why.empty());
        s.Boards(all);
        CHECK(s.Forms().empty());
        all.push_back(At_(1, .5, 1.5, -PI / 4, 100.15));           // 1.41 m is no length one can buy: two that overlap close it
        all.push_back(At_(1, .30, 1.70, -PI / 4, 100.15)); all.push_back(At_(1, .70, 1.30, -PI / 4, 100.15));
        s.Boards(all);
        CHECK(s.Forms().size() == 1);
        if (!s.Forms().empty()) CHECK(Near(s.Room(s.Forms()[0]), 1.5 * .15, 1e-3));
    }
    {   // two slabs side by side, the second against the hard edge of the first
        Field f; Site s(f);
        s.Boards(Turned(0, 0, .5, 1, 1, 100.15));
        s.Pour(0, 0, .6, 0);
        Wait(s, 700);
        CHECK(Near(f.Volume(f.concrete), .6, 1e-4));
        s.Boards({});
        const double c = std::cos(.5), n = std::sin(.5);
        std::vector<Board> second = Turned(2 * c, -2 * n, .5, 1, 1, 100.15);
        second.erase(second.begin() + 1);                          // its near side is the first slab
        s.Boards(second);
        CHECK(s.Forms().size() == 1);
        s.Pour(2 * c, -2 * n, .6, 0);
        Wait(s, 700);
        CHECK(s.Slabs().size() == 2 && Near(Total(s, f), 1.2, .02));
    }
    {   // bars at that angle, and the knowledge of them in the slab
        Field f; Site s(f);
        s.Boards(Turned(0, 0, .6, 1, 1, 100.15));
        Bar b; b.askew = true; b.yaw = .6; b.cells = 4;
        CHECK(s.Refuses(b).empty() && s.Lay(b) && !s.Refuses(b).empty() && s.BarNear(.05, .05, .3) == 0);
        b.x = std::cos(.6) * .9; b.z = -std::sin(.6) * .9;
        CHECK(s.Refuses(b).empty());
        b.x *= 1.2; b.z *= 1.2;
        CHECK(!s.Refuses(b).empty());
        b.x = b.z = 0; b.yaw = 2.1; b.cells = 8;
        CHECK(s.Refuses(b).empty() == (std::fabs(std::sin(1.5)) > 0));
        s.Pour(0, 0, .6, 0);
        Wait(s, 700);
        int with = 0;
        for (const SlabCell& c : s.Slabs()[0].cells) with += c.bar;
        CHECK(with >= 8 && with < 40 && s.Bars().empty());
    }
    {   // a curb, and its length
        Field f; Site s(f);
        std::vector<Board> all;
        const double yaw = .7, n = std::sin(yaw), c = std::cos(yaw);
        for (int i = 0; i < 4; i++) for (int way : { 1, -1 }) all.push_back(At_(2, c * .25 * way + n * (2 * i - 3), -n * .25 * way + c * (2 * i - 3), way > 0 ? yaw : yaw + PI, 100.15));
        for (int way : { 1, -1 }) all.push_back(At_(0, n * 4 * way, c * 4 * way, yaw - PI / 2 * way, 100.15));
        s.Boards(all);
        CHECK(s.Forms().size() == 1);
        s.Pour(0, 0, 9, 0);
        Wait(s, 700);
        CHECK(!s.Slabs().empty() && std::fabs(Curb(s.Slabs()[0], .25) - 8) < .7);
        if (!s.Slabs().empty()) printf("a curb of 8 m counts as %.2f\n", Curb(s.Slabs()[0], .25));
    }
    {   // the file knows all of it, wet and hard
        Field f; Site s(f);
        const std::vector<Board> boards = Turned(1, 1, .4, 1, 1, 100.15);
        s.Boards(boards);
        Bar r; r.askew = true; r.x = r.z = 1; r.yaw = .4; r.cells = 4;
        s.Lay(r);
        s.Pour(1, 1, .4, 0);
        Book b, back; std::string why;
        b.now.boards = boards; b.now.site = s.Keep();
        CHECK(Read(Print(b), &back, &why) && back.now.boards.size() == 4 && Same(back.now.boards[0], boards[0]) && back.now.site.bars.size() == 1 && back.now.site.bars[0].askew);
        Site t(f);
        t.Boards(back.now.boards); t.Take(back.now.site);
        CHECK(Near(t.Volume(), .4, 1e-5) && t.Forms().size() == 1);
        t.Pour(1, 1, .2, 0);
        Wait(t, 700);
        CHECK(Near(f.Volume(f.concrete), .6, 1e-4));
        b.now.boards.clear(); b.now.site = t.Keep();
        CHECK(Read(Print(b), &back, &why) && back.now.site.slabs.size() == 1);
        if (!back.now.site.slabs.empty()) {
            const Slab &p = t.Slabs()[0], &q = back.now.site.slabs[0];
            CHECK(p.cuts.size() == q.cuts.size() && p.sides.size() == q.sides.size() && Near(p.M2(.25), q.M2(.25), 1e-3));
            CHECK(Near(Of_(EdgeOf(f, p).tops), Of_(EdgeOf(f, q).tops), 1e-3));
        }
    }
    {   // told from its body, and not from that of another
        const Board b = At_(3, 3.3, -2.2, 1.1, 100.4);
        const Body o = BodyOf(b, .25);
        CHECK(FromBody(3, 0, o.x + .02, o.z, o.yaw + .03, b, .25) && !FromBody(3, 0, o.x + .2, o.z, o.yaw, b, .25) && !FromBody(2, 0, o.x, o.z, o.yaw, b, .25));
    }
    return Done();
}
