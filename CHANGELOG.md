# Changelog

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
