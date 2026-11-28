#include "bregonig.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

using breg_string = std::basic_string<breg_wchar_t>;

#if defined(_WIN32)
  #define BSTR(s) L##s
#else
  #define BSTR(s) u##s
#endif

std::atomic<int> g_failed{0};

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "[FAIL] line " << line << ": " << expr << "\n";
        g_failed.fetch_add(1, std::memory_order_relaxed);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

size_t bstrlen(const breg_wchar_t* s) {
    size_t n = 0;
    while (s != nullptr && s[n] != 0) {
        ++n;
    }
    return n;
}

breg_string slice(const breg_wchar_t* beg, const breg_wchar_t* end) {
    if (beg == nullptr || end == nullptr || end < beg) {
        return {};
    }
    return breg_string(beg, end);
}

void test_abi_layout() {
    std::cout << "Running test_abi_layout...\n";
    static_assert(sizeof(breg_wchar_t) == 2, "UTF-16 code unit must be 2 bytes");
    static_assert(offsetof(BREGEXP_W, outp) == 0, "outp must be at offset 0");
    static_assert(offsetof(BREGEXP_W, outp) < offsetof(BREGEXP_W, outendp), "field order");
    static_assert(offsetof(BREGEXP_W, outendp) < offsetof(BREGEXP_W, splitctr), "field order");
    static_assert(offsetof(BREGEXP_W, splitctr) < offsetof(BREGEXP_W, splitp), "field order");
    static_assert(offsetof(BREGEXP_W, splitp) < offsetof(BREGEXP_W, rsv1), "field order");
    static_assert(offsetof(BREGEXP_W, rsv1) < offsetof(BREGEXP_W, parap), "field order");
    static_assert(offsetof(BREGEXP_W, parap) < offsetof(BREGEXP_W, paraendp), "field order");
    static_assert(offsetof(BREGEXP_W, paraendp) < offsetof(BREGEXP_W, transtblp), "field order");
    static_assert(offsetof(BREGEXP_W, transtblp) < offsetof(BREGEXP_W, startp), "field order");
    static_assert(offsetof(BREGEXP_W, startp) < offsetof(BREGEXP_W, endp), "field order");
    static_assert(offsetof(BREGEXP_W, endp) < offsetof(BREGEXP_W, nparens), "field order");
    CHECK(sizeof(BREGEXP_W) > 0);
}

void test_version() {
    std::cout << "Running test_version...\n";
    const breg_wchar_t* ver = BRegexpVersionW();
    CHECK(ver != nullptr);
    breg_string v(ver);
    const breg_string prefix = BSTR("Bregonig-PCRE2 (PCRE2 ");
    CHECK(v.size() > prefix.size());
    CHECK(v.compare(0, prefix.size(), prefix) == 0);
    CHECK(v.back() == static_cast<breg_wchar_t>(')'));
}

