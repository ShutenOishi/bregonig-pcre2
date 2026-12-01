# サクラエディタ本体への PCRE2 互換エンジン提案書（Discussion #2930）

[README へ戻る](../README.md)

サクラエディタ本体（[`sakura-editor/sakura`](https://github.com/sakura-editor/sakura)）の GitHub Discussions（**`Ideas`** カテゴリ）へ方針相談として投稿した提案書です。

- **投稿済み Discussion:** [`sakura-editor/sakura#2930`](https://github.com/sakura-editor/sakura/discussions/2930)（2026-11-28 投稿 / カテゴリ: `Ideas`、2026-12-01 [`@berryzplus` さんへ補足返信済み](https://github.com/sakura-editor/sakura/discussions/2930#discussioncomment-20041071)）
- **投稿先を PR ではなく Discussion（`Ideas`）にした理由:**
  1. いきなり外部ライブラリ変更の PR を出すと、Onigmo 後方互換（[#322](https://github.com/sakura-editor/sakura/issues/322)）・ビルド時間（[#2503](https://github.com/sakura-editor/sakura/issues/2503)）・ライセンス（[`CONTRIBUTING.md`](https://github.com/sakura-editor/sakura/blob/master/CONTRIBUTING.md) の「Zlib 以外のライセンスは事前に相談」規定）の判断が先決になりやすいため。
  2. すでに動作するリリース（[`v1.4.0`](https://github.com/ShutenOishi/bregonig-pcre2/releases/tag/v1.4.0)）を示したうえで「どの段階での連携が歓迎されるか」をメンテナーへ相談する形が最も合意形成しやすいため。

---

## 投稿タイトル

```text
bregonig.dll 互換の PCRE2 ラッパー（Win32/x64/ARM64 対応）の選択肢追加・連携についてのご相談
```

## 投稿本文

はじめまして。サクラエディタ 2.4.3（Unicode 版）の `BREGEXP_W`（`bregonig.dll`）インターフェース互換で、本体変更なしに PCRE2 を利用できる差し替え用 DLL **[`bregonig-pcre2`](https://github.com/ShutenOishi/bregonig-pcre2)** を作成しました。

いきなり PR を出す前に、**既存 `bregonig.dll`（Onigmo）の代替選択肢としての案内・オプトイン導入・今後の連携** について、プロジェクトの方針としてどの段階が望ましいかご相談させていただきたく投稿します。

### 1. 背景と提案の概要

既存ユーザーの Onigmo 固有正規表現との後方互換性を損なわないよう、**既存 `bregonig.dll` の即時置き換えではなく、段階的・選択式（オプトイン）** での活用を想定しています。

サクラエディタ本体の課題・イシューとも以下のように関連しています：

| サクラエディタ側の課題・イシュー | `bregonig-pcre2` による解決・メリット |
| --- | --- |
| [#2042 Arm版への対応](https://github.com/sakura-editor/sakura/issues/2042) | PCRE2（SLJIT 含む）＋CMake により **Win32 / x64 / ARM64** の 3 アーキテクチャ（動的・単体の計 6 構成）を同一コードベースでビルド・配布済み |
| [#2828 Grep並列ファイル検索](https://github.com/sakura-editor/sakura/pull/2828) / [#2819](https://github.com/sakura-editor/sakura/pull/2819) | ハンドル独立の拡張可能 JIT スタック（32 KB〜512 KB）と `std::call_once` 初期化によりスレッドセーフ。16 スレッド並列負荷テスト＋ASan/UBSan で競合・リークゼロを検証済み |
| [#1943 `\xHH` が検索文字に使えない](https://github.com/sakura-editor/sakura/issues/1943) | PCRE2-16 ネイティブで `\xHH` / `\x{HHHH}` に対応（単体テストで回帰検証済み） |
| [#2851 ゼロ長一致置換](https://github.com/sakura-editor/sakura/issues/2851) / [#2280](https://github.com/sakura-editor/sakura/pull/2280) | ゼロ長一致のグローバル置換、`CBregexp::Compile()` のダミー空文字コンパイル、`MakePatternAlternate` 相当パターンの回帰テストを整備済み |
| [#2503 外部ライブラリビルド時間](https://github.com/sakura-editor/sakura/issues/2503) / [#81](https://github.com/sakura-editor/sakura/issues/81) | 標準 CMake＋`/MT` 静的 CRT（`VCRUNTIME140.dll` 非依存）＋動的版（`pcre2-16.dll` 単体更新可）と単体版（1 ファイル）の 2 形態に対応 |
| **ReDoS（フリーズ）耐性** | `MATCH_LIMIT`（200,000）および `MATCH_LIMIT_DEPTH`（5,000）により、`(a+)+$` 等の破滅的バックトラックでも 1 ms 未満で安全にエラー返却 |

### 2. 同一環境ベンチマーク（サクラエディタ 2.4.3 同梱 `bregonig.dll` 比）

GitHub Actions `windows-2022`（`v1.4.0` CI 実行 [`#46106407616`](https://github.com/ShutenOishi/bregonig-pcre2/actions/runs/46106407616)、Win32 Release、500,000 行 / 250,000 行、ウォームアップ 1 回＋5 トライアル中央値、[比較詳細](https://github.com/ShutenOishi/bregonig-pcre2/blob/main/docs/comparison.md)）：

| シナリオ | 元の `bregonig.dll`（Onigmo 6.2.0） | `bregonig-pcre2`（単体版 / PCRE2 10.49） | 倍率 |
| --- | ---: | ---: | ---: |
| Grep 行検索（500,000 行、50,000 件一致） | 82.71 ms | **16.69 ms** | **4.96 倍** |
| Unicode `\p{Han}`＋絵文字（500,000 行、50,000 件一致） | 133.11 ms | **21.82 ms** | **6.10 倍** |
| グローバル置換＋`\U`（250,000 行、500,000 箇所置換） | 268.02 ms | **65.66 ms** | **4.08 倍** |
| ReDoS `/(a+)+$/` | > 3,000 ms（タイムアウト） | **0.34 ms**（安全エラー返却） | **8,823 倍以上** |

### 3. 検証済みリリース実績（[`v1.4.0`](https://github.com/ShutenOishi/bregonig-pcre2/releases/tag/v1.4.0)）

- **全 9 CI ジョブ通過（[`#46106407616`](https://github.com/ShutenOishi/bregonig-pcre2/actions/runs/46106407616)）:** Win32 / x64 / ARM64（動的・単体の計 6 ビルド）、同一ジョブ 3 者ベンチマーク、Linux（Release＋ASan/UBSan）、Release 公開。
- **ABI・バイナリ検証:** 全 6 ビルドで名前装飾なし **10 関数**（従来 8 関数＋`BoMatchW`/`BoSubstW`）エクスポート、PE マシンヘッダ一致（`x86` / `x64` / `ARM64`）、`/MT` 静的 CRT、`FileVersion=1.4.0.0`。
- **回帰・並列テスト:** 全 13 スイートが Windows 4 構成＋Linux 3 系統で 100% 通過。
- **サプライチェーン検証:** 6 ZIP＋`SHA256SUMS.txt` の全 7 ファイルで `sha256sum -c` および GitHub Artifact Attestations（`gh attestation verify`）検証済み。

### 4. ライセンスと既知の Onigmo との差異（[#322](https://github.com/sakura-editor/sakura/issues/322) 関連）

[`CONTRIBUTING.md`](https://github.com/sakura-editor/sakura/blob/master/CONTRIBUTING.md) の記載に従い、ライセンス構成も事前に共有します：

- **ライセンス:** ラッパー本体は **MIT**、PCRE2 は **BSD 3-clause with PCRE2 Exception** です（現行 `bregonig.dll` の GPL / Artistic デュアルライセンスに比べ、Zlib ライセンスの本体との親和性が高い構成です）。
- **Onigmo 固有構文との差異:** 文字クラス交差（`[a-z&&[^c-f]]` 等）は PCRE2 構文と異なります（一般的な Perl 互換正規表現はそのまま動作）。
- **`BTransW` / `BSplitW`:** サクラエディタ本体では起動時の `GetProcAddress` のみで未使用のため、互換スタブとしてエクスポートしています。
- **不正 UTF-16:** `PCRE2_MATCH_INVALID_UTF` により孤立サロゲート混在ファイルでも検索継続できますが、`.` は孤立サロゲート自体をまたいでマッチしません（PCRE2 仕様）。

### 5. ご相談したいこと（段階的導入のイメージ）

以下のどの段階であればサクラエディタ本体側として受け入れやすいか、ご意見を伺えると幸いです：

1. **Phase 1（本体変更なし）:** Wiki やドキュメント上で、代替 DLL の選択肢・Onigmo との差異を案内する。
2. **Phase 2（オプトインの検証・ビルド選択肢）:** サクラエディタ側の既存特性テスト（`CBregexp` / `CRegexKeyword` / Grep）で `bregonig-pcre2` を任意選択して検証できる CI / ビルドオプションを PR として検討する。
3. **Phase 3（将来構想）:** `bregonig-pcre2` がエクスポート済みのデリミタ不要 API（`BoMatchW` / `BoSubstW`）を活用するオプションパスを検討する。

まずは方向性についてメンテナーの皆様のご意見・懸念点（後方互換、配布形態、ライセンス表記など）を教えていただけますでしょうか。よろしくお願いいたします。
