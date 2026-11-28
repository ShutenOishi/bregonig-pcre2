#include "bregonig_internal.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>

#if defined(_WIN32)
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
#endif

namespace bregonig_pcre2 {

namespace {

bool read_env_ascii(const char* name, std::string& out) {
    out.clear();
#if defined(_WIN32)
    char buf[128] = {};
    DWORD len = GetEnvironmentVariableA(name, buf, static_cast<DWORD>(sizeof(buf)));
    if (len == 0 || len >= sizeof(buf)) {
        return false;
    }
    out.assign(buf, len);
    return true;
#else
    const char* val = std::getenv(name);
    if (val == nullptr || val[0] == '\0') {
        return false;
    }
    out.assign(val);
    return true;
#endif
}

uint32_t parse_positive_u32(const std::string& s, uint32_t fallback) {
    if (s.empty()) {
        return fallback;
    }
    char* end = nullptr;
    unsigned long long v = std::strtoull(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0' || v == 0 ||
        v > static_cast<unsigned long long>(std::numeric_limits<uint32_t>::max())) {
        return fallback;
    }
    return static_cast<uint32_t>(v);
}

bool parse_bool_flag(const std::string& s) {
    std::string lower;
    lower.reserve(s.size());
    for (unsigned char c : s) {
        lower.push_back(static_cast<char>(std::tolower(c)));
    }
    return lower == "1" || lower == "true" || lower == "yes" || lower == "on";
}

const char16_t* as_u16(const breg_wchar_t* p) {
    return reinterpret_cast<const char16_t*>(p);
}

breg_wchar_t* as_breg_mut(const char16_t* p) {
    return const_cast<breg_wchar_t*>(reinterpret_cast<const breg_wchar_t*>(p));
}

const breg_wchar_t* as_breg_const(const char16_t* p) {
    return reinterpret_cast<const breg_wchar_t*>(p);
}

std::u16string pcre2_error_to_u16(int errcode) {
    PCRE2_UCHAR16 buf[128] = {};
    int rc = pcre2_get_error_message_16(errcode, buf, sizeof(buf) / sizeof(buf[0]));
    if (rc < 0) {
        return u"PCRE2 error";
    }
    return std::u16string(reinterpret_cast<const char16_t*>(buf));
}

std::unique_ptr<BregPcre2Handle> compile_parsed_pattern(
    std::u16string cache_key,
    ParsedPattern parsed,
    std::u16string& err_msg) {
    const RuntimeConfig& cfg = get_runtime_config();

    auto handle = std::make_unique<BregPcre2Handle>();
    handle->original_spec = std::move(cache_key);
    handle->pattern = std::move(parsed.pattern);
    handle->raw_options = std::move(parsed.raw_options);
    handle->is_subst = parsed.is_subst;
    handle->global = parsed.global;
    if (handle->is_subst) {
        handle->pcre2_replacement = translate_replacement_to_pcre2(parsed.replacement);
    }

    int errcode = 0;
    PCRE2_SIZE erroffset = 0;
    handle->code = pcre2_compile_16(
        reinterpret_cast<PCRE2_SPTR16>(handle->pattern.data()),
        static_cast<PCRE2_SIZE>(handle->pattern.size()),
        parsed.pcre2_options,
        &errcode,
        &erroffset,
        nullptr);

    if (handle->code == nullptr) {
        err_msg = u"Compile error: " + pcre2_error_to_u16(errcode);
        return nullptr;
    }

    // Attempt JIT compilation unless disabled via BREGONIG_PCRE2_DISABLE_JIT;
    // silently fall back to interpreter on failure.
    if (!cfg.disable_jit && pcre2_jit_compile_16(handle->code, PCRE2_JIT_COMPLETE) == 0) {
        handle->jit_enabled = true;
    }

    handle->match_data = pcre2_match_data_create_from_pattern_16(handle->code, nullptr);
    if (handle->match_data == nullptr) {
        err_msg = u"Failed to allocate PCRE2 match data";
        return nullptr;
    }

    handle->match_ctx = pcre2_match_context_create_16(nullptr);
    if (handle->match_ctx == nullptr) {
        err_msg = u"Failed to allocate PCRE2 match context";
        return nullptr;
    }

    pcre2_set_match_limit_16(handle->match_ctx, cfg.match_limit);
    pcre2_set_depth_limit_16(handle->match_ctx, cfg.depth_limit);

    if (handle->jit_enabled) {
        handle->jit_stack = pcre2_jit_stack_create_16(kJitStackStartSize, kJitStackMaxSize, nullptr);
        if (handle->jit_stack != nullptr) {
            pcre2_jit_stack_assign_16(handle->match_ctx, nullptr, handle->jit_stack);
        }
    }

    uint32_t capture_count = 0;
    pcre2_pattern_info_16(handle->code, PCRE2_INFO_CAPTURECOUNT, &capture_count);
    handle->pub.nparens = static_cast<int>(capture_count);
    handle->startp_vec.assign(static_cast<size_t>(capture_count) + 1, nullptr);
    handle->endp_vec.assign(static_cast<size_t>(capture_count) + 1, nullptr);

    handle->pub.startp = handle->startp_vec.data();
    handle->pub.endp = handle->endp_vec.data();
    handle->pub.parap = as_breg_mut(handle->original_spec.data());
    handle->pub.paraendp = as_breg_mut(handle->original_spec.data() + handle->original_spec.size());
    handle->pub.outp = nullptr;
    handle->pub.outendp = nullptr;
    handle->pub.splitctr = 0;
    handle->pub.splitp = nullptr;
    handle->pub.transtblp = nullptr;
    handle->pub.rsv1 = 0;

    return handle;
}

BregPcre2Handle* get_or_compile_handle(
    const breg_wchar_t* str,
    bool is_subst,
    BREGEXP_W** rxp,
    breg_wchar_t* msg) {
    if (rxp == nullptr) {
        write_error_msg_ascii(msg, "Invalid rxp parameter (NULL)");
        return nullptr;
    }

    BregPcre2Handle* existing = reinterpret_cast<BregPcre2Handle*>(*rxp);

    if (str == nullptr) {
        if (existing == nullptr) {
            write_error_msg_ascii(msg, "Pattern is NULL and no cached regex exists");
            return nullptr;
        }
        return existing;
    }

    const char16_t* spec_u16 = as_u16(str);
    if (existing != nullptr &&
        existing->is_subst == is_subst &&
        existing->original_spec == spec_u16) {
        return existing;
    }

    ParsedPattern parsed;
    std::u16string err_msg;
    if (!parse_perl_pattern(spec_u16, is_subst, parsed, err_msg)) {
        write_error_msg(msg, err_msg);
        return nullptr;
    }

    auto compiled = compile_parsed_pattern(std::u16string(spec_u16), std::move(parsed), err_msg);
    if (!compiled) {
        write_error_msg(msg, err_msg);
        return nullptr;
    }

    if (existing != nullptr) {
        delete existing;
    }

    BregPcre2Handle* raw = compiled.release();
    *rxp = &raw->pub;
    return raw;
}

BregPcre2Handle* get_or_compile_native_handle(
    const breg_wchar_t* patternp,
    const breg_wchar_t* substp,
    const breg_wchar_t* optionp,
    bool is_subst,
    BREGEXP_W** rxp,
    breg_wchar_t* msg) {
    if (rxp == nullptr) {
        write_error_msg_ascii(msg, "Invalid rxp parameter (NULL)");
        return nullptr;
    }

    BregPcre2Handle* existing = reinterpret_cast<BregPcre2Handle*>(*rxp);

    if (patternp == nullptr) {
        if (existing == nullptr) {
            write_error_msg_ascii(msg, "Pattern is NULL and no cached regex exists");
            return nullptr;
        }
        return existing;
    }

    // Build a collision-free cache key with NUL separators prefixed by mode tag
    std::u16string cache_key;
    cache_key.push_back(is_subst ? u'S' : u'M');
    cache_key.push_back(u'\0');
    cache_key.append(as_u16(patternp));
    cache_key.push_back(u'\0');
    if (is_subst && substp != nullptr) {
        cache_key.append(as_u16(substp));
    }
    cache_key.push_back(u'\0');
    if (optionp != nullptr) {
        cache_key.append(as_u16(optionp));
    }

    if (existing != nullptr &&
        existing->is_subst == is_subst &&
        existing->original_spec == cache_key) {
        return existing;
    }

    ParsedPattern parsed;
    parsed.is_subst = is_subst;
    parsed.pattern = as_u16(patternp);
    if (is_subst && substp != nullptr) {
        parsed.replacement = as_u16(substp);
    }
    if (optionp != nullptr) {
        parsed.raw_options = as_u16(optionp);
    }

    std::u16string err_msg;
    if (!parse_option_flags(optionp ? as_u16(optionp) : nullptr, is_subst,
                            parsed.pcre2_options, parsed.global, err_msg)) {
        write_error_msg(msg, err_msg);
        return nullptr;
    }

    auto compiled = compile_parsed_pattern(std::move(cache_key), std::move(parsed), err_msg);
    if (!compiled) {
        write_error_msg(msg, err_msg);
        return nullptr;
    }

    if (existing != nullptr) {
        delete existing;
    }

    BregPcre2Handle* raw = compiled.release();
    *rxp = &raw->pub;
    return raw;
}

bool validate_target_range(
    const breg_wchar_t* targetbegp,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    breg_wchar_t* msg) {
    if (targetbegp == nullptr || target == nullptr || targetendp == nullptr) {
        write_error_msg_ascii(msg, "Invalid target pointer (NULL)");
        return false;
    }
    if (target < targetbegp || targetendp < target) {
        write_error_msg_ascii(msg, "Invalid target pointer range");
        return false;
    }
    return true;
}

int execute_match(
    BregPcre2Handle* handle,
    const breg_wchar_t* targetbegp,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    uint32_t extra_match_options,
    breg_wchar_t* msg) {
    const PCRE2_SPTR16 subject = reinterpret_cast<PCRE2_SPTR16>(targetbegp);
    const PCRE2_SIZE subject_len = static_cast<PCRE2_SIZE>(targetendp - targetbegp);
    const PCRE2_SIZE start_offset = static_cast<PCRE2_SIZE>(target - targetbegp);

    int rc = pcre2_match_16(
        handle->code,
        subject,
        subject_len,
        start_offset,
        extra_match_options,
        handle->match_data,
        handle->match_ctx);

    if (rc == PCRE2_ERROR_NOMATCH) {
        std::fill(handle->startp_vec.begin(), handle->startp_vec.end(), nullptr);
        std::fill(handle->endp_vec.begin(), handle->endp_vec.end(), nullptr);
        return 0;
    }

    if (rc < 0) {
        write_error_msg(msg, u"Match error: " + pcre2_error_to_u16(rc));
        return -1;
    }

    const PCRE2_SIZE* ovector = pcre2_get_ovector_pointer_16(handle->match_data);
    const uint32_t ovec_count = pcre2_get_ovector_count_16(handle->match_data);
    const size_t total_slots = handle->startp_vec.size();

    std::fill(handle->startp_vec.begin(), handle->startp_vec.end(), nullptr);
    std::fill(handle->endp_vec.begin(), handle->endp_vec.end(), nullptr);

    const size_t fill_count = std::min(total_slots, static_cast<size_t>(ovec_count));
    for (size_t i = 0; i < fill_count; ++i) {
        const PCRE2_SIZE beg = ovector[2 * i];
        const PCRE2_SIZE end = ovector[2 * i + 1];
        if (beg != PCRE2_UNSET && end != PCRE2_UNSET) {
            handle->startp_vec[i] = const_cast<breg_wchar_t*>(targetbegp + beg);
            handle->endp_vec[i] = const_cast<breg_wchar_t*>(targetbegp + end);
        }
    }

    handle->pub.startp = handle->startp_vec.data();
    handle->pub.endp = handle->endp_vec.data();
    return 1;
}

int execute_subst(
    BregPcre2Handle* handle,
    const breg_wchar_t* targetbegp,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    breg_wchar_t* msg) {
    const PCRE2_SPTR16 subject = reinterpret_cast<PCRE2_SPTR16>(targetbegp);
    const PCRE2_SIZE subject_len = static_cast<PCRE2_SIZE>(targetendp - targetbegp);
    const PCRE2_SIZE start_offset = static_cast<PCRE2_SIZE>(target - targetbegp);

    uint32_t sub_opts = PCRE2_SUBSTITUTE_EXTENDED |
                        PCRE2_SUBSTITUTE_UNKNOWN_UNSET |
                        PCRE2_SUBSTITUTE_UNSET_EMPTY |
                        PCRE2_SUBSTITUTE_OVERFLOW_LENGTH;
    if (handle->global) {
        sub_opts |= PCRE2_SUBSTITUTE_GLOBAL;
    }

    PCRE2_SIZE buf_cap = std::max<PCRE2_SIZE>(subject_len * 2 + 64, 256);
    handle->subst_buffer.resize(buf_cap);
    PCRE2_SIZE out_len = buf_cap;

    int rc = pcre2_substitute_16(
        handle->code,
        subject,
        subject_len,
        start_offset,
        sub_opts,
        handle->match_data,
        handle->match_ctx,
        reinterpret_cast<PCRE2_SPTR16>(handle->pcre2_replacement.data()),
        static_cast<PCRE2_SIZE>(handle->pcre2_replacement.size()),
        reinterpret_cast<PCRE2_UCHAR16*>(handle->subst_buffer.data()),
        &out_len);

    if (rc == PCRE2_ERROR_NOMEMORY) {
        handle->subst_buffer.resize(out_len + 1);
        PCRE2_SIZE retry_len = handle->subst_buffer.size();
        rc = pcre2_substitute_16(
            handle->code,
            subject,
            subject_len,
            start_offset,
            sub_opts,
            handle->match_data,
            handle->match_ctx,
            reinterpret_cast<PCRE2_SPTR16>(handle->pcre2_replacement.data()),
            static_cast<PCRE2_SIZE>(handle->pcre2_replacement.size()),
            reinterpret_cast<PCRE2_UCHAR16*>(handle->subst_buffer.data()),
            &retry_len);
        out_len = retry_len;
    }

    if (rc < 0) {
        handle->pub.outp = nullptr;
        handle->pub.outendp = nullptr;
        write_error_msg(msg, u"Subst error: " + pcre2_error_to_u16(rc));
        return -1;
    }

    if (rc == 0) {
        handle->pub.outp = nullptr;
        handle->pub.outendp = nullptr;
        return 0;
    }

    handle->subst_buffer.resize(out_len);
    const char16_t* result_start = handle->subst_buffer.data() + start_offset;
    const char16_t* result_end = handle->subst_buffer.data() + out_len;
    handle->pub.outp = as_breg_const(result_start);
    handle->pub.outendp = as_breg_const(result_end);
    return rc;
}

}  // namespace

const RuntimeConfig& get_runtime_config() {
    static std::once_flag cfg_flag;
    static RuntimeConfig cfg;

    std::call_once(cfg_flag, []() {
        std::string val;
        if (read_env_ascii("BREGONIG_PCRE2_MATCH_LIMIT", val)) {
            cfg.match_limit = parse_positive_u32(val, kDefaultMatchLimit);
        }
        if (read_env_ascii("BREGONIG_PCRE2_DEPTH_LIMIT", val)) {
            cfg.depth_limit = parse_positive_u32(val, kDefaultMatchLimitDepth);
        }
        if (read_env_ascii("BREGONIG_PCRE2_DISABLE_JIT", val)) {
            cfg.disable_jit = parse_bool_flag(val);
        }
    });

    return cfg;
}

void write_error_msg(breg_wchar_t* msg, const std::u16string& text) {
    if (msg == nullptr) {
        return;
    }
    const size_t max_copy = static_cast<size_t>(BREGEXP_MAX_ERROR_MESSAGE_LEN - 1);
    const size_t copy_len = std::min(text.size(), max_copy);
    for (size_t i = 0; i < copy_len; ++i) {
        msg[i] = static_cast<breg_wchar_t>(text[i]);
    }
    msg[copy_len] = static_cast<breg_wchar_t>(0);
}

void write_error_msg_ascii(breg_wchar_t* msg, const char* ascii) {
    if (msg == nullptr) {
        return;
    }
    if (ascii == nullptr) {
        msg[0] = static_cast<breg_wchar_t>(0);
        return;
    }
    const size_t max_copy = static_cast<size_t>(BREGEXP_MAX_ERROR_MESSAGE_LEN - 1);
    size_t i = 0;
    for (; i < max_copy && ascii[i] != '\0'; ++i) {
        msg[i] = static_cast<breg_wchar_t>(static_cast<unsigned char>(ascii[i]));
    }
    msg[i] = static_cast<breg_wchar_t>(0);
}

}  // namespace bregonig_pcre2