void test_match_basic_japanese_and_surrogate_pairs() {
    std::cout << "Running test_match_basic_japanese_and_surrogate_pairs...\n";
    BREGEXP_W* rx = nullptr;
    breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

    const breg_string text = BSTR("サクラエディタ\xD83D\xDE00テスト\xD83C\xDF63\xD842\xDFB7野家");
    const breg_string pat  = BSTR("/(\xD83D\xDE00)([^\xD83C\xDF63]+)(\xD83C\xDF63)(\xD842\xDFB7)/k");

    int rc = BMatchW(pat.c_str(), text.data(), text.data() + text.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(msg[0] == 0);
    CHECK(rx != nullptr);
    CHECK(rx->nparens == 4);
    CHECK(slice(rx->startp[1], rx->endp[1]) == BSTR("\xD83D\xDE00"));
    CHECK(slice(rx->startp[2], rx->endp[2]) == BSTR("テスト"));
    CHECK(slice(rx->startp[3], rx->endp[3]) == BSTR("\xD83C\xDF63"));
    CHECK(slice(rx->startp[4], rx->endp[4]) == BSTR("\xD842\xDFB7"));

    const breg_string text2 = BSTR("Hello Sakura Editor");
    const breg_string pat2  = BSTR("/sakura/i");
    rc = BMatchW(pat2.c_str(), text2.data(), text2.data() + text2.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(slice(rx->startp[0], rx->endp[0]) == BSTR("Sakura"));

    const breg_string text3 = BSTR("first line\nsecond/line\nthird line");
    const breg_string pat3  = BSTR("m#^second/line$#m");
    rc = BMatchW(pat3.c_str(), text3.data(), text3.data() + text3.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(slice(rx->startp[0], rx->endp[0]) == BSTR("second/line"));

    const breg_string text4 = BSTR("abc");
    const breg_string pat4  = BSTR("/(a)(z)?(b)/");
    rc = BMatchW(pat4.c_str(), text4.data(), text4.data() + text4.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(rx->nparens == 3);
    CHECK(slice(rx->startp[1], rx->endp[1]) == BSTR("a"));
    CHECK(rx->startp[2] == nullptr && rx->endp[2] == nullptr);
    CHECK(slice(rx->startp[3], rx->endp[3]) == BSTR("b"));

    BRegfreeW(rx);
}

void test_match_ex_start_offset() {
    std::cout << "Running test_match_ex_start_offset...\n";
    BREGEXP_W* rx = nullptr;
    breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

    const breg_string text = BSTR("foo bar baz");

    const breg_string pat_bol = BSTR("/^bar/");
    int rc = BMatchExW(pat_bol.c_str(), text.data(), text.data() + 4, text.data() + text.size(), &rx, msg);
    CHECK(rc == 0);
    CHECK(msg[0] == 0);

    const breg_string pat_lb = BSTR("/(?<=foo )bar/");
    rc = BMatchExW(pat_lb.c_str(), text.data(), text.data() + 4, text.data() + text.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(slice(rx->startp[0], rx->endp[0]) == BSTR("bar"));

    BRegfreeW(rx);
}

void test_subst_single_global_backrefs_and_escapes() {
    std::cout << "Running test_subst_single_global_backrefs_and_escapes...\n";
    BREGEXP_W* rx = nullptr;
    breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

    const breg_string text1 = BSTR("cat dog cat");
    const breg_string pat1  = BSTR("s/cat/fox/");
    int rc = BSubstW(pat1.c_str(), text1.data(), text1.data() + text1.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(msg[0] == 0);
    CHECK(slice(rx->outp, rx->outendp) == BSTR("fox dog cat"));

    const breg_string text2 = BSTR("foo=123, bar=456");
    const breg_string pat2  = BSTR("s/([a-z]+)=([0-9]+)/[$&|\\1:$2]/g");
    rc = BSubstW(pat2.c_str(), text2.data(), text2.data() + text2.size(), &rx, msg);
    CHECK(rc == 2);
    CHECK(slice(rx->outp, rx->outendp) == BSTR("[foo=123|foo:123], [bar=456|bar:456]"));

    const breg_string text3 = BSTR("hello WORLD");
    const breg_string pat3  = BSTR("s/([a-z]+) ([A-Z]+)/\\U$1\\E\\t\\L\\2\\E\\r\\n/");
    rc = BSubstW(pat3.c_str(), text3.data(), text3.data() + text3.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(slice(rx->outp, rx->outendp) == BSTR("HELLO\tworld\r\n"));

    const breg_string text4 = BSTR("aaa bbb aaa");
    const breg_string pat4  = BSTR("s/aaa/XXX/g");
    rc = BSubstExW(pat4.c_str(), text4.data(), text4.data() + 4, text4.data() + text4.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(slice(rx->outp, rx->outendp) == BSTR("bbb XXX"));

    BRegfreeW(rx);
}

void test_sakura_edge_cases_and_invalid_utf16() {
    std::cout << "Running test_sakura_edge_cases_and_invalid_utf16...\n";
    BREGEXP_W* rx = nullptr;
    breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

    breg_string broken_utf16;
    broken_utf16.push_back(static_cast<breg_wchar_t>(0xD800));
    broken_utf16.append(BSTR("Sakura"));
    broken_utf16.push_back(static_cast<breg_wchar_t>(0xDC00));
    broken_utf16.append(BSTR("2026"));

    const breg_string pat_inv1 = BSTR("/(Sakura)/k");
    int rc = BMatchW(pat_inv1.c_str(), broken_utf16.data(), broken_utf16.data() + broken_utf16.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(msg[0] == 0);
    CHECK(slice(rx->startp[1], rx->endp[1]) == BSTR("Sakura"));

    const breg_string pat_inv2 = BSTR("/(2026)/k");
    rc = BMatchW(pat_inv2.c_str(), broken_utf16.data(), broken_utf16.data() + broken_utf16.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(msg[0] == 0);
    CHECK(slice(rx->startp[1], rx->endp[1]) == BSTR("2026"));

    breg_string sakura_pat;
    sakura_pat.push_back(static_cast<breg_wchar_t>('m'));
    sakura_pat.push_back(static_cast<breg_wchar_t>(0xFFFF));
    sakura_pat.append(BSTR("foo/bar#baz"));
    sakura_pat.push_back(static_cast<breg_wchar_t>(0xFFFF));
    sakura_pat.append(BSTR("km"));

    const breg_string text_delim = BSTR("xx foo/bar#baz yy");
    rc = BMatchW(sakura_pat.c_str(), text_delim.data(), text_delim.data() + text_delim.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(slice(rx->startp[0], rx->endp[0]) == BSTR("foo/bar#baz"));

    const breg_string text_zero = BSTR("hello world");
    const breg_string pat_zero  = BSTR("/(?=world)/");
    rc = BMatchW(pat_zero.c_str(), text_zero.data(), text_zero.data() + text_zero.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(rx->startp[0] == text_zero.data() + 6);
    CHECK(rx->endp[0] == text_zero.data() + 6);

    const breg_string text_esc = BSTR("abc");
    const breg_string pat_esc  = BSTR("s/(abc)/\\\\1=$1/");
    rc = BSubstW(pat_esc.c_str(), text_esc.data(), text_esc.data() + text_esc.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(slice(rx->outp, rx->outendp) == BSTR("\\1=abc"));

    const breg_string text_named = BSTR("あ key=value");
    const breg_string pat_named  = BSTR("s/\\x{3042} (?<k>[a-z]+)=(?<v>[a-z]+)/$+{v}:$+{k}/k");
    rc = BSubstW(pat_named.c_str(), text_named.data(), text_named.data() + text_named.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(slice(rx->outp, rx->outendp) == BSTR("value:key"));

    BRegfreeW(rx);
}

void test_cache_reuse_and_free() {
    std::cout << "Running test_cache_reuse_and_free...\n";
    BREGEXP_W* rx = nullptr;
    breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

    const breg_string pat = BSTR("/([0-9]+)/");
    const breg_string t1  = BSTR("id=100");
    const breg_string t2  = BSTR("id=200");
    const breg_string t3  = BSTR("id=300");

    int rc = BMatchW(pat.c_str(), t1.data(), t1.data() + t1.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(rx != nullptr);
    BREGEXP_W* first_ptr = rx;

    rc = BMatchW(pat.c_str(), t2.data(), t2.data() + t2.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(rx == first_ptr);
    CHECK(slice(rx->startp[1], rx->endp[1]) == BSTR("200"));

    rc = BMatchW(nullptr, t3.data(), t3.data() + t3.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(rx == first_ptr);
    CHECK(slice(rx->startp[1], rx->endp[1]) == BSTR("300"));

    BRegfreeW(rx);
    BRegfreeW(nullptr);
}

void test_redos_protection() {
    std::cout << "Running test_redos_protection...\n";
    BREGEXP_W* rx = nullptr;
    breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

    const breg_string evil_pat = BSTR("/(a+)+$/");
    const breg_string evil_input = BSTR("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaab");

    auto t0 = std::chrono::steady_clock::now();
    int rc = BMatchW(evil_pat.c_str(), evil_input.data(), evil_input.data() + evil_input.size(), &rx, msg);
    auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();

    CHECK(rc < 0);
    CHECK(bstrlen(msg) > 0);
    CHECK(elapsed_ms < 2000);

    BRegfreeW(rx);
}

void test_multithread_safety() {
    std::cout << "Running test_multithread_safety...\n";
    constexpr int kThreads = 8;
    constexpr int kIters = 500;

    std::vector<std::thread> workers;
    workers.reserve(kThreads);

    for (int tid = 0; tid < kThreads; ++tid) {
        workers.emplace_back([tid, kIters]() {
            const breg_wchar_t* ver = BRegexpVersionW();
            CHECK(ver != nullptr && bstrlen(ver) > 0);

            BREGEXP_W* rx_m = nullptr;
            BREGEXP_W* rx_s = nullptr;
            breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

            const breg_string m_pat = BSTR("/([a-z]+)_([0-9]+)_(\xD83D\xDE00)/k");
            const breg_string s_pat = BSTR("s/([a-z]+)=([0-9]+)/\\U$1\\E:$2/g");

            const breg_string m_text = (tid % 2 == 0)
                ? BSTR("prefix worker_42_\xD83D\xDE00 suffix")
                : BSTR("prefix thread_99_\xD83D\xDE00 suffix");
            const breg_string s_text = BSTR("alpha=10 beta=20");

            for (int i = 0; i < kIters; ++i) {
                int rcm = BMatchW(i == 0 ? m_pat.c_str() : nullptr,
                                  m_text.data(), m_text.data() + m_text.size(), &rx_m, msg);
                CHECK(rcm == 1);
                CHECK(msg[0] == 0);
                if (rcm == 1 && rx_m != nullptr) {
                    CHECK(slice(rx_m->startp[2], rx_m->endp[2]) == (tid % 2 == 0 ? BSTR("42") : BSTR("99")));
                }

                int rcs = BSubstW(i == 0 ? s_pat.c_str() : nullptr,
                                  s_text.data(), s_text.data() + s_text.size(), &rx_s, msg);
                CHECK(rcs == 2);
                CHECK(msg[0] == 0);
                if (rcs == 2 && rx_s != nullptr) {
                    CHECK(slice(rx_s->outp, rx_s->outendp) == BSTR("ALPHA:10 BETA:20"));
                }
            }

            BRegfreeW(rx_m);
            BRegfreeW(rx_s);
        });
    }

    for (auto& th : workers) {
        th.join();
    }
}

void test_deep_nesting_and_jit_stack() {
    std::cout << "Running test_deep_nesting_and_jit_stack...\n";
    BREGEXP_W* rx = nullptr;
    breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

    // 1. Deeply nested capturing groups (32 levels)
    breg_string deep_pat = BSTR("/");
    for (int i = 0; i < 32; ++i) deep_pat.push_back(static_cast<breg_wchar_t>('('));
    deep_pat.append(BSTR("Sakura"));
    for (int i = 0; i < 32; ++i) deep_pat.push_back(static_cast<breg_wchar_t>(')'));
    deep_pat.push_back(static_cast<breg_wchar_t>('/'));

    const breg_string text = BSTR("pre Sakura post");
    int rc = BMatchW(deep_pat.c_str(), text.data(), text.data() + text.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(msg[0] == 0);
    CHECK(rx != nullptr && rx->nparens == 32);
    if (rc == 1 && rx != nullptr && rx->nparens == 32) {
        CHECK(slice(rx->startp[32], rx->endp[32]) == BSTR("Sakura"));
    }

    // 2. Large subject (~64K code units) scan & 4K-depth alternation (exercises expandable 512KB JIT stack)
    breg_string large_text(65000, static_cast<breg_wchar_t>('x'));
    large_text.append(BSTR("TARGET_END"));
    const breg_string scan_pat = BSTR("/[xy]+?(TARGET_END)/");
    rc = BMatchW(scan_pat.c_str(), large_text.data(), large_text.data() + large_text.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(msg[0] == 0);
    if (rc == 1 && rx != nullptr) {
        CHECK(slice(rx->startp[1], rx->endp[1]) == BSTR("TARGET_END"));
    }

    breg_string deep_alt_text(3500, static_cast<breg_wchar_t>('x'));
    deep_alt_text.append(BSTR("END"));
    const breg_string deep_alt_pat = BSTR("/(?:x|y)+?(END)/");
    rc = BMatchW(deep_alt_pat.c_str(), deep_alt_text.data(), deep_alt_text.data() + deep_alt_text.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(msg[0] == 0);
    if (rc == 1 && rx != nullptr) {
        CHECK(slice(rx->startp[1], rx->endp[1]) == BSTR("END"));
    }

    BRegfreeW(rx);
}


void test_sakura_issue_regressions() {
    std::cout << "Running test_sakura_issue_regressions...\n";
    BREGEXP_W* rx = nullptr;
    breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

    // Issue #1943: \xHH hex escapes in search patterns
    const breg_string text_hex = BSTR("hello\tAB world");
    const breg_string pat_hex  = BSTR("/\x09\x41\x42/k");
    int rc = BMatchW(pat_hex.c_str(), text_hex.data(), text_hex.data() + text_hex.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(msg[0] == 0);
    CHECK(slice(rx->startp[0], rx->endp[0]) == BSTR("\tAB"));

    // Issue #2851: zero-length match substitution must not swallow following character
    const breg_string text_zl = BSTR("foo bar");
    const breg_string pat_zl  = BSTR("s/(?=bar)/[Z]/");
    rc = BSubstW(pat_zl.c_str(), text_zl.data(), text_zl.data() + text_zl.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(slice(rx->outp, rx->outendp) == BSTR("foo [Z]bar"));

    // Issue #2280 / CBregexp::Compile() dummy NUL buffer compile -> BMatchExW(nullptr, ...)
    const breg_wchar_t dummy_buf[2] = {0, 0};
    const breg_string pat_crlf = BSTR("/abc(?<![\\r\\n])(?=\\r|$)/km");
    BRegfreeW(rx);
    rx = nullptr;
    BMatchW(pat_crlf.c_str(), dummy_buf, dummy_buf + 1, &rx, msg);
    CHECK(msg[0] == 0);
    CHECK(rx != nullptr);

    const breg_string line_crlf = BSTR("xxx abc\r\n");
    rc = BMatchExW(nullptr, line_crlf.data(), line_crlf.data(), line_crlf.data() + line_crlf.size(), &rx, msg);
    CHECK(rc == 1);
    CHECK(slice(rx->startp[0], rx->endp[0]) == BSTR("abc"));

    BRegfreeW(rx);
}

void test_native_bo_apis() {
    std::cout << "Running test_native_bo_apis...\n";
    BREGEXP_W* rx = nullptr;
    breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};

    // Delimiter-free BoMatchW with slashes and '#' directly in pattern
    const breg_string pat = BSTR("(a/b#c)");
    const breg_string opt = BSTR("ki");
    const breg_string text = BSTR("xx A/B#C yy");

    int rc = BoMatchW(pat.c_str(), opt.c_str(), text.data(), text.data(), text.data() + text.size(), 0, &rx, msg);
    CHECK(rc == 1);
    CHECK(msg[0] == 0);
    CHECK(slice(rx->startp[1], rx->endp[1]) == BSTR("A/B#C"));
    BREGEXP_W* cached = rx;

    // Cache reuse with identical pattern/option
    rc = BoMatchW(pat.c_str(), opt.c_str(), text.data(), text.data() + 3, text.data() + text.size(), 1, &rx, msg);
    CHECK(rc == 1);
    CHECK(rx == cached);

    // one_shot=1 (anchored) at offset 0 must fail because match starts at offset 3
    rc = BoMatchW(pat.c_str(), opt.c_str(), text.data(), text.data(), text.data() + text.size(), 1, &rx, msg);
    CHECK(rc == 0);

    // Delimiter-free BoSubstW with global flag and backrefs
    BRegfreeW(rx);
    rx = nullptr;
    const breg_string spat = BSTR("([a-z]+)/([0-9]+)");
    const breg_string srep = BSTR("\\2#\\1");
    const breg_string sopt = BSTR("kg");
    const breg_string stext = BSTR("pre x/1 y/2");
    rc = BoSubstW(spat.c_str(), srep.c_str(), sopt.c_str(),
                  stext.data(), stext.data() + 4, stext.data() + stext.size(),
                  nullptr, &rx, msg);
    CHECK(rc == 2);
    CHECK(msg[0] == 0);
    CHECK(slice(rx->outp, rx->outendp) == BSTR("1#x 2#y"));

    BRegfreeW(rx);
}

void test_parallel_grep_stress() {
    std::cout << "Running test_parallel_grep_stress...\n";
    constexpr int kThreads = 16;
    constexpr int kIters = 200;

    std::vector<std::thread> workers;
    workers.reserve(kThreads);
    for (int tid = 0; tid < kThreads; ++tid) {
        workers.emplace_back([tid, kIters]() {
            breg_wchar_t msg[BREGEXP_MAX_ERROR_MESSAGE_LEN] = {};
            const breg_string pat_m = BSTR("/\\[WARN\\] id=([0-9]+)/k");
            const breg_string pat_bo = BSTR("user=([a-z]+)");
            const breg_string opt_bo = BSTR("k");
            const breg_string text = BSTR("2026 [WARN] id=777 user=sakura");

            for (int i = 0; i < kIters; ++i) {
                BREGEXP_W* rx = nullptr;
                int rc = BMatchExW(pat_m.c_str(), text.data(), text.data(), text.data() + text.size(), &rx, msg);
                CHECK(rc == 1 && msg[0] == 0);
                BRegfreeW(rx);

                BREGEXP_W* rx2 = nullptr;
                int rc2 = BoMatchW(pat_bo.c_str(), opt_bo.c_str(), text.data(), text.data(), text.data() + text.size(), 0, &rx2, msg);
                CHECK(rc2 == 1 && msg[0] == 0);
                if (rc2 == 1 && rx2 != nullptr) {
                    CHECK(slice(rx2->startp[1], rx2->endp[1]) == BSTR("sakura"));
                }
                BRegfreeW(rx2);
            }
            (void)tid;
        });
    }
    for (auto& th : workers) {
        th.join();
    }
}

}  // namespace


int main() {
    test_abi_layout();
    test_version();
    test_match_basic_japanese_and_surrogate_pairs();
    test_match_ex_start_offset();
    test_subst_single_global_backrefs_and_escapes();
    test_sakura_edge_cases_and_invalid_utf16();
    test_cache_reuse_and_free();
    test_redos_protection();
    test_multithread_safety();
    test_deep_nesting_and_jit_stack();
    test_sakura_issue_regressions();
    test_native_bo_apis();
    test_parallel_grep_stress();

    const int failed = g_failed.load();
    if (failed == 0) {
        std::cout << "ALL TESTS PASSED!\n";
        return 0;
    }
    std::cerr << failed << " TEST(S) FAILED!\n";
    return 1;
}
