# bregonig-pcre2

[日本語](README.md) | [English](README.en.md) | **[Before & After Comparison & Benchmarks](docs/comparison.en.md)** | **[Sakura Editor PR Proposal (Japanese)](docs/sakura-pr-proposal.md)** | **[Releases (Download)](https://github.com/ShutenOishi/bregonig-pcre2/releases)**

A drop-in **`BREGEXP_W` (`bregonig.dll`) interface-compatible DLL** powered by **PCRE2** for **Sakura Editor 2.4.3 (Unicode / UTF-16LE)** — works with zero changes to Sakura Editor itself.

Available in **two distribution flavors** across **Win32 / x64 / ARM64**:

- **Standalone build (`*-standalone.zip` — 1 file):** Statically embeds PCRE2 into a single **`bregonig.dll`** — drop-in 1-file replacement just like the original `bregonig.dll`.
- **Dynamic-link build (`win32.zip` / `x64.zip` / `arm64.zip` — 2 files):** Separates `bregonig.dll` and `pcre2-16.dll`. Future PCRE2 upgrades only require **replacing `pcre2-16.dll`**.
- **Fast, Safe & Zero Extra Runtime (both builds):** SLJIT acceleration (**~3.6x–6.1x faster** than bundled `bregonig.dll`), ReDoS backtracking limits, invalid UTF-16 tolerance (`PCRE2_MATCH_INVALID_UTF`), static CRT (`/MT` — no `VCRUNTIME140.dll` required), and MSVC LTCG optimization.

> See **[Before & After Comparison & Benchmarks](docs/comparison.en.md)** for full feature and Windows benchmark details.

## Installation (Sakura Editor 2.4.3)

### Option A: Automated PowerShell Installer / Uninstaller (`install.ps1`)

No git clone is required. Download **`install.ps1`** directly from [Releases](https://github.com/ShutenOishi/bregonig-pcre2/releases) to auto-detect Sakura Editor, back up the original `bregonig.dll` (`bregonig.dll.orig.bak`), verify `SHA256SUMS.txt`, and install in one command.

1. Close all running instances of Sakura Editor 2.4.3.
2. Download **`install.ps1`** from [Releases](https://github.com/ShutenOishi/bregonig-pcre2/releases).
3. Open PowerShell in the download folder (use **Run as Administrator** if Sakura Editor is installed under `C:\Program Files (x86)\sakura`) and run:

```powershell
# Install latest Win32 standalone build (for standard Sakura Editor 2.4.3)
powershell -ExecutionPolicy Bypass -File .\install.ps1

# Install Win32 dynamic build (2 files) into a custom folder
powershell -ExecutionPolicy Bypass -File .\install.ps1 -SakuraDir "C:\Tools\sakura" -Flavor dynamic

# Restore the original backed-up bregonig.dll
powershell -ExecutionPolicy Bypass -File .\install.ps1 -Uninstall
```

### Option B: Manual Installation

1. Close all running instances of Sakura Editor 2.4.3.
2. Back up the existing `bregonig.dll` in your Sakura Editor folder (next to `sakura.exe`), e.g. rename it to `bregonig.dll.bak`.
3. Download a **Win32 (x86)** archive from [Releases](https://github.com/ShutenOishi/bregonig-pcre2/releases) and copy the DLL file(s) into the same folder as `sakura.exe` (use `x64` or `arm64` if running a matching Sakura Editor build):

| Archive (Win32 / Standard Sakura Editor 2.4.3) | Files to Copy | Best For |
| --- | --- | --- |
| `bregonig-pcre2-win32-standalone.zip` (Standalone) | `bregonig.dll` only | Simple single-file drop-in deployment |
| `bregonig-pcre2-win32.zip` (Dynamic) | `bregonig.dll` + `pcre2-16.dll` | Upgrading PCRE2 later by simply replacing `pcre2-16.dll` |

4. Launch Sakura Editor and open the Search dialog (`Ctrl+F`) or **Help → About** to confirm (you can also inspect version metadata via Windows File Properties → Details):
   ```text
   Bregonig-PCRE2 (PCRE2 10.49)
   ```

### Verifying Downloads (SHA-256 & Build Provenance)

Releases include `SHA256SUMS.txt` and GitHub Artifact Attestations (SLSA build provenance):

```powershell
gh attestation verify bregonig-pcre2-win32-standalone.zip --repo ShutenOishi/bregonig-pcre2
```

## Usage & Practical Examples

Once installed, enable "Regular Expression" in Sakura Editor's Search (`Ctrl+F`), Replace (`Ctrl+R`), or Grep (`Ctrl+G`) dialogs as usual.

| Goal | Search Pattern | Replacement | Notes |
| --- | --- | --- | --- |
| Match Japanese characters | `\p{Han}+` / `\p{Hiragana}+` | — | Unicode character properties |
| Match emoji / surrogate pairs | `(😀\|🍣)+` | — | Native UTF-16 surrogate-pair handling |
| Reorder captured groups | `([a-z]+)=([0-9]+)` | `\2:\1` or `$2:$1` | Supports `\1`–`\9`, `$1`–`$99`, `$0`, `$&` |
| Named capture replacement | `(?<k>[a-z]+)=(?<v>[0-9]+)` | `$+{v}:$+{k}` | Supports Perl `$+{name}` and PCRE2 `${name}` |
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

### ReDoS Protection & Environment Variable Overrides

If a catastrophic backtracking pattern such as `(a+)+$` is evaluated, the wrapper stops safely once `MATCH_LIMIT` (200,000) or `MATCH_LIMIT_DEPTH` (5,000) is reached (typically under 1 ms) and returns an error message instead of hanging Sakura Editor.

Advanced users can override these limits or disable JIT via environment variables (read once at process startup with zero runtime overhead):

| Environment Variable | Default | Description |
| --- | --- | --- |
| `BREGONIG_PCRE2_MATCH_LIMIT` | `200000` | Maximum match steps (positive integer) |
| `BREGONIG_PCRE2_DEPTH_LIMIT` | `5000` | Maximum nesting/recursion depth (positive integer) |
| `BREGONIG_PCRE2_DISABLE_JIT` | `0` (JIT on) | Set to `1` / `true` to disable JIT and force interpreter fallback |

For manual UI verification, see the **[Sakura Editor 2.4.3 Manual E2E Checklist](docs/manual-test.en.md)**.

## Upgrading PCRE2 in the Future

- **Dynamic build (2 files):** **No rebuild of `bregonig.dll` is required.** Close Sakura Editor and overwrite `pcre2-16.dll` with a newer matching-architecture build (`Win32`, `x64`, or `ARM64`); the displayed version updates automatically.
- **Standalone build (1 file):** Re-run `powershell -ExecutionPolicy Bypass -File .\install.ps1` or replace `bregonig.dll` from the newer `bregonig-pcre2-*-standalone.zip` release.

## FAQ (Q&A)

**Q. Should I download Win32 (x86), x64, or ARM64?**
**A.** Official Sakura Editor 2.4.3 releases are **Win32 (x86)**, so choose **Win32** unless you explicitly run a custom x64 or ARM64 build of Sakura Editor.

**Q. Should I pick the standalone build or the dynamic build?**
**A.** For everyday use, the **standalone build (`win32-standalone.zip`)** is the simplest 1-file drop-in replacement and is slightly faster. Choose the **dynamic build (`win32.zip`)** if you want to upgrade PCRE2 later by simply replacing `pcre2-16.dll`.

**Q. Do I need to install the Visual C++ Redistributable?**
**A.** No. All release binaries are compiled with static CRT (`/MT`) and have no dependency on `VCRUNTIME140.dll`.

**Q. Will my existing regular expressions keep working? Any caveats?**
**A.** Standard Perl-compatible expressions work as expected. However, Onigmo-specific syntax such as character-class intersection (`[a-z&&[^c-f]]`) differs in PCRE2. Files containing lone UTF-16 surrogates remain searchable without errors (`PCRE2_MATCH_INVALID_UTF`), though `.` itself does not match across an invalid surrogate code unit (PCRE2 specification).

**Q. How can I verify that the downloaded DLL is genuine?**
**A.** You can verify checksums against `SHA256SUMS.txt`, or run `gh attestation verify <archive.zip> --repo ShutenOishi/bregonig-pcre2` with GitHub CLI to validate the SLSA build provenance generated by GitHub Actions.

**Q. How do I roll back to the original `bregonig.dll`?**
**A.** Run `powershell -ExecutionPolicy Bypass -File .\install.ps1 -Uninstall`, or close Sakura Editor, remove the placed `bregonig.dll` (and `pcre2-16.dll` for the dynamic build), and restore your original `bregonig.dll` backup.

---

## Developer Information (Architecture, Build & Tests)

### Architecture

- **Dynamic & Static PCRE2 Modes:** Defaults to dynamic linking (`BREGONIG_STATIC_PCRE2=OFF`) against `pcre2-16.dll`. Setting `-DBREGONIG_STATIC_PCRE2=ON` links `pcre2-16-static` (`PCRE2_STATIC`) to emit a single self-contained `bregonig.dll`.
- **Static CRT (`/MT`), LTCG & Version Resource (`.rc`):** FetchContent builds default to `BREGONIG_STATIC_CRT=ON` (`/MT`) and `BREGONIG_ENABLE_LTCG=ON` (`/GL /LTCG /OPT:REF /OPT:ICF` in Release), with Windows version metadata embedded via `src/bregonig.rc.in`.
- **Zero-Copy UTF-16 & Invalid UTF-16 Tolerance:** Uses `PCRE2_CODE_UNIT_WIDTH 16` with `PCRE2_UTF | PCRE2_MATCH_INVALID_UTF` to handle surrogate pairs and files containing lone surrogates safely.
- **`BREGEXP_W` ABI Compatibility:** Matches [`k-takata/bregonig`](https://github.com/k-takata/bregonig) (`bregexp.h`) and Sakura Editor (`CBregexpDll2.h`), embedding `BREGEXP_W` at offset `0` of internal `BregPcre2Handle`.
- **Caching, JIT & CRT Safety:** Reuses compiled `pcre2_code_16*` on identical patterns or `str == nullptr`, attempts `pcre2_jit_compile_16(..., PCRE2_JIT_COMPLETE)` with automatic fallback, and frees all PCRE2 objects strictly via PCRE2 APIs.

### Exported Functions (`__cdecl` / Undecorated via `.def` — 10 functions)

| Function | Description |
| --- | --- |
| `BRegexpVersionW` | Dynamically returns `"Bregonig-PCRE2 (PCRE2 10.xx)"` from PCRE2 |
| `BMatchW` / `BMatchExW` | Perl-style pattern matching (`BMatchExW` preserves `targetbegp` context) |
| `BSubstW` / `BSubstExW` | Perl-style single and global substitution |
| `BRegfreeW` | Safely releases `BREGEXP_W*` and all PCRE2 resources |
| `BoMatchW` / `BoSubstW` | Delimiter-free native match/subst APIs (`k-takata/bregonig` compatible) |
| `BTransW` / `BSplitW` | Compatibility stubs required by Sakura Editor's `CBregexpDll2::InitDllImp()` |

### Directory Structure

```text
bregonig-pcre2/
├── CMakeLists.txt              # Win32 / x64 / ARM64, dynamic & standalone, /MT, LTCG, .rc CMake build
├── CMakePresets.json           # Visual Studio Win32 / x64 / ARM64 × dynamic / standalone presets
├── LICENSE                     # MIT License
├── README.md                   # Japanese documentation (primary)
├── README.en.md                # English documentation (this file)
├── .github/workflows/ci.yml    # GitHub Actions CI & Release workflow (6 builds, SHA256SUMS.txt & Attestations)
├── scripts/
│   └── install.ps1             # PowerShell installer / verifier / uninstaller
├── docs/
│   ├── comparison.md           # Before/After comparison & benchmarks (Japanese)
│   ├── comparison.en.md        # Before/After comparison & benchmarks (English)
│   ├── manual-test.md          # Sakura Editor 2.4.3 manual E2E checklist (Japanese)
│   ├── manual-test.en.md       # Sakura Editor 2.4.3 manual E2E checklist (English)
│   ├── sakura-pr-proposal.md   # Upstream Sakura Editor PR / Discussion proposal (Japanese)
│   └── ci-workflow.yml         # Canonical CI workflow template
├── include/
│   └── bregonig.h              # Public ABI-compatible BREGEXP_W header
├── src/
│   ├── bregonig.def            # Undecorated __cdecl export definitions (10 functions)
│   ├── bregonig.rc.in          # Windows DLL version resource template
│   ├── bregonig_internal.hpp   # Internal wrapper handle & parser declarations
│   ├── pattern_parser.cpp      # Perl-style delimiter parser & replacement pre-processor
│   ├── pcre2_wrapper.cpp       # PCRE2-16 wrapper implementation
│   └── dllmain.cpp             # Windows DllMain
└── tests/
    ├── test_bregonig.cpp       # Standalone C++ unit test suite (13 suites incl. MT & Sakura regressions)
    └── bench_bregonig.cpp      # Dynamic DLL loader micro-benchmark
```

### Building, Testing & Benchmarking from Source

#### Windows (MSVC / Visual Studio 2022) — Win32 (x86) Dynamic (2 files)

```powershell
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
.\build-win32\bin\Release\bench_bregonig.exe .\build-win32\bin\Release\bregonig.dll
```

#### Windows (MSVC / Visual Studio 2022) — Win32 (x86) Standalone (1 file)

```powershell
cmake -S . -B build-win32-standalone -G "Visual Studio 17 2022" -A Win32 -DBREGONIG_STATIC_PCRE2=ON
cmake --build build-win32-standalone --config Release
ctest --test-dir build-win32-standalone -C Release --output-on-failure
.\build-win32-standalone\bin\Release\bench_bregonig.exe .\build-win32-standalone\bin\Release\bregonig.dll
```

Use `-A x64` for 64-bit builds or `-A ARM64` for Windows ARM64 builds (`scripts/install.ps1 -Arch arm64` is also supported).

#### Using vcpkg

```powershell
vcpkg install pcre2:x86-windows
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32 `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
```

#### Linux Unit Tests & Benchmarks (GCC / Ninja)

```bash
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure -V
./build-linux/bin/bench_bregonig
```

## License

[MIT License](LICENSE)
