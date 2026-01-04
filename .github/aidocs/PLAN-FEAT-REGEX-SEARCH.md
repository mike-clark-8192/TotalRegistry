# Plan: Regex Search Checkbox (PCRE2)

## Status (2026-01-03)
**Done**
- Added `Regex` checkbox to both `Find` and `Find All` dialogs.
- Added `FindOptions::Regex` flag and wired it into option plumbing.
- Added a small PCRE2-16 wrapper (`Pcre2Regex16`) with structured compile errors.
- Integrated regex matching into `RegistrySearcher` (compile once per run; match keys/values/string data).
- Added PCRE2 as a git submodule and a `PCRE2Lib` helper project for stable includes.
- Added repo build glue for native deps restore (WTL/WIL/Detours) so fresh clones build.

**TODO**
- Pin PCRE2 submodule exactly to `10.47` tag (currently ahead of tag).
- Decide whether to unify toolsets (v143 vs v145) or keep current workaround (WTLHelper WPO disabled).
- Add tests (option toggling + matching semantics + bad-UTF behaviors).

## Goal
Add a `Regex` checkbox to the search UI (both `Find` and `Find All`) so the search text can be interpreted as a regular expression using **PCRE2-16**, across all 3 search targets (**Keys**, **Values**, **Data**), while honoring the existing **Case Sensitive** checkbox behavior.

## Phase 1 Scope (locked in)
- Regex engine: **PCRE2-16**, statically linked.
- Pin PCRE2 version: **10.47**.
- `Data` searching remains **string-only** (consistent with current behavior):
  - `REG_SZ`, `REG_EXPAND_SZ`, `REG_MULTI_SZ`
  - Skip `REG_BINARY`, `REG_DWORD`, `REG_QWORD`, etc. for now.

## UX / Behavior (locked in)
- Add a `Regex` checkbox near existing options.
- When `Regex` is checked:
  - Disable and force-uncheck `Match Whole Strings Only`.
  - Remember the previous `Match Whole Strings Only` state and restore it when `Regex` is unchecked.
  - Keep `Case Sensitive` enabled.
- Invalid regex pattern:
  - Show an inline error (or status text) and disable the action button (`Find Next` / `Find All`) until fixed.

## Matching Semantics (locked in)
- Compile options:
  - Always: `PCRE2_UTF | PCRE2_UCP`
  - If `Case Sensitive` is unchecked: add `PCRE2_CASELESS`
- Hit semantics:
  - Match succeeds if the pattern matches **anywhere** in the string (no implicit anchoring).
  - Empty-string matches are allowed.
- Targets:
  - **Keys**: match against the key name string.
  - **Values**: match against the value name string.
  - **Data**:
    - `REG_SZ` / `REG_EXPAND_SZ`: match against the full UTF-16 string.
    - `REG_MULTI_SZ`: match each element string; any matching element is a hit.
- Invalid UTF subject data:
  - If PCRE2 reports a UTF error for a specific string, show a **simple modal warning**; the next click of `Find Next` advances past that problematic value/string.
- `Find All` bad-UTF handling:
  - Do not show a modal warning per occurrence.
  - Track a count of bad-UTF errors during the run and show a summary (count) when the search finishes or is cancelled.
- Match limit / depth limit:
  - Do not override PCRE2 defaults; if a match fails with a match-limit/depth-limit error, treat it as **fatal** (stop search and show an error).

## Implementation Steps
1. **Add option plumbing**
   - Add a new `FindOptions` flag (e.g., `FindOptions::Regex`) and persist it alongside the other Find settings.
2. **Update dialogs**
   - Add a new checkbox control + `IDC_...` for `Regex` in both `IDD_FIND` and `IDD_FINDALL`.
   - On toggle: disable/force-uncheck/restore `IDC_SEARCH_MATCHWHOLE`.
   - Add pattern validation feedback (inline error/status) when regex is enabled.
3. **PCRE2 integration**
   - Add PCRE2-16 source/binary to the build and static link.
   - Add a small wrapper (compile + match) that returns structured errors (message + offset).
4. **RegistrySearcher changes**
   - If regex is enabled:
     - Compile once per search start.
     - Replace the existing `CString::MakeUpper` + `Find()` predicate with a PCRE2 match against the appropriate subject text.
   - Keep existing behavior unchanged when regex is disabled.
   - On PCRE2 UTF error for a subject string: trigger the modal warning and continue past the item.
   - On PCRE2 match-limit/depth-limit error: stop and surface error.
5. **Tests**
   - Option interaction tests (regex disables whole-string-only and restores state).
   - Case-sensitive vs caseless tests for regex.
   - Data tests for `REG_SZ` and `REG_MULTI_SZ` element matching.
   - Invalid-pattern test (compile error blocks action).

## Remaining Decisions
- Confirm how PCRE2 10.47 is vendored for static linking (submodule vs checked-in source vs build artifact).
