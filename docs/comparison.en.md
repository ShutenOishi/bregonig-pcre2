# Before & After Feature Comparison (Standard `bregonig.dll` vs `bregonig-pcre2`)

[Back to README](../README.en.md) | [日本語](comparison.md)

This page compares the standard [`bregonig.dll`](https://github.com/k-takata/bregonig) (Onigmo / Oniguruma-based) bundled with Sakura Editor 2.4.3 (Unicode) against **`bregonig-pcre2`** (dynamically linked PCRE2-16 wrapper).

## Feature & Behavior Comparison

| Aspect | Before: Standard `bregonig.dll` (Onigmo) | After: `bregonig-pcre2` (PCRE2-16 Dynamic Link) |
| --- | --- | --- |
| **Regex Engine** | [Onigmo](https://github.com/k-takata/Onigmo) (Perl 5.14 era) | [PCRE2](https://github.com/PCRE2Project/pcre2) 10.49+ (modern Perl-compatible syntax & Unicode) |
| **Engine Upgrades** | Engine is built into `bregonig.dll`; requires rebuilding/replacing the entire DLL | **Drop-in `pcre2-16.dll` replacement only** — no rebuild of `bregonig.dll` needed |
| **Version Reporting** | Static version baked at build time | Dynamically queried from `pcre2-16.dll` at runtime (`Bregonig-PCRE2 (PCRE2 10.xx)`) |
| **Performance (JIT)** | Interpreter only (no JIT) | **SLJIT compilation enabled** with automatic fallback to standard matching |
| **ReDoS Protection** | No match/depth limit (patterns like `(a+)+$` can freeze the editor) | `MATCH_LIMIT` (200,000) and `MATCH_LIMIT_DEPTH` (5,000) return an error cleanly instead of freezing |
| **UTF-16 / Japanese & Emoji** | Native UTF-16LE (Unicode tables fixed at build time) | **Zero-copy UTF-16** passed straight to `libpcre2-16`; full surrogate-pair support, updated automatically when replacing `pcre2-16.dll` |
| **Regex Syntax** | Perl 5.14 + Onigmo extensions | Full PCRE2 syntax (Unicode properties `\p{Han}` / `\p{Hiragana}`, possessive quantifiers `++`/`*+`, atomic groups `(?>...)`, backtracking verbs `(*SKIP)(*FAIL)`, etc.) |
| **Substitution Expansion** | `\1`–`\9`, `$1`, `$0`, `$&`, `\U`/`\L`/`\E`, `\r\n\t`, etc. | Equivalent support (`PCRE2_SUBSTITUTE_EXTENDED` + Perl/bregonig pre-processing for `\1`–`\9`, `$1`, `$0`, `$&`, `\U`/`\L`/`\E`, `\r\n\t`) |
| **Sakura Editor Search / Replace / Grep** | Supported (`BMatchW` / `BMatchExW` / `BSubstW` / `BSubstExW`) | **Fully supported** (`BREGEXP_W` ABI compatible + compilation cache) |
| **`BTransW` / `BSplitW`** | Implemented | Compatibility stubs only (exported so Sakura Editor's `CBregexpDll2::InitDllImp()` loads cleanly; unused by standard search/replace/Grep) |
| **Files to Deploy** | `bregonig.dll` (1 file) | `bregonig.dll` + `pcre2-16.dll` (2 files in the same folder) |

## Key Benefits

- **Modern PCRE2 Syntax & Unicode:** Use current Unicode character properties (`\p{...}`), emoji surrogate pairs, and advanced PCRE2 constructs directly in Sakura Editor.
- **Faster Matching via JIT:** SLJIT accelerates repeated searches and Grep operations on large files.
- **Protection Against Editor Freezes:** Catastrophic backtracking patterns fail safely with an error message rather than hanging Sakura Editor.
- **Effortless Security & Engine Updates:** Replacing `pcre2-16.dll` immediately brings in new PCRE2 fixes and Unicode updates.

## Migration Notes

- **Minor Onigmo Dialect Differences:** Onigmo-specific extensions such as character-class intersection (`[a-z&&[^c-f]]`) differ in PCRE2. Standard Perl-compatible expressions work as expected.
- **Match Limit Errors:** Extremely backtracking-heavy expressions that exceed `MATCH_LIMIT` (200,000) intentionally return an error to prevent freezes. Optimize such patterns with possessive quantifiers (`++`) or atomic groups (`(?>...)`).
- **Rolling Back:** Delete the placed `bregonig.dll` and `pcre2-16.dll` and restore your original `bregonig.dll` backup at any time.
