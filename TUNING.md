# YACE Tuning and Match Notes

## Opening book and repertoire

The defaults are designed to keep normal play varied while following a chosen family closely:

```text
OwnBook        true
BookDepth      20
BookVariety    25
Opening        Auto
Defense        Auto
```

`Opening` and `Defense` accept the option names exactly as printed by `uci`; `Auto` lets the book choose. `Opening Alien_Gambit` follows the White side of the Caro-Kann Alien Gambit (1.e4 c6 2.d4 d5 3.Nc3 dxe4 4.Nxe4 Nf6 5.Ng5 h6 6.Nxf7 Kxf7 7.Nf3, including the 7...c5 main line and the 7...Bg4 / 7...Bf5 traps); if Black deviates the book falls back to its general choices and then to search. In Chess Lab the Play setup exposes the same choices per game, and stored defaults can be edited from the Engines page. Setting `OwnBook false` removes book moves entirely for benching or match testing; use `OwnBook false` in matches so book choices do not affect engine comparisons. The book does not change the search or evaluation of 1.2.0, and `go infinite` / `go ponder` bypass it.

## Thinking modes

`ThinkMode` selects a thinking style; `ThinkDepth` and `ThinkTime` add optional explicit ceilings (0 = mode default):

| ThinkMode | Time scale | Depth cap | Time cap | Use |
| --- | ---: | ---: | ---: | --- |
| Auto | 100% | none | none | Default, identical to the normal search |
| Instant | 10% | 6 | 250 ms | Bullet / instant replies |
| Fast | 35% | 12 | 1200 ms | Quick blitz-style play |
| Balanced | 100% | none | none | Same as Auto |
| Deep | 200% | none | none | More analysis per move |
| Maximum | 400% | none | none | Longest thinking within the remaining clock |

The mode scales both `go movetime` and clock budgets; `ThinkTime` caps the scaled result, and the clock branch never exceeds `timeLeft - 30 ms`. Explicit `go depth` is capped by the effective depth cap. `go ponder` ignores all mode limits; `go infinite` only honors an explicit `ThinkTime`/`ThinkDepth`. `Auto` with `ThinkDepth 0` and `ThinkTime 0` reproduces the previous behavior, so use it for matches and benchmarks. In Chess Lab the Play setup exposes the mode and both limits per game for YACE; analysis resets them to `Auto` / `0` / `0`.

Measured with `go movetime` and `OwnBook false` at 1 thread, 32 MB hash, on the middlegame position `r1bq1rk1/pp2bppp/2n1pn2/2pp4/3P4/2N1PN2/PP2BPPP/R1BQ1RK1 w - - 0 1`: `Instant` completes depth 6 in about 13 ms, `Fast` completes depth 9 in about 97 ms for a 600 ms movetime, `Auto` completes depth 12 in about 300 ms of search, `Deep` 200% and `Maximum` 400% scale 300 ms of movetime to about 600 ms and 1200 ms respectively. Actual move time can be slightly shorter than the budget because iterative deepening stops at the end of the last completed depth.

## Hardware used

- Intel Core i5-9300H, 4 physical cores / 8 logical processors
- 16 GB RAM
- Windows x64
- YACE 1.2.0, embedded 768 -> 512 x2 -> 1 SCReLU Leorik 512HL network

## Best known settings for score

```text
Hash          512
Threads       4
Aggression    0
Contempt      0
SacrificeBias 0
EvalScale     625
PlanRerank    1
```

Use a fixed 2400-2500 ms per move, or a time control with at least 2500 ms of base thinking time per move. The engine reserves about 5 percent of a fixed movetime for communication and plan verification, so a 2500 ms movetime normally produces a bestmove before 2450 ms.

Do not use 8 threads on this 4-core/8-thread CPU for maximum depth.

## Measured depth at 1 s, 512 MB

Start position:

| Threads | Completed depth | Nodes |
|---:|---:|---:|
| 1 | 13 | 616K |
| 2 | 14 | 1.29M |
| 4 | 14 | 1.86M |
| 8 | 14 | 2.45M |

