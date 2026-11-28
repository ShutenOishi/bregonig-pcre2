#include "bregonig.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <numeric>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
#endif

namespace {

using breg_string = std::basic_string<breg_wchar_t>;

#if defined(_WIN32)
  #define BSTR(s) L##s
#else
  #define BSTR(s) u##s
#endif

using FnVersion  = const breg_wchar_t* (BREGEXP_CALL *)(void);
using FnMatch    = int (BREGEXP_CALL *)(const breg_wchar_t*, const breg_wchar_t*, const breg_wchar_t*, BREGEXP_W**, breg_wchar_t*);
using FnSubst    = int (BREGEXP_CALL *)(const breg_wchar_t*, const breg_wchar_t*, const breg_wchar_t*, BREGEXP_W**, breg_wchar_t*);
using FnRegfree  = void (BREGEXP_CALL *)(BREGEXP_W*);

struct BregApi {
    FnVersion version = nullptr;
    FnMatch   match   = nullptr;
    FnSubst   subst   = nullptr;
    FnRegfree regfree = nullptr;
};

struct TrialStats {
    double median_ms = 0.0;
    double min_ms    = 0.0;
    double max_ms    = 0.0;
    double iqr_ms    = 0.0;
};

volatile long long g_sink = 0;

double elapsed_ms(std::chrono::steady_clock::time_point start) {
    auto dur = std::chrono::steady_clock::now() - start;
    return std::chrono::duration<double, std::milli>(dur).count();
}

TrialStats compute_stats(std::vector<double> samples) {
    std::sort(samples.begin(), samples.end());
    const size_t n = samples.size();
    TrialStats st;
    if (n == 0) {
        return st;
    }
    st.min_ms = samples.front();
    st.max_ms = samples.back();
    st.median_ms = (n % 2 == 1)
        ? samples[n / 2]
        : 0.5 * (samples[n / 2 - 1] + samples[n / 2]);
    // Interquartile range (Q3 - Q1) for n >= 4
    if (n >= 4) {
        st.iqr_ms = samples[(3 * n) / 4] - samples[n / 4];
    } else {
        st.iqr_ms = st.max_ms - st.min_ms;
    }
    return st;
}

template <typename Fn>
TrialStats measure_trials(int warmup_runs, int trials, Fn&& fn) {
    for (int w = 0; w < warmup_runs; ++w) {
        g_sink += fn();
    }
    std::vector<double> samples;
    samples.reserve(static_cast<size_t>(trials));
    for (int t = 0; t < trials; ++t) {
        auto t0 = std::chrono::steady_clock::now();
        long long acc = fn();
        double ms = elapsed_ms(t0);
        g_sink += acc;
        samples.push_back(ms);
    }
    return compute_stats(std::move(samples));
}

void print_bstr_ascii_safe(const breg_wchar_t* s) {
    if (!s) {
        std::cout << "(null)";
        return;
    }
    for (const breg_wchar_t* p = s; *p; ++p) {
        unsigned int ch = static_cast<unsigned int>(*p);
        if (ch >= 0x20 && ch <= 0x7E) {
            std::cout << static_cast<char>(ch);
        } else {
            std::cout << '?';
        }
    }
}

void print_stats_line(const char* label, const TrialStats& st, const char* count_label, long long count_val) {
    std::cout << std::fixed << std::setprecision(2)
              << label << ": " << st.median_ms << " ms median"
              << " (min=" << st.min_ms << ", max=" << st.max_ms << ", iqr=" << st.iqr_ms
              << ", " << count_label << "=" << count_val << ")\n";
}

int run_benchmarks(const BregApi& api) {
    constexpr int kLines       = 50000;  // ~3M UTF-16 code units
    constexpr int kMatchPasses = 10;     // 500,000 lines per trial
    constexpr int kSubstPasses = 5;      // 250,000 lines per trial
    constexpr int kWarmupRuns  = 1;
    constexpr int kTrials      = 5;

    const breg_wchar_t* ver = api.version();
    std::cout << "Engine: ";
    print_bstr_ascii_safe(ver);
    std::cout << " [warmup=" << kWarmupRuns << ", trials=" << kTrials << "]\n";

    // Build 50,000 varied log lines
    std::vector<breg_string> lines;
    lines.reserve(kLines);
    for (int i = 0; i < kLines; ++i) {
        if (i % 10 == 0) {
            lines.push_back(BSTR("2026-11-28 09:00:00 [WARN] user=sakura_admin id=987654 日本語ログ\xD83D\xDE00"));
        } else {
            lines.push_back(BSTR("2026-11-28 09:00:00 [INFO] user=guest_001 id=123456 通常メッセージ"));
        }
    }

    breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

    // Benchmark 1: Grep-style line-by-line regex match (500,000 lines / trial, cached)
    {
        BREGEXP_W* rx = nullptr;
        const breg_string pat = BSTR("/\\[WARN\\].*id=([0-9]+)/k");
        long long last_hits = 0;

        auto st = measure_trials(kWarmupRuns, kTrials, [&]() -> long long {
            long long hits = 0;
            for (int pass = 0; pass < kMatchPasses; ++pass) {
                for (const auto& line : lines) {
                    int rc = api.match(rx == nullptr ? pat.c_str() : nullptr,
                                       line.data(), line.data() + line.size(), &rx, msg);
                    if (rc > 0) ++hits;
                }
            }
            last_hits = hits;
            return hits;
        });

        api.regfree(rx);
        print_stats_line("1. Grep match (500,000 lines, cached)", st, "hits", last_hits);
    }

    // Benchmark 2: Unicode property + emoji search (500,000 lines / trial)
    {
        BREGEXP_W* rx = nullptr;
        const breg_string pat = BSTR("/\\p{Han}+ログ\xD83D\xDE00/k");
        long long last_hits = 0;

        auto st = measure_trials(kWarmupRuns, kTrials, [&]() -> long long {
            long long hits = 0;
            for (int pass = 0; pass < kMatchPasses; ++pass) {
                for (const auto& line : lines) {
                    int rc = api.match(rx == nullptr ? pat.c_str() : nullptr,
                                       line.data(), line.data() + line.size(), &rx, msg);
                    if (rc > 0) ++hits;
                }
            }
            last_hits = hits;
            return hits;
        });

        api.regfree(rx);
        print_stats_line("2. Unicode \\p{Han} + Emoji (500,000 lines)", st, "hits", last_hits);
    }

    // Benchmark 3: Global substitution with backreference & case fold (250,000 lines / trial)
    {
        BREGEXP_W* rx = nullptr;
        const breg_string pat = BSTR("s/([a-z]+)=([a-z0-9_]+)/\\U$1\\E:$2/g");
        long long last_subs = 0;

        auto st = measure_trials(kWarmupRuns, kTrials, [&]() -> long long {
            long long total_subs = 0;
            for (int pass = 0; pass < kSubstPasses; ++pass) {
                for (const auto& line : lines) {
                    int rc = api.subst(rx == nullptr ? pat.c_str() : nullptr,
                                       line.data(), line.data() + line.size(), &rx, msg);
                    if (rc > 0) total_subs += rc;
                }
            }
            last_subs = total_subs;
            return total_subs;
        });

        api.regfree(rx);
        print_stats_line("3. Global subst + \\U backrefs (250,000 lines)", st, "subs", last_subs);
    }

    // Benchmark 4: ReDoS guard latency with 3,000 ms safety timeout.
    // First probe checks whether the engine finishes within timeout; if so, runs 5 trials for stable median.
    {
        constexpr int kTimeoutMs = 3000;
        std::mutex mtx;
        std::condition_variable cv;
        bool finished = false;
        int probe_rc = 0;
        double probe_ms = 0.0;

        const breg_string evil_pat = BSTR("/(a+)+$/");
        const breg_string evil_input = BSTR("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaab");

        std::thread worker([&]() {
            BREGEXP_W* rx = nullptr;
            breg_wchar_t local_msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};
            auto t0 = std::chrono::steady_clock::now();
            int rc = api.match(evil_pat.c_str(), evil_input.data(), evil_input.data() + evil_input.size(), &rx, local_msg);
            double ms = elapsed_ms(t0);
            api.regfree(rx);
            {
                std::lock_guard<std::mutex> lk(mtx);
                probe_rc = rc;
                probe_ms = ms;
                finished = true;
            }
            cv.notify_one();
        });

        bool timed_out = false;
        {
            std::unique_lock<std::mutex> lk(mtx);
            if (!cv.wait_for(lk, std::chrono::milliseconds(kTimeoutMs), [&]() { return finished; })) {
                timed_out = true;
            }
        }

        if (timed_out) {
            std::cout << std::fixed << std::setprecision(2)
                      << "4. ReDoS guard /(a+)+$/ (30x'a'+'b'): > " << static_cast<double>(kTimeoutMs)
                      << " ms (TIMEOUT / no match limit)\n" << std::flush;
            worker.detach();
            std::_Exit(0);
        } else {
            worker.join();
            // Probe finished quickly (e.g. PCRE2 match_limit); collect 5 trials for stable median
            BREGEXP_W* rx = nullptr;
            breg_wchar_t local_msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};
            int last_rc = probe_rc;
            std::vector<double> samples;
            samples.reserve(kTrials);
            for (int t = 0; t < kTrials; ++t) {
                auto t0 = std::chrono::steady_clock::now();
                last_rc = api.match(rx == nullptr ? evil_pat.c_str() : nullptr,
                                    evil_input.data(), evil_input.data() + evil_input.size(), &rx, local_msg);
                samples.push_back(elapsed_ms(t0));
            }
            api.regfree(rx);
            auto st = compute_stats(std::move(samples));
            print_stats_line("4. ReDoS guard /(a+)+$/ (30x'a'+'b')", st, "rc", last_rc);
        }
    }

    return 0;
}

}  // namespace

