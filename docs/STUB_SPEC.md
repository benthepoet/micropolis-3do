# Stub spec

What the port does wherever the original's interface (its Tcl scripts)
controlled the simulation. The headless reference makes the same choices,
so the traces test them. PORT_PLAN, "Reference build", item 2, asks for
this file, and the owner signs it off.

`docs/FUNCTION_MAP.md` lists the seams and where the core calls them. This
file says what each one does. Line numbers are in `ref/micropolis-activity/`,
and Tcl is `res/micropolis.tcl` unless another file is named.

**Status: signed off by the owner** (PR #35, 2026-12-12). The reference
follows it (section 13). Sections 7 and 13 were corrected after sign-off,
in the reference PR.

## 1. The owner's choices

Made on 2026-12-12.

| Question | Choice |
| --- | --- |
| The yearly budget screen cancels itself after 30 seconds in the original. | **No countdown.** It waits for the player, as the original does once its timer is clicked off. |
| In the original the city runs on beside menus and windows. On the 3DO they cover the map. | **The city holds** while anything covers the map (section 2). |
| The 3DO can't reach the original's Fast and Super Fast pace. | **Offer all of the original's speeds.** Those two run as fast as the hardware allows (section 6). |
| A city that fails to load wipes the map of the city being played. | **Keep the current city.** The port checks a save before loading it (section 5). |

## 2. Frames, batches and holding

**A batch** is everything the player does between frame N and frame N+1.
It can take no real time or ten minutes. The simulation can't tell.

1. Inputs run in order, after frame N is complete and before frame N+1.
2. The virtual clock doesn't move during a batch, and no timer fires.
3. `Kick()` queues at most one idle `sim_update()` (`w_tk.c:680-686`). It
   runs once, after the batch, however many inputs asked for it.
4. Then the next timer or frame runs, at its own virtual time. Timers run
   in deadline order, and ties in the order they were created. A timer due
   at the very instant of the batch runs before the queued update, as in
   the reference (`hl_do_one_event`).

That is what the reference does with several script events at one frame,
so any game played on the 3DO can be written down as a script.

**Holding** means a batch stays open and no frame starts. The city holds
while the menu, tools, budget, evaluation, graphs, city map, query, save
and load screens, or a full-screen notice, cover the map. Holding is not
pausing: it calls nothing in the core, writes nothing to the call log and
changes no state. Messages in the bottom bar don't hold.

**Pausing** is the original's `sim Speed 0` or `sim Pause`. It is state, it
is logged, and it stays until something resumes it. While paused, a batch
is open too. The player can still build, as in the original.

**Screens read the core's values**, not the arguments of the last UI call.
Because the queued update waits for the end of the batch, funds, the date
or a message may have changed before the matching UI call is made. The
platform may read anything and must write nothing. If `MessagePort` is
set while paused, the bottom bar may show that message straight away. It
must leave `MessagePort` alone.

In the original, time passes during a pause: an earthquake or the fire
bombs of the Hamburg scenario (`DropFireBombs`, at 0, 300, 600 and 900 ms)
carry on behind the budget window. In the port they wait with everything
else. Under the virtual clock that is already what the reference does,
because an answer lands at the frame where the window opened.

## 3. The budget

### When it opens

- **Once a year**, from `DoBudgetNow` (`w_budget.c`), if auto-budget is
  off. If auto-budget is on but there isn't enough money, the original
  turns auto-budget off, sends message 29 and opens the window.
- **From the menu** (`whead.tcl:365`), at any frame boundary. This runs
  `UIShowBudgetAndWait` directly and spends nothing.

**The year's money is spent before the player answers.** `DoBudgetNow`
calls `UIShowBudgetAndWait` and then `Pause()`, which returns at once, and
spends at the present percentages. The player's answer sets the spending
levels from then on. The port keeps this, so `UIShowBudgetAndWait` must
return at once. The screen opens when the frame is complete.

### `UIShowBudgetAndWait`, in order

1. If no budget is open (`OldBudget` is 0), remember the road, fire and
   police funding and the tax rate, as `sim RoadFund` and the others
   report them, and set `OldBudget` to 1.
2. `Pause()`.
3. `UpdateBudget()`, then `UpdateBudgetWindow()`.

Left out: `ShowBudgets`, which creates the window, with its `update
idletasks` and its own `sim UpdateBudget` (these exist to draw the window);
the "Pausing to set the budget ..." text; the countdown; and voting, which
needs two players.

`UINewGame` sets `OldBudget` back to 0.

### What the player can do

| Action | Core calls, in order |
| --- | --- |
| Road, fire or police funding, 0 to 100 | `SetRoadFund(n)`, `SetFireFund(n)` or `SetPoliceFund(n)`, once for each value the slider reaches |
| Tax rate, 0 to 20 | `SetTaxRate(n)` |
| Auto-budget on or off | `SetAutoBudget(n)`, which also calls `UpdateBudget()` and so logs a `UIUpdateBudget` at once |
| Continue | `OldBudget` to 0, then `Resume()` |
| Reset | `SetRoadFund`, `SetFireFund`, `SetPoliceFund`, `SetTaxRate` with the remembered values, then `OldBudget` to 0. The screen stays open. |
| Cancel | Reset, then `Resume()` |

- `Resume()` goes back to the speed before the window opened. If the
  player had already paused with `TogglePause`, that speed is 0 and the
  city stays paused.
- After a Reset the remembered values stay, because only opening the
  window replaces them. A later Cancel restores the same ones.
- "The budget was reset", "was changed" and "wasn't changed" are Tcl's own
  texts. The core never sends them, so they are not in the call log. The
  port may show them.

### Funding percentages round down twice

`sim FireFund 29` stores `29 / 100.0` in a `float`. Reading it back,
`(int)(firePercent * 100.0)`, gives 28. Of the 101 values, 50 come back
one lower. Cancel and Reset restore what was read back, so **cancelling an
untouched budget can lower a fund by 1%**, and doing it again can lower it
further (71 goes to 70, 69, then 68). The port keeps this, and
it is in the bug register (BUG-004). `SetFireFund` and the others must be
paired with getters that truncate the same way.

The original's sliders add an echo: when the update reports a percentage
that differs from the slider, the slider moves and sends its new value
back. **The port and the reference have no echo.** In the original's own
build, which computes in x87 registers, the echo turned a 29 into a 28 as
soon as it was set. In the reference's arithmetic (SSE, PORT_PLAN's
choice) only 53 and 59 would move. The tax slider's echo sends the same
rate again, which changes nothing but queues one more screen update.

