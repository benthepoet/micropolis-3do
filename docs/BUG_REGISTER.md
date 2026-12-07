# Bug register

Bugs in the original Micropolis that the port keeps on purpose. One entry per bug.

| ID | Location in ref/ | What the player sees | Found in PR | Notes |
| --- | --- | --- | --- | --- |
| BUG-001 | `src/sim/s_eval.c:211-218` `VoteProblems` | The problem percentages in the evaluation window, and the random-number stream after each yearly evaluation. | M0a reference build | The wrap is `if (x > PROBNUM) x = 0;`, so `x` reaches 10 and the loop reads `ProblemTable[10]` and increments `ProblemVotes[10]`, past both 10-element arrays. The reference (gcc `-O0`; clang lays it out the same way) reads `ProblemTaken[0]`, which is 0 or 1 from the previous evaluation, as a tenth problem score. That changes how many `Rand(300)` calls the loop makes. The increment lands in `ProblemOrder[0]`, which `DoProblems` overwrites straight away. gcc `-O2` lays the globals out differently (it reads `CityNo` instead) and diverges from scenario 2 at frame 1513. The port must reproduce the reference layout explicitly: index 10 reads `ProblemTaken[0]` and writes `ProblemOrder[0]`. Norcroft's layout is not guaranteed. Found by the four-way cross-check, confirmed by UBSan (`index 10 out of bounds for type 'short int [10]'`). |
