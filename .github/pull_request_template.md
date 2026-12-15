## What this changes

<!-- What the change does and why. Link the issue it closes, e.g. "Closes #12". -->

## Bench

<!-- The last line of ./Volatile bench, also at the end of every commit message. -->
Bench:

## SPRT

<!--
Required when the bench differs from main, or when the change touches time management or the
threaded search (TimeManager, TimeManagerConstants, Search.cpp/.hpp, CommandGo.cpp), which the
fixed-depth bench cannot measure.
Paste the block printed by

    python3 scripts/openbench.py sprt <your-branch>

or, from the local runner (tests/RunSPRT.cpp), both final result blocks. CI looks for
two "H1 accepted" results. Leave this empty otherwise. If the change touches those files but
keeps the bench and does not change play, ask a maintainer for the "no-functional-change" label.
-->

## Checklist

- [ ] Every commit message has `Bench: <nodes>` and ends with a `Signed-off-by:` line
- [ ] `ctest` passes
- [ ] Only when an SPRT is needed (see above): STC and LTC SPRTs accepted, with the results
      here and in the commit message above its `Bench:` line