## 4. The end of a scenario

`DoScenarioScore` (`s_msg.c`) runs once, when `ScoreWait` runs out: 30
years for Dullsville, 10 for Bern, Detroit and Rio, 5 for the rest.

- **Winning** sends message -100, which becomes `UIShowPicture 100`. The
  notice holds the city until it is dismissed, then play goes on with no
  end. `UIWinGame` is never called: nothing calls `DoWinGame`.
- **Losing** sends message -200, then calls `UILoseGame`, which runs
  `Pause()`. The original asks one question with one answer, "Ok", and
  goes to the scenario picker. The port shows the losing screen, then its
  Start screen. The city can't be continued, as in the original. The
  original lets the player look around the paused city first; the port
  doesn't. `UIShowPicture 200` also arrives from the message, and the
  port shows one screen for both.

**For tests:** after winning, a scenario script runs 10 more game years
(7,680 frames). That covers the city living on after the
score. `ScoreType` keeps the scenario's number; what prevents a second
score is `ScoreWait` staying at 0 (`s_msg.c:81-85`).
After losing, only another game can follow. Without one the script ends:
`UILoseGame` has no scripted answer, so the result is `stopped no-pending-events`, and it must stop at the same frame
as the reference.

## 5. Starting, loading and saving

### The Start screen

The original's splash screen and scenario picker are replaced by the
port's title and Start screens. They call nothing in the core. Each choice
then makes the calls the original makes when it is started with `-s`, `-g`
or `-l`, which is also how every script starts:

| Choice | Command | Core calls, in order |
| --- | --- | --- |
| Scenario n | `UIStartScenario n` | `LoadScenario(n)`, then `UIPlayGame`. Then the Tcl shows the scenario's briefing, which calls nothing in the core. |
| New city | `UIPlayNewCity` | `sim Rand` for the map's seed, then `sim TreeLevel`, `LakeLevel`, `CurveLevel`, `CreateIsland` (all -1), `GenerateSomeCity(seed)`, `CityName`, `GameLevel`, then `UIPlayGame` |
| Load a city | `LoadCity`, then `UIStartLoad` | `LoadCity(file)`, then `UIPlayGame` |

