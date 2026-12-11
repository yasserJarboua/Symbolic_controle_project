#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <psapi.h>
#else
#  include <sys/resource.h>
#endif

struct Timer {
    using Clock = std::chrono::steady_clock;
    Clock::time_point t0 = Clock::now();

    void   start()         { t0 = Clock::now(); }
    double seconds() const { return std::chrono::duration<double>(Clock::now() - t0).count(); }
};

inline double medianSeconds(const std::function<void()>& fn, int reps) {
    std::vector<double> t(reps);
    for (int r = 0; r < reps; ++r) {
        Timer tm;
        fn();
        t[r] = tm.seconds();
    }
    std::sort(t.begin(), t.end());
    return t[reps / 2];
}

inline double peakMemoryMB() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc;
    K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));
    return pmc.PeakWorkingSetSize / 1048576.0;
#else
    rusage r;
    getrusage(RUSAGE_SELF, &r);
#  ifdef __APPLE__
    return r.ru_maxrss / 1048576.0;
#  else
    return r.ru_maxrss / 1024.0;
#  endif
#endif
}

struct CompetitionRow {
    uint64_t    N = 0;
    double      Tabs = 0;
    double      Tctrl = 0;
    int         iterations = 0;
    double      peakMB = 0;
    long double controllablePct = 0;
};

inline std::string formatSeconds(double s) {
    char buf[32];
    if (s < 1e-3)      std::snprintf(buf, sizeof buf, "%.1f us", s * 1e6);
    else if (s < 1.0)  std::snprintf(buf, sizeof buf, "%.2f ms", s * 1e3);
    else               std::snprintf(buf, sizeof buf, "%.2f s", s);
    return buf;
}

inline void printReport(const std::vector<CompetitionRow>& rows) {
    std::printf("\n| N | symbolic states | T_abs | T_ctrl | T_abs + T_ctrl | iterations | peak memory | controllable |\n");
    std::printf("|---|---|---|---|---|---|---|---|\n");
    for (const auto& r : rows) {
        std::printf("| %llu | 10^%llu | %s | %s | %s | %d | %.1f MB | %.4Lf %% |\n",
                    (unsigned long long)r.N, (unsigned long long)r.N,
                    formatSeconds(r.Tabs).c_str(), formatSeconds(r.Tctrl).c_str(),
                    formatSeconds(r.Tabs + r.Tctrl).c_str(),
                    r.iterations, r.peakMB, r.controllablePct);
    }
    std::printf("\n");
}
