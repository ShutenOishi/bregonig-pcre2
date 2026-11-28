# Upstream Proposal Draft for Sakura Editor (Issue / Discussion / PR)

[Back to README](../README.en.md) | [日本語](sakura-pr-proposal.md)

This document serves as a structured proposal draft for opening a Discussion / Issue / PR on [`sakura-editor/sakura`](https://github.com/sakura-editor/sakura).

## 1. Proposal Summary

Offer **`bregonig-pcre2`** — an ABI-compatible PCRE2 wrapper for `bregonig.dll` (Sakura Editor 2.4.3 Unicode / UTF-16LE) — as an **opt-in alternative** alongside the bundled Onigmo-based `bregonig.dll`, avoiding breaking changes for users relying on Onigmo-specific syntax.

## 2. Alignment with Sakura Editor Issues & PRs

| Sakura Editor Issue / PR | How `bregonig-pcre2` Helps |
| --- | --- |
| [#2042 ARM64 Support](https://github.com/sakura-editor/sakura/issues/2042) | Builds natively for **Win32, x64, and ARM64** via CMake + PCRE2 (SLJIT supports ARM64) |
| [#2828 Parallel Grep](https://github.com/sakura-editor/sakura/pull/2828) / [#2819](https://github.com/sakura-editor/sakura/pull/2819) | Per-handle expandable JIT stack (32 KB–512 KB) + `std::call_once` initialization; verified with 16-thread parallel stress tests under ASan/UBSan |
| [#1943 `\xHH` in Search Patterns](https://github.com/sakura-editor/sakura/issues/1943) | Supported natively by PCRE2-16 and covered by regression tests |
| [#2851 Zero-Length Replace](https://github.com/sakura-editor/sakura/issues/2851) / [#2280](https://github.com/sakura-editor/sakura/pull/2280) | Regression-tested for zero-length replacement, `CBregexp::Compile()` dummy NUL compile, and `MakePatternAlternate` CRLF anchors |
| [#2503 External Library Build Time](https://github.com/sakura-editor/sakura/issues/2503) / [#81](https://github.com/sakura-editor/sakura/issues/81) | Clean standalone CMake, static CRT (`/MT`, no `VCRUNTIME140.dll`), and both dynamic (`pcre2-16.dll`) and 1-file standalone builds |
| **ReDoS Resilience** | `MATCH_LIMIT` (200,000) & `MATCH_LIMIT_DEPTH` (5,000) abort catastrophic backtracking in <1 ms instead of hanging the editor |

## 3. Same-Machine Benchmarks vs. Bundled `bregonig.dll`

GitHub Actions `windows-2022` (Win32 Release, 500k/250k lines, 1 warmup + 5-trial median; [details](comparison.en.md)):

| Scenario | Original `bregonig.dll` (Onigmo 6.2.0) | `bregonig-pcre2` (Standalone / PCRE2 10.49) | Speedup |
| --- | ---: | ---: | ---: |
| Grep match (500,000 lines) | 113.97 ms | **28.13 ms** | **4.05x** |
| Unicode `\p{Han}` + Emoji (500,000 lines) | 189.81 ms | **34.06 ms** | **5.57x** |
| Global subst + `\U` (250,000 lines) | 486.98 ms | **104.09 ms** | **4.68x** |
| ReDoS `/(a+)+$/` | > 3,000 ms (timeout) | **0.55 ms** (clean error) | **>5,454x** |

## 4. License Compatibility

- **Sakura Editor:** Zlib
- **Original `bregonig.dll`:** GPL / Artistic dual license (Onigmo is BSD)
- **`bregonig-pcre2`:** **MIT** (wrapper) + **BSD 3-clause with PCRE2 Exception** (PCRE2)

Permissive MIT/BSD licensing aligns smoothly with Sakura Editor's Zlib license.

## 5. Known Differences vs. Onigmo

- Onigmo-specific character-class intersection (`[a-z&&[^c-f]]`) differs from PCRE2.
- `BTransW` / `BSplitW` are exported as compatibility stubs (imported by `CBregexpDll2::InitDllImp()` at load time, unused by Sakura Editor).
- `PCRE2_MATCH_INVALID_UTF` safely tolerates lone UTF-16 surrogates, though `.` does not match across an invalid surrogate itself.

## 6. Phased Adoption Roadmap

1. **Phase 1 (Zero Risk):** Document `bregonig-pcre2` as an optional drop-in PCRE2 engine.
2. **Phase 2 (Opt-In Build & Test):** Add an optional CMake/CI integration path running Sakura Editor's existing `CBregexp` / `CRegexKeyword` / Grep tests against `bregonig-pcre2`.
3. **Phase 3 (Native API Fast Path):** Optionally leverage exported delimiter-free `BoMatchW` / `BoSubstW` APIs to avoid Perl delimiter wrapping overhead.
