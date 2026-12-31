#include "store.h"
#include "data.h"
#include "file.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>

namespace mix {
namespace fs = std::filesystem;
static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static bool There(const std::string& f) { std::error_code e; return fs::exists(P(f), e); }
static fs::file_time_type Time(const std::string& f) {
    std::error_code e;
    const auto t = fs::last_write_time(P(f), e);
    return e ? fs::file_time_type{} : t;
}
static std::string Stamp(const std::string& f) { return f.empty() ? "" : std::to_string((long long)Time(f).time_since_epoch().count()); }
static std::string Safe(std::string s) {
    for (char& c : s) if (strchr("\\/:*?\"<>|", c) || (unsigned char)c < 32) c = '_';
    return s;
}

// ---- the text. Cells go in rows along x, those side by side together
template <class T, class F> static void Rows(std::vector<T> all, F at, const std::function<void(const T*, size_t)>& row) {
    std::sort(all.begin(), all.end(), [&](const T& a, const T& b) { const At p = at(a), q = at(b); return p.z != q.z ? p.z < q.z : p.x < q.x; });
    for (size_t i = 0, n; i < all.size(); i += n) {
        const At p = at(all[i]);
        for (n = 1; i + n < all.size() && at(all[i + n]) == At{ p.x + (int)n, p.z }; n++) {}
        row(&all[i], n);
    }
}
static double Round(double v, double to) { return std::round(v * to) / to; }
static void Add(Data& d, const std::string& when, const State& s) {
    for (const Board& b : s.boards) {
        Table& t = d.Add(when + "board").Set("size", std::to_string(SIZES[b.size].high) + "x" + std::to_string(SIZES[b.size].lng)).Set("top", b.top).Set("cut", b.cut);
        if (b.askew) t.Set("askew", Array{ b.x, b.z, b.yaw });
        else t.Set("side", b.side).Set("line", b.line).Set("from", b.from);
    }
    using Cell = std::pair<At, Wet>;
    Rows<Cell>(s.site.wet, [](const Cell& c) { return c.first; }, [&](const Cell* c, size_t n) {
        Array m, age, ground, brim;
        std::string finish;
        for (size_t i = 0; i < n; i++) {
            const Wet& w = c[i].second;
            m.push_back(Round(w.m, 1e8)); age.push_back(Round(-w.born, 100)); ground.push_back(Round(w.ground, 1e5));
            brim.push_back(std::isfinite(w.brim) ? Value(Round(w.brim, 1e5)) : Value("none"));
            finish += (char)('0' + w.finish + (w.counted ? 3 : 0));
        }
        const auto same = [](Array& a) { if (std::all_of(a.begin(), a.end(), [&](const Value& v) { return v == a[0]; })) a.resize(1); };
        same(age); same(brim);
        d.Add(when + "wet").Set("at", Array{ c->first.x, c->first.z }).Set("m", m).Set("age", age).Set("ground", ground).Set("brim", brim).Set("finish", finish);
    });
    for (const Bar& b : s.site.bars) if (b.askew) d.Add(when + "bar").Set("askew", Array{ b.x, b.z, b.yaw }).Set("cells", b.cells);
    else d.Add(when + "bar").Set("at", Array{ b.from.x, b.from.z }).Set("along_x", b.along_x).Set("cells", b.cells);
    for (const Slab& b : s.site.slabs) {
        d.Add(when + "slab").Set("id", (double)b.id).Set("top", b.top).Set("m3", b.m3).Set("room", b.room).Set("finished", b.finished);
        Rows<SlabCell>(b.cells, [](const SlabCell& c) { return c.at; }, [&](const SlabCell* c, size_t n) {
            std::string look;
            for (size_t i = 0; i < n; i++) look += (char)('0' + c[i].finish + (c[i].bar ? 3 : 0));
            Table& t = d.Add(when + "slab_row").Set("slab", (double)b.id).Set("at", Array{ c->at.x, c->at.z }).Set("look", look);
            if (std::any_of(c, c + n, [](const SlabCell& k) { return k.part != 1; })) { Array part; for (size_t i = 0; i < n; i++) part.push_back(Round(c[i].part, 1e6)); t.Set("part", part); }
        });
        for (const SlabCut& c : b.cuts) {
            Array p;
            for (const Dot& q : c.shape) { p.push_back(Round(q.x, 1e5)); p.push_back(Round(q.z, 1e5)); }
            d.Add(when + "slab_cut").Set("slab", (double)b.id).Set("at", Array{ c.at.x, c.at.z }).Set("shape", p);
        }
        for (const Line& l : b.sides) d.Add(when + "slab_side").Set("slab", (double)b.id).Set("line", Array{ l.x0, l.z0, l.x1, l.z1 });
    }
    for (const Rig& r : s.rigs) {
        Table& t = d.Add(when + "truck").Set("item", r.item).Set("at", Array{ r.at[0], r.at[1], r.at[2] }).Set("m3", r.load.m3).Set("age", r.load.age);
        if (r.load.gravel > 0) t.Set("gravel", r.load.gravel);
        if (r.load.cement > 0) t.Set("cement", r.load.cement);
        if (r.wide > 0) t.Set("wide", r.wide);
        if (r.deep > 0) t.Set("deep", r.deep);
    }
    using HotOne = std::pair<At, HotCell>;
    Rows<HotOne>(s.asphalt.hot, [](const HotOne& c) { return c.first; }, [&](const HotOne* c, size_t n) {
        Array m, age;
        std::string passes;
        for (size_t i = 0; i < n; i++) { m.push_back(Round(c[i].second.m, 1e5)); age.push_back(Round(c[i].second.age, 1)); passes += (char)('0' + std::min<int>(c[i].second.passes, 9)); }
        if (std::all_of(age.begin(), age.end(), [&](const Value& v) { return v == age[0]; })) age.resize(1);
        d.Add(when + "hot_mix").Set("at", Array{ c->first.x, c->first.z }).Set("m", m).Set("age", age).Set("passes", passes);
    });
    using NewOne = std::pair<At, NewCell>;
    Rows<NewOne>(s.asphalt.fresh, [](const NewOne& c) { return c.first; }, [&](const NewOne* c, size_t n) {
        for (size_t i = 0, k; i < n; i += k) {                     // half a minute more or less is not seen
            const auto age = [&](size_t j) { return std::round(-c[j].second.born / 30) * 30; };
            for (k = 1; i + k < n && age(i + k) == age(i) && c[i + k].second.rough == c[i].second.rough; k++) {}
            Table& t = d.Add(when + "new_asphalt").Set("at", Array{ c[i].first.x, c[i].first.z }).Set("cells", (double)k).Set("age", age(i));
            if (c[i].second.rough) t.Set("rough", true);
        }
    });
    for (const Haul& h : s.hauls) {
        Table& t = d.Add(when + "haul").Set("item", h.item).Set("at", Array{ h.at[0], h.at[1], h.at[2] }).Set("m3", h.m3).Set("age", h.age);
        if (h.back) t.Set("back", true);
        if (h.held > 0) t.Set("held", h.held);
    }
    for (const Part& p : s.parts) {
        Table& t = d.Add(when + "bridge_part").Set("item", p.item).Set("foot", Array{ p.foot[0], p.foot[1], p.foot[2] }).Set("yaw", p.yaw).Set("based", p.based);
        if (p.m3 > 0) t.Set("m3", p.m3).Set("age", p.age);
    }
    for (const Pallet& p : s.pallets) d.Add(when + "pallet").Set("at", Array{ p.at[0], p.at[1], p.at[2] }).Set("left", p.left);
    if (s.grindings > 0) d.Add(when + "plant").Set("grindings", s.grindings);
}
std::string Print(const Book& b) {
    Data d;
    d.top.Set("format", 1).Set("stamp", b.stamp);
    Add(d, "", b.now);
    Add(d, "saved_", b.saved);
    return Write(d);
}

static bool Place(const Table& t, At* a) {
    const std::vector<double> v = t.Numbers("at");
    if (v.size() != 2 || std::fabs(v[0]) > 1e6 || std::fabs(v[1]) > 1e6) return false;
    *a = { (int)v[0], (int)v[1] };
    return true;
}
static int Whole(const Table& t, const char* key) { return (int)std::clamp(t.Number(key), -1e6, 1e6); }
static bool Askew(const Table& t, double* x, double* z, double* yaw) {
    const std::vector<double> v = t.Numbers("askew");
    if (v.size() != 3 || std::fabs(v[0]) > 1e5 || std::fabs(v[1]) > 1e5 || std::fabs(v[2]) > 7) return false;
    *x = v[0]; *z = v[1]; *yaw = v[2];
    return true;
}
static State All(const Data& d, const std::string& when) {        // what makes no sense is left out
    State s;
    for (const Table* t : d.All(when + "board")) {
        Board b;
        b.size = SizeNamed(t->Text("size")); b.side = Whole(*t, "side"); b.line = Whole(*t, "line"); b.from = Whole(*t, "from");
        b.top = t->Number("top"); b.cut = Whole(*t, "cut");
        if (t->Find("askew")) { if (!Askew(*t, &b.x, &b.z, &b.yaw)) continue; b.askew = true; }
        if (b.size >= 0 && b.side >= 0 && b.side < 4 && b.cut >= 0 && b.cut < 4) s.boards.push_back(b);
    }
    for (const Table* t : d.All(when + "wet")) {
        At a;
        const std::vector<double> m = t->Numbers("m"), age = t->Numbers("age"), ground = t->Numbers("ground"), brim = t->Numbers("brim");
        const std::string finish = t->Text("finish");
        const size_t n = m.size();
        if (!Place(*t, &a) || !n || ground.size() != n || finish.size() != n || (age.size() != 1 && age.size() != n) || brim.size() > n) continue;
        const Value* tops = t->Find("brim");
        const Array* top = tops ? std::get_if<Array>(&tops->v) : nullptr;
        for (size_t i = 0; i < n; i++) {
            const int look = finish[i] - '0';
            if (!(m[i] > 0 && m[i] < 10) || look < 0 || look > 5) continue;
            Wet w;
            w.m = m[i]; w.born = -std::max(0., age[age.size() == 1 ? 0 : i]); w.ground = (float)ground[i];
            w.finish = (uint8_t)(look % 3); w.counted = look > 2;
            if (top && (top->size() == 1 || top->size() == n)) if (const double* b = std::get_if<double>(&(*top)[top->size() == 1 ? 0 : i].v)) w.brim = *b;
            s.site.wet.push_back({ { a.x + (int)i, a.z }, w });
        }
    }
    for (const Table* t : d.All(when + "bar")) {
        Bar b;
        b.along_x = t->Flag("along_x"); b.cells = Whole(*t, "cells");
        b.askew = t->Find("askew") != nullptr;
        if ((b.askew ? Askew(*t, &b.x, &b.z, &b.yaw) : Place(*t, &b.from)) && b.cells > 0 && b.cells <= 40) s.site.bars.push_back(b);
    }
    for (const Table* t : d.All(when + "slab")) {
        Slab b;
        const double id = t->Number("id");
        if (!(id >= 1 && id < 4e9)) continue;
        b.id = (uint32_t)id; b.top = t->Number("top"); b.m3 = t->Number("m3"); b.room = t->Number("room"); b.finished = t->Flag("finished");
        s.site.slabs.push_back(b);
    }
    for (const Table* t : d.All(when + "slab_row")) {
        At a;
        const std::string look = t->Text("look");
        const auto b = std::find_if(s.site.slabs.begin(), s.site.slabs.end(), [&](const Slab& k) { return k.id == t->Number("slab"); });
        if (!Place(*t, &a) || b == s.site.slabs.end()) continue;
        const std::vector<double> part = t->Numbers("part");
        for (size_t i = 0; i < look.size(); i++) if (look[i] >= '0' && look[i] <= '5')
            b->cells.push_back({ { a.x + (int)i, a.z }, (uint8_t)((look[i] - '0') % 3), look[i] > '2', part.size() == look.size() && part[i] > 0 && part[i] < 9 ? (float)part[i] : 1 });
    }
    const auto whose = [&](const Table& t) { return std::find_if(s.site.slabs.begin(), s.site.slabs.end(), [&](const Slab& k) { return k.id == t.Number("slab"); }); };
    for (const Table* t : d.All(when + "slab_cut")) {
        SlabCut c;
        const std::vector<double> p = t->Numbers("shape");
        const auto b = whose(*t);
        if (!Place(*t, &c.at) || b == s.site.slabs.end() || p.size() < 6 || p.size() > 32 || p.size() % 2) continue;
        for (size_t i = 0; i < p.size(); i += 2) c.shape.push_back({ p[i], p[i + 1] });
        b->cuts.push_back(std::move(c));
    }
    for (const Table* t : d.All(when + "slab_side")) {
        const std::vector<double> p = t->Numbers("line");
        const auto b = whose(*t);
        if (b != s.site.slabs.end() && p.size() == 4 && std::hypot(p[2] - p[0], p[3] - p[1]) > .001) b->sides.push_back({ p[0], p[1], p[2], p[3] });
    }
    std::erase_if(s.site.slabs, [](const Slab& b) { return b.cells.empty(); });
    for (const Table* t : d.All(when + "truck")) {
        Rig r;
        const std::vector<double> at = t->Numbers("at");
        r.item = t->Text("item");
        if (r.item.empty() || at.size() != 3) continue;
        std::copy(at.begin(), at.end(), r.at);
        const auto much = [&](const char* key, double most) { return std::clamp(t->Number(key), 0., most); };
        r.load = { much("m3", HOPPER), much("age", 1e9), much("gravel", TOWED), much("cement", 2 * TOWED), 0 };
        r.wide = much("wide", WIDTH_MOST); r.deep = much("deep", GRIND_MOST);
        s.rigs.push_back(r);
    }
    for (const Table* t : d.All(when + "pallet")) {
        const std::vector<double> at = t->Numbers("at");
        Pallet p;
        p.left = Whole(*t, "left");
        if (at.size() != 3 || !std::isfinite(at[0] + at[1] + at[2]) || p.left < 1 || p.left > 100) continue;
        std::copy(at.begin(), at.end(), p.at);
        s.pallets.push_back(p);
    }
    for (const Table* t : d.All(when + "bridge_part")) {
        Part p;
        const std::vector<double> foot = t->Numbers("foot");
        p.item = t->Text("item"); p.yaw = t->Number("yaw"); p.based = t->Flag("based"); p.m3 = std::clamp(t->Number("m3"), 0., 100.); p.age = std::clamp(t->Number("age"), 0., 1e9);
        if (p.item.empty() || foot.size() != 3 || !std::isfinite(foot[0] + foot[1] + foot[2] + p.yaw)) continue;
        std::copy(foot.begin(), foot.end(), p.foot);
        s.parts.push_back(p);
    }
    for (const Table* t : d.All(when + "hot_mix")) {
        At a;
        const std::vector<double> m = t->Numbers("m"), age = t->Numbers("age");
        const std::string passes = t->Text("passes");
        if (!Place(*t, &a) || m.empty() || passes.size() != m.size() || (age.size() != 1 && age.size() != m.size())) continue;
        for (size_t i = 0; i < m.size(); i++) {
            if (!(m[i] > 0 && m[i] < 10) || passes[i] < '0' || passes[i] > '9') continue;
            HotCell c;
            c.m = m[i]; c.age = std::max(0., age[age.size() == 1 ? 0 : i]); c.passes = (uint8_t)(passes[i] - '0');
            s.asphalt.hot.push_back({ { a.x + (int)i, a.z }, c });
        }
    }
    for (const Table* t : d.All(when + "new_asphalt")) {
        At a;
        const int n = Whole(*t, "cells");
        if (!Place(*t, &a) || n < 1 || n > 100000) continue;
        for (int i = 0; i < n; i++) s.asphalt.fresh.push_back({ { a.x + i, a.z }, { -std::max(0., t->Number("age")), 0, t->Flag("rough") } });
    }
    for (const Table* t : d.All(when + "haul")) {
        Haul h;
        const std::vector<double> at = t->Numbers("at");
        h.item = t->Text("item"); h.m3 = std::clamp(t->Number("m3"), 0., 200.); h.age = std::clamp(t->Number("age"), 0., 1e9); h.back = t->Flag("back"); h.held = std::clamp(t->Number("held"), 0., h.m3);
        if (h.item.empty() || at.size() != 3 || !(h.m3 > 0)) continue;
        std::copy(at.begin(), at.end(), h.at);
        s.hauls.push_back(h);
    }
    if (const Table* t = d.One(when + "plant")) s.grindings = std::clamp(t->Number("grindings"), 0., 1e6);
    return s;
}
bool Read(const std::string& text, Book* out, std::string* why) {
    Data d;
    if (!Parse(text, &d, why)) return false;
    if (d.top.Number("format") != 1) { *why = "it is of a newer version"; return false; }
    out->stamp = d.top.Text("stamp"); out->now = All(d, ""); out->saved = All(d, "saved_");
    return true;
}

// ---- the files
static std::mutex lock;
static std::string trouble;
static void Say(const std::string& what) { const std::lock_guard<std::mutex> l(lock); trouble = what; }
std::string Store::Trouble() {
    const std::lock_guard<std::mutex> l(lock);
    std::string t;
    t.swap(trouble);
    return t;
}
std::string Store::NewFile() const { return home + "/sites/new-" + Safe(map) + ".toml"; }      // of a map that was not saved yet
std::string Store::File() const {
    if (save.empty()) return NewFile();
    const auto u = P(save).stem().u8string();
    return home + "/sites/" + std::string(u.begin(), u.end()) + ".toml";
}
void Store::Write() {
    if (!open || home.empty()) return;
    book.stamp = stamp;
    later([file = File(), left = left, failed = failed, all = std::make_shared<const Book>(book)] {
        std::string why;
        const bool ok = Keep(file, left, Print(*all), &why);
        if (!failed->exchange(!ok) && !ok) Say("the concrete was not saved: " + why);
    });
}
State Store::Open(const std::string& h, const std::string& m, const std::string& s) {
    wait();
    home = h; map = m; save = s; stamp = Stamp(s); book = {}; left.clear(); *failed = false; open = true;
    if (home.empty()) return {};
    if (save.empty()) { Remove(NewFile()); Write(); return {}; }   // a new game starts with nothing, and says so: else its first save would find what a deleted one of that name left

    // The first save of a new map may be the one the game makes while it closes. What we had then lies in the new game's file, and is
    // older than that save, but younger than anything an earlier game left under the same name
    const std::string new_one = NewFile(), file = Latest(File(), new_one, save);
    const bool first = file == new_one;
    std::string text, from, why, bad;
    Book read;
    if (LoadSafely(file, &text, &from)) {
        if (Read(text, &read, &why)) book.now = !first && read.stamp == stamp ? read.saved : read.now;
        else bad = "the file of the concrete could not be read: " + why;
    } else if (There(file)) bad = "the file of the concrete is damaged, and so are its copies";
    if (!bad.empty()) { Say(bad); Aside(file); }
    if (first) left = new_one;
    book.saved = book.now;
    Write();
    return book.now;
}
void Store::Put(State now) {
    if (!open) return;
    book.now = std::move(now);
    Write();
}
bool Store::Saved(const std::string& s) const { return open && !s.empty() && (s != save || Stamp(s) != stamp); }
void Store::Mark(const std::string& s, State now) {
    if (!open) return;
    if (save.empty()) left = NewFile();
    save = s; stamp = Stamp(s); book.now = std::move(now); book.saved = book.now;
    Write();
}
void Store::Again() { if (*failed) Write(); }
void Store::Close() {
    wait();
    if (*failed) { Write(); wait(); }
    open = false; book = {};
}
}
