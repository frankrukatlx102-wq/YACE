# YACE

> **Name and provenance notice.** This repository is **YACE — Yet Another Chess Engine**, a new independent engine. It is **not** the early-2000s chess engine also called **Yace** / **YACE**, including the old engine sometimes referred to as **IPZ 2000**. It is not derived from that engine, shares no code or NNUE weights with it, and is not affiliated with its author. The search, board code, UCI layer, datagen, and NNUE integration here are the implementation in this repository. The only third-party material is documented in `THIRD_PARTY_NOTICES.md`.

YACE is a native Windows x64 C++20 UCI chess engine with a (768 x 5 -> 640) x 2 -> 1 x 8 SCReLU NNUE, an aggressive root-side evaluation, and a built-in named opening book. It builds as a single `yace.exe` with no runtime files. Current version: **1.5.1**.

## Toolchain

YACE is built with LLVM Clang and lld using the GNU Windows target, which provides the native Win32 threading and C++ standard library without POSIX shims. On this workspace the toolchain is LLVM-MinGW 23.1.6, UCRT runtime.

Required commands are run from the project root:

```powershell
clang++ -std=c++20 -O3 -mavx2 -mbmi -mbmi2 -mpopcnt -fuse-ld=lld -static -o yace.exe bitboard.cpp board.cpp nnue.cpp movegen.cpp search.cpp datagen.cpp book.cpp uci.cpp main.cpp
```

The first command builds the fallback evaluator and does not need `yace.nnue`. It is the bootstrap build for data generation.

```powershell
clang++ -std=c++20 -O3 -mavx2 -mbmi -mbmi2 -mpopcnt -DUSE_EMBEDDED_NET -fuse-ld=lld -static -o yace.exe bitboard.cpp board.cpp nnue.cpp movegen.cpp search.cpp datagen.cpp book.cpp uci.cpp main.cpp
```

The second command embeds `yace.nnue` through `incbin.h` and produces the final single-file engine. The file must be in the current working directory because `.incbin` is resolved by the compiler at compile time.

For a scalar NNUE fallback, omit `-mavx2`; the accumulator and dot kernels then use the portable scalar paths.

## UCI

Start `yace.exe` with no arguments and speak UCI.

Options:

| Option | Default | Range | Meaning |
| --- | ---: | ---: | --- |
| Hash | 128 | 1..32768 | Transposition table size in MiB |
| Threads | 1 | 1..128 | Lazy SMP search threads |
| Aggression | 240 | 0..300 | King-attack and initiative scale |
| Contempt | 15 | 0..200 | Draw avoidance for the root side, in centipawns |
| SacrificeBias | 240 | 0..300 | Compensation for material and preference for checked sacrifices |
| EvalScale | 625 | 200..2000 | Static evaluation scale in permille |
| PlanRerank | 1 | 0..1 | Keep a verified continuation across turns and compare close alternatives |
| OwnBook | true | true/false | Use the built-in named opening book before searching |
| BookDepth | 20 | 1..40 | Maximum book ply depth (1 = first move only) |
| BookVariety | 25 | 0..100 | Percent chance per move to pick a non-top book candidate |
| Opening | Auto | combo | White repertoire family: `Auto`, `Italian_Game`, `Ruy_Lopez`, `Scotch_Game`, `Scotch_Gambit`, `Vienna_Game`, `Kings_Gambit`, `Queens_Gambit`, `London_System`, `English_Opening`, `Reti_Opening`, `Kings_Indian_Attack`, `Catalan_Opening`, `Alien_Gambit` |
| Defense | Auto | combo | Black repertoire family: `Auto`, `Sicilian_Defence`, `Caro_Kann_Defence`, `French_Defence`, `Scandinavian_Defence`, `Alekhine_Defence`, `Pirc_Defence`, `Modern_Defence`, `Kings_Indian_Defence`, `Nimzo_Indian_Defence`, `Queens_Gambit_Declined`, `Slav_Defence`, `Dutch_Defence`, `Benoni_Defence`, `Grunfeld_Defence`, `Queens_Indian_Defence` |
| ThinkMode | Auto | combo | Thinking style: `Auto`, `Instant`, `Fast`, `Balanced`, `Deep`, `Maximum` |
| ThinkDepth | 0 | 0..64 | Extra maximum search depth; 0 = mode default |
| ThinkTime | 0 | 0..300000 | Extra maximum time per move in ms; 0 = mode default |
| Clear Hash | button | - | Clear the transposition table |

