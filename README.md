# bregonig-pcre2

[日本語](README.md) | [English](README.en.md) | **[導入前後の機能比較表・ベンチマーク](docs/comparison.md)** | **[サクラエディタ PR 提案書](docs/sakura-pr-proposal.md)** | **[Releases（ダウンロード）](https://github.com/ShutenOishi/bregonig-pcre2/releases)**

サクラエディタ 2.4.3（Unicode 版）の `BREGEXP_W`（`bregonig.dll`）インターフェース互換の差し替え用 DLL です。本体側の変更なしで、正規表現エンジンを最新の **PCRE2** へ差し替えられます。

用途に合わせて **2 つの配布形式**（Win32 / x64 / ARM64 の 3 アーキテクチャ対応）から選べます：

- **単体版（`*-standalone.zip` — 1 ファイル構成）:** PCRE2 を内蔵した **`bregonig.dll` 1 ファイルのみ**。従来の `bregonig.dll` と同じ 1 ファイル差し替えだけで導入できます。
- **動的リンク版（`win32.zip` / `x64.zip` / `arm64.zip` — 2 ファイル構成）:** `bregonig.dll` と `pcre2-16.dll` を分離。将来の PCRE2 更新時は **`pcre2-16.dll` を上書きするだけ** で最新化できます。
- **高速・安全・追加ランタイム不要（両版共通）:** SLJIT による高速検索（標準 `bregonig.dll` 比 **約 3.6〜6.1 倍**）、ReDoS（破滅的バックトラック）遮断、不正 UTF-16 耐性（`PCRE2_MATCH_INVALID_UTF`）、静的 CRT（`/MT` — `VCRUNTIME140.dll` 不要）、LTCG 最適化を備えています。

> 標準の `bregonig.dll` との詳しい違い・Windows 同一環境での実測ベンチマークは **[導入前後の機能比較表](docs/comparison.md)** をご覧ください。

## 導入方法（サクラエディタ 2.4.3）

### 方法 A: PowerShell スクリプト（`install.ps1`）で自動導入・原状復帰（かんたん）

リポジトリのクローンは不要です。[Releases](https://github.com/ShutenOishi/bregonig-pcre2/releases) から **`install.ps1`** をダウンロードして実行すると、サクラエディタフォルダの自動検出・既存 `bregonig.dll` のバックアップ（`bregonig.dll.orig.bak`）・SHA-256 検証・配置まで 1 コマンドで完了します。

1. サクラエディタ 2.4.3 をすべて終了します。
2. [Releases](https://github.com/ShutenOishi/bregonig-pcre2/releases) から **`install.ps1`** をダウンロードします。
3. `install.ps1` を保存したフォルダで PowerShell を開き（`C:\Program Files (x86)\sakura` へ導入する場合は **管理者として実行**）、以下を実行します：

```powershell
# 最新版（Win32 単体版 / サクラエディタ 2.4.3 標準版向け）を自動導入
powershell -ExecutionPolicy Bypass -File .\install.ps1

# フォルダを明示指定して動的リンク版（2 ファイル）を導入する場合
powershell -ExecutionPolicy Bypass -File .\install.ps1 -SakuraDir "C:\Tools\sakura" -Flavor dynamic

# 元の bregonig.dll へ原状復帰する場合
powershell -ExecutionPolicy Bypass -File .\install.ps1 -Uninstall
```

### 方法 B: 手動でダウンロードして配置

1. サクラエディタ 2.4.3 が起動している場合は終了します。
2. サクラエディタのインストールフォルダ（`sakura.exe` があるフォルダ）にある既存の `bregonig.dll` を、念のため `bregonig.dll.bak` などにリネームしてバックアップします。
3. [Releases](https://github.com/ShutenOishi/bregonig-pcre2/releases) から **Win32 (x86) 版** の ZIP をダウンロードし、中身の DLL を `sakura.exe` と同じフォルダへ配置します（x64 版・ARM64 版サクラエディタをお使いの場合は対応アーキテクチャ版を使用してください）。

| 配布ファイル（Win32 / サクラエディタ 2.4.3 標準版） | 配置するファイル | おすすめの用途 |
| --- | --- | --- |
| `bregonig-pcre2-win32-standalone.zip`（単体版） | `bregonig.dll` のみ | 1 ファイル差し替えだけで手軽に導入したい方 |
| `bregonig-pcre2-win32.zip`（動的リンク版） | `bregonig.dll` + `pcre2-16.dll` | 将来 `pcre2-16.dll` だけ差し替えて最新化したい方 |

4. サクラエディタを起動し、**検索ダイアログ（`Ctrl+F`）** や **ヘルプ → バージョン情報** で正規表現ライブラリが以下のように表示されていれば導入成功です（エクスプローラーの「プロパティ → 詳細」からもバージョン情報を確認できます）。
   ```text
   Bregonig-PCRE2 (PCRE2 10.49)
   ```

### ダウンロードファイルの検証（SHA-256 / ビルド来歴証明）

Releases には `SHA256SUMS.txt` と GitHub Artifact Attestations（SLSA ビルド来歴証明）を付与しています。

```powershell
# GitHub CLI で公式 CI からのビルド来歴を検証する例
gh attestation verify bregonig-pcre2-win32-standalone.zip --repo ShutenOishi/bregonig-pcre2
```

## 基本的な使い方・検索/置換の例

導入後は、サクラエディタ標準の検索（`Ctrl+F`）・置換（`Ctrl+R`）・Grep（`Ctrl+G`）で「正規表現」にチェックを入れるだけでそのまま PCRE2 が使われます。

| やりたいこと | 検索パターン例 | 置換パターン例 | 説明 |
| --- | --- | --- | --- |
| 日本語（漢字・ひらがな）を検索 | `\p{Han}+` / `\p{Hiragana}+` | — | Unicode プロパティで文字種を指定 |
| 絵文字・サロゲートペアを含む検索 | `(😀\|🍣)+` | — | UTF-16 サロゲートペアを 1 文字として正確に処理 |
| キャプチャを使った並べ替え | `([a-z]+)=([0-9]+)` | `\2:\1` または `$2:$1` | `\1`〜`\9`、`$1`〜`$99`、`$0`（`$&`）に対応 |
| 名前付きキャプチャで置換 | `(?<k>[a-z]+)=(?<v>[0-9]+)` | `$+{v}:$+{k}` | Perl 形式 `$+{name}` / PCRE2 形式 `${name}` に対応 |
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

### 重い正規表現（ReDoS）を入力した場合の挙動と環境変数チューニング

`(a+)+$` のようにバックトラックが爆発する正規表現を実行しても、サクラエディタがフリーズする前に安全制限（`MATCH_LIMIT = 200000` / `MATCH_LIMIT_DEPTH = 5000`）が働き、1 ミリ秒未満でエラーメッセージを返して安全に中断します。

巨大な 1 行 JSON 等で上限を引き上げたい場合や、トラブルシュートで JIT を無効化したい場合は、起動前に以下の環境変数を設定できます（プロセス起動時に 1 回のみ読み込むため実行時の性能影響はありません）：

| 環境変数 | 既定値 | 説明 |
| --- | --- | --- |
| `BREGONIG_PCRE2_MATCH_LIMIT` | `200000` | バックトラック試行回数の上限（正の整数） |
| `BREGONIG_PCRE2_DEPTH_LIMIT` | `5000` | ネスト・再帰深度の上限（正の整数） |
| `BREGONIG_PCRE2_DISABLE_JIT` | `0`（無効） | `1` / `true` を指定すると JIT コンパイルを無効化し通常実行を使用 |

実機での動作確認には **[サクラエディタ 2.4.3 実機 E2E テストチェックリスト](docs/manual-test.md)** を参照してください。

## PCRE2 を最新バージョンへアップデートする方法

- **動的リンク版（2 ファイル）の場合:** **`bregonig.dll` を差し替える必要はありません。** サクラエディタを終了し、同じアーキテクチャの新しい `pcre2-16.dll` を上書きコピーするだけでバージョン表示も含めて最新化されます。
- **単体版（1 ファイル・standalone）の場合:** 新しいバージョンの `bregonig-pcre2-*-standalone.zip` から `bregonig.dll` を上書きコピーするか、`powershell -ExecutionPolicy Bypass -File .\install.ps1` を再実行してください。

## よくある質問（Q&A）

**Q. Win32 (x86) / x64 / ARM64 のどれを使えばよいですか？**
**A.** サクラエディタ 2.4.3 の公式配布版は **Win32 (x86)** なので、迷ったら **Win32 版** を選んでください。自分でビルドした x64 版や ARM64 版のサクラエディタを使っている場合のみ、対応するアーキテクチャ版を選びます。

**Q. 単体版（standalone）と動的リンク版（dynamic）はどちらがおすすめですか？**
**A.** ふだん使いには `bregonig.dll` 1 ファイルを差し替えるだけの **単体版（`win32-standalone.zip`）** が最も手軽でわずかに高速です。将来 PCRE2 の新しいリリースが出たときに `pcre2-16.dll` だけ差し替えて運用したい場合は **動的リンク版（`win32.zip`）** を選んでください。

**Q. Visual C++ 再頒布可能パッケージのインストールは必要ですか？**
**A.** 不要です。配布 DLL はすべて静的 CRT（`/MT`）でビルドしているため、`VCRUNTIME140.dll` 等が入っていないクリーンな Windows 環境でもそのまま動作します。

**Q. これまで使っていた正規表現はそのまま動きますか？注意点はありますか？**
**A.** 一般的な Perl 互換正規表現であればそのまま動作します。ただし、標準 `bregonig.dll`（Onigmo）固有の文字クラス交差（`[a-z&&[^c-f]]` 等）は PCRE2 とは構文が異なります。また、孤立サロゲートを含む不正 UTF-16 ファイルでもエラーにならず検索を継続できますが、`.` 自体は孤立サロゲートをまたいでマッチしません（PCRE2 仕様）。

**Q. ダウンロードした DLL が正規のビルドか確認できますか？**
**A.** はい。各リリースに同梱の `SHA256SUMS.txt` でハッシュを照合できるほか、GitHub CLI で `gh attestation verify <ZIPファイル> --repo ShutenOishi/bregonig-pcre2` を実行すると、GitHub Actions 上でビルドされた来歴証明（SLSA）を検証できます。

**Q. 元の `bregonig.dll` に戻したいときはどうすればよいですか？**
**A.** `powershell -ExecutionPolicy Bypass -File .\install.ps1 -Uninstall` を実行するか、サクラエディタを終了して配置した `bregonig.dll`（動的リンク版は `pcre2-16.dll` も）を削除し、バックアップしておいた元の `bregonig.dll` を戻すだけでいつでも原状復帰できます。

---

## 開発者向け情報（設計・ビルド・テスト）

### 設計方針・アーキテクチャ

- **動的リンク / 静的リンク両対応:** 既定（`BREGONIG_STATIC_PCRE2=OFF`）では同一フォルダの `pcre2-16.dll` へ動的リンクし、`-DBREGONIG_STATIC_PCRE2=ON` で `pcre2-16-static` を組み込んだ 1 ファイル版（standalone）をビルドします。
- **静的 CRT（`/MT`）・LTCG 最適化・バージョンリソース（`.rc`）:** FetchContent ビルドでは既定で `BREGONIG_STATIC_CRT=ON`（`/MT`）および `BREGONIG_ENABLE_LTCG=ON`（Release ビルドに `/GL /LTCG /OPT:REF /OPT:ICF`）を適用し、`src/bregonig.rc.in` からバージョン情報を埋め込みます。
- **UTF-16 ゼロコピー直渡し＆不正 UTF-16 耐性:** `PCRE2_CODE_UNIT_WIDTH 16` に加え `PCRE2_UTF | PCRE2_MATCH_INVALID_UTF` を有効化し、サロゲートペアと孤立サロゲート混在テキストの両方を安全に処理します。
- **`BREGEXP_W` ABI 互換:** [`k-takata/bregonig`](https://github.com/k-takata/bregonig) の `bregexp.h` およびサクラエディタ `CBregexpDll2.h` と同一レイアウトの `BREGEXP_W` をラッパー構造体 `BregPcre2Handle` の先頭（`offsetof == 0`）に配置し、内部状態を末尾に隠蔽します。
- **コンパイルキャッシュ・JIT・CRT 安全性:** `*rxp != nullptr` かつ同一パターン（または `str == nullptr`）時は `pcre2_code_16*` を再利用します。`pcre2_jit_compile_16(..., PCRE2_JIT_COMPLETE)` は失敗時に通常マッチングへフォールバックし、PCRE2 が確保したリソースはすべて PCRE2 API で解放します。

### エクスポート関数（`__cdecl` / `.def` 名前装飾なし・計 10 関数）

| 関数名 | 概要 |
| --- | --- |
| `BRegexpVersionW` | 実行時の PCRE2 バージョンから `"Bregonig-PCRE2 (PCRE2 10.xx)"` を動的生成 |
| `BMatchW` / `BMatchExW` | Perl 形式パターンによる検索（`BMatchExW` は `targetbegp` 基準の開始位置指定に対応） |
| `BSubstW` / `BSubstExW` | Perl 形式パターンによる単発・グローバル置換 |
| `BRegfreeW` | `BREGEXP_W*` および内部の PCRE2 リソースを安全に解放 |
| `BoMatchW` / `BoSubstW` | デリミタ不要のネイティブ検索・置換 API（`k-takata/bregonig` 互換） |
| `BTransW` / `BSplitW` | サクラエディタ `CBregexpDll2::InitDllImp()` のロード要件を満たす互換スタブ |

### ディレクトリ構成

```text
bregonig-pcre2/
├── CMakeLists.txt              # Win32 / x64 / ARM64・動的/静的リンク・/MT・LTCG・.rc 対応 CMake
├── CMakePresets.json           # Visual Studio Win32 / x64 / ARM64 × 動的/単体 ビルドプリセット
├── LICENSE                     # MIT ライセンス
├── README.md                   # 日本語ドキュメント（本ファイル）
├── README.en.md                # 英語ドキュメント
├── .github/workflows/ci.yml    # GitHub Actions CI & Releases（6 ビルド・SHA256SUMS.txt・Attestations）
├── scripts/
│   └── install.ps1             # PowerShell 自動導入・SHA-256 検証・原状復帰スクリプト
├── docs/
│   ├── comparison.md           # 導入前後の機能比較表・ベンチマーク（日本語）
│   ├── comparison.en.md        # 導入前後の機能比較表・ベンチマーク（英語）
│   ├── manual-test.md          # サクラエディタ 2.4.3 実機 E2E テストチェックリスト（日本語）
│   ├── manual-test.en.md       # サクラエディタ 2.4.3 実機 E2E テストチェックリスト（英語）
│   ├── sakura-pr-proposal.md   # サクラエディタ本体向け PR / Discussion 提案書ドラフト
│   └── ci-workflow.yml         # CI ワークフロー正本
├── include/
│   └── bregonig.h              # BREGEXP_W 構造体定義および公開 API ヘッダ
├── src/
│   ├── bregonig.def            # 名前装飾なし __cdecl エクスポート定義ファイル（10 関数）
│   ├── bregonig.rc.in          # Windows DLL バージョンリソーステンプレート
│   ├── bregonig_internal.hpp   # 内部ラッパー構造体（BregPcre2Handle）およびパーサー宣言
│   ├── pattern_parser.cpp      # Perl 形式デリミタパーサー＆置換文字列前処理
│   ├── pcre2_wrapper.cpp       # PCRE2-16 ラッパー実装（API 本体・キャッシュ・JIT・安全制限）
│   └── dllmain.cpp             # Windows DllMain
└── tests/
    ├── test_bregonig.cpp       # C++ 単体テストスイート（全 13 スイート：並列・イシュー回帰含む）
    └── bench_bregonig.cpp      # 任意 DLL 動的ロード対応のマイクロベンチマーク
```

### ソースからのビルド・単体テスト・ベンチマーク手順

#### Windows (MSVC / Visual Studio 2022) — Win32 (x86) 動的リンク版（2 ファイル）

```powershell
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
.\build-win32\bin\Release\bench_bregonig.exe .\build-win32\bin\Release\bregonig.dll
```

#### Windows (MSVC / Visual Studio 2022) — Win32 (x86) 単体版（1 ファイル・standalone）

```powershell
cmake -S . -B build-win32-standalone -G "Visual Studio 17 2022" -A Win32 -DBREGONIG_STATIC_PCRE2=ON
cmake --build build-win32-standalone --config Release
ctest --test-dir build-win32-standalone -C Release --output-on-failure
.\build-win32-standalone\bin\Release\bench_bregonig.exe .\build-win32-standalone\bin\Release\bregonig.dll
```

※ x64 版は `-A x64`、ARM64 版は `-A ARM64` に変更します（`scripts/install.ps1 -Arch arm64` にも対応）。

#### vcpkg を使用する場合

```powershell
vcpkg install pcre2:x86-windows
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32 `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-win32 --config Release
ctest --test-dir build-win32 -C Release --output-on-failure
```

#### Linux での単体テスト・ベンチマーク（GCC / Ninja）

```bash
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release -DBREGONIG_USE_SYSTEM_PCRE2=ON
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure -V
./build-linux/bin/bench_bregonig
```

## ライセンス

[MIT License](LICENSE)