`UIPlayGame` is: `Resume()`, speed 3, `SetAutoGoto(1)`, the priority's
delay and skips, the view updates, `SetNeedRest(10)`. `headless.tcl` gives
the exact list, which the port follows.

The picker of the original generates a city to show behind it. The port
doesn't, because nothing would show it.

**A second game** makes the same calls, on whatever state the first game
left, as in the original. The scripts in `tests/scripts/m6` test it with the
`start` event (`docs/SCRIPT_FORMAT.md`, section 4).

### Loading

- **The port checks first.** It reads the whole file into memory and
  checks its length (and for a save, its checksum, M8). Only then does it
  call `LoadCity` or `LoadScenario`. `LoadScenario` ignores read errors in
  the original, so a bad disc read must be caught here too.
- If the check fails, the port shows a message and calls nothing in the
  core. From the menu, the current city goes on.
- `UIDidntLoadCity` is therefore not reached. Its seam is kept, and does
  what the original does (`FillMap(0)`, then the map update), so that the
  function tests can compare it.
- `UIDidLoadCity` runs `UIPlayGame` again when a city is loaded during
  play, as in the original. The game restarts at speed 3 even if it was
  paused.

### Saving

`UIDidSaveCity` and `UIDidntSaveCity` only report. `UISaveCityAs` opens the
save screen. None of them changes the core. The save format, the slots and
the file name the core logs for each are M8's, with the `save` and `load`
script events.

## 6. Speeds

The menu sets the original's Priority, as `SetPriority` does
(2677-2700), and Pause is `TogglePause`:

| Menu | `sim Delay` (us) | `sim Skips` | On the 3DO |
| --- | --- | --- | --- |
| Super Fast | 5 | 500 | As fast as it can |
| Fast | 5,000 | 20 | As fast as it can |
| Normal | 25,000 | 0 | 40 frames a second |
| Slow | 100,000 | 0 | 10 frames a second |
| Super Slow | 500,000 | 0 | 2 frames a second |
| Pause | | | Stopped |

- `TogglePause` always resumes at speed 3, as in the original.
- **A frame is never less than 50,000 us after the last while `NeedRest`
  or `ShakeNow` is set** (`w_tk.c:605-618`; TIMEBASE, section 2). That
  halves Normal's rate for 10 frames after play starts, for 5 after each
  tool input, and during an earthquake. The reference does this, and the
  port must too, because the spacing is state.
- Speeds 1 and 2 are not offered. The original has no menu for them.
- **Real time decides when a frame runs, never its virtual time**
  (`docs/TIMEBASE.md`, section 5). Frames are due on the virtual clock and
  the screen shows the latest one at 60 Hz. If the console falls behind,
  the game slows down and the result stays the same. At most 3 frames of
  lateness are carried over; the rest is forgotten.
- Skips also decides how often the original updates its views. That is
  core state, and the core follows it at every speed. What the 3DO draws
  is up to the platform.

## 7. Tools, views and auto-goto

**Tools.** A press is `ToolMode 1`, the tool, then `NeedRest 5`. A drag and
a release also set `NeedRest 5`, and a release ends with `UpdateMaps` and
`UpdateEditors`. `EditorToolDown`, `EditorToolDrag` and `EditorToolUp`
(2508-2556) give the order, and `headless.tcl` mirrors it. The port makes
the same calls for a button press, a step while held, and a release. Every
editor command ends with `Kick()`.

**The core always has two views**: one editor and one map, always visible.
How many there are, and whether each updates in a frame, is simulation
state, because updating a view animates tiles and draws random numbers
while the screen shakes. Where they look is not: the camera belongs to the
platform (FUNCTION_MAP, `HandleAutoGoto`; `tests/STATE_MANIFEST`).

The reference's editor is 256x256 pixels, so a script pans before it uses a
tool outside that area. The port has no such limit and makes no extra call.
The result is the same, because the tool queues a screen update of its own
and a batch has only one (section 2).

**Nothing redraws through the core.** The platform draws from the core's
arrays and never calls `DoUpdateEditor` or `DoUpdateMap` to refresh the
screen, because they animate tiles. Dismissing a screen calls nothing.

