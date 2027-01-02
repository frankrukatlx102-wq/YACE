# AGENTS.md

YACE is a self-contained Windows x64 C++20 UCI chess engine compiled to a single `yace.exe` with an embedded Leorik 3.2 NNUE network.

## Toolchain and build

- Use LLVM-MinGW Clang/lld (23.1.6 on this machine, GNU Windows target, UCRT), not the MSVC-target `C:\Program Files\LLVM` compiler. `clang++` is on `PATH`.
- Release build (embeds `yace.nnue` through `incbin.h`; `yace.nnue` must be in the repo root):
  `clang++ -std=c++20 -O3 -mavx2 -mbmi -mbmi2 -mpopcnt -DUSE_EMBEDDED_NET -fuse-ld=lld -static -o yace.exe bitboard.cpp board.cpp nnue.cpp movegen.cpp search.cpp datagen.cpp book.cpp uci.cpp main.cpp`
- Bootstrap build (fallback material evaluator, no `USE_EMBEDDED_NET`, does not need `yace.nnue`): omit `-DUSE_EMBEDDED_NET`.
- Scalar NNUE check: omit `-mavx2` (keeps working scalar kernels).
- The shipped `yace.exe` is rebuilt from current sources before release; tests must run against that rebuilt binary, not only an older one.

## Source rules

- Do not add comments to `.cpp`/`.hpp` sources; keep the existing no-comment style.
- `yace.nnue` is an unmodified official Leorik 3.2 file (`640HL-S-5io8-6116M-FRCv1.nnue`, SHA-256 in `THIRD_PARTY_NOTICES.md`). Do not edit weights/padding; update `THIRD_PARTY_NOTICES.md`, `nnue.hpp` (`NetworkSize`, bucket constants) and `nnue.cpp` together if the network ever changes.
- Keep version strings synchronized: `id name YACE X.Y.Z` in `uci.cpp`, `README.md`, `CHANGELOG.md`, release tag `vX.Y.Z`.
- `YACE_SOURCE_BUNDLE.md` is a concatenation of the root `.hpp`/`.cpp` files. Regenerate or update its affected sections whenever source files change (trailing blank lines in code blocks are trimmed).
- Opening lines in `book.cpp` are plain UCI move strings (`e2e4 ...`) and are expanded to legal positions at first use. Book lookups use the board Zobrist key, so keep en-passant canonicalization in `board.cpp` (hash the ep square only when an en-passant capture is legal); Chess Lab sends FENs, not `startpos moves`.
- `BookDepth`, `BookVariety`, `Opening`, `Defense` are native options. `Opening`/`Defense` combo vars in `uci.cpp` must match `Families[]` in `book.cpp` and Chess Lab's `YACE_OPENING_CHOICES` / `YACE_DEFENSE_CHOICES`.

## Testing gotchas

- Do not pipe `go ...` and `quit` together to YACE in PowerShell/cmd; `quit` stops the search before it finishes. Drive UCI interactively and wait for `bestmove` (Node/Python harness).
- PowerShell `git show vX.Y.Z:yace.exe > file` corrupts binaries (UTF-16). Use `cmd /c "git show vX.Y.Z:yace.exe > file"` or `git cat-file blob`.
- There is no built-in perft/bench command; compile a temporary harness linking `bitboard.cpp board.cpp nnue.cpp movegen.cpp search.cpp ...` (`-I . -DUSE_EMBEDDED_NET` from repo root) or drive UCI.
- After any NNUE/search/movegen change, verify at least: standard perft (startpos d5, Kiwipete d4 and CPW positions); NNUE incremental vs full `State::refresh` eval equality across legal playouts, castling, en passant and promotions; UCI legal bestmoves on mate/tactical positions (e.g. Leorik `mate_in_1.epd`/`mate_in_2.epd`); `go movetime`/`stop`/multi-thread smoke tests.
- For quick strength evidence, compare old/new binaries with a UCI match at fixed depth and `OwnBook false` using neutral options (`Aggression 0`, `Contempt 0`, `SacrificeBias 0`); do not treat tiny self-play samples as a rating.

## Chess Lab integration

- Local app: `C:\AI OPENCODE\CHESSPRACTICE` (not a git repo in this workspace).
- YACE sources live in `engine-src\yace` and runtime files in `engines\yace`; both must be synced with the YACE repo on release.
- Update `engines\registry.json` (`version`, description) and any new combo values in `src\lib\yaceRepertoire.ts` / `src\lib\engineProfiles.ts`.
- `C:\AI OPENCODE\CHESSPRACTICE\data\settings.json` contains saved per-engine options (currently neutral YACE values) and they override engine defaults in Chess Lab; do not overwrite user settings silently.
- Run `npm run typecheck` and `npm run build` after source changes. Restart the dev server (`node node_modules/tsx/dist/cli.mjs server/index.ts`, port 5178) and kill stale `yace.exe` processes before swapping the binary.
- Book moves can be tested end-to-end over `ws://127.0.0.1:5178/ws` with `{type:'play:move', engineId:'yace', fen, levelId:'maximum', engineOptions:{...}}` and `chess.js` legal moves; the server rate-limits 300 WebSocket messages per 10 seconds per connection (reconnect for long test sweeps).

## Release

- `gh` CLI is not installed. Use the GitHub REST API for releases; credentials are available through Git Credential Manager (`git credential fill` for `host=github.com`). Never print the token.
- Commit source, docs, `yace.nnue`, `yace.exe` and bundle together; tag `vX.Y.Z`; push `main` and the tag; create a GitHub release with `yace.exe` (and `yace.nnue` when it changed) as assets and include byte size + SHA-256 in the release body.
- Keep `yace.exe` in the repo as the final embedded-network build; bootstrap/test binaries go to a temp directory.
