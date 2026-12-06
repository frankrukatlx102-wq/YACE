# YACE

> **Name and provenance notice.** This repository is **YACE — Yet Another Chess Engine**, a new independent engine. It is **not** the early-2000s chess engine also called **Yace** / **YACE**, including the old engine sometimes referred to as **IPZ 2000**. It is not derived from that engine, shares no code or NNUE weights with it, and is not affiliated with its author. The search, board code, UCI layer, datagen, and NNUE integration here are the implementation in this repository. The only third-party material is documented in `THIRD_PARTY_NOTICES.md`.

YACE is a native Windows x64 C++20 UCI chess engine with a 768 -> 512 x2 -> 1 SCReLU NNUE and an aggressive root-side evaluation. It builds as a single `yace.exe` with no runtime files. Current version: **1.2.0**.

## Toolchain

YACE is built with LLVM Clang and lld using the GNU Windows target, which provides the native Win32 threading and C++ standard library without POSIX shims. On this workspace the toolchain is LLVM-MinGW 23.1.6, UCRT runtime.

Required commands are run from the project root:

```powershell
clang++ -std=c++20 -O3 -mavx2 -mbmi -mbmi2 -mpopcnt -fuse-ld=lld -static -o yace.exe bitboard.cpp board.cpp nnue.cpp movegen.cpp search.cpp datagen.cpp uci.cpp main.cpp
```

The first command builds the fallback evaluator and does not need `yace.nnue`. It is the bootstrap build for data generation.

```powershell
clang++ -std=c++20 -O3 -mavx2 -mbmi -mbmi2 -mpopcnt -DUSE_EMBEDDED_NET -fuse-ld=lld -static -o yace.exe bitboard.cpp board.cpp nnue.cpp movegen.cpp search.cpp datagen.cpp uci.cpp main.cpp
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
| Aggression | 0 | 0..300 | King-attack and initiative scale |
| Contempt | 0 | 0..200 | Draw avoidance for the root side, in centipawns |
| SacrificeBias | 0 | 0..300 | Compensation bonus when the root side is material down |
| EvalScale | 625 | 200..2000 | Static evaluation scale in permille |
| PlanRerank | 1 | 0..1 | Prefer pawn breaks, rook-file plans and queen-side pressure among near-equal root moves |
| Clear Hash | button | - | Clear the transposition table |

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
- Incremental NNUE accumulators with AVX2 saturating updates.
- Embedded Leorik 3.1 512HL network (MIT) evaluated at scale 625; see `THIRD_PARTY_NOTICES.md` for provenance.
- Mop-up evaluation for lopsided endgames, so won positions are converted instead of drifting into the 50-move rule.
- Lazy SMP, two-entry 32-byte atomic TT buckets with 16-bit key fingerprints, PVS, aspiration windows, null-move pruning, reverse futility pruning, futility pruning, late-move reductions, SEE pruning, singular extensions, check extensions, killers, countermoves, capture history, continuation history, and gravity history.
- Root plan rerank: among moves within a small score margin, prefer pawn breaks, rook-file opening, rook activation, passed-pawn pushes and queen-side pressure; penalise immediate piece retreats.
- Correction history option, 50-move-aware TT keys and mate-score validation before an early mate stop.
- Partially asymmetrical root evaluation: attack, pawn-storm, open-line, complexity, sacrifice compensation, and anti-queen-trade bonuses are applied only for the root side.
- Perft verification: start position depth 5 = 4,865,609; Kiwipete depth 4 = 4,085,603; standard perft suite passes at the depths in the project notes.

No external CCRL/CEGT rating has been measured for 1.2.0. In local self-play it is roughly 80-150 Elo stronger than 1.1.0 depending on time control and thread count; use a controlled match for independent validation.

## Files

- `types.hpp`
- `bitboard.hpp`, `bitboard.cpp`
- `board.hpp`, `board.cpp`
- `movegen.hpp`, `movegen.cpp`
- `nnue.hpp`, `nnue.cpp`
- `search.hpp`, `search.cpp`
- `datagen.hpp`, `datagen.cpp`
- `uci.hpp`, `uci.cpp`
- `main.cpp`
- `incbin.h`
- `yace.nnue`
- `book.epd`
- `LICENSE`
- `THIRD_PARTY_NOTICES.md`
- `TUNING.md`
- `CHANGELOG.md`