**Auto-goto** has two switches in the original. `autoGo` decides whether a
message goes looking for its place. The editor's own switch decides
whether that editor moves, and it starts **off** (`weditor.tcl:521`). The
menu's Auto-Goto entry sets the editor's. So `UIAutoGoto x y` does this:

- If the editor's switch is on: `UpdateMaps`, which queues a screen update
  and so can change the city. The 3DO moves its own view to tile x, y in
  whatever way suits it.
- If it is off: nothing.

The original's camera glides there and calls `UIDidStopPan` when it stops,
which plays a skid sound. That call comes from the camera, not the core.
The reference's camera doesn't glide, so the call is never in the log.

**Multiplayer, voting, chalk sharing, `DoPendTool`** and the overlay for
pending tools are left out. The game has one player, and `sim Players` is
always 1.

## 8. Disasters

The menu's "I guess so" runs the disaster's command once, between frames.
The monster picks its place with `Rand(120)`, then `Rand(100)`, from the
simulation's generator, before `MakeMonster`. An earthquake shakes for
3,000 ms of virtual time. Frames are at least 50 ms apart while it does
(section 6), so that is about 60 frames at Normal, not 120.

## 9. Messages, notices and sound

- The core logs a message by its text and a notice by its number. The
  port's own wording (notice 39, `docs/INTERFACE.md`) is platform data and
  doesn't show in the log.
- The Messages and Notices options are checked inside the seam, as the Tcl
  does. The call is made and logged either way.
- Sounds change nothing in the core, with one exception. A monster's roar
  evaluates `MonsterSpeed`, which is `Rand(40) + 70` from the simulation's
  generator, at the moment of the call. The seam must draw that number
  even if no sample plays (FUNCTION_MAP, finding 1).

## 10. The call log

- A UI call is logged when the core makes it, with the same text as the
  original's `Eval`. Calls the platform or a seam makes back into the core
  (`Pause()`, `SetTaxRate`) are not logged, but the UI calls those cause
  are.
- `UIStartMicropolis` carries two paths. The port logs the reference's:
  `UIStartMicropolis {ref/micropolis-activity} {ref/micropolis-activity/res/} {}`.
- The first call logged is the start script's own, which the original also
  makes through `Eval`. The port logs the reference's:
  `source ref/patches/headless/headless.tcl`.
- A city is named in the log by the name the reference uses for the same
  file. Bundled cities are `cities/<name>.cty`. Saves are for M8.

## 11. Every UI command

"None" means the seam calls nothing in the core. The 3DO column says what
the player gets.

| Command | Calls into the core | On the 3DO |
| --- | --- | --- |
| `UINewGame` | `OldBudget` to 0, `InitGame`, `EraseOverlay`, the views' starting values, the idle queue, `UpdateMaps` | |
| `UIStartScenario`, `UIPlayNewCity`, `UIStartLoad` | Section 5 | The game starts |
| `UIReallyStartGame` | None | Title and Start screens |
| `UIDidLoadScenario` | None | |
| `UIDidLoadCity` | `UIPlayGame`, during play | |
| `UIDidntLoadCity` | `FillMap(0)`, `UpdateMaps`; not reached (section 5) | A message |
| `UIDidGenerateNewCity` | `sim Update` | |
| `UIDidSaveCity`, `UIDidntSaveCity` | None | A message |
| `UISaveCityAs` | None | Save screen |
| `UIShowBudgetAndWait` | Section 3 | Budget screen |
| `UIUpdateBudget`, `UISetBudget`, `UISetBudgetValues` | None | Budget screen's figures |
| `UILoseGame` | `Pause()` | Losing screen |
| `UIWinGame` | None; never called | |
| `UIShowPicture` | None | A notice |
| `UIPopUpMessage`, `UISetMessage` | None | Bottom bar |
| `UIAutoGoto` | Section 7 | The map moves there |
| `UIEarthQuake` | None | The map shakes |
| `DropFireBombs` | `FireBomb` now, then at 300, 600 and 900 ms of virtual time | |
| `DoPendTool` | Not reached with one player | |
| `UIDidTool...` | None | The tool's sound |
| `UIShowZoneStatus` | None | Query screen |
| `UISetToolState`, `UISetMapState` | None | |
| `UISetDate`, `UISetFunds`, `UISetDemand`, `UISetCityName` | None | HUD |
| `UISetGameLevel` | None, but the level is kept: `UIPlayNewCity` starts the city at it | Menu |
| `UISetOptions`, `UISetSpeed` | None | Menu |
| `UISetEvaluation` | None | Evaluation screen |
| `UIMakeSound`, `UIMakeSoundOn`, `UIStartSound` | None, but for the monster's `Rand` (section 9) | Sound |
| `UIInitializeSound`, `UIShutDownSound`, `UIStopSound`, `UISoundOff` | None | Sound |

