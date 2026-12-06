# Where contributions would help

If you’re new to Volatile, start with a position you can explain. A FEN, the move or score you expected, and the engine command you used give another contributor enough information to reproduce the behaviour. For larger changes, open a discussion or issue first.

| Area | Current work and a useful next step |
|---|---|
| Parallel search | Lazy SMP shares a clustered transposition table. Make probing and storing entries safe across workers, then measure scaling across thread counts. |
| Time management | The engine considers root-move stability, falling scores, remaining time and increment. For a clock problem, record the time control, move overhead, clock before the move and time actually spent. |
| HCE and endgames | Passed pawns, king safety and drawish endgames already have dedicated terms. A position and its colour-reversed counterpart make a good starting point for a regression. Check feature traces before fitting new weights. |
| NNUE | The search accepts the NNUE backend. Loading real weights, incremental accumulator updates and the forward pass are still open. A small reference network with known outputs would make the implementation easier to verify. |
| Tuning | Evaluation weights come from the Texel tuner and search parameters from OpenBench SPSA. Texel data generated from Volatile's own self-play, rather than other engines' games, is the next step. |
| Testing infrastructure | Existing regressions cover search, move generation, evaluation and Texel traces. Tablebase edge cases, multi-thread correctness and distributed match testing are useful places to extend coverage. |
| Books and data | Include the origin, permitted uses and collection method with contributed openings or training positions. Keep held-out games separate from fitting data. |

[CONTRIBUTING.md](../CONTRIBUTING.md) explains how to build, test and submit a change, and the [conventions](AGENTS.md) give the details of code style, testing and commit format.
