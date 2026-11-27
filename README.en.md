# bregonig-pcre2

[日本語](README.md) | [English](README.en.md)

A drop-in **`bregonig.dll`-compatible PCRE2 wrapper DLL** written in C++17 for **Sakura Editor 2.4.3 (Unicode / UTF-16LE)**.

The wrapper (`bregonig.dll`) is dynamically linked against the PCRE2 16-bit engine (`pcre2-16.dll`) rather than statically linked, allowing you to upgrade to future PCRE2 releases simply by **replacing `pcre2-16.dll`** in the same folder.

## Key Features

- **Decoupled Dynamic Linking:** `bregonig.dll` links dynamically to `pcre2-16.dll` (without `PCRE2_STATIC`). `BRegexpVersionW()` queries `pcre2_config_16(PCRE2_CONFIG_VERSION, ...)` at runtime and returns `"Bregonig-PCRE2 (PCRE2 10.xx)"`.
- **Zero-Copy UTF-16 Pass-Through:** Uses `libpcre2-16` (`PCRE2_CODE_UNIT_WIDTH 16`) directly so `wchar_t*` strings from Sakura Editor are passed without UTF-16 ↔ UTF-8 conversion (full support for Japanese text and UTF-16 surrogate pairs such as emoji and CJK Extension B).
- **Strict `BREGEXP_W` ABI Compatibility:** Matches the exact field order, types, and alignment of `BREGEXP_W` from [`k-takata/bregonig`](https://github.com/k-takata/bregonig) and Sakura Editor's `CBregexpDll2.h`. Internal PCRE2 handles (`pcre2_code_16*`, `pcre2_match_data_16*`, `pcre2_match_context_16*`, substitution buffer, etc.) are hidden behind the public struct in a wrapper struct.
- **Compilation Cache:** Reuses the compiled `pcre2_code_16*` without recompilation when `*rxp != nullptr` and the pattern string matches (or when `str == nullptr`).
- **JIT with Automatic Fallback:** Attempts `pcre2_jit_compile_16(..., PCRE2_JIT_COMPLETE)` and falls back seamlessly to the standard matcher if JIT is unavailable or fails.
- **ReDoS Protection:** Configures `pcre2_match_context_16` with `MATCH_LIMIT = 200000` and `MATCH_LIMIT_DEPTH = 5000` so catastrophic backtracking patterns such as `(a+)+$` return an error cleanly instead of freezing the editor.
- **CRT-Safe Memory Management:** All PCRE2-allocated objects are released strictly via PCRE2 APIs (`pcre2_code_free_16`, `pcre2_match_data_free_16`, `pcre2_match_context_free_16`) inside `BRegfreeW`.

## Directory Structure

```text
bregonig-pcre2/
├── CMakeLists.txt              # Win32 (x86) & x64 CMake build (FetchContent / vcpkg / system PCRE2)
├── CMakePresets.json           # Visual Studio Win32 / x64 build presets
├── LICENSE                     # MIT License
├── README.md                   # Japanese documentation (primary)
├── README.en.md                # English documentation (this file)
├── docs/ci-workflow.yml    # GitHub Actions CI for Windows MSVC (Win32 & x64) and Linux GCC
├── include/
│   └── bregonig.h              # Public ABI-compatible BREGEXP_W header
├── src/
│   ├── bregonig.def            # Undecorated __cdecl DLL export definitions
│   ├── bregonig_internal.hpp   # Internal wrapper handle (BregPcre2Handle) & parser declarations
│   ├── pattern_parser.cpp      # Perl-style delimiter parser & replacement pre-processor
│   ├── pcre2_wrapper.cpp       # PCRE2-16 wrapper implementation (APIs, cache, JIT, safety limits)
│   └── dllmain.cpp             # Windows DllMain
└── tests/
    └── test_bregonig.cpp       # Standalone C++ unit test suite (no Sakura Editor required)
```

## Exported Functions (`__cdecl` / Undecorated via `.def`)

| Function | Description |
| --- | --- |
| `BRegexpVersionW` | Dynamically queries `pcre2-16.dll` and returns `"Bregonig-PCRE2 (PCRE2 10.xx)"` |
| `BMatchW` | Matches a Perl-style pattern (`/pat/opt`, `m#pat#opt`, etc.) |
| `BMatchExW` | Matches starting at `target` while preserving true line/string start `targetbegp` (for `^` and lookbehind) |
| `BSubstW` | Performs single or global Perl-style substitution (`s/pat/rep/opt`, etc.) |
| `BSubstExW` | Performs substitution starting at `target` with full `targetbegp` context |
| `BRegfreeW` | Frees `BREGEXP_W*` and all underlying PCRE2 resources |
| `BTransW` / `BSplitW` | Compatibility stubs required by Sakura Editor's `CBregexpDll2::InitDllImp()` |

## Supported Flags & Replacement Syntax

### Pattern Modifiers

| Flag | PCRE2 Mapping |
| --- | --- |
| `i` | `PCRE2_CASELESS` |
| `m` | `PCRE2_MULTILINE` |
| `s` | `PCRE2_DOTALL` |
| `x` | `PCRE2_EXTENDED` |
| `k` / `u` | `PCRE2_UTF \| PCRE2_UCP` (`PCRE2_UTF` is always enabled for UTF-16 safety) |
| `g` | Global substitution (`PCRE2_SUBSTITUTE_GLOBAL`) |

### Substitution Expansion (`PCRE2_SUBSTITUTE_EXTENDED`)

- Backreferences: `\1`–`\9`, `$1`–`$99`, `${1}`, `$0`, `$&`
- Control escapes: `\r`, `\n`, `\t`, `\f`, `\a`, `\e`
- Case folding: `\U...\E`, `\L...\E`, `\u`, `\l`

## Building & Running Unit Tests

### Windows (MSVC / Visual Studio 2022)

Standard Sakura Editor 2.4.3 is **Win32 (x86)**. By default, CMake fetches [PCRE2](https://github.com/PCRE2Project/pcre2) (`pcre2-10.49`) via `FetchContent` and builds both `pcre2-16.dll` and `bregonig.dll` as dynamically linked DLLs.

#### Win32 (x86) — for Sakura Editor 2.4.3

```powershell
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
```

#### x64

```powershell
cmake -S . -B build-x64 -G "Visual Studio 17 2022" -A x64
cmake --build build-x64 --config Release
ctest --test-dir build-x64 -C Release --output-on-failure
```

#### Using vcpkg

```powershell
vcpkg install pcre2:x86-windows
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32 `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
```

Outputs are placed together in `build-win32/bin/Release/` (or `build-x64/bin/Release/`):
- `bregonig.dll`
- `pcre2-16.dll`
- `test_bregonig.exe`

### Linux Unit Test Build (GCC / Ninja)

```bash
cmake -S . -B build-linux -G Ninja -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure -V
```

## Installing into Sakura Editor 2.4.3

1. Close all running instances of Sakura Editor 2.4.3.
2. Back up the existing `bregonig.dll` in the Sakura Editor installation directory (next to `sakura.exe`), e.g. rename it to `bregonig.dll.bak`.
3. Copy the **Win32 (x86)** build outputs into the same folder as `sakura.exe` (or use the x64 build if running an x64 build of Sakura Editor):
   - `bregonig.dll`
   - `pcre2-16.dll`
4. Launch Sakura Editor and open the Search dialog (`Ctrl+F`) or **Help → About** to verify the regex engine reports `Bregonig-PCRE2 (PCRE2 10.xx)`.
5. **Upgrading PCRE2 in the future:** Simply replace `pcre2-16.dll` with a newer matching-architecture build of `pcre2-16.dll` — no rebuild of `bregonig.dll` is required.

## License

[MIT License](LICENSE)
