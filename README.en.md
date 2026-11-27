# bregonig-pcre2

[日本語](README.md) | [English](README.en.md) | **[Before & After Feature Comparison](docs/comparison.en.md)** | **[Releases (Download)](https://github.com/ShutenOishi/bregonig-pcre2/releases)**

A drop-in **`bregonig.dll`-compatible PCRE2 wrapper DLL** for **Sakura Editor 2.4.3 (Unicode / UTF-16LE)**.

- **Drop-In Installation:** Place `bregonig.dll` and `pcre2-16.dll` next to `sakura.exe` to start using PCRE2 immediately.
- **Effortless Engine Upgrades:** Because `bregonig.dll` dynamically links to `pcre2-16.dll`, upgrading to future PCRE2 versions only requires **replacing `pcre2-16.dll`**.
- **Fast & Safe:** Combines SLJIT acceleration with backtracking limits (`MATCH_LIMIT` / `MATCH_LIMIT_DEPTH`) so ReDoS patterns do not freeze the editor.

> See the **[Before & After Feature Comparison](docs/comparison.en.md)** for a full breakdown against the bundled `bregonig.dll`.

## Installation (Sakura Editor 2.4.3)

1. Close all running instances of Sakura Editor 2.4.3.
2. Back up the existing `bregonig.dll` in your Sakura Editor folder (next to `sakura.exe`), e.g. rename it to `bregonig.dll.bak`.
3. Download the **Win32 (x86)** archive from [Releases](https://github.com/ShutenOishi/bregonig-pcre2/releases) (or build from source) and copy both files into the same folder as `sakura.exe` (use the x64 build if you run an x64 build of Sakura Editor):
   - `bregonig.dll`
   - `pcre2-16.dll`
4. Launch Sakura Editor and open the Search dialog (`Ctrl+F`) or **Help → About**. Confirm the regex library reports:
   ```text
   Bregonig-PCRE2 (PCRE2 10.49)
   ```

## Usage & Practical Examples

Once installed, enable "Regular Expression" in Sakura Editor's Search (`Ctrl+F`), Replace (`Ctrl+R`), or Grep (`Ctrl+G`) dialogs as usual.

| Goal | Search Pattern | Replacement | Notes |
| --- | --- | --- | --- |
| Match Japanese characters | `\p{Han}+` / `\p{Hiragana}+` | — | Unicode character properties |
| Match emoji / surrogate pairs | `(😀\|🍣)+` | — | Native UTF-16 surrogate-pair handling |
| Reorder captured groups | `([a-z]+)=([0-9]+)` | `\2:\1` or `$2:$1` | Supports `\1`–`\9`, `$1`–`$99`, `$0`, `$&` |
| Change case in replacements | `([a-z]+)_([A-Z]+)` | `\U$1\E-\L$2\E` | Supports `\U`, `\L`, `\u`, `\l`, `\E` |
| Insert tabs or newlines | `,` | `\t` / `\r\n` | Expands `\r`, `\n`, `\t`, etc. |

### Supported Pattern Modifiers

| Flag | PCRE2 Mapping |
| --- | --- |
| `i` | Case-insensitive (`PCRE2_CASELESS`) |
| `m` | Multiline mode (`PCRE2_MULTILINE`) |
| `s` | Dot matches newline (`PCRE2_DOTALL`) |
| `x` | Extended syntax (`PCRE2_EXTENDED`) |
| `k` / `u` | Unicode character properties (`PCRE2_UTF \| PCRE2_UCP`) |
| `g` | Global substitution (`PCRE2_SUBSTITUTE_GLOBAL`) |

### ReDoS Protection Behavior

If a catastrophic backtracking pattern such as `(a+)+$` is evaluated, the wrapper stops safely once `MATCH_LIMIT` (200,000) or `MATCH_LIMIT_DEPTH` (5,000) is reached and returns an error message instead of hanging Sakura Editor.

## Upgrading PCRE2 in the Future

No rebuild of `bregonig.dll` is required when a new PCRE2 release comes out:

1. Close Sakura Editor.
2. Overwrite `pcre2-16.dll` in the Sakura Editor folder with a newer matching-architecture build (`Win32` or `x64`).
3. Restart Sakura Editor — the displayed version string updates automatically from the new `pcre2-16.dll`.

## FAQ & Notes

- **Win32 (x86) vs x64:** Official Sakura Editor 2.4.3 releases are **Win32 (x86)**. Use the Win32 build unless you specifically run an x64 build of Sakura Editor.
- **Rolling back:** Delete `bregonig.dll` and `pcre2-16.dll`, then restore your backed-up original `bregonig.dll`.
- **Compatibility details:** See **[Before & After Feature Comparison](docs/comparison.en.md)**.

---

## Developer Information (Architecture, Build & Tests)

### Architecture

- **Dynamic Link Separation:** `PCRE2_STATIC` is never defined; `bregonig.dll` dynamically links against `pcre2-16.dll` in the same directory.
- **Zero-Copy UTF-16:** Uses `PCRE2_CODE_UNIT_WIDTH 16` to pass `wchar_t*` directly without UTF-16 ↔ UTF-8 conversion.
- **`BREGEXP_W` ABI Compatibility:** Matches [`k-takata/bregonig`](https://github.com/k-takata/bregonig) (`bregexp.h`) and Sakura Editor (`CBregexpDll2.h`), embedding `BREGEXP_W` at offset `0` of internal `BregPcre2Handle`.
- **Caching, JIT & CRT Safety:** Reuses compiled `pcre2_code_16*` on identical patterns or `str == nullptr`, attempts `pcre2_jit_compile_16(..., PCRE2_JIT_COMPLETE)` with automatic fallback, and frees all PCRE2 objects strictly via PCRE2 APIs.

### Exported Functions (`__cdecl` / Undecorated via `.def`)

| Function | Description |
| --- | --- |
| `BRegexpVersionW` | Dynamically returns `"Bregonig-PCRE2 (PCRE2 10.xx)"` from `pcre2-16.dll` |
| `BMatchW` / `BMatchExW` | Perl-style pattern matching (`BMatchExW` preserves `targetbegp` context) |
| `BSubstW` / `BSubstExW` | Perl-style single and global substitution |
| `BRegfreeW` | Safely releases `BREGEXP_W*` and all PCRE2 resources |
| `BTransW` / `BSplitW` | Compatibility stubs required by Sakura Editor's `CBregexpDll2::InitDllImp()` |

### Directory Structure

```text
bregonig-pcre2/
├── CMakeLists.txt              # Win32 (x86) & x64 CMake build (FetchContent / vcpkg / system PCRE2)
├── CMakePresets.json           # Visual Studio Win32 / x64 build presets
├── LICENSE                     # MIT License
├── README.md                   # Japanese documentation (primary)
├── README.en.md                # English documentation (this file)
├── docs/
│   ├── comparison.md           # Before/After comparison (Japanese)
│   ├── comparison.en.md        # Before/After comparison (English)
│   └── ci-workflow.yml         # GitHub Actions CI & Release workflow template
├── include/
│   └── bregonig.h              # Public ABI-compatible BREGEXP_W header
├── src/
│   ├── bregonig.def            # Undecorated __cdecl export definitions
│   ├── bregonig_internal.hpp   # Internal wrapper handle & parser declarations
│   ├── pattern_parser.cpp      # Perl-style delimiter parser & replacement pre-processor
│   ├── pcre2_wrapper.cpp       # PCRE2-16 wrapper implementation
│   └── dllmain.cpp             # Windows DllMain
└── tests/
    └── test_bregonig.cpp       # Standalone C++ unit test suite
```

### Building & Testing from Source

#### Windows (MSVC / Visual Studio 2022) — Win32 (x86)

By default, CMake fetches [PCRE2](https://github.com/PCRE2Project/pcre2) (`pcre2-10.49`) via `FetchContent` and builds both `pcre2-16.dll` and `bregonig.dll` dynamically.

```powershell
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
```

#### Windows (MSVC / Visual Studio 2022) — x64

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

Outputs are written to `build-win32/bin/Release/` (or `build-x64/bin/Release/`): `bregonig.dll`, `pcre2-16.dll`, and `test_bregonig.exe`.

#### Linux Unit Test Build (GCC / Ninja)

```bash
cmake -S . -B build-linux -G Ninja -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure -V
```

### GitHub Actions CI & Automated Releases

The CI workflow is installed as `.github/workflows/ci.yml` (identical to `docs/ci-workflow.yml`), enabling automated Windows MSVC (`Win32` & `x64`) and Linux GCC builds/tests, plus automatic ZIP attachment (`bregonig-pcre2-win32.zip` and `bregonig-pcre2-x64.zip`) to GitHub Releases on `v*` tags or manual `workflow_dispatch` runs with a `release_tag`.

## License

[MIT License](LICENSE)
