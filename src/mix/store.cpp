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
static void Remove(const std::string& f) {
    std::error_code e;
    for (const char* tail : { "", ".1", ".2", ".3" }) fs::remove(P(f + tail), e);
}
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
    for (const Board& b : s.boards) d.Add(when + "board").Set("size", std::to_string(SIZES[b.size].high) + "x" + std::to_string(SIZES[b.size].lng))
        .Set("side", b.side).Set("line", b.line).Set("from", b.from).Set("top", b.top).Set("cut", b.cut);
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
    for (const Bar& b : s.site.bars) d.Add(when + "bar").Set("at", Array{ b.from.x, b.from.z }).Set("along_x", b.along_x).Set("cells", b.cells);
    for (const Slab& b : s.site.slabs) {
        d.Add(when + "slab").Set("id", (double)b.id).Set("top", b.top).Set("m3", b.m3).Set("room", b.room).Set("finished", b.finished);
        Rows<SlabCell>(b.cells, [](const SlabCell& c) { return c.at; }, [&](const SlabCell* c, size_t n) {
            std::string look;
            for (size_t i = 0; i < n; i++) look += (char)('0' + c[i].finish + (c[i].bar ? 3 : 0));
            d.Add(when + "slab_row").Set("slab", (double)b.id).Set("at", Array{ c->at.x, c->at.z }).Set("look", look);
        });
    }
    for (const Rig& r : s.rigs) {
        Table& t = d.Add(when + "truck").Set("item", r.item).Set("at", Array{ r.at[0], r.at[1], r.at[2] }).Set("m3", r.load.m3).Set("age", r.load.age);
        if (r.load.gravel > 0) t.Set("gravel", r.load.gravel);
        if (r.load.cement > 0) t.Set("cement", r.load.cement);
    }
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
static State All(const Data& d, const std::string& when) {        // what makes no sense is left out
    State s;
    for (const Table* t : d.All(when + "board")) {
        Board b;
        b.size = SizeNamed(t->Text("size")); b.side = Whole(*t, "side"); b.line = Whole(*t, "line"); b.from = Whole(*t, "from");
        b.top = t->Number("top"); b.cut = Whole(*t, "cut");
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
        if (Place(*t, &b.from) && b.cells > 0 && b.cells <= 40) s.site.bars.push_back(b);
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
        for (size_t i = 0; i < look.size(); i++) if (look[i] >= '0' && look[i] <= '5')
            b->cells.push_back({ { a.x + (int)i, a.z }, (uint8_t)((look[i] - '0') % 3), look[i] > '2' });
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
        s.rigs.push_back(r);
    }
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
    later([file = File(), all = std::make_shared<const Book>(book)] {
        std::string why;
        if (!SaveSafely(file, Print(*all), &why)) Say("the concrete was not saved: " + why);
    });
}
State Store::Open(const std::string& h, const std::string& m, const std::string& s) {
    wait();
    home = h; map = m; save = s; stamp = Stamp(s); book = {}; open = true;
    if (home.empty()) return {};
    if (save.empty()) { Remove(NewFile()); Write(); return {}; }   // a new game starts with nothing, and says so: else its first save would find what a deleted one of that name left

    const std::string own = File(), new_one = NewFile();
    // The first save of a new map may be the one the game makes while it closes. What we had then lies in the new game's file, and is
    // older than that save, but younger than anything an earlier game left under the same name
    const bool first = There(new_one) && Time(new_one) <= Time(save) && (!There(own) || Time(own) <= Time(new_one));
    const std::string& file = first ? new_one : own;
    std::string text, from, why, bad;
    Book read;
    if (LoadSafely(file, &text, &from)) {
        if (Read(text, &read, &why)) book.now = !first && read.stamp == stamp ? read.saved : read.now;
        else bad = "the file of the concrete could not be read: " + why;
    } else if (There(file)) bad = "the file of the concrete is damaged, and so are its copies";
    if (!bad.empty()) { Say(bad); std::error_code e; fs::rename(P(file), P(file + ".broken"), e); }
    if (first) Remove(new_one);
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
    const std::string left = save.empty() ? NewFile() : "";
    save = s; stamp = Stamp(s); book.now = std::move(now); book.saved = book.now;
    Write();
    if (!left.empty()) later([left] { Remove(left); });
}
void Store::Close() { open = false; wait(); book = {}; }
}