#if defined(_WIN32)
int wmain(int argc, wchar_t* argv[]) {
    std::wstring dll_path = L"bregonig.dll";
    if (argc >= 2 && argv[1] != nullptr && argv[1][0] != L'\0') {
        dll_path = argv[1];
    }

    // Resolve full path so LOAD_WITH_ALTERED_SEARCH_PATH loads sibling pcre2-16.dll
    wchar_t full_path[MAX_PATH] = {};
    DWORD n = GetFullPathNameW(dll_path.c_str(), MAX_PATH, full_path, nullptr);
    const wchar_t* load_target = (n > 0 && n < MAX_PATH) ? full_path : dll_path.c_str();

    HMODULE hmod = LoadLibraryExW(load_target, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!hmod) {
        std::cerr << "Failed to load DLL (GetLastError=" << GetLastError() << ")\n";
        return 1;
    }

    BregApi api;
    api.version = reinterpret_cast<FnVersion>(GetProcAddress(hmod, "BRegexpVersionW"));
    api.match   = reinterpret_cast<FnMatch>(GetProcAddress(hmod, "BMatchW"));
    api.subst   = reinterpret_cast<FnSubst>(GetProcAddress(hmod, "BSubstW"));
    api.regfree = reinterpret_cast<FnRegfree>(GetProcAddress(hmod, "BRegfreeW"));

    if (!api.version || !api.match || !api.subst || !api.regfree) {
        std::cerr << "Failed to resolve required BREGEXP_W exports from DLL\n";
        FreeLibrary(hmod);
        return 1;
    }

    int rc = run_benchmarks(api);
    FreeLibrary(hmod);
    return rc;
}
#else
int main() {
    BregApi api;
    api.version = &BRegexpVersionW;
    api.match   = &BMatchW;
    api.subst   = &BSubstW;
    api.regfree = &BRegfreeW;
    return run_benchmarks(api);
}
#endif
