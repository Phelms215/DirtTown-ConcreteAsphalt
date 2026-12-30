// How long one round of ours takes, in the log for every 600 of them when the setting for it is on
#pragma once
#include "host.h"
#include <algorithm>
#include <map>
#include <string>
#include <windows.h>

struct Clock {
    const char* of; double sum = 0, most = 0; int n = 0; LARGE_INTEGER from{}, lap{};
    std::map<std::string, double> parts{};                         // the longest each took in one round
    static double Since(LARGE_INTEGER then) { LARGE_INTEGER to, per; QueryPerformanceCounter(&to); QueryPerformanceFrequency(&per); return 1000. * (double)(to.QuadPart - then.QuadPart) / (double)per.QuadPart; }
    void Start() { QueryPerformanceCounter(&from); lap = from; }
    void Lap(const char* part) { if (host::timed) { double& longest = parts[part]; longest = std::max(longest, Since(lap)); QueryPerformanceCounter(&lap); } }
    void Stop() {
        if (!host::timed) return;
        const double ms = Since(from);
        sum += ms; most = std::max(most, ms);
        if (++n < 600) return;
        std::string slow;
        for (const auto& [part, longest] : parts) if (longest > .3) slow += host::Says(", %s %.1f", part.c_str(), longest);
        host::ml->Log(host::MOD, "%s: %.3f ms on average, %.3f at most%s", of, sum / n, most, slow.c_str());
        sum = most = 0; n = 0; parts.clear();
    }
};
