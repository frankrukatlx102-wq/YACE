# Changelog

## 1.5.1

- Persist up to three planned moves across matching replies. Search close alternatives without attack, sacrifice and contempt bonuses before changing the final move.
- Check material offers against legal captures and the opponent's best reply. Prefer a safer alternative when a sacrifice loses its compensation.
- Add the Scotch Gambit to the attacking repertoire and raise the default SacrificeBias to 240.

## 1.5.0

- Integrated Leorik 3.2 NNUE with five mirrored king buckets, 640 hidden units per perspective and eight material buckets.
- Default attack settings are Aggression 240, SacrificeBias 180 and Contempt 15. Coordinated attacks and pressure on the enemy king receive a bounded bonus that fades in the endgame.
- Search protects attacking moves around the enemy king from early quiet-move pruning. Checks retain their full depth. Null moves cannot follow another null move.
- Fixed plan verification before search shutdown, illegal king recaptures in exchange evaluation and transposition entries retaining moves from unrelated positions.
- Auto repertoire favors the Scotch, Sicilian and King's Indian in attacking mode.

## 1.4.1

- Canonicalize the en passant square: YACE only stores and hashes it when an enemy pawn can actually capture en passant, matching standard FEN producers such as chess.js. This fixes named opening book lookups when Chess Lab (or any GUI) starts from a FEN instead of a `position startpos moves ...` sequence; e.g. after `e4 c6 d4 d5` the Alien Gambit line now plays `b1c3` again.

## 1.4.0

- Added thinking modes: `ThinkMode` combo (`Auto`, `Instant`, `Fast`, `Balanced`, `Deep`, `Maximum`) with time-scale factors 100%, 10%, 35%, 100%, 200% and 400%. `Instant` caps depth at 6 and time at 250 ms, `Fast` caps depth at 12 and time at 1200 ms.
- Added `ThinkDepth` (0..64, 0 = mode default) and `ThinkTime` (0..300000 ms, 0 = mode default) as explicit ceilings on top of the selected mode. Modes scale explicit `go movetime` and clock budgets, never exceed the remaining clock, and report `info string think mode ...`; `go ponder` stays unlimited.
- Search/evaluation speed cleanups: insertion sort instead of `std::stable_sort` in root, main and quiescence move ordering, no zero-initialisation of hot move arrays, precomputed LMR reduction table, early-exit `givesCheck`, cheap attacked-square pre-check before SEE pruning, faster check/attack paths and Zobrist/attack table lookup.
- Single-thread NPS in a middlegame position rose from about 0.92-1.03M to about 1.08-1.18M nodes/s on the same hardware with identical `Auto` move choices and PVs.
- Chess Lab Play setup exposes the thinking mode and optional depth/time limits per game for YACE; analysis keeps full strength (`Auto`, no limits).

## 1.3.1

- Added the `Alien_Gambit` White opening family to the built-in book: Caro-Kann 1.e4 c6 2.d4 d5 3.Nc3 dxe4 4.Nxe4 Nf6 5.Ng5 h6 6.Nxf7 Kxf7 7.Nf3 with the main 7...c5 line and the 7...Bg4 / 7...Bf5 traps, plus a 3.Nd2 move-order line.

## 1.3.0

- Added an embedded named opening book with 11 White opening families and 15 Black defence families (82 main lines).
- Added UCI options `OwnBook` (default true), `BookDepth` (default 20), `BookVariety` (default 25), `Opening` (default `Auto`) and `Defense` (default `Auto`).
- Book moves are reported as `info string book move <uci> (<family name>)` and returned without searching; `go infinite` and `go ponder` bypass the book.
- If the opponent leaves a selected family, YACE falls back to the general book and then to search. Book moves are validated against legal move generation before being played.
- Integrated per-game repertoire choices into Chess Lab: the engine options are editable in the Engines page, and the Play setup lets the player choose a YACE opening or defence for each game without rewriting saved defaults.

## 1.2.0

- Replaced the Maelstrom network with the MIT-licensed Leorik 3.1 512HL network (SHA-256 `2762E7E0...833CA2`) evaluated at `EvalScale 625`; this also removes the Leela ODbL attribution burden.
- Fixed SEE attacker reuse, the king-zone colour test, the null-move move-stack entry, the qsearch static-eval leak, and the mate-score early-stop threshold.
- Added two-entry 32-byte TT buckets with 16-bit key fingerprints, TT-move legality checks, depth-preserving replacement, and 50-move-aware TT keys. Mate scores that cannot finish inside the 50-move rule are downgraded.
- Search selectivity: tighter late-move pruning, narrower pruning exemptions, history-scaled LMR, smaller king-zone ordering bonuses, root previous-best ordering, a qsearch ply cap, and bounded check/single-reply extensions.
- Added the root plan rerank (`PlanRerank`, default on): among near-equal root moves, prefer pawn breaks, rook-file opening, rook activation, passed-pawn pushes and queen-side pressure; penalise immediate piece retreats.
- Added mop-up evaluation for lopsided endgames so won positions are converted instead of drifting into the 50-move rule.
- Time management now reserves 1/45 of the remaining clock and caps the hard limit at about three times the soft limit; this eliminated blitz forfeits in self-play.
- Defaults changed to `Aggression 0`, `Contempt 0`, `SacrificeBias 0`; added `EvalScale`, `PlanRerank`, `Clear Hash`, and multi-word UCI option parsing.
- Search-only rebuild versus 1.1.0: +83 Elo (140 games, 5+0.05, 1 thread). Full 1.2.0 versus 1.1.0: 70.6%, +152 Elo (80 games, 5+0.05, 4 threads, 256 MB); 1.1.0 forfeited 18 games on time.
- Leorik 512 at scale 625 versus Maelstrom 512: +38 +/- 48 Elo (100 games, 10+0.1).
- Mate-in-2 sample of 100 at depth 10: 88 of 89 claimed mates verified through the PV, versus 66 of 88 in 1.1.0. WAC-60 depth 12: 56/60.

## 1.1.0

- Raised the clock budget from the old conservative 1/30 split to a 1/20 soft target with a larger hard cap.
- Kept king and queen quiet moves out of aggressive futility and late-move pruning, so tactical king walks and queen repositions are not discarded in reduced searches.
- Added `TUNING.md` with competitive and aggressive UCI profiles, thread/hash measurements, and the Drofa 4.1 comparison.
- Updated the Chess Lab profile to Hash 512, Threads 4, Aggression 0, Contempt 0, SacrificeBias 0 for maximum practical score.
- Version reported by UCI is now `1.1.0`.

## 1.0.0

- First public YACE release.
- 768 -> 512 x2 -> 1 SCReLU NNUE with embedded weights.
- Lazy SMP, PVS, aspiration windows, transposition table, null-move pruning, LMR, SEE pruning, killers, history and countermoves.
- Root-side aggressive evaluation, sacrifice compensation, contempt and datagen.