Thinking modes scale the search budget without changing the evaluation or move legality. `Auto` and `Balanced` use the normal budget; `Instant` searches about 10% of the budget (depth cap 6, 250 ms cap), `Fast` about 35% (depth cap 12, 1200 ms cap), `Deep` 200% and `Maximum` 400%. `ThinkDepth` and `ThinkTime` add an explicit depth or millisecond ceiling on top of the mode; both are always safe caps, so a mode never exceeds the remaining clock. Explicit `go depth`/`go movetime` are scaled or capped the same way, while `go infinite` and `go ponder` ignore the mode limits unless an explicit `ThinkTime`/`ThinkDepth` is set (ponder always stays unlimited). Each search reports `info string think mode ...` with the resolved limits.

At Aggression 180 or higher, Auto prioritizes the Scotch Game, Sicilian Defence and King's Indian Defence where the book covers them. With SacrificeBias 200 or higher, the Scotch Gambit takes priority over the Scotch Game. Its main line includes 5.c3 dxc3 6.Bxf7+ Kxf7 7.Qd5+ Ke8 8.Qh5+ Kf8 9.Qxc5+. Explicit repertoire selections take priority. Set Aggression, SacrificeBias and Contempt to zero for neutral evaluation.

PlanRerank remembers up to three upcoming moves for the engine, each tied to the position expected after the opponent's reply. A different position starts a new plan. In game searches from depth 7, the engine can favor a planned move within 55 centipawns of the leader. A second search with the style bonuses disabled checks the opponent's best reply and limits the gap to 45 centipawns. An optional sacrifice must survive this check within 22 centipawns and show acceptance in the verified line. A mate score takes precedence. The extra search runs within the time budget and is skipped for node-limited searches.

When a book move is played YACE reports `info string book move <uci> (<family name>)` and returns it as `bestmove` without starting a search. A named opening is used when YACE has White; a named defence is used when YACE has Black. If the opponent leaves the selected family, the book falls back to its general `Auto` choices at positions it still covers, and then to normal search. `go infinite` and `go ponder` bypass the book.

Supported commands include `uci`, `isready`, `ucinewgame`, `position startpos|fen ... moves ...`, `go wtime btime winc binc movestogo depth nodes movetime infinite ponder`, `stop`, and `quit`. A dedicated `std::getline` reader thread keeps `stop`, `quit`, and `isready` responsive while search runs.

## Datagen

```powershell
.\yace.exe --datagen 8 book.epd training.bin
```

The datagen mode runs continuous multithreaded self-play. Each game starts from a random EPD book position, plays 2-4 random legal moves, then searches at depth 8 with Aggression 160, Contempt 100, and SacrificeBias 120. Quiet positions are written in 32-byte BulletFormat records. Stop the process with Ctrl+C.

Record layout:

| Offset | Size | Field |
| ---: | ---: | --- |
| 0 | 8 | occupancy bitboard, little endian |
| 8 | 16 | 32 piece nibbles in ascending occupancy-bit order |
| 24 | 2 | score from White's perspective, signed little endian |
| 26 | 1 | result: 0 Black win, 1 draw, 2 White win |
| 27 | 1 | side-to-move king square |
| 28 | 1 | opponent king square |
| 29 | 3 | zero padding |

