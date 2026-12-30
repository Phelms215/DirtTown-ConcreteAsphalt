// Hundreds of boards and thousands of wet cells
#include "field.h"
#include <chrono>
static double Ms(const std::chrono::steady_clock::time_point& t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }
int main() {
    Field f; Site s(f);
    std::vector<Board> all;
    for (int x = -60; x < 48; x += 16) for (int z = -60; z < 48; z += 16) for (const Board& b : Round(Box{ x, z, x + 12, z + 12 }, 100.15)) all.push_back(b);
    auto t = std::chrono::steady_clock::now();
    s.Boards(all);
    const double look = Ms(t);
    CHECK(s.Forms().size() == 49 && all.size() == 1176);
    t = std::chrono::steady_clock::now();
    for (const Form& form : s.Forms()) s.Pour(f.X(form.cells[0]), f.Z(form.cells[0]), 1.3, 0);
    const double pour = Ms(t) / 49;
    CHECK(s.All().size() == 7056);
    t = std::chrono::steady_clock::now();
    const size_t pieces = s.Surface().size();
    const double surface = Ms(t);
    CHECK(pieces == 196);
    t = std::chrono::steady_clock::now();
    for (int i = 0; i < 600; i++) { s.now += 1 / 60.; s.Settle(); }
    const double tick = Ms(t) / 600;
    s.now += 600;
    t = std::chrono::steady_clock::now();
    double worst = 0;
    for (int i = 0; i < 60; i++) { const auto u = std::chrono::steady_clock::now(); s.Settle(); worst = std::max(worst, Ms(u)); }
    CHECK(s.Volume() == 0 && s.Slabs().size() == 49 && Near(f.Volume(f.concrete), 49 * 1.3, 1e-2));
    printf("%zu boards: finding the forms %.1f ms. One pour %.2f ms. 7056 wet cells: drawn anew %.1f ms, a tick %.4f ms, worst tick while all of it sets %.1f ms\n", all.size(), look, pour, surface, tick, worst);
    CHECK(tick < .5);
    return Done();
}
