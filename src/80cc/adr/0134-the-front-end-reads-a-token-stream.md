# ADR 0134 — The front end reads a token stream, bridged to the old line buffer

Status: **Accepted**, migration **in progress**. The plan is
`src/80cc/TOKENISER_MIGRATION_PLAN.md`. Not gated.

## Context

The front end inherited sccz80's character-level lexing: `preproc.c` fills a
global `line[]`, and the parser walks it with a global `lptr` through `ch()`,
`nch()`, `gch()`, `cmatch()`, `match()` and `amatch()`. That model cannot
tell `<` from `<=` without peeking by hand, cannot see a keyword as anything but
a string, and needs a hand-written save/restore of `lptr` for every lookahead.
C23 adds more of exactly what it is bad at: `[[ ... ]]` attribute lists,
`u8"..."` prefixes, digit separators, `0b` literals, `#embed`.

## Decision

1. **A tokeniser (`tokeniser.c`, `tokeniser.h`) is the front end's lexer.** It
   produces `Token`s with a `TokenKind` (a distinct kind per punctuator, so
   `<` `<=` `<<` `<<=` are never confused), a keyword id for keywords, and the
   source span. It supports lookahead and checkpoints (`tk_peek`, `tk_save`,
   `tk_restore`).
2. **It is fed from the existing input, one line at a time.** `vinline()` still
   fills `line[]`; the line is handed over with `tk_feed_line`. This keeps the
   preprocessor interface (ucpp output and the `-cc` source lines) untouched.
3. **A bridge keeps the two cursors in step.** The parser still holds `lptr`.
   Every bridge call first aligns the tokeniser to it with
   `tk_align_to_buf_pos`, then peeks or consumes a token and advances `lptr` by
   the token's source span:
   - `cmatch` / `rcmatch` map a punctuator character to a `TokenKind`
     (`punct_kind_for_char`) and match the token;
   - `amatch` and `swallow(KW_*)` match an identifier or keyword token;
   - the "L3" shims `tk_peek_kind_at_lptr`, `tk_match_kind_at_lptr` and
     `tk_peek_kw_at_lptr` serve multi-character punctuators and keyword
     dispatch.
4. **Characters that are not punctuators still read `line[lptr]` directly**
   (quotes, backslash, `_`, digits). A string or character is lexed as one
   token, so the parser has no token-level way to ask "does a quote start
   here?".
5. **New front-end code is written against tokens where it can be.** The C23
   work used `swallow`, `tk_peek_kind_at_lptr` and `amatch`, and kept
   `lptr` save/restore only where a lookahead was already written that way
   (for example the `(T){` test in `initials()`).

## Direction

The plan removes the bridge in eight phases, each tested with `long_ir` in
both frame modes and with token-stream dumps that must stay byte-identical:

0. count script and golden `--lex-only` dumps;
1. `lptr` save/restore becomes `tk_save` / `tk_restore`;
2. `cmatch` / `rcmatch` become `tk_match_kind` / `tk_peek`;
3. `amatch` becomes a token text match;
4. `match("...")` becomes a kind or text match, with `#asm` / `#endasm` to be
   routed through the pragma token or dropped;
5. `ch()` / `nch()` / `inbyte()` go, which includes the non-punctuator
   fallback in decision 4;
6. `line[]` and `lptr` go, and the tokeniser's refill callback reads the input;
7. the shims go;
8. `lex.c`'s legacy helpers go.

The plan puts phases 5 and 6 at high risk, because `preproc.c` is the input
pipeline. Its estimate is 12 to 15 days.

## Consequences

Measured on this branch on 2026-12-04: 169 call sites of
`cmatch` / `rcmatch` / `match` / `amatch` / `rmatch2` outside `lex.c`, and 62
uses of `lptr` outside `lex.c` and `preproc.c`. (The plan counted 232 across all
files when it was written.)

Two cursors have to agree. Each bridge call pays an alignment, and a path that
moves `lptr` without telling the tokeniser, or the reverse, desynchronises
them. End of input is the usual place: `cmatch` reports "Unexpected end of
file", so a caller that can legitimately be at the end (an empty translation
unit, an attribute check) has to test `c_eof` first.

A backtracking parse that saves `lptr` and restores it relies on the alignment
to re-sync the tokeniser. That works, and is the reason those sites are phase 1.

## Open questions (from the plan)

- Is `cache_source_line()` still needed for `-cc` mode?
- Does the tokeniser skip whitespace, so `blanks()` can go?
- Keep `current_tokeniser` as a singleton, or pass a `Tokeniser *` through the
  parser?
- Does any caller rely on the non-punctuator `cmatch` fallback? Audit before
  deleting it.
- `#asm` / `#endasm`: route through the pragma token, or drop (zpragma
  normally rewrites them to `__asm` / `__endasm`)?

## Tests

Today: `long_ir` (every front-end feature runs through the bridge) and the
C23 files in it, `c23.c`, `c23attr_at.c`, `c23attr_kw.c`, `c23off.c`. The
golden token-stream dumps in the plan (phase 0) do not exist yet.
