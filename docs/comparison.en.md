# Before & After Feature Comparison (Standard `bregonig.dll` vs `bregonig-pcre2`)

[Back to README](../README.en.md) | [日本語](comparison.md)

This page compares the standard [`bregonig.dll`](https://github.com/k-takata/bregonig) (Onigmo / Oniguruma-based) bundled with Sakura Editor 2.4.3 (Unicode) against **`bregonig-pcre2`** (PCRE2-16 wrapper), including reproducible micro-benchmark results.

## Feature & Behavior Comparison

| Aspect | Before: Standard `bregonig.dll` (Onigmo) | After: `bregonig-pcre2` (PCRE2-16) |
| --- | --- | --- |
| **Regex Engine** | [Onigmo](https://github.com/k-takata/Onigmo) (Perl 5.14 era) | [PCRE2](https://github.com/PCRE2Project/pcre2) 10.49+ (modern Perl-compatible syntax & Unicode) |
| **Supported Architectures** | Win32 (x86) / x64 | **Win32 (x86) / x64 / ARM64** (6 builds: dynamic & standalone, verified in CI) |
| **Engine Upgrades** | Engine is built into `bregonig.dll`; requires rebuilding/replacing the entire DLL | **Dynamic build:** drop-in `pcre2-16.dll` replacement only<br>**Standalone build:** replace the single `bregonig.dll` |
| **Version Reporting** | Static version baked at build time | Dynamically queried from PCRE2 at runtime (`Bregonig-PCRE2 (PCRE2 10.xx)`) + embedded Windows DLL version resource (`.rc`) |
| **Performance (JIT)** | Interpreter only (no JIT) | **SLJIT compilation enabled** with automatic fallback to standard matching |
| **ReDoS Protection** | No match/depth limit (patterns like `(a+)+$` can freeze the editor) | `MATCH_LIMIT` (200,000) and `MATCH_LIMIT_DEPTH` (5,000) return an error cleanly instead of freezing (tunable via environment variables) |
| **UTF-16 / Emoji & Invalid UTF-16** | Native UTF-16LE (Unicode tables fixed at build time) | **Zero-copy UTF-16** passed straight to `libpcre2-16`; full surrogate-pair support + `PCRE2_MATCH_INVALID_UTF` allows safe searching even in files with lone surrogates |
| **VC++ Runtime Dependency** | None | **None (`/MT` static CRT)** — runs on clean Windows installations without `VCRUNTIME140.dll` |
| **Regex Syntax** | Perl 5.14 + Onigmo extensions | Full PCRE2 syntax (Unicode properties `\p{Han}` / `\p{Hiragana}`, possessive quantifiers `++`/`*+`, atomic groups `(?>...)`, backtracking verbs `(*SKIP)(*FAIL)`, named captures `$+{name}`, etc.) |
| **Substitution Expansion** | `\1`–`\9`, `$1`, `$0`, `$&`, `\U`/`\L`/`\E`, `\r\n\t`, etc. | Equivalent support (`PCRE2_SUBSTITUTE_EXTENDED` + Perl/bregonig pre-processing for `\1`–`\9`, `$1`, `$0`, `$&`, `$+{name}`, `\U`/`\L`/`\E`, `\r\n\t`) |
| **Sakura Editor Search / Replace / Grep** | Supported (`BMatchW` / `BMatchExW` / `BSubstW` / `BSubstExW` / `BoMatchW` / `BoSubstW`) | **Fully supported** (`BREGEXP_W` ABI compatible + compilation cache + delimiter-free `BoMatchW`/`BoSubstW` APIs) |
| **`BTransW` / `BSplitW`** | Implemented | Compatibility stubs only (exported so Sakura Editor's `CBregexpDll2::InitDllImp()` loads cleanly; unused by standard search/replace/Grep) |
| **Files to Deploy** | `bregonig.dll` (1 file) | **Dynamic build:** `bregonig.dll` + `pcre2-16.dll` (2 files)<br>**Standalone build:** `bregonig.dll` (1 file) |

## Dynamic Build vs. Standalone Build

| Aspect | Dynamic Build (2 files) | Standalone Build (1 file) |
| --- | --- | --- |
| **Search / Replace Speed** | Baseline (SLJIT) | **Virtually identical to slightly faster** (cross-module LTCG optimization yields a few percent speedup below) |
| **Deployment Simplicity** | Place 2 DLLs in the same folder | **Single `bregonig.dll` drop-in replacement** (no missing DLL or name collision risk) |
| **Future PCRE2 Upgrades** | **Replace `pcre2-16.dll` only** | Replace `bregonig.dll` (or rebuild) |

## Benchmark Results (`bench_bregonig`)

Measured **on the same machine, inside a single job** by the GitHub Actions `benchmark-comparison` job (`windows-2022`, Win32 / x86 Release builds for `v1.4.0`; [CI run log](https://github.com/ShutenOishi/bregonig-pcre2/actions/runs/46106407616)). To minimize jitter, each scenario reports the **median of 5 trials after 1 warmup** along with the interquartile range (IQR). The original `bregonig.dll` is the genuine DLL taken from the official Sakura Editor 2.4.3 distribution (`bregonig.dll Ver.4.20 with Onigmo 6.2.0`). The bundled benchmark (`tests/bench_bregonig.cpp`, PCRE2 10.49 with SLJIT) loads each target DLL dynamically. Hit/substitution counts are identical for all three.

| Benchmark Scenario | Original `bregonig.dll` (Onigmo 6.2.0) | Dynamic Build (PCRE2 10.49) | Standalone Build (PCRE2 10.49) | Speedup (Dynamic / Standalone) |
| --- | ---: | ---: | ---: | ---: |
| **1. Grep-style line match** (500,000 lines, cached) | 82.71 ms (IQR 4.69) | **18.25 ms** (IQR 0.50) | **16.69 ms** (IQR 0.20) | **4.53x / 4.96x** |
| **2. Unicode `\p{Han}` + Emoji search** (500,000 lines) | 133.11 ms (IQR 0.08) | **23.06 ms** (IQR 0.82) | **21.82 ms** (IQR 1.14) | **5.77x / 6.10x** |
| **3. Global substitution + `\U` backrefs** (250,000 lines) | 268.02 ms (IQR 0.73) | **73.98 ms** (IQR 0.62) | **65.66 ms** (IQR 1.25) | **3.62x / 4.08x** |
| **4. ReDoS guard** (`/(a+)+$/` vs `'a'x30+'b'`) | > 3,000 ms (timeout, no match limit) | **0.34 ms** (IQR 0.00) | **0.34 ms** (IQR 0.00) | **>8,823x / >8,823x** |

Notes: Scenarios 1–2 report 50,000 hits and Scenario 3 reports 500,000 substitutions for all three DLLs. In Scenario 4 the original `bregonig.dll` did not finish within 3 seconds (no match limit), while `bregonig-pcre2` aborts safely in under 1 ms with an error (`rc=-1`) thanks to its backtrack limit. In Win32 measurements the standalone build is slightly faster than the dynamic build due to cross-module LTCG, though the difference is negligible in everyday interactive use.

## Key Benefits

- **Modern PCRE2 Syntax & Unicode:** Use current Unicode character properties (`\p{...}`), emoji surrogate pairs, and advanced PCRE2 constructs directly in Sakura Editor.
- **Faster Matching via JIT:** SLJIT executes 500,000-line Grep loops in tens of milliseconds.
- **Protection Against Editor Freezes:** Catastrophic backtracking patterns abort safely in under 1 ms instead of hanging Sakura Editor.
- **Zero Extra Runtime & Verifiable Downloads:** Built with static CRT (`/MT`) and accompanied by `SHA256SUMS.txt` and GitHub Artifact Attestations (SLSA build provenance) in Releases.

## Migration Notes

- **Minor Onigmo Dialect Differences:** Onigmo-specific extensions such as character-class intersection (`[a-z&&[^c-f]]`) differ in PCRE2. Standard Perl-compatible expressions work as expected.
- **Invalid UTF-16 Handling:** `PCRE2_MATCH_INVALID_UTF` prevents UTF-16 validation errors on files containing lone surrogates; per PCRE2 semantics, `.` does not match across an invalid surrogate code unit itself.
- **Rolling Back:** Run `powershell -ExecutionPolicy Bypass -File .\install.ps1 -Uninstall`, or delete the placed `bregonig.dll` (and `pcre2-16.dll` if using the dynamic build) and restore your original `bregonig.dll` backup at any time.
