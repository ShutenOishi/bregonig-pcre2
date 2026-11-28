#include "bregonig.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <mutex>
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

double elapsed_ms(std::chrono::steady_clock::time_point start) {
    auto dur = std::chrono::steady_clock::now() - start;
    return std::chrono::duration<double, std::milli>(dur).count();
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

int run_benchmarks(const BregApi& api) {
    const breg_wchar_t* ver = api.version();
    std::cout << "Engine: ";
    print_bstr_ascii_safe(ver);
    std::cout << "\n";

    // Build 20,000 log lines (~1.2M UTF-16 code units)
    constexpr int kLines = 20000;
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

    // Benchmark 1: Grep-style line-by-line regex match with cached handle (20,000 lines x 5 passes = 100,000 calls)
    {
        BREGEXP_W* rx = nullptr;
        const breg_string pat = BSTR("/\\[WARN\\].*id=([0-9]+)/k");
        int hits = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (int pass = 0; pass < 5; ++pass) {
            for (const auto& line : lines) {
                int rc = api.match(rx == nullptr ? pat.c_str() : nullptr,
                                   line.data(), line.data() + line.size(), &rx, msg);
                if (rc > 0) ++hits;
            }
        }
        double ms = elapsed_ms(t0);
        api.regfree(rx);
        std::cout << std::fixed << std::setprecision(2)
                  << "1. Grep match (100,000 lines, cached): " << ms << " ms (hits=" << hits << ")\n";
    }

    // Benchmark 2: Unicode property + emoji search (20,000 lines x 5 passes = 100,000 calls)
    {
        BREGEXP_W* rx = nullptr;
        const breg_string pat = BSTR("/\\p{Han}+ログ\xD83D\xDE00/k");
        int hits = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (int pass = 0; pass < 5; ++pass) {
            for (const auto& line : lines) {
                int rc = api.match(rx == nullptr ? pat.c_str() : nullptr,
                                   line.data(), line.data() + line.size(), &rx, msg);
                if (rc > 0) ++hits;
            }
        }
        double ms = elapsed_ms(t0);
        api.regfree(rx);
        std::cout << std::fixed << std::setprecision(2)
                  << "2. Unicode \\p{Han} + Emoji (100,000 lines): " << ms << " ms (hits=" << hits << ")\n";
    }

    // Benchmark 3: Global substitution with backreference & case fold (20,000 lines)
    {
        BREGEXP_W* rx = nullptr;
        const breg_string pat = BSTR("s/([a-z]+)=([a-z0-9_]+)/\\U$1\\E:$2/g");
        long long total_subs = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (const auto& line : lines) {
            int rc = api.subst(rx == nullptr ? pat.c_str() : nullptr,
                               line.data(), line.data() + line.size(), &rx, msg);
            if (rc > 0) total_subs += rc;
        }
        double ms = elapsed_ms(t0);
        api.regfree(rx);
        std::cout << std::fixed << std::setprecision(2)
                  << "3. Global subst + \\U backrefs (20,000 lines): " << ms << " ms (subs=" << total_subs << ")\n";
    }

    // Benchmark 4: ReDoS guard latency with 3,000 ms safety timeout (for engines without match limits)
    {
        constexpr int kTimeoutMs = 3000;
        std::mutex mtx;
        std::condition_variable cv;
        bool finished = false;
        int out_rc = 0;
        double out_ms = 0.0;

        std::thread worker([&]() {
            BREGEXP_W* rx = nullptr;
            breg_wchar_t local_msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};
            const breg_string evil_pat = BSTR("/(a+)+$/");
            const breg_string evil_input = BSTR("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaab");
            auto t0 = std::chrono::steady_clock::now();
            int rc = api.match(evil_pat.c_str(), evil_input.data(), evil_input.data() + evil_input.size(), &rx, local_msg);
            double ms = elapsed_ms(t0);
            api.regfree(rx);
            {
                std::lock_guard<std::mutex> lk(mtx);
                out_rc = rc;
                out_ms = ms;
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
            std::cout << std::fixed << std::setprecision(2)
                      << "4. ReDoS guard /(a+)+$/ (30x'a'+'b'): " << out_ms
                      << " ms (rc=" << out_rc << ")\n";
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
