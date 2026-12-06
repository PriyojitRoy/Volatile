## What this changes

<!-- What the change does and why. Link the issue it closes, e.g. "Closes #12". -->

## Bench

<!-- The last line of ./Volatile bench, also at the end of every commit message. -->
Bench:

## SPRT

<!--
Required when the bench differs from main, which means the engine plays differently.
Paste the block printed by

    python3 scripts/openbench.py sprt <your-branch>

or, from the local runner (tests/RunSPRT.cpp), both final result blocks. CI looks for
two "H1 accepted" results. Leave this empty when the bench is unchanged.
-->

## Checklist

- [ ] Every commit message ends with `Bench: <nodes>` and a `Signed-off-by:` line
- [ ] `ctest` passes
- [ ] STC and LTC SPRTs accepted (only when the bench changed)
