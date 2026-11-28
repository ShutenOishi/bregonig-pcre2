#pragma once

#include "bregonig.h"

#define PCRE2_CODE_UNIT_WIDTH 16
#include <pcre2.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace bregonig_pcre2 {

constexpr uint32_t kDefaultMatchLimit      = 200000u;
constexpr uint32_t kDefaultMatchLimitDepth = 5000u;
constexpr PCRE2_SIZE kJitStackStartSize    = 32u * 1024u;
constexpr PCRE2_SIZE kJitStackMaxSize      = 512u * 1024u;

struct RuntimeConfig {
    uint32_t match_limit = kDefaultMatchLimit;
    uint32_t depth_limit = kDefaultMatchLimitDepth;
    bool     disable_jit = false;
};

/*
 * Loads optional environment-variable overrides once per process:
 *   BREGONIG_PCRE2_MATCH_LIMIT  (positive integer, default 200000)
 *   BREGONIG_PCRE2_DEPTH_LIMIT  (positive integer, default 5000)
 *   BREGONIG_PCRE2_DISABLE_JIT  ("1" / "true" / "yes" / "on" to disable JIT)
 */
const RuntimeConfig& get_runtime_config();

struct ParsedPattern {
    bool is_subst = false;
    bool global   = false;
    uint32_t pcre2_options = 0;
    std::u16string pattern;
    std::u16string replacement;
    std::u16string raw_options;
};

/*
 * Parse Perl-style match/subst pattern string:
 *   Match: /pattern/flags, m#pattern#flags, m(pattern)flags, etc.
 *   Subst: s/pattern/replace/flags, s#pattern#replace#flags, s(pat)(rep)flags, etc.
 */
bool parse_perl_pattern(
    const char16_t* spec,
    bool expect_subst,
    ParsedPattern& out,
    std::u16string& err_msg);

/*
 * Parse raw option flag string for delimiter-free BoMatchW / BoSubstW APIs.
 */
bool parse_option_flags(
    const char16_t* option_str,
    bool allow_global,
    uint32_t& out_pcre2_options,
    bool& out_global,
    std::u16string& err_msg);

/*
 * Convert Perl/bregonig replacement escapes (\1-\9, $&, $+{name}) to PCRE2_SUBSTITUTE_EXTENDED syntax.
 */
std::u16string translate_replacement_to_pcre2(const std::u16string& rep);

/*
 * Helper to write error message safely into caller's msg buffer
 * (up to BREGEXP_MAX_ERROR_MESSAGE_LEN code units, always NUL-terminated).
 */
void write_error_msg(breg_wchar_t* msg, const std::u16string& text);
void write_error_msg_ascii(breg_wchar_t* msg, const char* ascii);

/*
 * Internal wrapper handle.
 * `pub` MUST remain the first member so `BREGEXP_W*` and `BregPcre2Handle*`
 * share the exact same address without breaking ABI layout.
 */
struct BregPcre2Handle {
    BREGEXP_W pub{};

    std::u16string original_spec;
    std::u16string pattern;
    std::u16string pcre2_replacement;
    std::u16string raw_options;

    bool is_subst = false;
    bool global   = false;
    bool jit_enabled = false;

    pcre2_code_16*          code       = nullptr;
    pcre2_match_data_16*    match_data = nullptr;
    pcre2_match_context_16* match_ctx  = nullptr;
    pcre2_jit_stack_16*     jit_stack  = nullptr;

    std::vector<breg_wchar_t*> startp_vec;
    std::vector<breg_wchar_t*> endp_vec;
    std::u16string             subst_buffer;

    BregPcre2Handle() = default;

    ~BregPcre2Handle() {
        if (match_ctx != nullptr) {
            pcre2_match_context_free_16(match_ctx);
            match_ctx = nullptr;
        }
        if (jit_stack != nullptr) {
            pcre2_jit_stack_free_16(jit_stack);
            jit_stack = nullptr;
        }
        if (match_data != nullptr) {
            pcre2_match_data_free_16(match_data);
            match_data = nullptr;
        }
        if (code != nullptr) {
            pcre2_code_free_16(code);
            code = nullptr;
        }
    }

    BregPcre2Handle(const BregPcre2Handle&) = delete;
    BregPcre2Handle& operator=(const BregPcre2Handle&) = delete;
};

static_assert(offsetof(BregPcre2Handle, pub) == 0,
              "BREGEXP_W pub must be at offset 0 of BregPcre2Handle");

}  // namespace bregonig_pcre2