Not carried over: typed cheats and the "heat" toy, voting, and the
original's help pages.

## 12. Script events

`docs/SCRIPT_FORMAT.md` reserves these. They get these meanings:

| Event | Meaning |
| --- | --- |
| `budget open` | New. The menu's Budget entry. |
| `fund road`, `fire` or `police`, 0 to 100 | One slider step |
| `budget continue`, `reset`, `cancel` | Section 3 |

- `fund` and the three answers need the budget open. Otherwise they are a
  script error.
- While it is open, only `fund`, `tax`, `option autobudget` and the answers
  are allowed, because the port's screen offers nothing else.
- A frame can't start while it is open, so the answer carries the frame it
  opened at.
- An optional header line, `answer budget continue` or `answer budget
  cancel`, answers any budget that the script's events leave open at that
  frame. Long runs need it: a city that runs short of money turns
  auto-budget off by itself.

## 13. What the reference changed for this

Done in the reference PR that followed this spec. `tests/harness/dialogs.py`
checks it in CI.

1. `UIAutoGoto` (`headless.tcl`) used to do nothing, on the grounds that
   editors start with auto-goto off. But the `option autogoto 1` event
   turns it on, and then the original updates the maps. `smoke-city` has
   the option on until frame 600, so its golden trace changes. The other
   two scripts' traces don't.
2. The camera's glide, and so `UIDidStopPan`, is left out (section 7).
3. The `fund` and `budget` events and the `answer budget` header line work,
   in `mps.c`, `driver.c` and `headless.tcl`. After `UILoseGame`, any event
   is a script error.

Added on 2026-12-22, when the port's own runner first ran:

4. `UISetGameLevel` (`headless.tcl`) keeps the level, as the original's
   does (`micropolis.tcl:5134`). Before, `start generate 2` and `3` both
   started at level 1. No golden trace changes.

## 14. Checked against the original GUI game

The original was built by `spike/guipace`, run on a virtual display and
driven through its own procedures on 2026-12-12, with every `sim` command
printed. City: `haight.cty`.

| Checked | Seen |
| --- | --- |
| Opening the budget | `UpdateBudget` (the window), `Pause`, `UpdateBudget`, `UpdateBudgetWindow`; speed 0 |
| Fire funding to 29 | `FireFund 29`, then the echo's `FireFund 28`; reads back 28 |
| Tax to 9 | `TaxRate 9` twice, the second from the echo |
| Continue | `Resume`; speed 3 again, tax and funding kept |
| Cancel | `RoadFund`, `FireFund`, `PoliceFund`, `TaxRate` with the old values, `Resume` |
| Left alone for 33 s | The same calls as Cancel |
| Loading a missing file while paused | `Fill 0`, `UpdateMaps`; funds, tax and speed unchanged |
| `UILoseGame` | `Pause`; `TogglePause` can't restart the city |
| Going on to the picker | `Pause`, then a new city is generated; funds 20,000 |

`UIAutoGoto` with the editor's switch on was read from the source and
tried in the headless reference, not in the GUI game. Winning was read
from the source only.

## 15. Known differences from the original

All follow from the choices above. The traces can't show them, because the
reference makes the same choices.

1. No budget countdown.
2. The city holds behind screens, and timers hold with it.
3. No slider echoes: a fund can settle up to 1% higher than it did in the
   original, and some extra screen updates (tile animation steps) are
   missing.
4. Several inputs between two frames share one screen update. The original
   could fit one in after each.
5. Frames are exactly `delay` apart, or 50 ms where section 6 says so. The
   original added its own run time.
6. A damaged save leaves the current city alone.
7. The losing city can't be looked at after the losing screen, and the
   picker's background city isn't generated.
