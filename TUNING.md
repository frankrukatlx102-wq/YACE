# YACE Tuning and Match Notes

## Hardware used

- Intel Core i5-9300H, 4 physical cores / 8 logical processors
- 16 GB RAM
- Windows x64
- YACE 1.1.0, embedded 768 -> 512 x2 -> 1 SCReLU NNUE

## Best known settings for score

These are the settings that maximize practical strength on the test machine.

```text
Hash          512
Threads       4
Aggression    0
Contempt      0
SacrificeBias 0
```

Use a fixed 2500 ms per move, or a time control with at least 2500 ms of base thinking time per move. A strong external opening book is preferable to random opening positions.

Do not use 8 threads on this 4-core/8-thread CPU for maximum depth. Benchmarks at 1 s from the start position:

| Threads | Completed depth | Nodes |
|---:|---:|---:|
| 1 | 11 | 1.34M |
| 2 | 11 | 1.47M |
| 4 | 12 | 3.45M |
| 8 | 11 | 3.54M |

## Aggression compromise

If the aggressive character matters more than the last few percent of Elo:

```text
Hash          512
Threads       4
Aggression    80
Contempt      30
SacrificeBias 50
```

The current aggressive Chess Lab profile (Aggression 210, Contempt 120, SacrificeBias 200) is a style profile, not a maximum-score profile. In a 60-position WAC sample at depth 10, Aggression 0 and the default aggressive settings both scored 58/60, but the competitive settings were faster. The difference is primarily in practical game risk, not tactical recognition.

## Drofa 4.1 comparison

Drofa 4.1.0 (`Drofa_popcnt.exe`) is an approximately 3244 CCRL Blitz engine. It is substantially stronger in search depth and endgame play than YACE 1.0/1.1.0.

A maximum-level diagnostic at 2500 ms per move, with YACE on 4 threads / 512 MB and Drofa on 4 threads / 512 MB, produced:

| Engine | Typical completed depth | Typical nodes per move |
|---|---:|---:|
| YACE | 12-14 | 3M-6M |
| Drofa | 19-22 | 6M-7M |

The Ruy Lopez diagnostic reached 32 plies with YACE still in the game, but Drofa was already six to eight plies deeper and held the practical initiative. The same depth gap was visible in the 200 ms and 1000 ms probes.

A 5/5 score against Drofa 4.1 at equal maximum settings was not achieved. It is not a credible claim for the current search. The engine needs a major search/search-selectivity improvement, not just a UCI option change, before that target is realistic.

## What would be needed for 5/5 vs Drofa maximum

- A search-selectivity and move-ordering rewrite on the level of the Maelstrom/Drofa search, or
- a deliberate handicap for Drofa: fewer threads, less hash, less time, or a lower Chess Lab level.

Without a handicap, setting Drofa to 1 thread and default hash is still not enough: Drofa's depth 20+ at 2500 ms remains above YACE's 12-14.

## Chess Lab settings changed

`C:\AI OPENCODE\CHESSPRACTICE\data\settings.json` now uses the competitive YACE profile:

```json
"yace": {
  "Hash": "512",
  "Threads": "4",
  "Aggression": "0",
  "Contempt": "0",
  "SacrificeBias": "0"
}
```

The previous aggressive profile was saved as `settings.json.yace-aggressive.bak`. To restore it, copy the backup over `settings.json` while Chess Lab is not running.
