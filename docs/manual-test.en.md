# Sakura Editor 2.4.3 Manual E2E Verification Checklist

[Back to README](../README.en.md) | [日本語](manual-test.md)

Use this checklist to verify Sakura Editor 2.4.3 UI paths (highlighting, Grep replace, encodings, large files) that cannot be covered by standalone unit tests alone.

## 1. Installation & Metadata

- [ ] Deploy via `.\scripts\install.ps1` (or manually) and confirm Sakura Editor launches without errors
- [ ] Inspect `bregonig.dll` → **Properties → Details** in Windows Explorer and confirm Product Name `bregonig-pcre2` and File Version `1.3.0.0`
- [ ] Open Search (`Ctrl+F`) or **Help → About** and confirm `Bregonig-PCRE2 (PCRE2 10.49)` is reported
- [ ] (Optional) Verify downloaded ZIPs against `SHA256SUMS.txt` and `gh attestation verify`

## 2. Search & Replace (Unicode, Surrogate Pairs & Syntax)

- [ ] Search Japanese text and Unicode properties (`\p{Han}+`, `\p{Hiragana}+`)
- [ ] Search and capture emoji (`😀`, `🍣`) and CJK Extension B surrogate pairs (`𠮷`)
- [ ] Verify Case-Sensitive toggle ON/OFF works accurately
- [ ] Verify replacements (`Ctrl+R`): `\1`–`\9`, `$1`, `$0`/`$&`, `$+{name}` (named captures), `\U...\E`, `\L...\E`, `\r\n`, `\t`
- [ ] Verify Replace All and selection / box-selection replacements complete without corruption
- [ ] Verify zero-length matches (`^`, `$`, `(?=...)`) complete without infinite loops

## 3. Grep, Regex Keywords & Mixed Encodings

- [ ] Run multi-file Grep (`Ctrl+G`) and Grep Replace
- [ ] Verify Regex Keywords syntax highlighting in **Type-specific Settings → Regex Keywords**
- [ ] Test CRLF / LF / CR mixed files and Shift_JIS / UTF-8 / UTF-16LE files
- [ ] Confirm searching files containing lone UTF-16 surrogates or binary bytes does not crash or error out

## 4. Safety, Large Files & Environment Overrides

- [ ] Search `/(a+)+$/` against `aaaaaaaaaaaaaaaaaaaaaaaaaaaaaab` and confirm Sakura Editor stays responsive (aborts cleanly instead of hanging)
- [ ] Search a large (~100 MB+) log file and verify responsiveness
- [ ] Launch with `BREGONIG_PCRE2_DISABLE_JIT=1` and confirm fallback interpreter works cleanly
- [ ] Launch with `BREGONIG_PCRE2_MATCH_LIMIT=1000000` and confirm normal operation

## 5. Rollback (Uninstall)

- [ ] Run `.\scripts\install.ps1 -Uninstall` (or restore manually) and confirm Sakura Editor reverts to `bregonig.dll Ver.4.20 with Onigmo 6.2.0`