Piece nibble values are 0..11 in the order White P,N,B,R,Q,K and Black p,n,b,r,q,k.

## Implementation Notes

- Magic bitboards and generated leaper tables.
- Zobrist hashing with incremental castling, en-passant, and side keys.
- Legal move generation with direct check, pin, en-passant, and castling validation.
- Incremental NNUE accumulators with AVX2 saturating updates. Each side uses its own mirrored king bucket. A bucket change rebuilds only that side. The piece count selects one of eight output layers.
- Embedded Leorik 3.2 640HL network (MIT) evaluated at scale 625; see `THIRD_PARTY_NOTICES.md` for provenance.
- Embedded named opening book: 13 White opening families and 15 Black defence families, 90 main lines stored as UCI moves and expanded to legal positions at first use, with per-family weighting and weighted variety. The White repertoire includes the Alien Gambit (1.e4 c6 2.d4 d5 3.Nc3 dxe4 4.Nxe4 Nf6 5.Ng5 h6 6.Nxf7 Kxf7 7.Nf3) with its main line and Bg4/Bf5 traps.
- Mop-up evaluation for lopsided endgames, so won positions are converted instead of drifting into the 50-move rule.
- Lazy SMP, two-entry 32-byte atomic TT buckets with 16-bit key fingerprints, PVS, aspiration windows, null-move pruning, reverse futility pruning, futility pruning, late-move reductions, SEE pruning, singular extensions, check extensions, killers, countermoves, capture history, continuation history, and gravity history.
- Root plan rerank: prefer verified continuations, coordinated attacks, pawn breaks, rook activity and passed-pawn pushes among close candidates.
- Root-aware and 50-move-aware TT keys and mate-score validation before an early mate stop.
- Partially asymmetrical root evaluation: attack, pawn-storm, open-line, sacrifice compensation, and anti-queen-trade bonuses are applied only for the root side.
- Perft verification: start position depth 5 = 4,865,609; Kiwipete depth 4 = 4,085,603; standard perft suite passes at the depths in the project notes.

## Historical version notes

No external CCRL/CEGT rating has been measured for 1.2.0. In local self-play it is roughly 80-150 Elo stronger than 1.1.0 depending on time control and thread count; use a controlled match for independent validation. Version 1.3.0 adds the opening book and repertoire options on the same search and evaluation as 1.2.0; 1.3.1 adds the Alien Gambit White repertoire family. Version 1.4.0 adds thinking modes (`ThinkMode`, `ThinkDepth`, `ThinkTime`) and speed-oriented search cleanups (allocation-free insertion sorts, precomputed LMR reduction table, lazy check detection and faster check/attack lookups), roughly 10-18% more searched nodes per second on the same hardware and the same move choices in `Auto` mode. Version 1.4.1 canonicalizes the en passant square in the board hash (only when an en passant capture is actually available), which fixes named opening book lookups when a game starts from a FEN such as in Chess Lab. Version 1.5.0 moves to the Leorik 3.2 640HL network with mirrored king buckets and eight output buckets, adds the attacking defaults and the Scotch Gambit, and fixes SEE king recaptures, plan verification shutdown and TT move reuse. Version 1.5.1 persists short plans across predicted replies, verifies material offers against legal captures and opponent replies, and raises the default SacrificeBias to 240.

## Files

- `types.hpp`
- `bitboard.hpp`, `bitboard.cpp`
- `board.hpp`, `board.cpp`
- `movegen.hpp`, `movegen.cpp`
- `nnue.hpp`, `nnue.cpp`
- `search.hpp`, `search.cpp`
- `datagen.hpp`, `datagen.cpp`
- `book.hpp`, `book.cpp`
- `uci.hpp`, `uci.cpp`
- `main.cpp`
- `incbin.h`
- `yace.nnue`
- `book.epd`
- `LICENSE`
- `THIRD_PARTY_NOTICES.md`
- `TUNING.md`
- `CHANGELOG.md`
