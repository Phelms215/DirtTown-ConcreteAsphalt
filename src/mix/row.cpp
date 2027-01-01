#include "row.h"
#include <algorithm>
#include <utility>

namespace mix::row {
double Gap(double bend) { return .006 + 2 * HALF_W * std::tan(std::fabs(bend) / 2); }
Goes Next(const Stood& hung, const std::vector<Stood>& row, double reach) {
    constexpr double TURN = 35 * PI / 180;
    Goes best;
    best.off = reach;
    for (const Stood& b : row) for (const int end : { 1, -1 }) {
        if (std::hypot(b.x - hung.x, b.z - hung.z) > LONG + reach + .5 || std::fabs(b.y - hung.y) > 2.5) continue;
        const double out = b.yaw + (end > 0 ? 0 : PI);             // the way the row goes on
        double turn = std::remainder(hung.yaw - out, PI);          // either way round
        if (std::fabs(turn) > TURN) continue;
        const double was = turn;
        turn = std::fabs(turn) < 1.5 * PI / 180 ? 0 : std::clamp(turn, -BEND, BEND);
        const double g = Gap(turn) / 2, to = out + turn;
        Stood at{ b.x + std::sin(out) * (LONG / 2 + g) + std::sin(to) * (LONG / 2 + g), b.y, b.z + std::cos(out) * (LONG / 2 + g) + std::cos(to) * (LONG / 2 + g), std::remainder(end > 0 ? to : to + PI, 2 * PI) };
        const double off = std::hypot(at.x - hung.x, at.z - hung.z);
        if (off >= best.off || std::any_of(row.begin(), row.end(), [&](const Stood& o) { return &o != &b && std::hypot(o.x - at.x, o.z - at.z) < LONG / 2 && std::fabs(o.y - at.y) < 1; })) continue;
        best = { true, at, off, std::fabs(was - turn) };
    }
    return best;
}
double Meters(const std::vector<std::pair<Stood, double>>& all, const Strip& s) {
    constexpr double BIN = .1;
    if (s.line.p.size() < 2 || s.to <= s.from) return 0;
    std::vector<char> there((size_t)std::ceil((s.to - s.from) / BIN) + 1);
    for (const auto& [b, lng] : all) {
        const int n = (int)std::ceil(lng / BIN * 1.5);
        for (int i = 0; i <= n; i++) { const double f = lng * ((double)i / n - .5) * .999; double at; if (s.Has(b.x + std::sin(b.yaw) * f, b.z + std::cos(b.yaw) * f, &at)) there[std::min(there.size() - 1, (size_t)((at - s.from) / BIN))] = 1; }
    }
    return std::min(s.to - s.from, BIN * (double)std::count(there.begin(), there.end(), (char)1));
}
}
