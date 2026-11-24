# Volatile architecture

## Position and game history

`core/Board.hpp` represents a position. Piece bitboards, mailbox, occupancy, side to move, move counters, hashes, blockers, and evaluation state are private. Inline accessors expose values or const references. Mutation goes through position parsing, reset, and make/unmake operations.

Search supplies `GameState` objects from its recursive stack. `core/GameHistory.hpp` owns stable persistent states for UCI moves and datagen. It is separate from Board, so a position no longer embeds a maximum-length game buffer. A state supplied to Board must remain alive until its move is unmade or the position is reset. Board copies do not own the source's historical state chain; callers must respect that lifetime.

HCE material and piece-square scores remain incremental. NNUE accumulator storage and updates are compiled only when `USE_NNUE` is enabled.

## Search resources and presentation

Each `Search` owns its `HistoryTables`, search stack, transposition table, and root-node accounting. Heuristic storage is allocated once per Search instance. Recursive search does not allocate a new history table. MovePicker receives a concrete reference to the tables, while SEE is a stateless utility.

Search reports a `SearchIteration` at completed iterations. UCI installs the reporting callback and formats depth, score, time, nodes, and best-move information. The callback is outside the recursive search path. `uci/BoardDisplay` and `uci/Logo` hold presentation code.

The tablebase library and evaluation caches still have process-wide lifetime. This arrangement is not a claim of concurrent multi-worker safety; adding parallel search requires a separate ownership and synchronization design.

## Shared HCE evaluation and tuning

The evaluator uses the following shared definitions:

- `PawnFeatures.hpp`: pawn structure and parameter dispatch.
- `MobilityFeatures.hpp`: pawn attacks, safe mobility, restricted pieces, and king-zone activity.
- `PieceFeatures.hpp`: attack maps, threats, safe pawn pushes, slider support, king safety, pawn storm, shelter, outposts, rook files, blocked passers, trapped pieces, space, and material imbalance.
- `Endgame.cpp`: fixed endgame bonuses, draw classification, and scaling.

Feature visitors are templates. The runtime sink reads packed MG/EG weights and accumulates scores directly, retaining the pawn and evaluation caches. The tuning sink records signed feature counts. Its parameter-address lookup table and coefficient storage are used only in the tuning build's adapter; they are not part of runtime score accumulation. Neither sink introduces virtual dispatch per feature.

The tuner parses positions with the engine Board and calls the same visitors. Material and piece-square counts are reconstructed for a tuning position; normal play retains incremental Board updates. `tune/ParameterLayout.hpp` defines serialization order once for deployed values and trace indices. It preserves the reserved unused parameter slot and four fixed endgame slots. Endgame coefficients stay frozen because the external tuner's scalar feature coefficients cannot represent those EG-only terms directly.

`Evaluate.cpp` handles caching, score accumulation, tapering, and integer endgame scaling. The tuner uses floating-point interpolation, so compilation alone does not establish numerical parity or playing strength.

## Source layout

`ApplicationLib` contains UCI and datagen and links against `EngineLib`. Regression and Texel targets consume `EngineLib` directly.

Engine declarations live under `include/` and implementations under `src/`, grouped into `core`, `search`, `eval`, and `uci`. `tools/Datagen.cpp` and `tools/tuning/RunSPSA.cpp` contain application workflows. The Texel adapter and parameter files remain under `tune/`. Fathom is vendored under `third_party/fathom`; the engine-facing wrapper remains `src/search/Tablebase.cpp`.

## Build and validation boundaries

`BUILD_TESTING` and `BUILD_TUNING` explicitly enable their targets. `USE_NNUE` selects the evaluator. `NATIVE_ARCH` controls host-specific instruction flags; `ENABLE_SANITIZERS` adds address and undefined-behavior instrumentation. A single-configuration build defaults to Release. Debug, sanitizer, native-release, and portable-release presets use separate directories.

CTest registers evaluation, search, move-generation, and tuning-trace suites. Building these executables does not execute them. SPRT and optimizer runs are separate explicit actions. Compilation, behavioral parity, throughput measurements, and playing-strength measurements answer different questions.
