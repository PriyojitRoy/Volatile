# How Volatile searches a position

A UCI `position` command builds a board and applies the moves played so far. When the GUI sends `go`, the engine allocates time, checks for a book or tablebase move, and starts iterative deepening. At each completed depth the GUI receives the score, elapsed time, node count and principal variation. The best move goes back to the GUI when the search ends.

## The board and its history

[Board](../include/core/Board.hpp) keeps bitboards for move generation and a mailbox for looking up the piece on a square. Making a move updates the board, its hashes and its evaluation state. The caller supplies a `GameState` that holds enough information to undo the move.

[GameHistory](../include/core/GameHistory.hpp) owns the records for moves already played. Search supplies records from its recursive stack. Board copies refer to an existing history chain, so the original records must outlive the search. Repetition detection uses that chain to distinguish a cycle inside the current search from a repeat in the game history. A null move ends the scan.

## Following a search

| Question | Where to look |
|---|---|
| How much time does the engine spend? | [TimeManager.cpp](../src/search/TimeManager.cpp) computes soft and hard limits. [Search.cpp](../src/search/Search.cpp) decides whether to begin another iteration. |
| What happens at each node? | [Negamax.cpp](../src/search/Negamax.cpp) handles bounds, pruning, reduced searches, extensions and history updates. |
| Which move gets tried first? | [MovePicker.cpp](../src/search/MovePicker.cpp) stages moves using the hash move, static exchange evaluation, killers and history. |
| What happens at the search horizon? | [Quiescence.cpp](../src/search/Quiescence.cpp) searches tactical moves and legal evasions when in check. |
| What does a helper share? | Each Lazy SMP worker owns its stack and histories. Workers share the four-entry clustered [transposition table](../src/search/TT.cpp). Its current probe and store paths access ordinary fields concurrently, an open issue for multi-thread search. |
| Who prints the result? | [UCIHandler.cpp](../src/uci/UCIHandler.cpp) formats the search callback and dispatches commands. |

## How HCE and Texel share features

The board updates material and piece-square scores incrementally. Pawn structure is cached by pawn hash. Piece mobility, threats, king safety and passed-pawn features depend on the full position. The [HCE evaluator](../src/eval/hce/Evaluate.cpp) combines these contributions, scales the endgame score and blends the middlegame and endgame values according to material phase. Both evaluation caches are thread-local.

A feature visitor identifies a parameter, a colour and a count. In play, the visitor adds the weighted contribution directly to the score. During Texel fitting, the same visitor records a coefficient. For example, the distance from a king to a passer’s stop square is defined once and contributes to both paths. The [piece visitor](../include/eval/hce/PieceFeatures.hpp) builds the attack maps and mobility, then calls the themed visitors: [threats](../include/eval/hce/ThreatFeatures.hpp), [king safety](../include/eval/hce/KingFeatures.hpp), [piece placement](../include/eval/hce/PlacementFeatures.hpp), and [passed-pawn and endgame terms](../include/eval/hce/EndgameFeatures.hpp). Material-dependent scaling lives in [Endgame.cpp](../src/eval/hce/Endgame.cpp).

When adding a feature, follow it through [ParameterLayout.hpp](../tune/ParameterLayout.hpp), the [tuning adapter](../tune/VolatileEval.cpp), and both parameter scripts: [extract_params.py](../scripts/extract_params.py), which writes the current weights for the tuner, and [apply_params.py](../scripts/apply_params.py), which writes the tuned weights back. The tuner reads parameters by position, so a new term goes at the same place in the layout and in both scripts. The trace regressions compare runtime evaluation with scores reconstructed from coefficients.

## Build boundaries

`EngineLib` contains the position, search, evaluation and Fathom wrapper. `ApplicationLib` adds UCI and data generation. The regression and Texel targets link to the engine. `USE_NNUE` selects an alternative evaluator at compile time and enables accumulator storage on the board. The current NNUE forward pass returns zero and its loader is a placeholder.