using namespace bregonig_pcre2;

extern "C" {

BREGEXP_API const breg_wchar_t* BREGEXP_CALL BRegexpVersionW(void) {
    static std::once_flag init_flag;
    static std::u16string version_str;

    std::call_once(init_flag, []() {
        PCRE2_UCHAR16 ver_buf[64] = {};
        int rc = pcre2_config_16(PCRE2_CONFIG_VERSION, ver_buf);

        std::u16string pcre_ver;
        if (rc > 0) {
            const char16_t* raw = reinterpret_cast<const char16_t*>(ver_buf);
            size_t i = 0;
            while (raw[i] != u'\0' && raw[i] != u' ') {
                pcre_ver.push_back(raw[i]);
                ++i;
            }
        }
        if (pcre_ver.empty()) {
            pcre_ver = u"unknown";
        }

        version_str = u"Bregonig-PCRE2 (PCRE2 " + pcre_ver + u")";
    });

    return reinterpret_cast<const breg_wchar_t*>(version_str.c_str());
}

BREGEXP_API int BREGEXP_CALL BMatchExW(
    const breg_wchar_t* str,
    const breg_wchar_t* targetbegp,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    BREGEXP_W** rxp,
    breg_wchar_t* msg) {
    if (msg != nullptr) {
        msg[0] = static_cast<breg_wchar_t>(0);
    }

    if (!validate_target_range(targetbegp, target, targetendp, msg)) {
        return -1;
    }

    BregPcre2Handle* handle = get_or_compile_handle(str, /*is_subst=*/false, rxp, msg);
    if (handle == nullptr) {
        return -1;
    }

    return execute_match(handle, targetbegp, target, targetendp, 0, msg);
}

BREGEXP_API int BREGEXP_CALL BMatchW(
    const breg_wchar_t* str,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    BREGEXP_W** rxp,
    breg_wchar_t* msg) {
    return BMatchExW(str, target, target, targetendp, rxp, msg);
}

BREGEXP_API int BREGEXP_CALL BSubstExW(
    const breg_wchar_t* str,
    const breg_wchar_t* targetbegp,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    BREGEXP_W** rxp,
    breg_wchar_t* msg) {
    if (msg != nullptr) {
        msg[0] = static_cast<breg_wchar_t>(0);
    }

    if (!validate_target_range(targetbegp, target, targetendp, msg)) {
        return -1;
    }

    BregPcre2Handle* handle = get_or_compile_handle(str, /*is_subst=*/true, rxp, msg);
    if (handle == nullptr) {
        return -1;
    }

    return execute_subst(handle, targetbegp, target, targetendp, msg);
}

BREGEXP_API int BREGEXP_CALL BSubstW(
    const breg_wchar_t* str,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    BREGEXP_W** rxp,
    breg_wchar_t* msg) {
    return BSubstExW(str, target, target, targetendp, rxp, msg);
}

BREGEXP_API int BREGEXP_CALL BoMatchW(
    const breg_wchar_t* patternp,
    const breg_wchar_t* optionp,
    const breg_wchar_t* strstartp,
    const breg_wchar_t* targetstartp,
    const breg_wchar_t* targetendp,
    int one_shot,
    BREGEXP_W** rxp,
    breg_wchar_t* msg) {
    if (msg != nullptr) {
        msg[0] = static_cast<breg_wchar_t>(0);
    }

    const breg_wchar_t* beg = (strstartp != nullptr) ? strstartp : targetstartp;
    if (!validate_target_range(beg, targetstartp, targetendp, msg)) {
        return -1;
    }

    BregPcre2Handle* handle = get_or_compile_native_handle(
        patternp, nullptr, optionp, /*is_subst=*/false, rxp, msg);
    if (handle == nullptr) {
        return -1;
    }

    uint32_t extra_opts = (one_shot != 0) ? PCRE2_ANCHORED : 0u;
    return execute_match(handle, beg, targetstartp, targetendp, extra_opts, msg);
}

BREGEXP_API int BREGEXP_CALL BoSubstW(
    const breg_wchar_t* patternp,
    const breg_wchar_t* substp,
    const breg_wchar_t* optionp,
    const breg_wchar_t* strstartp,
    const breg_wchar_t* targetstartp,
    const breg_wchar_t* targetendp,
    BCallBackW /*callback*/,
    BREGEXP_W** rxp,
    breg_wchar_t* msg) {
    if (msg != nullptr) {
        msg[0] = static_cast<breg_wchar_t>(0);
    }

    const breg_wchar_t* beg = (strstartp != nullptr) ? strstartp : targetstartp;
    if (!validate_target_range(beg, targetstartp, targetendp, msg)) {
        return -1;
    }

    BregPcre2Handle* handle = get_or_compile_native_handle(
        patternp, substp, optionp, /*is_subst=*/true, rxp, msg);
    if (handle == nullptr) {
        return -1;
    }

    return execute_subst(handle, beg, targetstartp, targetendp, msg);
}

BREGEXP_API void BREGEXP_CALL BRegfreeW(BREGEXP_W* rx) {
    if (rx == nullptr) {
        return;
    }
    BregPcre2Handle* handle = reinterpret_cast<BregPcre2Handle*>(rx);
    delete handle;
}

BREGEXP_API int BREGEXP_CALL BTransW(
    const breg_wchar_t* /*str*/,
    breg_wchar_t* /*target*/,
    breg_wchar_t* /*targetendp*/,
    BREGEXP_W** /*rxp*/,
    breg_wchar_t* msg) {
    write_error_msg_ascii(msg, "BTransW is not supported by Bregonig-PCRE2");
    return -1;
}

BREGEXP_API int BREGEXP_CALL BSplitW(
    const breg_wchar_t* /*str*/,
    breg_wchar_t* /*target*/,
    breg_wchar_t* /*targetendp*/,
    int /*limit*/,
    BREGEXP_W** /*rxp*/,
    breg_wchar_t* msg) {
    write_error_msg_ascii(msg, "BSplitW is not supported by Bregonig-PCRE2");
    return -1;
}

}  // extern "C"
