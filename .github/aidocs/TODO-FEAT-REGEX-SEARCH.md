# TODO: Regex Search Checkbox (PCRE2-16)

Implementation checklist for adding a `Regex` option to both `Find` and `Find All`.

## Options / Settings
- [x] Add `FindOptions::Regex` flag in `RegExp/FindOptions.h`.
- [ ] Persist `FindOptions::Regex` via `AppSettings::Find` (same mechanism as other Find flags).
- [ ] Ensure default remains regex **off**.

## Resources / UI
- [x] Add a new checkbox control to `IDD_FIND` in `RegExp/RegExp.rc` (label: `Regex`).
- [x] Add a new checkbox control to `IDD_FINDALL` in `RegExp/RegExp.rc` (label: `Regex`).
- [x] Add a new control ID (e.g., `IDC_SEARCH_REGEX`) in `RegExp/resource.h`.
- [ ] Wire `IDC_SEARCH_REGEX` in `RegExp/FindDlg.cpp`:
  - [x] Load/save it via `UpdateUI()` and `UpdateOptions()`.
  - [x] On toggle: disable + force-uncheck `IDC_SEARCH_MATCHWHOLE`, remember previous state, restore when regex turns off.
  - [x] Add inline pattern validation when regex is enabled (disable `IDC_FIND` on invalid pattern).
- [ ] Wire `IDC_SEARCH_REGEX` in `RegExp/FindAllDlg.cpp`:
  - [x] Load/save it via `UpdateUI()` and `UpdateOptions()`.
  - [x] On toggle: same disable/force-uncheck/restore behavior for `IDC_SEARCH_MATCHWHOLE`.
  - [x] Add inline pattern validation when regex is enabled (disable `IDC_FIND` on invalid pattern).
- [ ] Add tooltip/help text for `Regex` noting PCRE2 syntax and a minimal example.

## PCRE2 10.47 (static link)
- [x] Vendor PCRE2 into the repo (git submodule).
- [x] Add a small helper project (`PCRE2Lib`) and hook it into the solution for stable includes.
- [x] Update project build files (e.g., `RegExp/RegExp.vcxproj`) to include/link PCRE2-16.
- [ ] Ensure required PCRE2 compile defines/options are set for the chosen build (and that `pcre2-16` is used).
- [ ] Add/verify license attribution requirements for PCRE2 distribution.

## Regex wrapper (recommended)
- [ ] Add a small wrapper API for:
  - [x] Compile: returns compiled pattern or `{errorMessage, errorOffset}`.
  - [x] Match: returns `{isMatch}` or an error code/category (bad UTF, match/depth limit, other).
- [ ] Ensure compile options are exactly:
  - [x] Always: `PCRE2_UTF | PCRE2_UCP`
  - [x] If `Case Sensitive` is unchecked: add `PCRE2_CASELESS`
- [ ] Ensure match semantics are "match anywhere" (no implicit `^...$` anchoring).
- [ ] Allow patterns that match empty string.

## RegistrySearcher integration
- [ ] Add logic in `RegExp/RegistrySearcher.cpp` to switch predicates:
  - [ ] If regex disabled: keep current behavior (including whole-string-only option).
  - [ ] If regex enabled:
    - [x] Compile once per search start (not per item).
    - [x] Keys: match against subkey name.
    - [x] Values: match against value name.
    - [x] Data (phase 1): only `REG_SZ`, `REG_EXPAND_SZ`, `REG_MULTI_SZ` (match per element for multi-sz).
- [ ] Remove/avoid mutating `_searchText` for regex mode (do not uppercase the pattern).

## Error handling (locked-in behaviors)
- [ ] Invalid pattern (compile error):
  - [x] Block starting search and show message (+ offset when available).
- [ ] Bad UTF in subject text during matching:
  - [ ] `Find Next`: show a simple modal warning; next click advances past the problematic value/string.
  - [ ] `Find All`: count occurrences and show a summary (count) when the search finishes or is cancelled.
- [ ] PCRE2 match-limit / depth-limit errors:
  - [ ] Treat as fatal: stop search and show an error.

## Completion / Reporting
- [ ] Ensure `Find All` completion path can show the “bad UTF count” summary (may require passing counts via completion message or exposing counters from `RegistrySearcher`).
- [ ] Ensure cancellation still works and counters reflect partial runs.

## Tests
- [ ] Option interaction:
  - [ ] Regex disables + force-unchecks `Match Whole Strings Only`.
  - [ ] Regex toggle restores prior `Match Whole Strings Only` state.
- [ ] Case behavior:
  - [ ] `Case Sensitive` checked vs unchecked affects regex match as expected.
- [ ] Data types:
  - [ ] `REG_SZ` and `REG_MULTI_SZ` element matching.
- [ ] Invalid regex blocks search and shows error.
- [ ] `Find All` bad-UTF summary count increments and displays on completion/cancel.

## Manual QA
- [ ] Verify regex matches keys/values/data strings in both dialogs.
- [ ] Verify whole-string-only stays disabled while regex is on, and is restored when regex is off.
- [ ] Verify Unicode behavior on non-ASCII text with case-insensitive matching.
- [ ] Verify behavior on a known-malformed string (triggers bad-UTF handling).
