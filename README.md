# bregonig-pcre2

[日本語](README.md) | [English](README.en.md)

サクラエディタ 2.4.3（Unicode / UTF-16LE 版）でそのまま差し替えて使える、**`bregonig.dll` 互換の PCRE2 ラッパー DLL**（C++17 / CMake）です。

ラッパー本体（`bregonig.dll`）と正規表現エンジン本体（`pcre2-16.dll`）を動的リンクで分離しているため、将来 PCRE2 の新バージョンがリリースされた際も **`pcre2-16.dll` を上書き差し替えするだけ** で最新エンジンに追従できます。

## 主な特徴

- **動的リンク分離構成:** `bregonig.dll` は `PCRE2_STATIC` を定義せず、同一フォルダの `pcre2-16.dll` に動的リンクします。`BRegexpVersionW()` は実行時に `pcre2_config_16(PCRE2_CONFIG_VERSION, ...)` からバージョンを取得して `"Bregonig-PCRE2 (PCRE2 10.xx)"` を返します。
- **UTF-16 ゼロコピー直渡し:** `libpcre2-16`（`PCRE2_CODE_UNIT_WIDTH 16`）を直接呼び出すため、UTF-16 ⇔ UTF-8 変換を行わずにサクラエディタからの `wchar_t*` をそのまま処理します（サロゲートペアの絵文字・補助漢字にも対応）。
- **`BREGEXP_W` ABI 完全互換:** [`k-takata/bregonig`](https://github.com/k-takata/bregonig) の `bregexp.h` およびサクラエディタ `CBregexpDll2.h` と一致するメモリレイアウトを維持し、PCRE2 の内部ハンドル（`pcre2_code_16*`, `pcre2_match_data_16*`, `pcre2_match_context_16*`、置換バッファ等）をラッパー構造体の後ろに隠蔽します。
- **コンパイルキャッシュ:** `*rxp != nullptr` かつ同一パターンの場合（および `str == nullptr` 指定時）は再コンパイルを行わず、既存の `pcre2_code_16*` を再利用します。
- **JIT 高速化と安全フォールバック:** コンパイル時に `pcre2_jit_compile_16(..., PCRE2_JIT_COMPLETE)` を試行し、非対応環境や失敗時はエラーにせず通常のインタープリタへ自動フォールバックします。
- **ReDoS（破滅的バックトラック）対策:** `pcre2_match_context_16` に `MATCH_LIMIT = 200000`・`MATCH_LIMIT_DEPTH = 5000` を設定し、`(a+)+$` のような重い正規表現でエディタがフリーズするのを防ぎエラー返却します。
- **安全なメモリ管理:** PCRE2 が確保したリソースはすべて PCRE2 API（`pcre2_code_free_16`, `pcre2_match_data_free_16`, `pcre2_match_context_free_16`）経由で解放し、CRT 境界をまたぐクラッシュを防ぎます。

## ディレクトリ構成

```text
bregonig-pcre2/
├── CMakeLists.txt              # Win32 (x86) / x64 対応 CMake（FetchContent / vcpkg / システム PCRE2）
├── CMakePresets.json           # Visual Studio Win32 / x64 ビルドプリセット
├── LICENSE                     # MIT ライセンス
├── README.md                   # 日本語ドキュメント（本ファイル）
├── README.en.md                # 英語ドキュメント
├── docs/ci-workflow.yml    # Windows MSVC (Win32 / x64) & Linux GCC 自動ビルド・テスト CI
├── include/
│   └── bregonig.h              # BREGEXP_W 構造体定義および公開 API ヘッダ
├── src/
│   ├── bregonig.def            # 名前装飾なし __cdecl エクスポート定義ファイル
│   ├── bregonig_internal.hpp   # 内部ラッパー構造体（BregPcre2Handle）およびパーサー宣言
│   ├── pattern_parser.cpp      # Perl 形式デリミタパーサー＆置換文字列前処理
│   ├── pcre2_wrapper.cpp       # PCRE2-16 ラッパー実装（API 本体・キャッシュ・JIT・安全制限）
│   └── dllmain.cpp             # Windows DllMain
└── tests/
    └── test_bregonig.cpp       # サクラエディタ不要の C++ 単体テストスイート
```

## エクスポート関数（`__cdecl` / 名前装飾なし）

| 関数名 | 概要 |
| --- | --- |
| `BRegexpVersionW` | 実行時の `pcre2-16.dll` バージョンから `"Bregonig-PCRE2 (PCRE2 10.xx)"` を動的生成して返却 |
| `BMatchW` | Perl 形式パターン（`/pat/opt`, `m#pat#opt` 等）による検索 |
| `BMatchExW` | 真の先頭 `targetbegp` を保持したまま開始位置 `target` から検索（`^` や後読みに対応） |
| `BSubstW` | Perl 形式置換（`s/pat/rep/opt` 等）による単発・グローバル置換 |
| `BSubstExW` | 真の先頭 `targetbegp` を保持したまま開始位置 `target` から置換 |
| `BRegfreeW` | `BREGEXP_W*` および内部の PCRE2 リソースを安全に解放 |
| `BTransW` / `BSplitW` | サクラエディタ `CBregexpDll2::InitDllImp()` のロード要件を満たすための互換スタブ |

## 対応フラグ・置換展開

### パターンフラグ

| フラグ | PCRE2 への変換 |
| --- | --- |
| `i` | `PCRE2_CASELESS`（大文字・小文字を区別しない） |
| `m` | `PCRE2_MULTILINE`（複数行モード） |
| `s` | `PCRE2_DOTALL`（`.` が改行にもマッチ） |
| `x` | `PCRE2_EXTENDED`（拡張モード） |
| `k` / `u` | `PCRE2_UTF \| PCRE2_UCP`（Unicode / 文字プロパティ有効。UTF-16 処理のため `PCRE2_UTF` は常に有効） |
| `g` | グローバル置換（`PCRE2_SUBSTITUTE_GLOBAL`） |

### 置換展開（`PCRE2_SUBSTITUTE_EXTENDED` ベース）

- 後方参照: `\1`〜`\9`、`$1`〜`$99`、`${1}`、`$0`、`$ &`（`$&`）
- 制御文字エスケープ: `\r`, `\n`, `\t`, `\f`, `\a`, `\e`
- 大文字・小文字変換: `\U...\E`, `\L...\E`, `\u`, `\l`

## ビルド・単体テスト手順

### Windows (MSVC / Visual Studio 2022)

サクラエディタ 2.4.3 標準版は **Win32 (x86)** です。デフォルトでは CMake の `FetchContent` により公式の [PCRE2](https://github.com/PCRE2Project/pcre2)（既定タグ: `pcre2-10.49`）を取得し、`pcre2-16.dll` と `bregonig.dll` を動的リンク構成でビルドします。

#### Win32 (x86) ビルド＆テスト（サクラエディタ 2.4.3 向け）

```powershell
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
```

#### x64 ビルド＆テスト

```powershell
cmake -S . -B build-x64 -G "Visual Studio 17 2022" -A x64
cmake --build build-x64 --config Release
ctest --test-dir build-x64 -C Release --output-on-failure
```

#### vcpkg を使用する場合

```powershell
vcpkg install pcre2:x86-windows
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32 `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
```

ビルドが完了すると、`build-win32/bin/Release/`（または `build-x64/bin/Release/`）に以下が生成されます。

- `bregonig.dll`
- `pcre2-16.dll`
- `test_bregonig.exe`

### Linux での単体テストビルド（GCC / Ninja）

```bash
cmake -S . -B build-linux -G Ninja -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure -V
```

## サクラエディタ 2.4.3 への配置手順

1. サクラエディタ 2.4.3 が起動している場合は終了します。
2. サクラエディタのインストールフォルダ（`sakura.exe` があるフォルダ）にある既存の `bregonig.dll` を必要に応じてバックアップ（例: `bregonig.dll.bak`）します。
3. ビルドで生成された **Win32 (x86) 版** の以下の 2 ファイルを、`sakura.exe` と同じフォルダへコピーします（x64 版サクラエディタをお使いの場合は x64 ビルドを使用してください）：
   - `bregonig.dll`
   - `pcre2-16.dll`
4. サクラエディタを起動し、**検索ダイアログ（`Ctrl+F`）** または **ヘルプ → バージョン情報** で正規表現ライブラリのバージョンが `Bregonig-PCRE2 (PCRE2 10.xx)` と表示されることを確認します。
5. **将来の PCRE2 更新方法:** 新しい PCRE2 から同じアーキテクチャ（Win32 または x64）の `pcre2-16.dll` をビルドまたは入手し、フォルダ内の `pcre2-16.dll` を上書き差し替えするだけで更新が完了します（`bregonig.dll` の再ビルドは不要です）。

## ライセンス

[MIT License](LICENSE)
