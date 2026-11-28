#include "bregonig_internal.hpp"

namespace bregonig_pcre2 {

namespace {

bool is_ascii_space(char16_t c) {
    return c == u' ' || c == u'\t' || c == u'\r' || c == u'\n';
}

char16_t matching_close_delimiter(char16_t open) {
    switch (open) {
        case u'(': return u')';
        case u'[': return u']';
        case u'{': return u'}';
        case u'<': return u'>';
        default:   return open;
    }
}

bool is_paired_delimiter(char16_t open) {
    return open == u'(' || open == u'[' || open == u'{' || open == u'<';
}

/*
 * Extract a delimited segment starting immediately after the opening delimiter.
 * On success, `pos` is updated to point right after the closing delimiter.
 */
bool extract_segment(
    const char16_t* s,
    size_t len,
    size_t& pos,
    char16_t open_delim,
    char16_t close_delim,
    bool paired,
    std::u16string& out) {
    out.clear();
    int depth = 1;

    while (pos < len) {
        char16_t ch = s[pos];
        if (ch == u'\\') {
            if (pos + 1 < len) {
                char16_t next = s[pos + 1];
                if (next == close_delim || (paired && next == open_delim)) {
                    // Unescape escaped delimiter
                    out.push_back(next);
                    pos += 2;
                    continue;
                }
                // Preserve all other escape sequences (including \\) verbatim
                out.push_back(ch);
                out.push_back(next);
                pos += 2;
                continue;
            }
            // Trailing single backslash
            out.push_back(ch);
            ++pos;
            continue;
        }

        if (paired && ch == open_delim) {
            ++depth;
            out.push_back(ch);
            ++pos;
            continue;
        }

        if (ch == close_delim) {
            --depth;
            if (depth == 0) {
                ++pos;  // consume closing delimiter
                return true;
            }
            out.push_back(ch);
            ++pos;
            continue;
        }

        out.push_back(ch);
        ++pos;
    }

    return false;  // closing delimiter not found
}

bool parse_flags(
    const char16_t* s,
    size_t pos,
    size_t len,
    bool allow_global,
    ParsedPattern& out,
    std::u16string& err_msg) {
    // Always enable PCRE2_UTF for UTF-16 surrogate pair safety, and
    // PCRE2_MATCH_INVALID_UTF so files with lone surrogates can still be searched safely.
    uint32_t opts = PCRE2_UTF | PCRE2_MATCH_INVALID_UTF;
    bool global = false;
    out.raw_options.assign(s + pos, s + len);

    for (size_t i = pos; i < len; ++i) {
        char16_t f = s[i];
        switch (f) {
            case u'i':
                opts |= PCRE2_CASELESS;
                break;
            case u'm':
                opts |= PCRE2_MULTILINE;
                break;
            case u's':
                opts |= PCRE2_DOTALL;
                break;
            case u'x':
                opts |= PCRE2_EXTENDED;
                break;
            case u'k':
                // bregonig Kanji/Unicode mode -> UTF + Unicode character properties
                opts |= (PCRE2_UTF | PCRE2_UCP);
                break;
            case u'u':
                opts |= (PCRE2_UTF | PCRE2_UCP);
                break;
            case u'g':
                if (allow_global) {
                    global = true;
                }
                break;
            case u'a':
            case u'd':
            case u'l':
            case u'o':
            case u'R':
                // Accepted Sakura Editor / Perl compatibility modifiers
                break;
            default:
                err_msg = u"Unknown pattern option flag";
                return false;
        }
    }

    out.pcre2_options = opts;
    out.global = global;
    return true;
}

}  // namespace

bool parse_perl_pattern(
    const char16_t* spec,
    bool expect_subst,
    ParsedPattern& out,
    std::u16string& err_msg) {
    if (spec == nullptr || spec[0] == u'\0') {
        err_msg = u"Empty pattern string";
        return false;
    }

    size_t len = 0;
    while (spec[len] != u'\0') {
        ++len;
    }

    size_t pos = 0;
    while (pos < len && is_ascii_space(spec[pos])) {
        ++pos;
    }
    if (pos >= len) {
        err_msg = u"Empty pattern string";
        return false;
    }

    out = ParsedPattern{};
    out.is_subst = expect_subst;

    if (expect_subst) {
        if (spec[pos] != u's') {
            err_msg = u"Substitute pattern must start with 's'";
            return false;
        }
        ++pos;
        if (pos >= len) {
            err_msg = u"Missing delimiter after 's'";
            return false;
        }

        char16_t open_delim = spec[pos++];
        char16_t close_delim = matching_close_delimiter(open_delim);
        bool paired = is_paired_delimiter(open_delim);

        if (!extract_segment(spec, len, pos, open_delim, close_delim, paired, out.pattern)) {
            err_msg = u"Unterminated search pattern in s///";
            return false;
        }

        if (paired) {
            // For paired delimiters like s(pat)(rep)g, skip optional spaces and read replacement delimiter
            while (pos < len && is_ascii_space(spec[pos])) {
                ++pos;
            }
            if (pos >= len) {
                err_msg = u"Missing replacement delimiter in s()()";
                return false;
            }
            char16_t rep_open = spec[pos++];
            char16_t rep_close = matching_close_delimiter(rep_open);
            bool rep_paired = is_paired_delimiter(rep_open);
            if (!extract_segment(spec, len, pos, rep_open, rep_close, rep_paired, out.replacement)) {
                err_msg = u"Unterminated replacement string in s()()";
                return false;
            }
        } else {
            if (!extract_segment(spec, len, pos, open_delim, close_delim, false, out.replacement)) {
                err_msg = u"Unterminated replacement string in s///";
                return false;
            }
        }

        return parse_flags(spec, pos, len, /*allow_global=*/true, out, err_msg);
    } else {
        // Match syntax: either m<delim>pat<close_delim>flags or <delim>pat<close_delim>flags
        if (spec[pos] == u'm' && pos + 1 < len) {
            ++pos;
        }
        if (pos >= len) {
            err_msg = u"Missing pattern delimiter";
            return false;
        }

        char16_t open_delim = spec[pos++];
        char16_t close_delim = matching_close_delimiter(open_delim);
        bool paired = is_paired_delimiter(open_delim);

        if (!extract_segment(spec, len, pos, open_delim, close_delim, paired, out.pattern)) {
            err_msg = u"Unterminated match pattern";
            return false;
        }

        return parse_flags(spec, pos, len, /*allow_global=*/false, out, err_msg);
    }
}

std::u16string translate_replacement_to_pcre2(const std::u16string& rep) {
    std::u16string result;
    result.reserve(rep.size() + 8);

    const size_t n = rep.size();
    for (size_t i = 0; i < n; ++i) {
        char16_t ch = rep[i];

        if (ch == u'\\' && i + 1 < n) {
            char16_t next = rep[i + 1];
            if (next >= u'1' && next <= u'9') {
                // Convert Perl/bregonig \1..\9 backreference to PCRE2 ${1}..${9}
                result.append(u"${");
                result.push_back(next);
                result.push_back(u'}');
                ++i;
                continue;
            }
            // Preserve all other backslash escapes (\\, \r, \n, \t, \U, \L, \u, \l, \E, \$, etc.)
            result.push_back(ch);
            result.push_back(next);
            ++i;
            continue;
        }

        if (ch == u'$' && i + 1 < n) {
            char16_t next = rep[i + 1];
            if (next == u'&') {
                // Normalize $& to ${0} for consistent full-match expansion across PCRE2 versions
                result.append(u"${0}");
                ++i;
                continue;
            }
            if (next == u'$') {
                // Escaped literal dollar in PCRE2_SUBSTITUTE_EXTENDED
                result.append(u"$$");
                ++i;
                continue;
            }
            if (next == u'+' && i + 2 < n && rep[i + 2] == u'{') {
                // Convert Perl $+{name} named capture reference to PCRE2 ${name}
                result.append(u"${");
                i += 2;
                continue;
            }
        }

        result.push_back(ch);
    }

    return result;
}


bool parse_option_flags(
    const char16_t* option_str,
    bool allow_global,
    uint32_t& out_pcre2_options,
    bool& out_global,
    std::u16string& err_msg) {
    ParsedPattern tmp;
    if (option_str == nullptr) {
        out_pcre2_options = PCRE2_UTF | PCRE2_MATCH_INVALID_UTF;
        out_global = false;
        return true;
    }
    size_t len = 0;
    while (option_str[len] != u'\0') {
        ++len;
    }
    if (!parse_flags(option_str, 0, len, allow_global, tmp, err_msg)) {
        return false;
    }
    out_pcre2_options = tmp.pcre2_options;
    out_global = tmp.global;
    return true;
}

}  // namespace bregonig_pcre2