Other positions at 1 s with 4 threads: Kiwipete depth 11, endgame depth 22. The endgame depth is clearly above the 1.1.0 figure because of the higher search selectivity and the Leorik network.

## Strength comparison with 1.1.0

- Search-only rebuild (before the network and plan changes): +83 Elo over 1.1.0, 140 games, 5+0.05, 1 thread, 64 MB, `book.epd`.
- Full 1.2.0 versus 1.1.0: 70.6 percent, +152 Elo, 80 games, 5+0.05, 4 threads, 256 MB. 1.1.0 forfeited 18 games on time with its old 1/20 clock reserve; the score without timeouts is closer to even, so the +152 figure is not a pure strength estimate.
- The honest single-thread search/evaluation gain is about +80 Elo; the rest is time-management robustness and the network.

## Network comparison

All matches used the same search build, `PlanRerank 0`, 1 thread, `book.epd`.

| Match | Result |
|---|---|
| Leorik 512 at EvalScale 1000 vs Maelstrom 512 | -83 +/- 40 Elo (140 games, 5+0.05) |
| Leorik 512 at EvalScale 625 vs Maelstrom 512 | +17 +/- 36 Elo (140 games, 5+0.05) |
| Leorik 512 at EvalScale 625 vs Maelstrom 512 | +38 +/- 48 Elo (100 games, 10+0.1) |

The raw Leorik output is WDL-calibrated and is far too large for YACE's pruning margins. Scale 625 is the value used by default. `EvalScale` remains a UCI option so other networks can be tried without a rebuild.

## Mate reliability

100 mate-in-2 positions from `mate-in-2.epd`, depth 10, 1 thread:

| Version | Claimed mates | PV-verified mates |
|---|---:|---:|
| 1.1.0 | 88 | 66 |
| 1.2.0 | 89 | 88 |

The 1.1.0 early mate stop accepted unconfirmed mate scores. 1.2.0 requires the same mate score to repeat at a greater depth than the mate distance.

## Tactical suites

WAC-60, 4 threads, 512 MB:

| Depth | Score |
|---:|---:|
| 10 | 56/60 |
| 12 | 56/60 |

WAC-60, 1 thread, 256 MB: 56/60 at depth 10 and 12.

## Endgame conversion

At 100 ms per move, 1 thread:

| Endgame | Moves to mate |
|---|---:|
| KQK | 19 |
| KRK | 37 |
| KQK (different square) | 19 |

The mop-up term drives the losing king to the edge and brings the stronger king closer only when the stronger side has no pawns and the weaker side has at most a minor piece of material.

## Drofa 4.1 comparison

Drofa 4.1.0 (`Drofa_popcnt.exe`) is an approximately 3244 CCRL Blitz engine. Five games of a six-game match at 2500 ms per move with 4 threads and 512 MB per engine were completed before the session was restarted:

| Game | Colours | Result |
|---|---|---|
| 1 | YACE White | Draw by repetition |
| 2 | YACE Black | Drofa won by mate |
| 4 | YACE Black | YACE won on time (Drofa overran 109 ms) |
| 5 | YACE White | Drofa won by mate |

The meaningful result is the draw with White; Drofa remains clearly stronger at equal maximum settings. Typical middlegame depth was 15-16 for YACE and 19-22 for Drofa. The gap has narrowed from the 12-14 of 1.1.0, but not enough for a 5/5 target.

A 5/5 score against Drofa at equal maximum settings is still not a credible claim. The engine has gained roughly 80 Elo of search strength and a better network, but Drofa remains deeper and stronger in the endgame. A handicap (fewer Drofa threads, less hash, less time, or a lower Chess Lab level) is still required for a 5/5 target.

## Chess Lab settings

`C:\AI OPENCODE\CHESSPRACTICE\data\settings.json` should use:

```json
"yace": {
  "Hash": "512",
  "Threads": "4",
  "Aggression": "0",
  "Contempt": "0",
  "SacrificeBias": "0",
  "EvalScale": "625",
  "PlanRerank": "1"
}
```

The previous aggressive profile remains in `settings.json.yace-aggressive.bak`.
