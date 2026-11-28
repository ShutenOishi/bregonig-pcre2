#include "bregonig.h"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

using breg_string = std::basic_string<breg_wchar_t>;

#if defined(_WIN32)
  #define BSTR(s) L##s
#else
  #define BSTR(s) u##s
#endif

double elapsed_ms(std::chrono::steady_clock::time_point start) {
    auto dur = std::chrono::steady_clock::now() - start;
    return std::chrono::duration<double, std::milli>(dur).count();
}

}  // namespace

int main() {
    const breg_wchar_t* ver = BRegexpVersionW();
    std::cout << "Engine: ";
    for (const breg_wchar_t* p = ver; p && *p; ++p) {
        std::cout << static_cast<char>(*p);
    }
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
                int rc = BMatchW(rx == nullptr ? pat.c_str() : nullptr,
                                 line.data(), line.data() + line.size(), &rx, msg);
                if (rc > 0) ++hits;
            }
        }
        double ms = elapsed_ms(t0);
        BRegfreeW(rx);
        std::cout << std::fixed << std::setprecision(2)
                  << "1. Grep match (100,000 lines, cached JIT): " << ms << " ms (hits=" << hits << ")\n";
    }

    // Benchmark 2: Unicode property + emoji search (20,000 lines x 5 passes)
    {
        BREGEXP_W* rx = nullptr;
        const breg_string pat = BSTR("/\\p{Han}+\\x{30ED}\\x{30B0}\\x{1F600}/k");
        int hits = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (int pass = 0; pass < 5; ++pass) {
            for (const auto& line : lines) {
                int rc = BMatchW(rx == nullptr ? pat.c_str() : nullptr,
                                 line.data(), line.data() + line.size(), &rx, msg);
                if (rc > 0) ++hits;
            }
        }
        double ms = elapsed_ms(t0);
        BRegfreeW(rx);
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
            int rc = BSubstW(rx == nullptr ? pat.c_str() : nullptr,
                             line.data(), line.data() + line.size(), &rx, msg);
            if (rc > 0) total_subs += rc;
        }
        double ms = elapsed_ms(t0);
        BRegfreeW(rx);
        std::cout << std::fixed << std::setprecision(2)
                  << "3. Global subst + \\U backrefs (20,000 lines): " << ms << " ms (subs=" << total_subs << ")\n";
    }

    // Benchmark 4: ReDoS guard latency
    {
        BREGEXP_W* rx = nullptr;
        const breg_string evil_pat = BSTR("/(a+)+$/");
        const breg_string evil_input = BSTR("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaab");
        auto t0 = std::chrono::steady_clock::now();
        int rc = BMatchW(evil_pat.c_str(), evil_input.data(), evil_input.data() + evil_input.size(), &rx, msg);
        double ms = elapsed_ms(t0);
        BRegfreeW(rx);
        std::cout << std::fixed << std::setprecision(2)
                  << "4. ReDoS guard /(a+)+$/ (30x'a'+'b'): " << ms << " ms (rc=" << rc << ")\n";
    }

    return 0;
}
