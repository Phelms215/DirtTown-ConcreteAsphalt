// The file beside the player's saves, and a map that is left and opened again
#include "../src/mix/file.h"
#include "../src/mix/store.h"
#include "field.h"
#include <chrono>
#include <filesystem>
#include <fstream>
namespace fs = std::filesystem;
static const fs::path ROOT = fs::temp_directory_path() / "concrete_test";
static int minute = 0;
static void Saved(const std::string& f) {                          // the game writes its save, each later than the one before
    std::ofstream(f) << "game";
    fs::last_write_time(f, fs::file_time_type::clock::now() + std::chrono::minutes(++minute));
}
static State With(double m3) { State s; Rig r; r.item = "conc_mixer_truck"; r.at[0] = 3; r.load.m3 = m3; r.load.age = 7; s.rigs.push_back(r); return s; }
static double Has(const State& s) { return s.rigs.empty() ? -1 : s.rigs[0].load.m3; }

int main() {
    fs::remove_all(ROOT);
    fs::create_directories(ROOT / "saves");
    const std::string home = (ROOT / "concrete").string(), a = (ROOT / "saves/valley.save").string(), b = (ROOT / "saves/valley 2.save").string();
    const auto boards = Round(Box{ 0, 0, 12, 12 }, 100.15);
    {   // poured, half of it saved, played on, left: both states come back as they were
        Field f; Site s(f);
        const Field ground = f;
        s.Boards(boards);
        Bar bar; bar.from = { 0, 3 }; bar.along_x = true; bar.cells = 8;
        s.Lay(bar);
        s.Pour(1, 1, .7, 0); s.Pour(6, 6, .2, 0);
        s.now += 200; s.Settle();
        s.Float(1, 1, .5);
        Store t;
        t.Open(home, "valley.toml", "");
        const auto State_ = [&] { State k; k.boards = boards; k.site = s.Keep(); return k; };
        t.Put(State_());
        Saved(a);
        CHECK(t.Saved(a));
        t.Mark(a, State_());
        CHECK(!t.Saved(a));
        const double volume = s.Volume();
        s.Pour(1, 1, .65, 0);
        s.now += 100; s.Settle();
        t.Put(State_());
        t.Close();
        CHECK(t.Trouble().empty());

        Store u;                                                   // that save is loaded: what came after it is gone
        const State k = u.Open(home, "valley.toml", a);
        Field g = ground; Site r(g);
        r.Boards(k.boards); r.Take(k.site);
        CHECK(k.boards.size() == boards.size() && r.Forms().size() == 1 && r.Bars().size() == 1);
        CHECK(Near(r.Volume(), volume, 1e-6) && Near(r.Age(*r.WetAt({ 5, 5 })), 200, .1) && r.WetAt({ 3, 3 })->finish == SMOOTH);
        CHECK(std::isfinite(r.WetAt({ 3, 3 })->brim) && !std::isfinite(r.WetAt(g.Cell(6, 6))->brim));
        r.Pour(1, 1, .65, 0);
        Wait(r, 600);
        CHECK(r.Volume() == 0 && Near(g.Volume(g.concrete), volume + .65, 1e-3) && r.Slabs().size() == 1 && r.Slabs()[0].finished);
        State now; now.boards = k.boards; now.site = r.Keep();
        u.Put(now);
        Saved(a);                                                  // the game saves while it closes: we never saw it
        u.Close();

        Store v;                                                   // the latest state, then: the slab, nothing wet
        const State l = v.Open(home, "valley.toml", a);
        Site q(g);
        q.Boards(l.boards); q.Take(l.site);
        CHECK(q.Volume() == 0 && q.Slabs().size() == 1 && q.Slabs()[0].cells.size() == 144 && Near(q.Slabs()[0].m3, r.Slabs()[0].m3, 1e-6));
        int held = 0;
        for (const SlabCell& c : q.Slabs()[0].cells) held += c.bar;
        CHECK(held == 24);
        q.Take(k.site);                                            // our file is older than the ground: what is ground already does not come twice
        CHECK(!q.WetAt({ 5, 5 }) && !q.WetAt(g.Cell(6, 6)));
    }
    {   // half of it is ground when the map is closed
        Field f; Site s(f);
        s.Boards(Round(Box{ 0, 0, 40, 40 }, 100.15));
        s.Pour(1, 1, 15, 0);
        s.now = 601; s.Settle(); s.Settle();
        CHECK(!s.All().empty() && s.All().size() < 1600 && s.Slabs().size() == 1);
        Book k; k.now.site = s.Keep();
        Book r; std::string why;
        CHECK(Read(Print(k), &r, &why));
        Site q(f);
        q.Boards(Round(Box{ 0, 0, 40, 40 }, 100.15));
        q.Take(r.now.site);
        for (int i = 0; i < 20; i++) q.Settle();
        CHECK(q.Volume() == 0 && Near(f.Volume(f.concrete), 15, 1e-3) && q.Slabs().size() == 1 && Near(q.Slabs()[0].m3, 15, 1e-3));
    }
    {   // the text, and rubbish in it
        Book k; k.now = With(3); k.now.boards = boards; k.stamp = "12"; k.saved = With(1);
        k.now.rigs[0].load.gravel = .1;
        Book r; std::string why;
        CHECK(Read(Print(k), &r, &why) && Print(r) == Print(k) && r.stamp == "12" && Has(r.saved) == 1 && r.now.rigs[0].load.gravel == .1);
        CHECK(!Read("format = 2\n", &r, &why) && !Read("[[wet", &r, &why));
        const char* odd = "format = 1\n[[wet]]\nat = [1]\n[[wet]]\nat = [1, 2]\nm = [1, 2]\nage = [1]\nground = [5]\nfinish = \"00\"\n"
            "[[wet]]\nat = [1, 2]\nm = [-1, 0.1]\nage = [1]\nground = [5, 5]\nfinish = \"00\"\n[[wet]]\nat = [1, 2]\nm = [0.1]\nage = [1]\nground = [5]\nfinish = \"9\"\n"
            "[[board]]\nsize = \"15x7\"\n[[board]]\nsize = \"15x50\"\nside = 9\n[[slab]]\nid = 0\n[[slab]]\nid = 4\n[[slab_row]]\nslab = 9\nat = [1, 1]\nlook = \"00\"\n"
            "[[bar]]\nat = [1, 1]\ncells = 9000\n[[truck]]\nitem = \"x\"\nat = [1, 2]\n";
        CHECK(Read(odd, &r, &why) && r.now.site.wet.size() == 1 && r.now.boards.empty() && r.now.site.slabs.empty() && r.now.site.bars.empty() && r.now.rigs.empty());
    }
    {   // another slot keeps its own, and a new game starts with nothing
        Store s;
        s.Open(home, "valley.toml", a);
        s.Put(With(2)); Saved(a); s.Mark(a, With(2));
        s.Put(With(5)); Saved(b);
        CHECK(s.Saved(b));
        s.Mark(b, With(5));
        s.Close();
        Store t;
        CHECK(Has(t.Open(home, "valley.toml", a)) == 2 && Has(t.Open(home, "valley.toml", b)) == 5 && Has(t.Open(home, "valley.toml", "")) == -1);
    }
    {   // damaged: the copy before it, then none, and it says so
        const std::string f = home + "/sites/valley.toml";
        Store s;
        s.Open(home, "valley.toml", a);
        s.Put(With(4)); s.Put(With(6)); s.Close();
        Saved(a);
        std::ofstream(f, std::ios::trunc) << "half a fi";
        Store t;
        CHECK(Has(t.Open(home, "valley.toml", a)) == 4 && t.Trouble().empty());
        t.Close();
        for (const char* tail : { "", ".1", ".2", ".3" }) std::ofstream(f + tail, std::ios::trunc) << "rubbish";
        Store u;
        CHECK(Has(u.Open(home, "valley.toml", a)) == -1 && !u.Trouble().empty() && u.Trouble().empty() && fs::exists(f + ".broken"));
    }
    {   // no folder to write in
        std::ofstream(ROOT / "file") << "x";
        Store s;
        s.Open((ROOT / "file").string(), "valley.toml", a);
        s.Put(With(1));
        CHECK(!s.Trouble().empty());
        Store t;
        CHECK(Has(t.Open("", "valley.toml", a)) == -1);
        t.Put(With(1));
        CHECK(t.Trouble().empty());
    }
    fs::remove_all(ROOT);
    return Done();
}
