# サクラエディタ本体への PCRE2 互換エンジン提案ドラフト（Issue / Discussion / PR 向け）

[README へ戻る](../README.md)

サクラエディタ本体（[`sakura-editor/sakura`](https://github.com/sakura-editor/sakura)）へ Discussion / Issue で方針相談および PR を行う際の技術提案書ドラフトです（`sakura-editor/sakura` の開発議論に合わせて日本語版のみ管理しています）。

## 1. 提案の概要

サクラエディタ 2.4.3（Unicode / UTF-16LE 版）の `bregonig.dll` と ABI 完全互換の PCRE2 ラッパー **`bregonig-pcre2`**（最新リリース: [`v1.4.0`](https://github.com/ShutenOishi/bregonig-pcre2/releases/tag/v1.4.0)）を、**既存 `bregonig.dll`（Onigmo）の代替選択肢** として導入・案内することを提案します。

既存ユーザーの Onigmo 固有正規表現との後方互換性を損なわないよう、いきなり完全置き換えするのではなく **段階的・選択式（オプトイン）** での採用を想定しています。

## 2. サクラエディタ本体の課題・イシューとの対応

| サクラエディタ側の課題・イシュー | `bregonig-pcre2` による解決・メリット |
| --- | --- |
| [#2042 Arm版への対応](https://github.com/sakura-editor/sakura/issues/2042) | PCRE2（SLJIT 含む）と CMake により **Win32 / x64 / ARM64** の 3 アーキテクチャ（動的・単体の計 6 構成）を同一コードベースでビルド・配布済み（PE マシンヘッダ検証済み） |
| [#2828 Grep並列ファイル検索](https://github.com/sakura-editor/sakura/pull/2828) / [#2819](https://github.com/sakura-editor/sakura/pull/2819) | ハンドル独立の拡張可能 JIT スタック（32 KB〜512 KB）と `std::call_once` 初期化によりスレッドセーフ。16 スレッド並列負荷テスト＋ASan/UBSan で競合・リークゼロを検証済み |
| [#1943 `\xHH` が検索文字に使えない](https://github.com/sakura-editor/sakura/issues/1943) | PCRE2-16 ネイティブで `\xHH` / `\x{HHHH}` をサポートし、単体テストで回帰検証済み |
| [#2851 ゼロ長一致の置換不具合](https://github.com/sakura-editor/sakura/issues/2851) / [#2280](https://github.com/sakura-editor/sakura/pull/2280) | ゼロ長マッチ置換・`CBregexp::Compile()` ダミー空文字コンパイル・`MakePatternAlternate` 相当パターンの回帰テストを整備済み |
| [#2503 外部ライブラリビルド時間](https://github.com/sakura-editor/sakura/issues/2503) / [#81](https://github.com/sakura-editor/sakura/issues/81) | 標準 CMake + `/MT` 静的 CRT（`VCRUNTIME140.dll` 非依存）+ 動的リンク版（`pcre2-16.dll` 差し替え更新可）と単体版（1 ファイル）の 2 形態に対応 |
| **セキュリティ・ReDoS 耐性** | `MATCH_LIMIT`（200,000）および `MATCH_LIMIT_DEPTH`（5,000）により、`(a+)+$` 等の破滅的バックトラックでも 1 ms 未満で安全にエラー返却しエディタがフリーズしない |

## 3. 同一環境ベンチマーク（サクラエディタ 2.4.3 同梱 `bregonig.dll` 比）

GitHub Actions `windows-2022`（`v1.4.0` CI 実行 [`#46106407616`](https://github.com/ShutenOishi/bregonig-pcre2/actions/runs/46106407616)、Win32 Release、500,000 行 / 250,000 行、ウォームアップ 1 回＋5 トライアル中央値、[比較詳細](comparison.md)）：

| シナリオ | 元の `bregonig.dll`（Onigmo 6.2.0） | `bregonig-pcre2`（単体版 / PCRE2 10.49） | 倍率 |
| --- | ---: | ---: | ---: |
| Grep 行検索（500,000 行、50,000 件一致） | 82.71 ms | **16.69 ms** | **4.96 倍** |
| Unicode `\p{Han}`＋絵文字（500,000 行、50,000 件一致） | 133.11 ms | **21.82 ms** | **6.10 倍** |
| グローバル置換＋`\U`（250,000 行、500,000 箇所置換） | 268.02 ms | **65.66 ms** | **4.08 倍** |
| ReDoS `/(a+)+$/` | > 3,000 ms（タイムアウト） | **0.34 ms**（安全エラー返却） | **8,823 倍以上** |

## 4. 検証済みリリース実績（`v1.4.0`）

最新リリース [`v1.4.0`](https://github.com/ShutenOishi/bregonig-pcre2/releases/tag/v1.4.0)（CI 実行 [`#46106407616`](https://github.com/ShutenOishi/bregonig-pcre2/actions/runs/46106407616)）にて、以下すべてを自動 CI および実物バイナリで検証済みです。

- **全 9 CI ジョブ通過:** Win32 / x64 / ARM64（動的・単体の計 6 ビルド）、同一ジョブ 3 者ベンチマーク、Linux（Release 動的・単体＋ASan/UBSan）、Release 公開のすべてが成功。
- **ABI・バイナリ品質:** 全 6 ビルドで名前装飾なし **10 関数**（従来 8 関数＋`BoMatchW`/`BoSubstW`）エクスポート、PE マシンヘッダ一致（`x86` / `x64` / `ARM64`）、`/MT` 静的 CRT（`VCRUNTIME140` / `MSVCP140` 依存なし）、`FileVersion=1.4.0.0` を確認済み。
- **回帰・並列負荷テスト:** 全 13 テストスイート（`test_sakura_issue_regressions`、`test_native_bo_apis`、`test_parallel_grep_stress` 含む）が Windows 4 構成＋Linux 3 系統で 100% 通過。
- **サプライチェーン検証:** 配布 6 ZIP＋`SHA256SUMS.txt` の全 7 ファイルで `sha256sum -c` および GitHub Artifact Attestations（`gh attestation verify`）の検証に成功。

## 5. ライセンス親和性

| コンポーネント | ライセンス |
| --- | --- |
| サクラエディタ本体 | Zlib |
| 現行 `bregonig.dll` | GPL / Artistic デュアルライセンス（Onigmo は BSD） |
| **`bregonig-pcre2`** | **MIT**（ラッパー）+ **BSD 3-clause with PCRE2 Exception**（PCRE2） |

MIT / BSD 系のため、Zlib ライセンスのサクラエディタ本体との再配布・将来的な統合においてライセンス上の摩擦が少ない構成です。

## 6. 既知の Onigmo との差異（透明性の確保）

- **文字クラス交差:** Onigmo 固有の `[a-z&&[^c-f]]` 等は PCRE2 構文と異なります（一般的な Perl 互換正規表現はそのまま動作）。
- **`BTransW` / `BSplitW`:** サクラエディタ本体では起動時の `GetProcAddress` のみで実際には未使用のため、互換スタブとしてエクスポートしています。
- **不正 UTF-16:** `PCRE2_MATCH_INVALID_UTF` により孤立サロゲート混在ファイルでも検索継続できますが、`.` は孤立サロゲート自体をまたいでマッチしません（PCRE2 仕様）。

## 7. 段階的導入ロードマップ案

1. **Phase 1（影響ゼロ・即時可能）:** サクラエディタ公式ドキュメント／Wiki にて、PCRE2 互換差し替え DLL としての選択肢・制限事項を案内。
2. **Phase 2（ビルド選択肢の追加）:** サクラエディタ側の CMake / CI にて、任意で `bregonig-pcre2` を選択できるビルドオプションおよび既存 `CBregexp` / `CRegexKeyword` / Grep 特性テストでの自動検証を追加。
3. **Phase 3（API 最適化・将来構想）:** `bregonig-pcre2` がエクスポート済みのデリミタ不要 API（`BoMatchW` / `BoSubstW`）を活用し、`MakePatternSub` のデリミタ囲みコストを削減するオプションパスを検討。
