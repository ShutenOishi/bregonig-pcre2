# bregonig-pcre2

[日本語](README.md) | [English](README.en.md) | **[導入前後の機能比較表](docs/comparison.md)** | **[Releases（ダウンロード）](https://github.com/ShutenOishi/bregonig-pcre2/releases)**

サクラエディタ 2.4.3（Unicode 版）の正規表現エンジンを、最新の **PCRE2** へ差し替えられる `bregonig.dll` 互換ラッパーです。

用途に合わせて **2 つの配布形式** から選べます：

- **動的リンク版（`win32.zip` / `x64.zip` — 2 ファイル構成）:** `bregonig.dll` と `pcre2-16.dll` を分離。将来の PCRE2 更新時は **`pcre2-16.dll` を上書きするだけ** で最新化できます。
- **単体版（`win32-standalone.zip` / `x64-standalone.zip` — 1 ファイル構成）:** PCRE2 を内蔵した **`bregonig.dll` 1 ファイルのみ**。従来の `bregonig.dll` と同じ 1 ファイル差し替えだけで導入できます。
- **高速・安全（両版共通）:** SLJIT による JIT コンパイル高速化と、重い正規表現（ReDoS）でエディタが固まらないバックトラック制限を備えています。

> 標準の `bregonig.dll` との詳しい違いや、動的リンク版・単体版の比較は **[導入前後の機能比較表](docs/comparison.md)** をご覧ください。

## 導入方法（サクラエディタ 2.4.3）

1. サクラエディタ 2.4.3 が起動している場合は終了します。
2. サクラエディタのインストールフォルダ（`sakura.exe` があるフォルダ）にある既存の `bregonig.dll` を、念のため `bregonig.dll.bak` などにリネームしてバックアップします。
3. [Releases](https://github.com/ShutenOishi/bregonig-pcre2/releases) から **Win32 (x86) 版** の ZIP をダウンロードし、中身の DLL を `sakura.exe` と同じフォルダへ配置します（x64 版サクラエディタをお使いの場合は `x64` 版を使用してください）。

| 配布ファイル（Win32 / サクラエディタ 2.4.3 標準版） | 配置するファイル | おすすめの用途 |
| --- | --- | --- |
| `bregonig-pcre2-win32.zip`（動的リンク版） | `bregonig.dll` + `pcre2-16.dll` | 将来 `pcre2-16.dll` だけ差し替えて最新化したい方 |
| `bregonig-pcre2-win32-standalone.zip`（単体版） | `bregonig.dll` のみ | 1 ファイル差し替えだけで手軽に導入したい方 |

4. サクラエディタを起動し、**検索ダイアログ（`Ctrl+F`）** や **ヘルプ → バージョン情報** で正規表現ライブラリが以下のように表示されていれば導入成功です。
   ```text
   Bregonig-PCRE2 (PCRE2 10.49)
   ```

## 基本的な使い方・検索/置換の例

導入後は、サクラエディタ標準の検索（`Ctrl+F`）・置換（`Ctrl+R`）・Grep（`Ctrl+G`）で「正規表現」にチェックを入れるだけでそのまま PCRE2 が使われます。

| やりたいこと | 検索パターン例 | 置換パターン例 | 説明 |
| --- | --- | --- | --- |
| 日本語（漢字・ひらがな）を検索 | `\p{Han}+` / `\p{Hiragana}+` | — | Unicode プロパティで文字種を指定 |
| 絵文字・サロゲートペアを含む検索 | `(😀\|🍣)+` | — | UTF-16 サロゲートペアを 1 文字として正確に処理 |
| キャプチャを使った並べ替え | `([a-z]+)=([0-9]+)` | `\2:\1` または `$2:$1` | `\1`〜`\9`、`$1`〜`$99`、`$0`（`$&`）に対応 |
| マッチ箇所を大文字・小文字変換 | `([a-z]+)_([A-Z]+)` | `\U$1\E-\L$2\E` | `\U`（大文字化）・`\L`（小文字化）・`\E`（終了）に対応 |
| タブ・改行を含む置換 | `,` | `\t` / `\r\n` | `\r`, `\n`, `\t` などの制御文字を展開 |

### 対応しているパターン修飾子（フラグ）

| フラグ | 動作 |
| --- | --- |
| `i` | 大文字・小文字を区別しない（`PCRE2_CASELESS`） |
| `m` | 複数行モード（`PCRE2_MULTILINE`） |
| `s` | `.` を改行にもマッチさせる（`PCRE2_DOTALL`） |
| `x` | 拡張モード（`PCRE2_EXTENDED`） |
| `k` / `u` | Unicode 文字プロパティ有効（`PCRE2_UTF \| PCRE2_UCP`） |
| `g` | 行内のすべてを置換（`PCRE2_SUBSTITUTE_GLOBAL`） |

### 重い正規表現（ReDoS）を入力した場合の挙動

`(a+)+$` のようにバックトラックが爆発する正規表現を実行しても、サクラエディタがフリーズする前に安全制限（`MATCH_LIMIT = 200000` / `MATCH_LIMIT_DEPTH = 5000`）が働き、エラーメッセージを返して安全に中断します。

## PCRE2 を最新バージョンへアップデートする方法

- **動的リンク版（2 ファイル）の場合:** **`bregonig.dll` を差し替える必要はありません。** サクラエディタを終了し、同じアーキテクチャの新しい `pcre2-16.dll` を上書きコピーするだけでバージョン表示も含めて最新化されます。
- **単体版（1 ファイル・standalone）の場合:** 新しいバージョンの `bregonig-pcre2-*-standalone.zip` から `bregonig.dll` を上書きコピーしてください。

## よくある質問・注意点

- **Win32 (x86) と x64 のどちらを使えばよいですか？**
  サクラエディタ 2.4.3 の公式配布版は **Win32 (x86)** です。特別な 64bit 版ビルドを使っていない限り Win32 (x86) 版を使用してください。
- **動的リンク版と単体版（standalone）で速度差はありますか？**
  検索・置換の体感速度はほぼ同じです。将来の PCRE2 単体更新を重視するなら動的リンク版、1 ファイル配置の手軽さを重視するなら単体版を選んでください。
- **元の `bregonig.dll` に戻すには？**
  配置した `bregonig.dll`（動的リンク版の場合は `pcre2-16.dll` も）を削除し、バックアップしておいた元の `bregonig.dll` を戻すだけです。
- **標準版との互換性や違いは？**
  詳細は **[導入前後の機能比較表](docs/comparison.md)** を参照してください。

---

## 開発者向け情報（設計・ビルド・テスト）

### 設計方針・アーキテクチャ

- **動的リンク / 静的リンク両対応:** 既定（`BREGONIG_STATIC_PCRE2=OFF`）では同一フォルダの `pcre2-16.dll` へ動的リンクし、`-DBREGONIG_STATIC_PCRE2=ON` で `pcre2-16-static` を組み込んだ 1 ファイル版（standalone）をビルドします。
- **UTF-16 ゼロコピー直渡し:** `PCRE2_CODE_UNIT_WIDTH 16` を使用し、UTF-16 ⇔ UTF-8 変換なしで `wchar_t*` を直接 `libpcre2-16` へ渡します。
- **`BREGEXP_W` ABI 互換:** [`k-takata/bregonig`](https://github.com/k-takata/bregonig) の `bregexp.h` およびサクラエディタ `CBregexpDll2.h` と同一レイアウトの `BREGEXP_W` をラッパー構造体 `BregPcre2Handle` の先頭（`offsetof == 0`）に配置し、内部状態（`pcre2_code_16*`, `pcre2_match_data_16*`, `pcre2_match_context_16*`, 置換バッファ等）を末尾に隠蔽します。
- **コンパイルキャッシュ・JIT・CRT 安全性:** `*rxp != nullptr` かつ同一パターン（または `str == nullptr`）時は `pcre2_code_16*` を再利用します。`pcre2_jit_compile_16(..., PCRE2_JIT_COMPLETE)` は失敗時に通常マッチングへフォールバックし、PCRE2 が確保したリソースはすべて PCRE2 API で解放します。

### エクスポート関数（`__cdecl` / `.def` 名前装飾なし）

| 関数名 | 概要 |
| --- | --- |
| `BRegexpVersionW` | 実行時の PCRE2 バージョンから `"Bregonig-PCRE2 (PCRE2 10.xx)"` を動的生成 |
| `BMatchW` / `BMatchExW` | Perl 形式パターンによる検索（`BMatchExW` は `targetbegp` 基準の開始位置指定に対応） |
| `BSubstW` / `BSubstExW` | Perl 形式パターンによる単発・グローバル置換 |
| `BRegfreeW` | `BREGEXP_W*` および内部の PCRE2 リソースを安全に解放 |
| `BTransW` / `BSplitW` | サクラエディタ `CBregexpDll2::InitDllImp()` のロード要件を満たす互換スタブ |

### ディレクトリ構成

```text
bregonig-pcre2/
├── CMakeLists.txt              # Win32 (x86) / x64・動的/静的リンク両対応 CMake
├── CMakePresets.json           # Visual Studio Win32 / x64 × 動的/単体 ビルドプリセット
├── LICENSE                     # MIT ライセンス
├── README.md                   # 日本語ドキュメント（本ファイル）
├── README.en.md                # 英語ドキュメント
├── .github/workflows/ci.yml    # GitHub Actions CI & Releases 自動化ワークフロー
├── docs/
│   ├── comparison.md           # 導入前後の機能比較表（日本語）
│   ├── comparison.en.md        # 導入前後の機能比較表（英語）
│   └── ci-workflow.yml         # CI ワークフロー正本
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

### ソースからのビルド・単体テスト手順

#### Windows (MSVC / Visual Studio 2022) — Win32 (x86) 動的リンク版（2 ファイル）

デフォルトでは CMake の `FetchContent` により公式の [PCRE2](https://github.com/PCRE2Project/pcre2)（既定タグ: `pcre2-10.49`）を取得し、`pcre2-16.dll` と `bregonig.dll` を動的リンク構成でビルドします。

```powershell
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
```

#### Windows (MSVC / Visual Studio 2022) — Win32 (x86) 単体版（1 ファイル・standalone）

```powershell
cmake -S . -B build-win32-standalone -G "Visual Studio 17 2022" -A Win32 -DBREGONIG_STATIC_PCRE2=ON
cmake --build build-win32-standalone --config Release
ctest --test-dir build-win32-standalone -C Release --output-on-failure
```

※ x64 版をビルドする場合は `-A x64` に変更します。

#### vcpkg を使用する場合

```powershell
vcpkg install pcre2:x86-windows
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32 `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
```

ビルド成果物は `build-*/bin/Release/` に出力されます（動的版: `bregonig.dll` + `pcre2-16.dll`、単体版: `bregonig.dll` のみ）。

#### Linux での単体テストビルド（GCC / Ninja）

```bash
# 動的リンク版
cmake -S . -B build-linux -G Ninja -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure -V

# 単体（静的リンク）版
cmake -S . -B build-linux-standalone -G Ninja -DBREGONIG_STATIC_PCRE2=ON
cmake --build build-linux-standalone
ctest --test-dir build-linux-standalone --output-on-failure -V
```

### GitHub Actions CI & Releases 自動化

`.github/workflows/ci.yml`（正本: `docs/ci-workflow.yml`）により、`main` へのプッシュ・PR・`v*` タグプッシュ・手動実行（`workflow_dispatch`）で Windows MSVC（Win32 / x64 × 動的版 / 単体版）と Linux GCC のビルド・単体テストが自動実行され、リリース実行時は 4 種類の ZIP（`win32`, `win32-standalone`, `x64`, `x64-standalone`）が自動的に GitHub Releases へ添付されます。

## ライセンス

[MIT License](LICENSE)
