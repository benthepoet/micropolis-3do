# Function map

Every function and global the pinned source compiles, and whether the
port keeps it. `CLAUDE.md` porting rule 6 and PORT_PLAN's coverage
checklist both work from this file.

**This file is generated.** The decisions are in
`tools/fmap/classes.txt`; the facts (what calls what, what writes what)
are read from the reference's own gcc -O0 object files. To change the
map, edit `classes.txt` and run, after `make -C ref/build`:

    container/run.sh python3 tools/fmap/fmap.py

CI runs `fmap.py check`, which fails if this file is out of date or if a
rule below is broken.

## Classes

| Class | Meaning |
| --- | --- |
| core | Ported line for line into `core/`. Touches nothing outside it. |
| split | Ported into `core/`, and reaches the platform through the named seams in `core/platform_api.h`. |
| platform | Not ported. The 3DO layer does this job its own way. |
| out | Not ported, and nothing replaces it. The note says why. PORT_PLAN's three tags count this as platform. |

Rules the check enforces:

1. Every function has exactly one class.
2. A core function calls only core and split functions, and C string and
   character functions.
3. Everything a split function reaches outside the core is covered by a
   named seam, and a function that reaches nothing outside isn't split.
   The map names each function of the original that a seam replaces, so
   none can drop out of the port unseen.
4. A function that isn't ported writes no core global, unless
   `classes.txt` says why that is harmless.

Rule 4 sees direct stores and stores into arrays by name (`Map[x][y] =`).
It does not see a store through some other pointer, such as a sprite, a
view, or a map row held in a local variable, so it is a lower bound: a
review of the platform rows still matters. `tools/fmap/plant.sh` runs in
CI and shows that each rule fails when it is broken.

`g_cam.c`, `w_cam.c` and `w_net.c` compile to nothing here (`CAM` and
`NET` are off), so they have no rows. `w_print.c` (printing a city) has
none either: neither the original's makefile nor the reference builds it.

## How the seams work

- **`UI...`, `DoPendTool` and `DropFireBombs`** are the Tcl commands the
  original sends its interface. The seam has the command's name and
  arguments, and is called at the point where the original calls `Eval`.
  The text building before it (`sprintf`, `makeDollarDecimalStr`) is
  core code, because the call log records the finished text. Where a
  command names a window, the seam takes the view.
- **Some of those commands call back into the simulation.** Their Tcl
  runs `sim ...` commands that change state: `UINewGame`,
  `UIDidGenerateNewCity`, `UIStartScenario`, `UIShowBudgetAndWait`,
  `UILoseGame`, `DropFireBombs` and others. What each does is
  `docs/STUB_SPEC.md`'s job, not a free choice of the platform layer.
- **`Clock...`** is the virtual clock and its timers and idle queue
  (TIMEBASE section 3), never the 3DO's clock.
- **`Set...`** replace `sim` commands that write a global directly. The
  interface and the scripts call them, so they run from platform to
  core.
- **`DrawEditor` and `DrawMap`** may draw anything or nothing. The state
  changes in `DoUpdateEditor` and `DoUpdateMap` stay in the core and run
  every frame, drawn or not.

The signatures are settled with STUB_SPEC; this file fixes the names and
the places they are called from.

## Findings

1. **A monster's roar steps the generator.** A monster appearing, and
   its later roars, run `MakeSound("city", "Monster -speed
   [MonsterSpeed]")` (`s_msg.c:343`, `w_sprite.c:1005`). Tcl evaluates
   the brackets, and `MonsterSpeed` (`res/micropolis.tcl:1027`) calls
   `sim Rand 40`. So with sound on, each roar is a generator call, which
   the port must make at the same point.
2. **Every load, scenario and new city runs `UINewGame`**
   (`InitWillStuff`, `DoNewGame`). It calls `sim InitGame`, resets the
   editor and map views, then runs `update` and `sim UpdateMaps`
   (`res/micropolis.tcl:5201`). The port must make the same calls.
3. Writing this map showed that the headless reference skipped both. It
   mirrors them now (`ref/patches/README.md`, "New game and the
   monster's roar"). Golden traces made from the `ref-1` tag predate
   that and need regenerating from a new tag.
4. **Tcl steps the simulation's generator in three places.** The port's
   interface must make the same calls in the same order:

   | Tcl | When | Calls | Headless reference |
   | --- | --- | --- | --- |
   | `UIMakeMonster` (`micropolis.tcl:4933`) | Monster chosen from the disaster menu | `Rand 120`, then `Rand 100`; the results are not used | Mirrored |
   | `UIGenerateNewCity` (`micropolis.tcl:4835`) | New city | `Rand16()` once, for the city's seed | Mirrored |
   | `MonsterSpeed` (`micropolis.tcl:1027`) | A monster's roar, with sound on | `Rand 40` | Mirrored |

   `ExplosionPitch` and `HonkPitch` would too, but nothing calls them.
5. **The number of views is a simulation input.** During an earthquake
   every editor view and every map view that passes its skip and
   visibility tests makes `2 x ShakeNow` `Rand(16)` calls
   (`w_editor.c:906`, `w_map.c:397`). The reference has one editor view
   and one map view, both always visible (`ref/patches/README.md`,
   "Display views"), and the core must keep exactly those two, whatever
   the 3DO shows. `ditherMap` and `FindXDisplay` also call `Rand`, but
   only on a black-and-white display and when a colour can't be
   allocated; the reference does neither.
6. **A failed load clears the map.** `UIDidntLoadCity`
   (`micropolis.tcl:5192`) runs `sim Fill 0` and `sim UpdateMaps`. The
   core keeps this as `FillMap`. The port checks a file before loading
   it, so play never gets there (STUB_SPEC, section 5).
7. **Setting commands run extra updates.** `Kick` queues `DelayedUpdate`,
   which runs a whole `sim_update` outside a frame: messages, the date
   and tile animation. Most `sim` commands call it.
8. **Nothing may redraw through the update functions between frames.**
   `DisplayTileView` calls `DoUpdateEditor` when a mapped window needs
   repainting, so in the original game uncovering a window during an
   earthquake steps the generator. The reference has no mapped window
   and never does this; nor may the port.
9. **Dead code.** `random.c`, `FindPTele`, `GenerateBus`, `DoWinGame`,
   `_load_long`, `_save_long`, `ShutDownSound` and `DoPopUpMessage` are
   never reached. The ones in core files are ported anyway (rule 3 of
   CLAUDE.md: no cleanup); `random.c` is left out whole.

## Left out, for the owner to confirm

| What | Why |
| --- | --- |
| Typed cheats and tool hot keys (`doKeyDown`, `doKeyUp`) | The 3DO has no keyboard. Typing "fund" gives money and others start disasters. `ResetLastKeys` stays, because it clears `PunishCnt`, which is hashed. |
| The heat toy (`sim_heat`, `SimCmdHeat*`) | Only a typed cheat or the Tcl console reaches it. TIMEBASE section 1 already leaves it out. |
| Network voting on tools (`SimCmdPlayers`, `SimCmdVotes`) | One player. `Players` stays 1, so no tool waits for a vote. |

## Totals

| Class | Functions |
| --- | --- |
| core | 289 |
| split | 113 |
| platform | 299 |
| out | 62 |

449 globals and static tables: 363 core, 86 platform.

## Seams

Every function `core/platform_api.h` needs, and the split functions that call it.

| Seam | Called from |
| --- | --- |
| `ClockCancel` | DoEarthQuake, StopEarthquake, StopMicropolisTimer |
| `ClockIdle` | Kick, StartMicropolisTimer |
| `ClockIdleCancel` | StopMicropolisTimer |
| `ClockNow` | LoadCity, LoadScenario, GenerateSomeCity, sim_init, sim_update, GameStarted, TickCount |
| `ClockTimer` | DoEarthQuake, ReallyStartMicropolisTimer |
| `DebugPrint` | GetIndString |
| `DoPendTool` | DoPendTool |
| `DrawEditor` | DoUpdateEditor |
| `DrawGraphs` | DoSimInit, graphDoer |
| `DrawMap` | DoUpdateMap |
| `DropFireBombs` | DropFireBombs |
| `FileClose` | _load_file, saveFile |
| `FileError` | LoadCity, SaveCity, SaveCityAs |
| `FileOpen` | _load_file, saveFile |
| `FileRead` | _load_long, _load_short |
| `FileSize` | _load_file |
| `FileWrite` | _save_long, _save_short |
| `FillMap` | SimCmdFill |
| `InkAdd` | ChalkTo |
| `InkErase` | EraserTo |
| `InkStart` | ChalkStart |
| `MemAlloc` | LoadCity, SaveCityAs, GetIndString, SimCmdCityFileName, NewSprite, InitNewView, MakeNewSim |
| `MemAllocZero` | NewPtr |
| `MemFree` | LoadCity, LoadScenario, SaveCityAs, GenerateSomeCity, SimCmdCityFileName, DestroySprite |
| `PlatformInit` | sim_init |
| `ResetDynamicData` | SimCmdResetDynamic |
| `SeedValue` | RandomlySeedRand |
| `SetAutoBudget` | SimCmdAutoBudget |
| `SetAutoBulldoze` | SimCmdAutoBulldoze |
| `SetAutoGoto` | SimCmdAutoGoto |
| `SetCityFileName` | SimCmdCityFileName |
| `SetCreateIsland` | SimCmdCreateIsland |
| `SetCurveLevel` | SimCmdCurveLevel |
| `SetDelay` | SimCmdDelay |
| `SetDisasters` | SimCmdDisasters |
| `SetDoAnimation` | SimCmdDoAnimation |
| `SetDoMessages` | SimCmdDoMessages |
| `SetDoNotices` | SimCmdDoNotices |
| `SetDynamicData` | SimCmdDynamicData |
| `SetFireFund` | SimCmdFireFund |
| `SetFundsTo` | SimCmdFunds |
| `SetLakeLevel` | SimCmdLakeLevel |
| `SetNeedRest` | SimCmdNeedRest |
| `SetOverRide` | SimCmdOverRide |
| `SetPendingTool` | SimCmdPendingTool |
| `SetPendingX` | SimCmdPendingX |
| `SetPendingY` | SimCmdPendingY |
| `SetPoliceFund` | SimCmdPoliceFund |
| `SetRoadFund` | SimCmdRoadFund |
| `SetSkip` | SimCmdSkip |
| `SetSound` | SimCmdSound |
| `SetTaxRate` | SimCmdTaxRate |
| `SetTreeLevel` | SimCmdTreeLevel |
| `ShowFrame` | UpdateFlush |
| `StringData` | GetIndString |
| `UIAutoGoto` | DoAutoGoto |
| `UIDidGenerateNewCity` | GenerateSomeCity |
| `UIDidLoadCity` | DidLoadCity |
| `UIDidLoadScenario` | DidLoadScenario |
| `UIDidSaveCity` | DidSaveCity |
| `UIDidTool` | DidTool |
| `UIDidntLoadCity` | DidntLoadCity |
| `UIDidntSaveCity` | DidntSaveCity |
| `UIEarthQuake` | DoEarthQuake |
| `UIInitializeSound` | InitializeSound |
| `UILoseGame` | DoLoseGame |
| `UIMakeSound` | MakeSound |
| `UIMakeSoundOn` | MakeSoundOn |
| `UINewGame` | DoNewGame |
| `UIPlayNewCity` | DoPlayNewCity |
| `UIPopUpMessage` | DoPopUpMessage |
| `UIReallyStartGame` | DoReallyStartGame |
| `UISaveCityAs` | DoSaveCityAs |
| `UISetBudget` | SetBudget |
| `UISetBudgetValues` | SetBudgetValues |
| `UISetCityName` | setAnyCityName |
| `UISetDate` | updateDate |
| `UISetDemand` | SetDemand |
| `UISetEvaluation` | SetEvaluation |
| `UISetFunds` | ReallyUpdateFunds |
| `UISetGameLevel` | UpdateGameLevel |
| `UISetMapState` | DoSetMapState |
| `UISetMessage` | SetMessageField |
| `UISetOptions` | UpdateOptionsMenu |
| `UISetSpeed` | setSpeed |
| `UISetToolState` | DoSetWandState |
| `UIShowBudgetAndWait` | ShowBudgetWindowAndStartWaiting |
| `UIShowPicture` | DoShowPicture |
| `UIShowZoneStatus` | DoShowZoneStatus |
| `UIShutDownSound` | ShutDownSound |
| `UISoundOff` | SoundOff |
| `UIStartLoad` | DoStartLoad |
| `UIStartScenario` | DoStartScenario |
| `UIStartSound` | DoStartSound |
| `UIStopSound` | DoStopSound |
| `UIUpdateBudget` | UpdateBudget |
| `UIWinGame` | DoWinGame |
| `ViewInit` | InitNewView |
| `ViewPixel` | ToolDown, ToolDrag |
| `ViewRedraw` | InvalidateEditors, InvalidateMaps, RedrawEditors, RedrawMaps, EraserTo, DoSetMapState |
| `ViewRedrawCancel` | sim_update_editors |

## Checklist: functions to port

A row is ticked (a `done` line in `classes.txt`) when its function is in `core/` and passes the function-level comparison.

### Globals and data tables

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `initMapArrays` | s_alloc.c:150 | core |  |  |
| [x] | `NewPtr` | w_stubs.c:111 | split | `MemAllocZero` |  |
| [x] | `MakeNewSim` | w_x.c:254 | split | `MemAlloc` |  |
| [x] | `InitNewView` | w_x.c:504 | split | `MemAlloc`, `ViewInit` | the core keeps the view fields it reads; the rest is X11; the seam replaces FindXDisplay, IncRefDisplay, GetPixmaps, DoResizeView |

### Random number generator

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `sim_rand` | rand.c:44 | core |  |  |
| [x] | `sim_srand` | rand.c:51 | core |  |  |
| [x] | `Rand` | s_sim.c:1195 | core |  |  |
| [x] | `Rand16` | s_sim.c:1209 | core |  |  |
| [x] | `Rand16Signed` | s_sim.c:1216 | core |  |  |
| [x] | `RandomlySeedRand` | s_sim.c:1227 | split | `SeedValue` | the seed comes from the platform (or a script) instead of the clock |
| [x] | `SeedRand` | s_sim.c:1237 | core |  |  |

### Main loop and timebase

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [ ] | `InitWillStuff` | s_init.c:69 | core |  |  |
| [ ] | `ResetMapState` | s_init.c:134 | core |  |  |
| [ ] | `ResetEditorState` | s_init.c:144 | core |  |  |
| [x] | `SimFrame` | s_sim.c:90 | core |  |  |
| [x] | `Simulate` | s_sim.c:113 | core |  |  |
| [x] | `DoSimInit` | s_sim.c:207 | split | `DrawGraphs` | the seam replaces doAllGraphs |
| [x] | `InitSimMemory` | s_sim.c:295 | core |  |  |
| [x] | `SimLoadInit` | s_sim.c:333 | core |  |  |
| [x] | `SetCommonInits` | s_sim.c:398 | core |  |  |
| [x] | `SetValves` | s_sim.c:414 | core |  |  |
| [x] | `ClearCensus` | s_sim.c:524 | core |  |  |
| [x] | `TakeCensus` | s_sim.c:559 | core |  |  |
| [x] | `Take2Census` | s_sim.c:611 | core |  |  |
| [ ] | `sim_init` | sim.c:167 | split | `ClockNow`, `PlatformInit` | tkMustExit and signal_init are the process's business; the seam replaces initGraphs, setUpMapProcs, signal_init |
| [x] | `sim_update` | sim.c:249 | split | `ClockNow` |  |
| [x] | `sim_update_editors` | sim.c:270 | split | `ViewRedrawCancel` |  |
| [x] | `sim_update_maps` | sim.c:288 | core |  |  |
| [x] | `sim_update_graphs` | sim.c:322 | core |  |  |
| [x] | `sim_update_budgets` | sim.c:328 | core |  |  |
| [x] | `sim_update_evaluations` | sim.c:339 | core |  |  |
| [x] | `sim_loop` | sim.c:560 | core |  | without its heat_steps branch |
| [x] | `DoNewEditor` | w_editor.c:831 | core |  |  |
| [x] | `DoUpdateEditor` | w_editor.c:838 | split | `DrawEditor` | keeps the skip and visibility tests, animateTiles, and the shake: 2 x ShakeNow Rand(16) calls for every editor view that passes those tests, so the number of views is a simulation input; the seam replaces HandleAutoGoto, MemDrawBeegMapRect, WireDrawBeegMapRect, DrawOutside, DrawPending, DrawObjects, DrawOverlay, DrawCursor |
| [ ] | `InitGraphMax` | w_graph.c:571 | core |  | also sets negative history values to 0 |
| [x] | `DoNewMap` | w_map.c:335 | core |  |  |
| [x] | `DoUpdateMap` | w_map.c:343 | split | `DrawMap` | keeps the skip and visibility tests, and the shake: 2 x ShakeNow Rand(16) calls for every map view that passes them; the seam replaces MemDrawMap, WireDrawMap, DrawMapInk, DrawMapEditorViews |
| [x] | `TickCount` | w_stubs.c:100 | split | `ClockNow` |  |
| [ ] | `GameStarted` | w_stubs.c:120 | split | `ClockNow` |  |
| [ ] | `DoPlayNewCity` | w_stubs.c:153 | split | `UIPlayNewCity` |  |
| [ ] | `DoReallyStartGame` | w_stubs.c:159 | split | `UIReallyStartGame` |  |
| [ ] | `DoStartLoad` | w_stubs.c:165 | split | `UIStartLoad` |  |
| [ ] | `DoStartScenario` | w_stubs.c:171 | split | `UIStartScenario` |  |
| [ ] | `InitGame` | w_stubs.c:186 | core |  |  |
| [x] | `MicropolisTimerProc` | w_tk.c:581 | core |  |  |
| [x] | `ReallyStartMicropolisTimer` | w_tk.c:600 | split | `ClockTimer` | the 50 ms rest applies whenever a display exists |
| [x] | `StartMicropolisTimer` | w_tk.c:632 | split | `ClockIdle` |  |
| [x] | `StopMicropolisTimer` | w_tk.c:643 | split | `ClockIdleCancel`, `ClockCancel` |  |
| [x] | `DelayedUpdate` | w_tk.c:671 | core |  | runs a whole sim_update outside a frame, so Kick changes state |
| [x] | `Kick` | w_tk.c:680 | split | `ClockIdle` |  |
| [x] | `StopEarthquake` | w_tk.c:690 | split | `ClockCancel` |  |
| [x] | `DoEarthQuake` | w_tk.c:700 | split | `UIEarthQuake`, `ClockCancel`, `ClockTimer` |  |
| [x] | `Pause` | w_util.c:124 | core |  |  |
| [x] | `Resume` | w_util.c:134 | core |  |  |
| [x] | `setSpeed` | w_util.c:143 | split | `UISetSpeed` |  |
| [x] | `setSkips` | w_util.c:170 | core |  |  |
| [x] | `SetGameLevelFunds` | w_util.c:177 | core |  |  |
| [x] | `SetGameLevel` | w_util.c:197 | core |  |  |
| [x] | `UpdateGameLevel` | w_util.c:204 | split | `UISetGameLevel` |  |
| [x] | `setCityName` | w_util.c:213 | core |  |  |
| [x] | `setAnyCityName` | w_util.c:226 | split | `UISetCityName` |  |
| [x] | `SetYear` | w_util.c:236 | core |  |  |
| [x] | `CurrentYear` | w_util.c:250 | core |  |  |
| [ ] | `DoNewGame` | w_util.c:269 | split | `UINewGame` |  |
| [x] | `UpdateFlush` | w_x.c:151 | split | `ShowFrame` | counts sim_skip down |

### Map scan

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `DoNilPower` | s_sim.c:238 | core |  |  |
| [x] | `MapScan` | s_sim.c:695 | core |  | optimised, not line for line (docs/OPTIMIZATIONS.md) |
| [x] | `DoRail` | s_sim.c:747 | core |  |  |
| [x] | `DoRadTile` | s_sim.c:765 | core |  |  |
| [x] | `DoRoad` | s_sim.c:772 | core |  |  |
| [x] | `DoBridge` | s_sim.c:813 | core |  |  |
| [x] | `GetBoatDis` | s_sim.c:898 | core |  |  |
| [x] | `DoFire` | s_sim.c:921 | core |  |  |
| [x] | `FireZone` | s_sim.c:958 | core |  |  |
| [x] | `RepairZone` | s_sim.c:988 | core |  |  |
| [x] | `DoSPZone` | s_sim.c:1014 | core |  |  |
| [x] | `DrawStadium` | s_sim.c:1120 | core |  |  |
| [x] | `DoAirport` | s_sim.c:1133 | core |  |  |
| [x] | `CoalSmoke` | s_sim.c:1145 | core |  |  |
| [x] | `DoMeltdown` | s_sim.c:1159 | core |  |  |

### Zones

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `DoZone` | s_zone.c:68 | core |  |  |
| [x] | `DoHospChur` | s_zone.c:97 | core |  |  |
| [x] | `SetSmoke` | s_zone.c:121 | core |  |  |
| [x] | `DoIndustrial` | s_zone.c:161 | core |  |  |
| [x] | `DoCommercial` | s_zone.c:192 | core |  |  |
| [x] | `DoResidential` | s_zone.c:230 | core |  |  |
| [x] | `MakeHosp` | s_zone.c:272 | core |  |  |
| [x] | `GetCRVal` | s_zone.c:287 | core |  |  |
| [x] | `DoResIn` | s_zone.c:300 | core |  |  |
| [x] | `DoComIn` | s_zone.c:327 | core |  |  |
| [x] | `DoIndIn` | s_zone.c:342 | core |  |  |
| [x] | `IncROG` | s_zone.c:351 | core |  |  |
| [x] | `DoResOut` | s_zone.c:357 | core |  |  |
| [x] | `DoComOut` | s_zone.c:400 | core |  |  |
| [x] | `DoIndOut` | s_zone.c:414 | core |  |  |
| [x] | `RZPop` | s_zone.c:428 | core |  |  |
| [x] | `CZPop` | s_zone.c:437 | core |  |  |
| [x] | `IZPop` | s_zone.c:447 | core |  |  |
| [x] | `BuildHouse` | s_zone.c:457 | core |  |  |
| [x] | `ResPlop` | s_zone.c:490 | core |  |  |
| [x] | `ComPlop` | s_zone.c:499 | core |  |  |
| [x] | `IndPlop` | s_zone.c:508 | core |  |  |
| [x] | `EvalLot` | s_zone.c:517 | core |  |  |
| [x] | `ZonePlop` | s_zone.c:541 | core |  |  |
| [x] | `EvalRes` | s_zone.c:569 | core |  |  |
| [x] | `EvalCom` | s_zone.c:588 | core |  |  |
| [x] | `EvalInd` | s_zone.c:598 | core |  |  |
| [x] | `DoFreePop` | s_zone.c:605 | core |  |  |
| [x] | `SetZPower` | s_zone.c:624 | core |  |  |

### Traffic

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `MakeTraf` | s_traf.c:77 | core |  |  |
| [x] | `SetTrafMem` | s_traf.c:109 | core |  |  |
| [x] | `PushPos` | s_traf.c:142 | core |  |  |
| [x] | `PullPos` | s_traf.c:151 | core |  |  |
| [x] | `FindPRoad` | s_traf.c:160 | core |  |  |
| [x] | `FindPTele` | s_traf.c:181 | core |  | never called |
| [x] | `TryDrive` | s_traf.c:202 | core |  | optimised, not line for line (docs/OPTIMIZATIONS.md) |
| [x] | `TryGo` | s_traf.c:224 | core |  |  |
| [x] | `GetFromMap` | s_traf.c:249 | core |  |  |
| [x] | `DriveDone` | s_traf.c:275 | core |  |  |
| [x] | `RoadTest` | s_traf.c:319 | core |  |  |

### Power

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `MoveMapSim` | s_power.c:74 | core |  |  |
| [x] | `TestForCond` | s_power.c:149 | core |  |  |
| [x] | `DoPowerScan` | s_power.c:186 | core |  | optimised, not line for line (docs/OPTIMIZATIONS.md) |
| [x] | `PushPowerStack` | s_power.c:233 | core |  |  |
| [x] | `PullPowerStack` | s_power.c:244 | core |  |  |

### Overlay scans

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `FireAnalysis` | s_scan.c:77 | core |  |  |
| [x] | `PopDenScan` | s_scan.c:93 | core |  | optimised, not line for line (docs/OPTIMIZATIONS.md) |
| [x] | `GetPDen` | s_scan.c:142 | core |  |  |
| [x] | `PTLScan` | s_scan.c:167 | core |  | optimised, not line for line (docs/OPTIMIZATIONS.md) |
| [x] | `GetPValue` | s_scan.c:257 | core |  |  |
| [x] | `GetDisCC` | s_scan.c:277 | core |  |  |
| [x] | `CrimeScan` | s_scan.c:300 | core |  |  |
| [x] | `SmoothTerrain` | s_scan.c:347 | core |  | optimised when not dithering, not line for line (docs/OPTIMIZATIONS.md) |
| [x] | `DoSmooth` | s_scan.c:381 | core |  | optimised when not dithering, not line for line (docs/OPTIMIZATIONS.md) |
| [x] | `DoSmooth2` | s_scan.c:428 | core |  | optimised when not dithering, not line for line (docs/OPTIMIZATIONS.md) |
| [x] | `ClrTemArray` | s_scan.c:475 | core |  | optimised, not line for line (docs/OPTIMIZATIONS.md) |
| [x] | `SmoothFSMap` | s_scan.c:487 | core |  |  |
| [x] | `SmoothPSMap` | s_scan.c:508 | core |  |  |
| [x] | `DistIntMarket` | s_scan.c:529 | core |  |  |
| [x] | `DecTrafficMem` | s_sim.c:256 | core |  |  |
| [x] | `DecROGMem` | s_sim.c:273 | core |  |  |

### Budget and funding

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `CollectTax` | s_sim.c:641 | core |  |  |
| [x] | `UpdateFundEffects` | s_sim.c:670 | core |  |  |
| [x] | `InitFundingLevel` | w_budget.c:80 | core |  |  |
| [x] | `DoBudget` | w_budget.c:93 | core |  |  |
| [x] | `DoBudgetFromMenu` | w_budget.c:99 | core |  |  |
| [x] | `DoBudgetNow` | w_budget.c:105 | core |  |  |
| [x] | `drawBudgetWindow` | w_budget.c:221 | core |  |  |
| [x] | `ReallyDrawBudgetWindow` | w_budget.c:227 | core |  |  |
| [x] | `drawCurrPercents` | w_budget.c:260 | core |  |  |
| [x] | `ReallyDrawCurrPercents` | w_budget.c:266 | core |  |  |
| [x] | `UpdateBudgetWindow` | w_budget.c:296 | core |  |  |
| [x] | `UpdateBudget` | w_budget.c:309 | split | `UIUpdateBudget` |  |
| [x] | `ShowBudgetWindowAndStartWaiting` | w_budget.c:317 | split | `UIShowBudgetAndWait` |  |
| [x] | `SetBudget` | w_budget.c:325 | split | `UISetBudget` |  |
| [x] | `SetBudgetValues` | w_budget.c:336 | split | `UISetBudgetValues` |  |
| [x] | `Spend` | w_stubs.c:85 | core |  |  |
| [x] | `SetFunds` | w_stubs.c:91 | core |  |  |
| [x] | `makeDollarDecimalStr` | w_util.c:67 | core |  |  |

### Evaluation

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `CityEvaluation` | s_eval.c:82 | core |  |  |
| [x] | `EvalInit` | s_eval.c:101 | core |  |  |
| [x] | `GetAssValue` | s_eval.c:123 | core |  |  |
| [x] | `DoPopNum` | s_eval.c:142 | core |  |  |
| [x] | `DoProblems` | s_eval.c:163 | core |  |  |
| [x] | `VoteProblems` | s_eval.c:201 | core |  |  |
| [x] | `AverageTrf` | s_eval.c:224 | core |  |  |
| [x] | `GetUnemployment` | s_eval.c:244 | core |  |  |
| [x] | `GetFire` | s_eval.c:263 | core |  |  |
| [x] | `GetScore` | s_eval.c:276 | core |  |  |
| [x] | `DoVotes` | s_eval.c:332 | core |  |  |
| [x] | `doScoreCard` | w_eval.c:80 | core |  |  |
| [x] | `ChangeEval` | w_eval.c:129 | core |  |  |
| [x] | `scoreDoer` | w_eval.c:135 | core |  |  |
| [x] | `SetEvaluation` | w_eval.c:144 | split | `UISetEvaluation` |  |

### Disasters

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `DoDisasters` | s_disast.c:74 | core |  |  |
| [x] | `ScenarioDisaster` | s_disast.c:118 | core |  |  |
| [x] | `MakeMeltdown` | s_disast.c:151 | core |  |  |
| [x] | `FireBomb` | s_disast.c:167 | core |  |  |
| [x] | `MakeEarthquake` | s_disast.c:178 | core |  |  |
| [x] | `SetFire` | s_disast.c:205 | core |  |  |
| [x] | `MakeFire` | s_disast.c:225 | core |  | the simulation never calls it; the interface does (w_keys.c, sim MakeFire) |
| [x] | `Vunerable` | s_disast.c:246 | core |  |  |
| [x] | `MakeFlood` | s_disast.c:260 | core |  |  |
| [x] | `DoFlood` | s_disast.c:293 | core |  |  |
| [x] | `DropFireBombs` | w_stubs.c:180 | split | `DropFireBombs` | the seam is the whole function; the Tcl it runs makes three more FireBomb calls on the clock (TIMEBASE section 3) |

### Sprites

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `NewSprite` | w_sprite.c:249 | split | `MemAlloc` |  |
| [x] | `InitSprite` | w_sprite.c:272 | core |  |  |
| [x] | `DestroyAllSprites` | w_sprite.c:384 | core |  |  |
| [x] | `DestroySprite` | w_sprite.c:394 | split | `MemFree` |  |
| [x] | `GetSprite` | w_sprite.c:425 | core |  |  |
| [x] | `MakeSprite` | w_sprite.c:438 | core |  |  |
| [x] | `MakeNewSprite` | w_sprite.c:452 | core |  |  |
| [x] | `GetChar` | w_sprite.c:510 | core |  |  |
| [x] | `TurnTo` | w_sprite.c:521 | core |  |  |
| [x] | `TryOther` | w_sprite.c:536 | core |  |  |
| [x] | `SpriteNotInBounds` | w_sprite.c:550 | core |  |  |
| [x] | `GetDir` | w_sprite.c:564 | core |  |  |
| [x] | `GetDis` | w_sprite.c:591 | core |  |  |
| [x] | `CheckSpriteCollision` | w_sprite.c:604 | core |  |  |
| [x] | `MoveObjects` | w_sprite.c:614 | core |  |  |
| [x] | `DoTrainSprite` | w_sprite.c:663 | core |  |  |
| [x] | `DoCopterSprite` | w_sprite.c:713 | core |  |  |
| [x] | `DoAirplaneSprite` | w_sprite.c:785 | core |  |  |
| [x] | `DoShipSprite` | w_sprite.c:836 | core |  |  |
| [x] | `MakeAirCrash` | w_sprite.c:913 | core |  | compiled empty (the pinned build defines NO_AIRCRASH) |
| [x] | `DoMonsterSprite` | w_sprite.c:930 | core |  |  |
| [x] | `DoTornadoSprite` | w_sprite.c:1066 | core |  |  |
| [x] | `DoExplosionSprite` | w_sprite.c:1117 | core |  |  |
| [x] | `DoBusSprite` | w_sprite.c:1144 | core |  |  |
| [x] | `CanDriveOn` | w_sprite.c:1346 | core |  |  |
| [x] | `ExplodeSprite` | w_sprite.c:1370 | core |  |  |
| [x] | `checkWet` | w_sprite.c:1415 | core |  |  |
| [x] | `Destroy` | w_sprite.c:1426 | core |  |  |
| [x] | `OFireZone` | w_sprite.c:1459 | core |  |  |
| [x] | `StartFire` | w_sprite.c:1483 | core |  |  |
| [x] | `GenerateTrain` | w_sprite.c:1501 | core |  |  |
| [x] | `GenerateBus` | w_sprite.c:1511 | core |  | never called |
| [x] | `GenerateShip` | w_sprite.c:1520 | core |  |  |
| [x] | `MakeShipHere` | w_sprite.c:1551 | core |  |  |
| [x] | `MakeMonster` | w_sprite.c:1557 | core |  |  |
| [x] | `MonsterHere` | w_sprite.c:1584 | core |  |  |
| [x] | `GenerateCopter` | w_sprite.c:1594 | core |  |  |
| [x] | `GeneratePlane` | w_sprite.c:1602 | core |  |  |
| [x] | `MakeTornado` | w_sprite.c:1610 | core |  |  |
| [x] | `MakeExplosion` | w_sprite.c:1628 | core |  |  |
| [x] | `MakeExplosionAt` | w_sprite.c:1637 | core |  |  |

### Tile animation

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `animateTiles` | g_ani.c:67 | core |  | optimised, not line for line (docs/OPTIMIZATIONS.md) |

### Tools

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `ConnecTile` | w_con.c:96 | core |  |  |
| [x] | `_LayDoze` | w_con.c:155 | core |  |  |
| [x] | `_LayRoad` | w_con.c:203 | core |  |  |
| [x] | `_LayRail` | w_con.c:309 | core |  |  |
| [x] | `_LayWire` | w_con.c:400 | core |  |  |
| [x] | `_FixZone` | w_con.c:497 | core |  |  |
| [x] | `_FixSingle` | w_con.c:521 | core |  |  |
| [x] | `setWandState` | w_tool.c:135 | core |  |  |
| [x] | `putDownPark` | w_tool.c:151 | core |  |  |
| [x] | `putDownNetwork` | w_tool.c:176 | core |  |  |
| [x] | `checkBigZone` | w_tool.c:201 | core |  |  |
| [x] | `tally` | w_tool.c:279 | core |  |  |
| [x] | `checkSize` | w_tool.c:296 | core |  |  |
| [x] | `check3x3border` | w_tool.c:315 | core |  |  |
| [x] | `check3x3` | w_tool.c:351 | core |  |  |
| [x] | `check4x4border` | w_tool.c:442 | core |  |  |
| [x] | `check4x4` | w_tool.c:483 | core |  |  |
| [x] | `check6x6border` | w_tool.c:577 | core |  |  |
| [x] | `check6x6` | w_tool.c:613 | core |  |  |
| [x] | `getDensityStr` | w_tool.c:732 | core |  |  |
| [x] | `doZoneStatus` | w_tool.c:769 | core |  |  |
| [x] | `DoShowZoneStatus` | w_tool.c:809 | split | `UIShowZoneStatus` |  |
| [x] | `put3x3Rubble` | w_tool.c:821 | core |  |  |
| [x] | `put4x4Rubble` | w_tool.c:843 | core |  |  |
| [x] | `put6x6Rubble` | w_tool.c:865 | core |  |  |
| [x] | `DidTool` | w_tool.c:886 | split | `UIDidTool` |  |
| [x] | `DoSetWandState` | w_tool.c:898 | split | `UISetToolState` |  |
| [x] | `query_tool` | w_tool.c:912 | core |  |  |
| [x] | `bulldozer_tool` | w_tool.c:926 | core |  |  |
| [x] | `road_tool` | w_tool.c:1007 | core |  |  |
| [x] | `rail_tool` | w_tool.c:1026 | core |  |  |
| [x] | `wire_tool` | w_tool.c:1045 | core |  |  |
| [x] | `park_tool` | w_tool.c:1064 | core |  |  |
| [x] | `residential_tool` | w_tool.c:1081 | core |  |  |
| [x] | `commercial_tool` | w_tool.c:1099 | core |  |  |
| [x] | `industrial_tool` | w_tool.c:1117 | core |  |  |
| [x] | `police_dept_tool` | w_tool.c:1135 | core |  |  |
| [x] | `fire_dept_tool` | w_tool.c:1153 | core |  |  |
| [x] | `stadium_tool` | w_tool.c:1171 | core |  |  |
| [x] | `coal_power_plant_tool` | w_tool.c:1189 | core |  |  |
| [x] | `nuclear_power_plant_tool` | w_tool.c:1207 | core |  |  |
| [x] | `seaport_tool` | w_tool.c:1225 | core |  |  |
| [x] | `airport_tool` | w_tool.c:1243 | core |  |  |
| [x] | `network_tool` | w_tool.c:1261 | core |  |  |
| [x] | `ChalkTool` | w_tool.c:1298 | core |  |  |
| [x] | `ChalkStart` | w_tool.c:1310 | split | `InkStart` | the seam replaces NewInk, StartInk |
| [x] | `ChalkTo` | w_tool.c:1329 | split | `InkAdd` | ink is never read by the simulation, but the chalk and eraser calls are in the call log; the seam replaces AddInk |
| [x] | `EraserTool` | w_tool.c:1382 | core |  |  |
| [x] | `InkInBox` | w_tool.c:1394 | core |  |  |
| [x] | `EraserStart` | w_tool.c:1428 | core |  |  |
| [x] | `EraserTo` | w_tool.c:1434 | split | `ViewRedraw`, `InkErase` | the seam replaces FreeInk |
| [x] | `do_tool` | w_tool.c:1466 | core |  |  |
| [x] | `current_tool` | w_tool.c:1539 | core |  |  |
| [x] | `DoTool` | w_tool.c:1545 | core |  |  |
| [x] | `ToolDown` | w_tool.c:1567 | split | `ViewPixel` | the seam replaces ViewToPixelCoords |
| [x] | `ToolUp` | w_tool.c:1595 | core |  |  |
| [x] | `ToolDrag` | w_tool.c:1605 | split | `ViewPixel` | the seam replaces ViewToPixelCoords |
| [x] | `DoPendTool` | w_tool.c:1688 | split | `DoPendTool` | the seam is the whole function; not reached with one player (STUB_SPEC, section 7) |

### Messages and scenario win/lose checks

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `SendMessages` | s_msg.c:75 | core |  |  |
| [x] | `CheckGrowth` | s_msg.c:189 | core |  |  |
| [x] | `DoScenarioScore` | s_msg.c:215 | core |  |  |
| [x] | `ClearMes` | s_msg.c:254 | core |  |  |
| [x] | `SendMes` | s_msg.c:265 | core |  |  |
| [x] | `SendMesAt` | s_msg.c:288 | core |  |  |
| [x] | `doMessage` | s_msg.c:297 | core |  |  |
| [x] | `DoAutoGoto` | s_msg.c:404 | split | `UIAutoGoto` |  |
| [x] | `SetMessageField` | s_msg.c:414 | split | `UISetMessage` |  |
| [x] | `DoShowPicture` | s_msg.c:428 | split | `UIShowPicture` |  |
| [x] | `DoLoseGame` | s_msg.c:437 | split | `UILoseGame` |  |
| [x] | `DoWinGame` | s_msg.c:443 | split | `UIWinGame` | never called; DoScenarioScore sends message -100 instead |
| [x] | `GetIndString` | w_resrc.c:165 | split | `MemAlloc`, `StringData`, `DebugPrint` | the text of messages, zone names and statuses; StringData is res/stri.* built into the disc |

### Terrain generator

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [ ] | `GenerateNewCity` | s_gen.c:82 | core |  |  |
| [ ] | `GenerateSomeCity` | s_gen.c:88 | split | `MemFree`, `ClockNow`, `UIDidGenerateNewCity` |  |
| [x] | `ERand` | s_gen.c:115 | core |  |  |
| [x] | `GenerateMap` | s_gen.c:127 | core |  |  |
| [x] | `ClearMap` | s_gen.c:157 | core |  |  |
| [x] | `ClearUnnatural` | s_gen.c:167 | core |  |  |
| [x] | `MakeNakedIsland` | s_gen.c:183 | core |  |  |
| [x] | `MakeIsland` | s_gen.c:218 | core |  |  |
| [x] | `MakeLakes` | s_gen.c:226 | core |  |  |
| [x] | `GetRandStart` | s_gen.c:252 | core |  |  |
| [x] | `MoveMap` | s_gen.c:261 | core |  |  |
| [x] | `TreeSplash` | s_gen.c:271 | core |  |  |
| [x] | `DoTrees` | s_gen.c:294 | core |  |  |
| [x] | `SmoothRiver` | s_gen.c:313 | core |  |  |
| [x] | `IsTree` | s_gen.c:349 | core |  |  |
| [x] | `SmoothTrees` | s_gen.c:358 | core |  |  |
| [x] | `DoRivers` | s_gen.c:396 | core |  |  |
| [x] | `DoBRiv` | s_gen.c:414 | core |  |  |
| [x] | `DoSRiv` | s_gen.c:439 | core |  |  |
| [x] | `PutOnMap` | s_gen.c:464 | core |  |  |
| [x] | `BRivPlop` | s_gen.c:486 | core |  |  |
| [x] | `SRivPlop` | s_gen.c:506 | core |  |  |
| [x] | `SmoothWater` | s_gen.c:523 | core |  |  |

### City file load and save

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [ ] | `_swap_shorts` | s_fileio.c:72 | core |  |  |
| [ ] | `_swap_longs` | s_fileio.c:86 | core |  |  |
| [ ] | `_half_swap_longs` | s_fileio.c:105 | core |  |  |
| [ ] | `_load_short` | s_fileio.c:123 | split | `FileRead` |  |
| [ ] | `_load_long` | s_fileio.c:135 | split | `FileRead` | never called |
| [ ] | `_save_short` | s_fileio.c:147 | split | `FileWrite` |  |
| [ ] | `_save_long` | s_fileio.c:162 | split | `FileWrite` | never called |
| [ ] | `_load_file` | s_fileio.c:178 | split | `FileOpen`, `FileSize`, `FileClose` |  |
| [ ] | `loadFile` | s_fileio.c:239 | core |  |  |
| [ ] | `saveFile` | s_fileio.c:311 | split | `FileOpen`, `FileClose` |  |
| [ ] | `LoadScenario` | s_fileio.c:377 | split | `MemFree`, `ClockNow` |  |
| [ ] | `DidLoadScenario` | s_fileio.c:472 | split | `UIDidLoadScenario` |  |
| [ ] | `LoadCity` | s_fileio.c:478 | split | `MemFree`, `MemAlloc`, `ClockNow`, `FileError` |  |
| [ ] | `DidLoadCity` | s_fileio.c:518 | split | `UIDidLoadCity` |  |
| [ ] | `DidntLoadCity` | s_fileio.c:524 | split | `UIDidntLoadCity` |  |
| [ ] | `SaveCity` | s_fileio.c:532 | split | `FileError` |  |
| [ ] | `DoSaveCityAs` | s_fileio.c:551 | split | `UISaveCityAs` |  |
| [ ] | `DidSaveCity` | s_fileio.c:557 | split | `UIDidSaveCity` |  |
| [ ] | `DidntSaveCity` | s_fileio.c:563 | split | `UIDidntSaveCity` |  |
| [ ] | `SaveCityAs` | s_fileio.c:571 | split | `MemFree`, `MemAlloc`, `FileError` |  |

### Display state the simulation keeps (heads, options, redraw flags)

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `ChangeCensus` | w_graph.c:523 | core |  |  |
| [x] | `graphDoer` | w_graph.c:530 | split | `DrawGraphs` | clears CensusChanged and NewGraph, which are hashed; the seam replaces doAllGraphs, EventuallyRedrawGraph |
| [x] | `InvalidateMaps` | w_tk.c:244 | split | `ViewRedraw` |  |
| [x] | `InvalidateEditors` | w_tk.c:258 | split | `ViewRedraw` |  |
| [x] | `RedrawMaps` | w_tk.c:272 | split | `ViewRedraw` |  |
| [x] | `RedrawEditors` | w_tk.c:286 | split | `ViewRedraw` |  |
| [x] | `DoUpdateHeads` | w_update.c:79 | core |  |  |
| [x] | `UpdateEditors` | w_update.c:88 | core |  |  |
| [x] | `UpdateMaps` | w_update.c:95 | core |  |  |
| [x] | `UpdateGraphs` | w_update.c:101 | core |  |  |
| [x] | `UpdateEvaluation` | w_update.c:107 | core |  |  |
| [x] | `UpdateHeads` | w_update.c:113 | core |  |  |
| [x] | `UpdateFunds` | w_update.c:120 | core |  |  |
| [x] | `ReallyUpdateFunds` | w_update.c:127 | split | `UISetFunds` | clamps TotalFunds to 0 when it is negative |
| [x] | `doTimeStuff` | w_update.c:150 | core |  |  |
| [x] | `updateDate` | w_update.c:158 | split | `UISetDate` | wraps the year at 1,000,000 and runs doMessage every frame |
| [x] | `showValves` | w_update.c:194 | core |  |  |
| [x] | `drawValve` | w_update.c:203 | core |  |  |
| [x] | `SetDemand` | w_update.c:230 | split | `UISetDemand` |  |
| [x] | `updateOptions` | w_update.c:240 | core |  |  |
| [x] | `UpdateOptionsMenu` | w_update.c:261 | split | `UISetOptions` |  |
| [x] | `DoSetMapState` | w_util.c:256 | split | `ViewRedraw`, `UISetMapState` |  |
| [x] | `DoPopUpMessage` | w_util.c:287 | split | `UIPopUpMessage` | never called |

### Sound calls

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [x] | `InitializeSound` | w_sound.c:72 | split | `UIInitializeSound` |  |
| [ ] | `ShutDownSound` | w_sound.c:84 | split | `UIShutDownSound` | never called |
| [x] | `MakeSound` | w_sound.c:93 | split | `UIMakeSound` |  |
| [x] | `MakeSoundOn` | w_sound.c:105 | split | `UIMakeSoundOn` |  |
| [ ] | `StartBulldozer` | w_sound.c:118 | core |  |  |
| [ ] | `StopBulldozer` | w_sound.c:129 | core |  |  |
| [ ] | `SoundOff` | w_sound.c:138 | split | `UISoundOff` |  |
| [ ] | `DoStartSound` | w_sound.c:146 | split | `UIStartSound` |  |
| [ ] | `DoStopSound` | w_sound.c:155 | split | `UIStopSound` |  |

### Settings and commands from the interface

| Done | Function | Where | Class | Seams | Note |
| --- | --- | --- | --- | --- | --- |
| [ ] | `ResetLastKeys` | w_keys.c:82 | core |  | clears PunishCnt, which is hashed |
| [x] | `SimCmdCreateIsland` | w_sim.c | split | `SetCreateIsland` |  |
| [x] | `SimCmdCurveLevel` | w_sim.c | split | `SetCurveLevel` |  |
| [x] | `SimCmdLakeLevel` | w_sim.c | split | `SetLakeLevel` |  |
| [x] | `SimCmdOverRide` | w_sim.c | split | `SetOverRide` |  |
| [x] | `SimCmdPendingTool` | w_sim.c | split | `SetPendingTool` |  |
| [x] | `SimCmdPendingX` | w_sim.c | split | `SetPendingX` |  |
| [x] | `SimCmdPendingY` | w_sim.c | split | `SetPendingY` |  |
| [x] | `SimCmdTreeLevel` | w_sim.c | split | `SetTreeLevel` |  |
| [ ] | `SimCmdCityFileName` | w_sim.c:197 | split | `MemFree`, `MemAlloc`, `SetCityFileName` |  |
| [x] | `SimCmdSkip` | w_sim.c:283 | split | `SetSkip` |  |
| [x] | `SimCmdDelay` | w_sim.c:305 | split | `SetDelay` |  |
| [x] | `SimCmdFunds` | w_sim.c:487 | split | `SetFundsTo` | writes TotalFunds without SetFunds |
| [x] | `SimCmdTaxRate` | w_sim.c:510 | split | `SetTaxRate` |  |
| [x] | `SimCmdFireFund` | w_sim.c:532 | split | `SetFireFund` |  |
| [x] | `SimCmdPoliceFund` | w_sim.c:555 | split | `SetPoliceFund` |  |
| [x] | `SimCmdRoadFund` | w_sim.c:578 | split | `SetRoadFund` |  |
| [x] | `SimCmdAutoBudget` | w_sim.c:621 | split | `SetAutoBudget` |  |
| [x] | `SimCmdAutoGoto` | w_sim.c:644 | split | `SetAutoGoto` |  |
| [x] | `SimCmdAutoBulldoze` | w_sim.c:666 | split | `SetAutoBulldoze` |  |
| [x] | `SimCmdDisasters` | w_sim.c:688 | split | `SetDisasters` |  |
| [x] | `SimCmdSound` | w_sim.c:710 | split | `SetSound` |  |
| [x] | `SimCmdFill` | w_sim.c:916 | split | `FillMap` | a failed city load fills the map with tile 0 through it (UIDidntLoadCity, res/micropolis.tcl:5192) |
| [x] | `SimCmdDynamicData` | w_sim.c:936 | split | `SetDynamicData` | sets NewMapFlags, which is hashed |
| [x] | `SimCmdResetDynamic` | w_sim.c:966 | split | `ResetDynamicData` |  |
| [x] | `SimCmdDoAnimation` | w_sim.c:1293 | split | `SetDoAnimation` |  |
| [x] | `SimCmdDoMessages` | w_sim.c:1314 | split | `SetDoMessages` |  |
| [x] | `SimCmdDoNotices` | w_sim.c:1335 | split | `SetDoNotices` |  |
| [x] | `SimCmdNeedRest` | w_sim.c:1466 | split | `SetNeedRest` |  |

## Functions not ported

| Function | Where | Class | Group | Note |
| --- | --- | --- | --- | --- |
| `drawBeegMaps` | g_bigmap.c:68 | platform | video |  |
| `MemDrawBeegMapRect` | g_bigmap.c:74 | platform | video |  |
| `WireDrawBeegMapRect` | g_bigmap.c:264 | platform | video |  |
| `GetCI` | g_map.c:105 | platform | video |  |
| `drawPopDensity` | g_map.c:115 | platform | video |  |
| `drawRateOfGrowth` | g_map.c:129 | platform | video |  |
| `drawTrafMap` | g_map.c:156 | platform | video |  |
| `drawPolMap` | g_map.c:172 | platform | video |  |
| `drawCrimeMap` | g_map.c:187 | platform | video |  |
| `drawLandMap` | g_map.c:202 | platform | video |  |
| `drawFireRadius` | g_map.c:217 | platform | video |  |
| `drawPoliceRadius` | g_map.c:232 | platform | video |  |
| `setUpMapProcs` | g_map.c:246 | platform | video |  |
| `MemDrawMap` | g_map.c:266 | platform | video |  |
| `ditherMap` | g_map.c:279 | platform | video | calls Rand, on black-and-white displays only |
| `maybeDrawRect` | g_map.c:350 | platform | video |  |
| `drawRect` | g_map.c:363 | platform | video |  |
| `MickGetHexa` | g_setup.c:202 | platform | video |  |
| `GetObjectXpms` | g_setup.c:212 | platform | video |  |
| `GetPixmaps` | g_setup.c:242 | platform | video |  |
| `GetViewTiles` | g_setup.c:289 | platform | video |  |
| `drawAll` | g_smmaps.c:178 | platform | video |  |
| `drawRes` | g_smmaps.c:185 | platform | video |  |
| `drawCom` | g_smmaps.c:194 | platform | video |  |
| `drawInd` | g_smmaps.c:204 | platform | video |  |
| `drawLilTransMap` | g_smmaps.c:216 | platform | video |  |
| `drawPower` | g_smmaps.c:233 | platform | video |  |
| `dynamicFilter` | g_smmaps.c:365 | platform | video |  |
| `drawDynamic` | g_smmaps.c:403 | platform | video |  |
| `sim_srandom` | random.c:195 | out | random | as sim_random |
| `sim_initstate` | random.c:234 | out | random | as sim_random |
| `sim_setstate` | random.c:297 | out | random | as sim_random |
| `sim_random` | random.c:350 | out | random | the file is unused: nothing outside it calls it; Rand() uses rand.c |
| `upstream_main` | sim.c | platform | glue | writes core state: the port's start-up sets Startup, StartupName and StartupGameLevel before sim_init |
| `sim_exit` | sim.c:100 | platform | glue |  |
| `sim_really_exit` | sim.c:107 | platform | glue |  |
| `env_init` | sim.c:133 | platform | glue |  |
| `SignalExitHandler` | sim.c:225 | platform | glue |  |
| `signal_init` | sim.c:239 | platform | glue |  |
| `sim_heat` | sim.c:410 | out | loop | the heat toy; no menu reaches it (TIMEBASE section 1) |
| `sim_timeout_loop` | sim.c:551 | out | loop | never called |
| `MatchArg` | sim.c:597 | platform | glue |  |
| `DisplaySimDate` | w_date.c:110 | platform | ui |  |
| `DestroySimDate` | w_date.c:133 | platform | ui |  |
| `EventuallyRedrawDate` | w_date.c:141 | platform | ui |  |
| `SimDateEventProc` | w_date.c:159 | platform | ui |  |
| `ComputeDateGeometry` | w_date.c:198 | platform | ui |  |
| `DateCmdconfigure` | w_date.c:238 | platform | ui |  |
| `DateCmdposition` | w_date.c:256 | platform | ui |  |
| `DateCmdsize` | w_date.c:274 | platform | ui |  |
| `DateCmdVisible` | w_date.c:296 | platform | ui |  |
| `DateCmdReset` | w_date.c:321 | platform | ui |  |
| `DateCmdSet` | w_date.c:340 | platform | ui |  |
| `DoDateCmd` | w_date.c:371 | platform | ui |  |
| `DateViewCmd` | w_date.c:397 | platform | ui |  |
| `ConfigureSimDate` | w_date.c:457 | platform | ui |  |
| `date_command_init` | w_date.c:475 | platform | ui |  |
| `InitNewDate` | w_date.c:495 | platform | ui |  |
| `DestroyDate` | w_date.c:540 | platform | ui |  |
| `DoResizeDate` | w_date.c:565 | platform | ui |  |
| `DoNewDate` | w_date.c:587 | platform | ui |  |
| `DoUpdateDate` | w_date.c:597 | platform | ui |  |
| `EditorCmdconfigure` | w_editor.c:73 | platform | video |  |
| `EditorCmdposition` | w_editor.c:91 | platform | video |  |
| `EditorCmdsize` | w_editor.c:107 | platform | video |  |
| `EditorCmdAutoGoto` | w_editor.c:129 | platform | video |  |
| `EditorCmdSound` | w_editor.c:148 | platform | video |  |
| `EditorCmdSkip` | w_editor.c:167 | platform | video |  |
| `EditorCmdUpdate` | w_editor.c:185 | platform | video |  |
| `EditorCmdPan` | w_editor.c:195 | platform | input |  |
| `EditorCmdToolConstrain` | w_editor.c:216 | platform | input |  |
| `EditorCmdToolState` | w_editor.c:238 | platform | input |  |
| `EditorCmdToolMode` | w_editor.c:256 | platform | input |  |
| `EditorCmdDoTool` | w_editor.c:274 | platform | input |  |
| `EditorCmdToolDown` | w_editor.c:295 | platform | input |  |
| `EditorCmdToolDrag` | w_editor.c:313 | platform | input |  |
| `EditorCmdToolUp` | w_editor.c:331 | platform | input |  |
| `EditorCmdPanStart` | w_editor.c:349 | platform | input |  |
| `EditorCmdPanTo` | w_editor.c:368 | platform | input |  |
| `EditorCmdPanBy` | w_editor.c:392 | platform | input |  |
| `EditorCmdTweakCursor` | w_editor.c:410 | platform | video |  |
| `EditorCmdVisible` | w_editor.c:420 | platform | video |  |
| `EditorCmdKeyDown` | w_editor.c:443 | platform | input |  |
| `EditorCmdKeyUp` | w_editor.c:455 | platform | input |  |
| `EditorCmdTileCoord` | w_editor.c:467 | platform | input |  |
| `EditorCmdChalkStart` | w_editor.c:489 | platform | input |  |
| `EditorCmdChalkTo` | w_editor.c:507 | platform | input |  |
| `EditorCmdAutoGoing` | w_editor.c:525 | platform | video |  |
| `EditorCmdAutoSpeed` | w_editor.c:548 | platform | video |  |
| `EditorCmdAutoGoal` | w_editor.c:570 | platform | video |  |
| `EditorCmdSU` | w_editor.c:600 | platform | video |  |
| `EditorCmdShowMe` | w_editor.c:622 | platform | video |  |
| `EditorCmdFollow` | w_editor.c:643 | platform | video |  |
| `EditorCmdShowOverlay` | w_editor.c:674 | platform | video |  |
| `EditorCmdOverlayMode` | w_editor.c:695 | platform | video |  |
| `EditorCmdDynamicFilter` | w_editor.c:716 | platform | video |  |
| `EditorCmdWriteJpeg` | w_editor.c:737 | out | glue | compiled out |
| `editor_command_init` | w_editor.c:752 | platform | video |  |
| `DoEditorCmd` | w_editor.c:802 | platform | video |  |
| `HandleAutoGoto` | w_editor.c:921 | platform | video | moves the view. It sets NewMap, but sim_update_maps clears that in the same frame; writes core state: NewMap, cleared again in the same sim_update |
| `DrawOutside` | w_editor.c:980 | platform | video |  |
| `DrawPending` | w_editor.c:1017 | platform | video |  |
| `DrawCursor` | w_editor.c:1081 | platform | video |  |
| `TimeElapsed` | w_editor.c:1409 | platform | video |  |
| `DrawOverlay` | w_editor.c:1426 | platform | video |  |
| `DrawTheOverlay` | w_editor.c:1515 | platform | video |  |
| `ClipTheOverlay` | w_editor.c:1558 | platform | video |  |
| `DisplaySimGraph` | w_graph.c:103 | platform | ui |  |
| `DestroySimGraph` | w_graph.c:128 | platform | ui |  |
| `EventuallyRedrawGraph` | w_graph.c:136 | platform | ui |  |
| `SimGraphEventProc` | w_graph.c:154 | platform | ui |  |
| `GraphCmdconfigure` | w_graph.c:192 | platform | ui |  |
| `GraphCmdposition` | w_graph.c:210 | platform | ui |  |
| `GraphCmdsize` | w_graph.c:228 | platform | ui |  |
| `GraphCmdVisible` | w_graph.c:250 | platform | ui |  |
| `GraphCmdRange` | w_graph.c:275 | platform | ui | writes core state: as DoNewGraph |
| `GraphCmdMask` | w_graph.c:301 | platform | ui | writes core state: as DoNewGraph |
| `DoGraphCmd` | w_graph.c:328 | platform | ui |  |
| `GraphViewCmd` | w_graph.c:354 | platform | ui |  |
| `ConfigureSimGraph` | w_graph.c:409 | platform | ui |  |
| `graph_command_init` | w_graph.c:437 | platform | ui |  |
| `drawMonth` | w_graph.c:459 | platform | ui |  |
| `doAllGraphs` | w_graph.c:474 | platform | ui |  |
| `initGraphs` | w_graph.c:550 | platform | ui |  |
| `InitNewGraph` | w_graph.c:607 | platform | ui |  |
| `DestroyGraph` | w_graph.c:644 | platform | ui |  |
| `DoResizeGraph` | w_graph.c:669 | platform | ui |  |
| `DoNewGraph` | w_graph.c:691 | platform | ui | writes core state: NewGraph, cleared by graphDoer in the next sim_update |
| `DoUpdateGraph` | w_graph.c:701 | platform | ui |  |
| `Tk_IntervalCmd` | w_inter.c:318 | platform | ui |  |
| `IntervalWidgetCmd` | w_inter.c:402 | platform | ui |  |
| `DestroyInterval` | w_inter.c:517 | platform | ui |  |
| `ConfigureInterval` | w_inter.c:574 | platform | ui |  |
| `ComputeIntervalGeometry` | w_inter.c:692 | platform | ui |  |
| `DisplayVerticalInterval` | w_inter.c:796 | platform | ui |  |
| `DisplayVerticalValue` | w_inter.c:955 | platform | ui |  |
| `DisplayHorizontalInterval` | w_inter.c:1010 | platform | ui |  |
| `DisplayHorizontalValue` | w_inter.c:1167 | platform | ui |  |
| `PixelToValue` | w_inter.c:1222 | platform | ui |  |
| `ValueToPixel` | w_inter.c:1290 | platform | ui |  |
| `IntervalEventProc` | w_inter.c:1330 | platform | ui |  |
| `IntervalMouseProc` | w_inter.c:1376 | platform | ui |  |
| `StartTrackInterval` | w_inter.c:1436 | platform | ui |  |
| `TrackInterval` | w_inter.c:1466 | platform | ui |  |
| `SetInterval` | w_inter.c:1510 | platform | ui |  |
| `NotifyInterval` | w_inter.c:1551 | platform | ui |  |
| `EventuallyRedrawInterval` | w_inter.c:1587 | platform | ui |  |
| `doKeyDown` | w_keys.c:94 | out | input | typed cheat codes and tool hot keys; the 3DO has no keyboard; writes core state: left out with the cheats |
| `doKeyUp` | w_keys.c:294 | out | input | as doKeyDown |
| `MapCmdconfigure` | w_map.c:74 | platform | video |  |
| `MapCmdposition` | w_map.c:91 | platform | video |  |
| `MapCmdsize` | w_map.c:106 | platform | video |  |
| `MapCmdMapState` | w_map.c:127 | platform | video |  |
| `MapCmdShowEditors` | w_map.c:148 | platform | video |  |
| `MapCmdPanStart` | w_map.c:168 | platform | video |  |
| `MapCmdPanTo` | w_map.c:211 | platform | video |  |
| `MapCmdVisible` | w_map.c:241 | platform | video |  |
| `MapCmdViewAt` | w_map.c:263 | platform | video |  |
| `map_command_init` | w_map.c:283 | platform | video |  |
| `DoMapCmd` | w_map.c:308 | platform | video |  |
| `DrawMapEditorViews` | w_map.c:420 | platform | video |  |
| `CompareColor` | w_map.c:484 | platform | video |  |
| `WireDrawMap` | w_map.c:494 | platform | video |  |
| `DrawMapInk` | w_map.c:573 | platform | video |  |
| `Tk_PieMenuCmd` | w_piem.c:392 | platform | ui |  |
| `PieMenuWidgetCmd` | w_piem.c:510 | platform | ui |  |
| `DestroyPieMenu` | w_piem.c:959 | platform | ui |  |
| `DestroyPieMenuEntry` | w_piem.c:1019 | platform | ui |  |
| `ConfigurePieMenu` | w_piem.c:1082 | platform | ui |  |
| `ConfigurePieMenuEntry` | w_piem.c:1177 | platform | ui |  |
| `ComputePieMenuGeometry` | w_piem.c:1306 | platform | ui |  |
| `DisplayPieMenu` | w_piem.c:1352 | platform | ui |  |
| `UpdatePieMenu` | w_piem.c:1417 | platform | ui |  |
| `UpdatePieMenuEntries` | w_piem.c:1431 | platform | ui |  |
| `GetPieMenuIndex` | w_piem.c:1516 | platform | ui |  |
| `PieMenuEventProc` | w_piem.c:1601 | platform | ui |  |
| `EventuallyRedrawPieMenu` | w_piem.c:1668 | platform | ui |  |
| `PopupPieMenu` | w_piem.c:1703 | platform | ui |  |
| `NowPopupPieMenu` | w_piem.c:1720 | platform | ui |  |
| `NeverPopupPieMenu` | w_piem.c:1728 | platform | ui |  |
| `EventuallyPopupPieMenu` | w_piem.c:1740 | platform | ui |  |
| `DeferPopupPieMenu` | w_piem.c:1757 | platform | ui |  |
| `UnpostSubPieMenu` | w_piem.c:1785 | platform | ui |  |
| `ActivatePieMenuEntry` | w_piem.c:1827 | platform | ui |  |
| `CalcPieMenuItem` | w_piem.c:1913 | platform | ui |  |
| `LayoutPieMenu` | w_piem.c:2075 | platform | ui |  |
| `ShapePieMenu` | w_piem.c:2305 | platform | ui |  |
| `GetResource` | w_resrc.c:86 | platform | glue |  |
| `ReleaseResource` | w_resrc.c:133 | out | glue | never called |
| `ResourceSize` | w_resrc.c:139 | platform | glue |  |
| `ResourceName` | w_resrc.c:148 | out | glue | never called |
| `ResourceID` | w_resrc.c:157 | out | glue | never called |
| `SimCmdBobHeight` | w_sim.c | out | settings |  |
| `SimCmdCityName` | w_sim.c | platform | settings |  |
| `SimCmdClearMap` | w_sim.c | platform | settings |  |
| `SimCmdClearUnnatural` | w_sim.c | platform | settings |  |
| `SimCmdDisplays` | w_sim.c | platform | settings |  |
| `SimCmdDoBudget` | w_sim.c | platform | settings |  |
| `SimCmdDoBudgetFromMenu` | w_sim.c | platform | settings |  |
| `SimCmdEraseOverlay` | w_sim.c | platform | settings |  |
| `SimCmdExpensive` | w_sim.c | out | settings | writes core state: no script or menu uses it; it stays 1000 |
| `SimCmdFireBomb` | w_sim.c | platform | settings |  |
| `SimCmdGameStarted` | w_sim.c | platform | settings |  |
| `SimCmdGenerateNewCity` | w_sim.c | platform | settings |  |
| `SimCmdGenerateSomeCity` | w_sim.c | platform | settings |  |
| `SimCmdInitGame` | w_sim.c | platform | settings |  |
| `SimCmdLoadCity` | w_sim.c | platform | settings |  |
| `SimCmdLoadScenario` | w_sim.c | platform | settings |  |
| `SimCmdMakeAirCrash` | w_sim.c | platform | settings |  |
| `SimCmdMakeEarthquake` | w_sim.c | platform | settings |  |
| `SimCmdMakeExplosion` | w_sim.c | platform | settings |  |
| `SimCmdMakeFire` | w_sim.c | platform | settings |  |
| `SimCmdMakeFlood` | w_sim.c | platform | settings |  |
| `SimCmdMakeMeltdown` | w_sim.c | platform | settings |  |
| `SimCmdMakeMonster` | w_sim.c | platform | settings |  |
| `SimCmdMakeTornado` | w_sim.c | platform | settings |  |
| `SimCmdPause` | w_sim.c | platform | settings |  |
| `SimCmdPlayers` | w_sim.c | out | settings | network voting on tools; the port has one player; writes core state: one player, so it stays 1 |
| `SimCmdReallyQuit` | w_sim.c | platform | settings |  |
| `SimCmdRedrawEditors` | w_sim.c | platform | settings |  |
| `SimCmdRedrawMaps` | w_sim.c | platform | settings |  |
| `SimCmdResume` | w_sim.c | platform | settings |  |
| `SimCmdSaveCity` | w_sim.c | platform | settings |  |
| `SimCmdSaveCityAs` | w_sim.c | platform | settings |  |
| `SimCmdSmoothRiver` | w_sim.c | platform | settings |  |
| `SimCmdSmoothTrees` | w_sim.c | platform | settings |  |
| `SimCmdSmoothWater` | w_sim.c | platform | settings |  |
| `SimCmdSoundOff` | w_sim.c | platform | settings |  |
| `SimCmdStartBulldozer` | w_sim.c | platform | settings |  |
| `SimCmdStopBulldozer` | w_sim.c | platform | settings |  |
| `SimCmdUpdateBudget` | w_sim.c | platform | settings |  |
| `SimCmdUpdateBudgetWindow` | w_sim.c | platform | settings |  |
| `SimCmdUpdateEditors` | w_sim.c | platform | settings |  |
| `SimCmdUpdateEvaluation` | w_sim.c | platform | settings |  |
| `SimCmdUpdateGraphs` | w_sim.c | platform | settings |  |
| `SimCmdUpdateHeads` | w_sim.c | platform | settings |  |
| `SimCmdUpdateMaps` | w_sim.c | platform | settings |  |
| `SimCmdVotes` | w_sim.c | out | settings | writes core state: one player |
| `SimCmdGameLevel` | w_sim.c:219 | platform | settings |  |
| `SimCmdSpeed` | w_sim.c:240 | platform | settings |  |
| `SimCmdSkips` | w_sim.c:261 | platform | settings |  |
| `SimCmdWorldX` | w_sim.c:326 | platform | settings |  |
| `SimCmdWorldY` | w_sim.c:339 | platform | settings |  |
| `SimCmdHeatSteps` | w_sim.c:352 | out | settings | with sim_heat; writes core state: left out with sim_heat |
| `SimCmdHeatFlow` | w_sim.c:373 | out | settings | writes core state: left out with sim_heat |
| `SimCmdHeatRule` | w_sim.c:393 | out | settings | writes core state: left out with sim_heat |
| `SimCmdYear` | w_sim.c:601 | platform | settings |  |
| `SimCmdFlush` | w_sim.c:732 | out | settings |  |
| `SimCmdFlushStyle` | w_sim.c:744 | out | settings |  |
| `SimCmdDonDither` | w_sim.c:765 | out | settings | writes core state: no script or menu uses it; it stays 0 |
| `SimCmdDoOverlay` | w_sim.c:786 | out | settings |  |
| `SimCmdMonsterGoal` | w_sim.c:807 | out | settings | no script or menu uses it |
| `SimCmdHelicopterGoal` | w_sim.c:836 | out | settings |  |
| `SimCmdMonsterDirection` | w_sim.c:865 | out | settings |  |
| `SimCmdTile` | w_sim.c:890 | out | settings | writes core state: no script or menu uses it |
| `SimCmdPerformance` | w_sim.c:979 | out | settings |  |
| `SimCmdCollapseMotion` | w_sim.c:993 | out | settings |  |
| `SimCmdUpdate` | w_sim.c:1013 | platform | settings |  |
| `SimCmdLandValue` | w_sim.c:1020 | platform | settings |  |
| `SimCmdTraffic` | w_sim.c:1033 | platform | settings |  |
| `SimCmdCrime` | w_sim.c:1046 | platform | settings |  |
| `SimCmdUnemployment` | w_sim.c:1059 | platform | settings |  |
| `SimCmdFires` | w_sim.c:1072 | platform | settings |  |
| `SimCmdPollution` | w_sim.c:1085 | platform | settings |  |
| `SimCmdPolMaxX` | w_sim.c:1098 | platform | settings |  |
| `SimCmdPolMaxY` | w_sim.c:1111 | platform | settings |  |
| `SimCmdTrafMaxX` | w_sim.c:1124 | platform | settings |  |
| `SimCmdTrafMaxY` | w_sim.c:1137 | platform | settings |  |
| `SimCmdMeltX` | w_sim.c:1150 | platform | settings |  |
| `SimCmdMeltY` | w_sim.c:1163 | platform | settings |  |
| `SimCmdCrimeMaxX` | w_sim.c:1176 | platform | settings |  |
| `SimCmdCrimeMaxY` | w_sim.c:1189 | platform | settings |  |
| `SimCmdCenterX` | w_sim.c:1202 | platform | settings |  |
| `SimCmdCenterY` | w_sim.c:1215 | platform | settings |  |
| `SimCmdFloodX` | w_sim.c:1228 | platform | settings |  |
| `SimCmdFloodY` | w_sim.c:1241 | platform | settings |  |
| `SimCmdCrashX` | w_sim.c:1254 | platform | settings |  |
| `SimCmdCrashY` | w_sim.c:1267 | platform | settings |  |
| `SimCmdDollars` | w_sim.c:1280 | platform | settings |  |
| `SimCmdRand` | w_sim.c:1356 | platform | settings | steps the simulation's generator. A new city and the monster menu entry call it from Tcl (Findings) |
| `SimCmdPlatform` | w_sim.c:1378 | platform | settings |  |
| `SimCmdVersion` | w_sim.c:1391 | platform | settings |  |
| `SimCmdOpenWebBrowser` | w_sim.c:1399 | out | settings |  |
| `SimCmdQuoteURL` | w_sim.c:1421 | out | settings |  |
| `SimCmdMultiPlayerMode` | w_sim.c:1486 | platform | settings |  |
| `SimCmdSugarMode` | w_sim.c:1501 | platform | settings |  |
| `SimCmdHasAirCrash` | w_sim.c:1516 | platform | settings |  |
| `SimCmd` | w_sim.c:1536 | platform | glue |  |
| `sim_command_init` | w_sim.c:1556 | platform | glue |  |
| `SpriteCmdExplode` | w_sprite.c | out | settings | no script or menu uses the per-sprite commands |
| `SpriteCmdaccel` | w_sprite.c | out | settings |  |
| `SpriteCmdcontrol` | w_sprite.c | out | settings |  |
| `SpriteCmdcount` | w_sprite.c | out | settings |  |
| `SpriteCmddest_x` | w_sprite.c | out | settings |  |
| `SpriteCmddest_y` | w_sprite.c | out | settings |  |
| `SpriteCmddir` | w_sprite.c | out | settings |  |
| `SpriteCmdflag` | w_sprite.c | out | settings |  |
| `SpriteCmdframe` | w_sprite.c | out | settings |  |
| `SpriteCmdheight` | w_sprite.c | out | settings |  |
| `SpriteCmdname` | w_sprite.c | out | settings |  |
| `SpriteCmdnew_dir` | w_sprite.c | out | settings |  |
| `SpriteCmdorig_x` | w_sprite.c | out | settings |  |
| `SpriteCmdorig_y` | w_sprite.c | out | settings |  |
| `SpriteCmdsound_count` | w_sprite.c | out | settings |  |
| `SpriteCmdspeed` | w_sprite.c | out | settings |  |
| `SpriteCmdstep` | w_sprite.c | out | settings |  |
| `SpriteCmdturn` | w_sprite.c | out | settings |  |
| `SpriteCmdtype` | w_sprite.c | out | settings |  |
| `SpriteCmdwidth` | w_sprite.c | out | settings |  |
| `SpriteCmdx` | w_sprite.c | out | settings |  |
| `SpriteCmdx_hot` | w_sprite.c | out | settings |  |
| `SpriteCmdx_offset` | w_sprite.c | out | settings |  |
| `SpriteCmdy` | w_sprite.c | out | settings |  |
| `SpriteCmdy_hot` | w_sprite.c | out | settings |  |
| `SpriteCmdy_offset` | w_sprite.c | out | settings |  |
| `DoSpriteCmd` | w_sprite.c:101 | platform | glue |  |
| `SpriteCmd` | w_sprite.c:127 | platform | glue |  |
| `SpriteCmdInit` | w_sprite.c:183 | out | settings |  |
| `sprite_command_init` | w_sprite.c:201 | platform | glue | writes core state: sets GlobalSprites to NULL, as C does at start |
| `DrawObjects` | w_sprite.c:461 | platform | video |  |
| `DrawSprite` | w_sprite.c:482 | platform | video |  |
| `ReallyQuit` | w_stubs.c:193 | platform | glue |  |
| `TileViewCmd` | w_tk.c:128 | platform | glue |  |
| `ConfigureTileView` | w_tk.c:224 | platform | glue |  |
| `DisplayTileView` | w_tk.c:301 | platform | glue | redraws a mapped window between frames. The reference has no mapped window, so the port must never run DoUpdateEditor or DoUpdateMap from here |
| `EventuallyRedrawView` | w_tk.c:337 | platform | glue |  |
| `CancelRedrawView` | w_tk.c:347 | platform | glue |  |
| `TileAutoScrollProc` | w_tk.c:357 | platform | glue |  |
| `TileViewEventProc` | w_tk.c:402 | platform | glue |  |
| `DestroyTileView` | w_tk.c:499 | platform | glue |  |
| `StdinProc` | w_tk.c:508 | platform | glue |  |
| `StructureProc` | w_tk.c:550 | platform | glue |  |
| `DelayedMap` | w_tk.c:559 | out | glue | never called |
| `DidStopPan` | w_tk.c:571 | platform | glue |  |
| `FixMicropolisTimer` | w_tk.c:662 | out | glue | never called |
| `StopToolkit` | w_tk.c:713 | platform | glue |  |
| `Eval` | w_tk.c:721 | platform | glue |  |
| `tk_main` | w_tk.c:735 | platform | glue | writes core state: sets `sim` from MakeNewSim; the port's start-up does the same |
| `DoGeneratedCityImage` | w_util.c:275 | out | ui | empty, and never called |
| `DoStartElmd` | w_util.c:281 | out | ui | empty, and never called |
| `ViewToTileCoords` | w_x.c:95 | platform | input |  |
| `ViewToPixelCoords` | w_x.c:123 | platform | input | the map pixel under the pointer; scripts record tools at this layer |
| `CatchXError` | w_x.c:208 | platform | video |  |
| `DoStopMicropolis` | w_x.c:219 | platform | video |  |
| `DoTimeoutListen` | w_x.c:247 | platform | video |  |
| `FindXDisplay` | w_x.c:273 | platform | video | calls Rand for each colour it cannot allocate; the port allocates none |
| `IncRefDisplay` | w_x.c:489 | platform | video |  |
| `DecRefDisplay` | w_x.c:495 | platform | video |  |
| `DestroyView` | w_x.c:618 | platform | video |  |
| `AllocPixels` | w_x.c:712 | platform | video |  |
| `DoResizeView` | w_x.c:726 | platform | video |  |
| `DoPanBy` | w_x.c:1250 | platform | video |  |
| `DoPanTo` | w_x.c:1256 | platform | video |  |
| `DoAdjustPan` | w_x.c:1276 | platform | video | every pan calls RedrawMaps, which sets sim_skip and each map view's skip to 0. The input layer must decide whether its pans do the same |
| `AllocTiles` | w_x.c:1394 | platform | video |  |
| `FreeTiles` | w_x.c:1425 | platform | video |  |
| `NewInk` | w_x.c:1448 | platform | video |  |
| `FreeInk` | w_x.c:1469 | platform | video |  |
| `StartInk` | w_x.c:1476 | platform | video |  |
| `AddInk` | w_x.c:1484 | platform | video |  |
| `EraseOverlay` | w_x.c:1555 | platform | video |  |

## Globals and static tables

A global is core when a ported function touches it. Statics inside a function are named with that function.

| Global | Where | Bytes | Class | Written by | Read by |
| --- | --- | --- | --- | --- | --- |
| `aniSynch` | g_ani.c | 1024 | core |  |  |
| `aniTile` | g_ani.c | 2048 | core |  | animateTiles |
| `valMap` | g_map.c:75 | 18 | platform |  | maybeDrawRect |
| `valGrayMap` | g_map.c:80 | 18 | platform |  | maybeDrawRect |
| `mapProcs` | g_map.c:86 | 60 | platform | setUpMapProcs | MemDrawMap |
| `gray25_bits` | g_setup.c:73 | 32 | platform |  | GetPixmaps |
| `gray50_bits` | g_setup.c:95 | 32 | platform |  | GetPixmaps |
| `gray75_bits` | g_setup.c:117 | 32 | platform |  | GetPixmaps |
| `vert_bits` | g_setup.c:138 | 32 | platform |  | GetPixmaps |
| `horiz_bits` | g_setup.c:160 | 32 | platform |  | GetPixmaps |
| `diag_bits` | g_setup.c:182 | 32 | platform |  | GetPixmaps |
| `DynamicData` | g_smmaps.c:65 | 128 | core | SimCmdDynamicData, SimCmdResetDynamic | dynamicFilter, SimCmdDynamicData |
| `ref_rand_next` | rand.c | 4 | core | sim_rand, sim_srand | sim_rand |
| `degrees` | random.c:117 | 20 | platform | sim_initstate | sim_setstate |
| `seps` | random.c:118 | 20 | platform |  | sim_setstate |
| `randtbl` | random.c:139 | 128 | platform |  |  |
| `fptr` | random.c:163 | 4 | platform | sim_random, sim_setstate, sim_srandom | sim_random |
| `rptr` | random.c:164 | 4 | platform | sim_random, sim_setstate, sim_srandom | sim_initstate, sim_random, sim_setstate |
| `state` | random.c:176 | 4 | platform | sim_initstate, sim_setstate | sim_initstate, sim_random, sim_setstate, sim_srandom |
| `rand_type` | random.c:177 | 4 | platform | sim_setstate | sim_initstate, sim_random, sim_setstate, sim_srandom |
| `rand_deg` | random.c:178 | 4 | platform | sim_initstate, sim_setstate | sim_initstate, sim_setstate, sim_srandom |
| `rand_sep` | random.c:179 | 4 | platform | sim_setstate | sim_setstate, sim_srandom |
| `end_ptr` | random.c:180 | 4 | platform | sim_initstate, sim_setstate | sim_random |
| `SMapX` | s_alloc.c:68 | 2 | core | MoveMapSim, PullPowerStack, TestForCond, PopDenScan and 5 more | DoFlood, DoPowerScan, MoveMapSim, PushPowerStack and 30 more |
| `SMapY` | s_alloc.c:68 | 2 | core | MoveMapSim, PullPowerStack, TestForCond, PopDenScan and 5 more | DoFlood, DoPowerScan, MoveMapSim, PushPowerStack and 30 more |
| `CChr` | s_alloc.c:69 | 2 | core | DoNilPower, MapScan, ZonePlop | DoRail, DoRoad, MapScan, SetZPower |
| `CChr9` | s_alloc.c:69 | 2 | core | MapScan | TestForCond, DoBridge, DoRail, DoRoad and 10 more |
| `FirePop` | s_alloc.c:71 | 2 | core | ClearCensus, MapScan | GetFire, MapScan |
| `RailTotal` | s_alloc.c:71 | 2 | core | ClearCensus, DoRail | GetAssValue, SendMessages, CollectTax, DoRail |
| `RoadTotal` | s_alloc.c:71 | 2 | core | ClearCensus, DoRoad | GetAssValue, SendMessages, CollectTax, DoRoad |
| `ComPop` | s_alloc.c:73 | 2 | core | ClearCensus, SimLoadInit, DoCommercial | DoPopNum, GetUnemployment, CheckGrowth, SendMessages and 4 more |
| `IndPop` | s_alloc.c:73 | 2 | core | ClearCensus, SimLoadInit, DoIndustrial | DoPopNum, GetUnemployment, CheckGrowth, SendMessages and 4 more |
| `LastTotalPop` | s_alloc.c:73 | 2 | core | SetValves |  |
| `ResPop` | s_alloc.c:73 | 2 | core | ClearCensus, SimLoadInit, DoResidential | DoPopNum, GetUnemployment, CheckGrowth, SendMessages and 4 more |
| `TotalPop` | s_alloc.c:73 | 2 | core | DoSimInit, InitSimMemory, SetValves | CityEvaluation, SendMessages, CollectTax, SetValves and 1 more |
| `ComZPop` | s_alloc.c:74 | 2 | core | ClearCensus, DoCommercial | SendMessages, DoCommercial |
| `IndZPop` | s_alloc.c:74 | 2 | core | ClearCensus, DoIndustrial | SendMessages, DoIndustrial |
| `ResZPop` | s_alloc.c:74 | 2 | core | ClearCensus, DoResidential | SendMessages, DoResidential |
| `TotalZPop` | s_alloc.c:74 | 2 | core | SendMessages | SendMessages |
| `ChurchPop` | s_alloc.c:75 | 2 | core | ClearCensus, DoHospChur | TakeCensus, DoHospChur |
| `HospPop` | s_alloc.c:75 | 2 | core | ClearCensus, DoHospChur | GetAssValue, TakeCensus, DoHospChur |
| `StadiumPop` | s_alloc.c:75 | 2 | core | ClearCensus, DoSPZone | GetAssValue, SendMessages, DoSPZone |
| `FireStPop` | s_alloc.c:76 | 2 | core | ClearCensus, DoSPZone | GetAssValue, SendMessages, CollectTax, DoSPZone |
| `PolicePop` | s_alloc.c:76 | 2 | core | ClearCensus, DoSPZone | GetAssValue, SendMessages, CollectTax, DoSPZone |
| `APortPop` | s_alloc.c:77 | 2 | core | ClearCensus, DoSPZone | GetAssValue, SendMessages, DoSPZone |
| `CoalPop` | s_alloc.c:77 | 2 | core | ClearCensus, DoSPZone | GetAssValue, SendMessages, DoPowerScan, DoSPZone |
| `NuclearPop` | s_alloc.c:77 | 2 | core | ClearCensus, DoSPZone | GetAssValue, SendMessages, DoPowerScan, DoSPZone |
| `PortPop` | s_alloc.c:77 | 2 | core | ClearCensus, DoSPZone | GetAssValue, SendMessages, DoSPZone |
| `NeedChurch` | s_alloc.c:79 | 2 | core | TakeCensus, MakeHosp | DoHospChur, MakeHosp |
| `NeedHosp` | s_alloc.c:79 | 2 | core | TakeCensus, MakeHosp | DoHospChur, MakeHosp |
| `CrimeAverage` | s_alloc.c:80 | 2 | core | CrimeScan, SimLoadInit | DoProblems, DoScenarioScore, SendMessages, SetValves and 2 more |
| `LVAverage` | s_alloc.c:80 | 2 | core | PTLScan, SimLoadInit | DoProblems, CollectTax, SetValves, SimCmdLandValue |
| `PolluteAverage` | s_alloc.c:80 | 2 | core | PTLScan, SimLoadInit | DoDisasters, DoProblems, SendMessages, SetValves and 2 more |
| `CityTime` | s_alloc.c:82 | 4 | core | LoadScenario, loadFile, GenerateSomeCity, SimLoadInit and 3 more | loadFile, saveFile, CheckGrowth, SendMessages and 8 more |
| `StartingYear` | s_alloc.c:83 | 2 | core | sim_init | DoUpdateGraph, updateDate, CurrentYear, SetYear |
| `Map` | s_alloc.c:85 | 480 | core | initMapArrays | animateTiles, MemDrawBeegMapRect, WireDrawBeegMapRect, drawAll and 78 more |
| `Res2HisMax` | s_alloc.c:87 | 2 | core | Take2Census, InitGraphMax | Take2Census, InitGraphMax, doAllGraphs |
| `ResHisMax` | s_alloc.c:87 | 2 | core | TakeCensus, InitGraphMax | TakeCensus, InitGraphMax, doAllGraphs |
| `Com2HisMax` | s_alloc.c:88 | 2 | core | Take2Census, InitGraphMax | Take2Census, InitGraphMax, doAllGraphs |
| `ComHisMax` | s_alloc.c:88 | 2 | core | TakeCensus, InitGraphMax | TakeCensus, InitGraphMax, doAllGraphs |
| `Ind2HisMax` | s_alloc.c:89 | 2 | core | Take2Census, InitGraphMax | Take2Census, InitGraphMax, doAllGraphs |
| `IndHisMax` | s_alloc.c:89 | 2 | core | TakeCensus, InitGraphMax | TakeCensus, InitGraphMax, doAllGraphs |
| `CensusChanged` | s_alloc.c:90 | 2 | core | ChangeCensus, graphDoer | graphDoer |
| `MessagePort` | s_alloc.c:92 | 2 | core | InitWillStuff, ClearMes, SendMes, doMessage and 1 more | SendMes, doMessage |
| `MesX` | s_alloc.c:93 | 2 | core | ClearMes, SendMes, SendMesAt, doMessage and 1 more | doMessage |
| `MesY` | s_alloc.c:93 | 2 | core | ClearMes, SendMes, SendMesAt, doMessage and 1 more | doMessage |
| `FireSpend` | s_alloc.c:95 | 4 | core | DoBudgetNow, SimCmdFireFund | UpdateFundEffects, DoBudgetNow |
| `PoliceSpend` | s_alloc.c:95 | 4 | core | DoBudgetNow, SimCmdPoliceFund | UpdateFundEffects, DoBudgetNow |
| `RoadSpend` | s_alloc.c:95 | 4 | core | DoBudgetNow, SimCmdRoadFund | UpdateFundEffects, DoBudgetNow |
| `FireFund` | s_alloc.c:96 | 4 | core | InitWillStuff, CollectTax | CollectTax, UpdateFundEffects, DoBudgetNow |
| `PoliceFund` | s_alloc.c:96 | 4 | core | InitWillStuff, CollectTax | CollectTax, UpdateFundEffects, DoBudgetNow |
| `RoadFund` | s_alloc.c:96 | 4 | core | InitWillStuff, CollectTax | CollectTax, UpdateFundEffects, DoBudgetNow |
| `FireEffect` | s_alloc.c:97 | 2 | core | InitWillStuff, CollectTax, SetCommonInits, SimLoadInit and 1 more | GetScore, SendMessages, DoSPZone |
| `PoliceEffect` | s_alloc.c:97 | 2 | core | InitWillStuff, CollectTax, SetCommonInits, SimLoadInit and 1 more | GetScore, SendMessages, DoSPZone |
| `RoadEffect` | s_alloc.c:97 | 2 | core | InitWillStuff, CollectTax, SetCommonInits, SimLoadInit and 1 more | GetScore, SendMessages, DoRail, DoRoad |
| `TaxFund` | s_alloc.c:98 | 4 | core | CollectTax, SetCommonInits | CollectTax, DoBudgetNow, ReallyDrawBudgetWindow |
| `CityTax` | s_alloc.c:99 | 2 | core | LoadScenario, loadFile, sim_init, SimCmdTaxRate | DoProblems, GetScore, loadFile, saveFile and 6 more |
| `TaxFlag` | s_alloc.c:99 | 2 | core | InitWillStuff, SetCommonInits | CollectTax |
| `tileSynch` | s_alloc.c:100 | 1 | core | sim_init |  |
| `PopDensity` | s_alloc.c:102 | 240 | core | initMapArrays | drawPopDensity, dynamicFilter, initMapArrays, InitWillStuff and 4 more |
| `TrfDensity` | s_alloc.c:103 | 240 | core | initMapArrays | drawTrafMap, dynamicFilter, AverageTrf, InitWillStuff and 5 more |
| `PollutionMem` | s_alloc.c:104 | 240 | core | initMapArrays | drawPolMap, dynamicFilter, InitWillStuff, PTLScan and 4 more |
| `LandValueMem` | s_alloc.c:105 | 240 | core | initMapArrays | drawLandMap, dynamicFilter, AverageTrf, InitWillStuff and 6 more |
| `CrimeMem` | s_alloc.c:106 | 240 | core | initMapArrays | drawCrimeMap, dynamicFilter, InitWillStuff, CrimeScan and 2 more |
| `tem` | s_alloc.c:107 | 240 | core | initMapArrays | ClrTemArray, DoSmooth, DoSmooth2, PTLScan and 1 more |
| `tem2` | s_alloc.c:108 | 240 | core | initMapArrays | DoSmooth, DoSmooth2, PopDenScan |
| `TerrainMem` | s_alloc.c:109 | 120 | core | initMapArrays | InitWillStuff, PTLScan, SmoothTerrain |
| `Qtem` | s_alloc.c:110 | 120 | core | initMapArrays | PTLScan, SmoothTerrain |
| `RateOGMem` | s_alloc.c:112 | 390 | core | InitWillStuff, DecROGMem, FireZone, IncROG and 1 more | drawRateOfGrowth, dynamicFilter, DecROGMem, FireZone and 3 more |
| `FireStMap` | s_alloc.c:113 | 390 | core | SmoothFSMap, ClearCensus, DoSPZone | FireAnalysis, SmoothFSMap, DoSPZone |
| `PoliceMap` | s_alloc.c:114 | 390 | core | InitWillStuff, SmoothPSMap, ClearCensus, DoSPZone | CrimeScan, SmoothPSMap, DoSPZone |
| `PoliceMapEffect` | s_alloc.c:115 | 390 | core | InitWillStuff, CrimeScan | drawPoliceRadius, dynamicFilter |
| `FireRate` | s_alloc.c:117 | 390 | core | InitWillStuff, FireAnalysis | drawFireRadius, dynamicFilter, DoFire |
| `ComRate` | s_alloc.c:118 | 390 | core | InitWillStuff, DistIntMarket | EvalCom |
| `STem` | s_alloc.c:119 | 390 | core | SmoothFSMap, SmoothPSMap | SmoothFSMap, SmoothPSMap |
| `terrainBase` | s_alloc.c:121 | 4 | core | initMapArrays | initMapArrays |
| `qTemBase` | s_alloc.c:122 | 4 | core | initMapArrays | initMapArrays |
| `tem1Base` | s_alloc.c:123 | 4 | core | initMapArrays | initMapArrays |
| `tem2Base` | s_alloc.c:124 | 4 | core | initMapArrays | initMapArrays |
| `popPtr` | s_alloc.c:126 | 4 | core | initMapArrays | initMapArrays |
| `trfPtr` | s_alloc.c:127 | 4 | core | initMapArrays | initMapArrays |
| `polPtr` | s_alloc.c:128 | 4 | core | initMapArrays | initMapArrays |
| `landPtr` | s_alloc.c:129 | 4 | core | initMapArrays | initMapArrays |
| `crimePtr` | s_alloc.c:130 | 4 | core | initMapArrays | initMapArrays |
| `auxPopPtr` | s_alloc.c:132 | 4 | core | initMapArrays | initMapArrays |
| `auxTrfPtr` | s_alloc.c:133 | 4 | core | initMapArrays | initMapArrays |
| `auxPolPtr` | s_alloc.c:134 | 4 | core | initMapArrays | initMapArrays |
| `auxLandPtr` | s_alloc.c:135 | 4 | core | initMapArrays | initMapArrays |
| `auxCrimePtr` | s_alloc.c:136 | 4 | core | initMapArrays | initMapArrays |
| `brettPtr` | s_alloc.c:137 | 4 | core | initMapArrays |  |
| `mapPtr` | s_alloc.c:139 | 4 | core | initMapArrays | initMapArrays |
| `ResHis` | s_alloc.c:140 | 4 | core | initMapArrays | _load_file, saveFile, InitSimMemory, SetValves and 4 more |
| `ComHis` | s_alloc.c:141 | 4 | core | initMapArrays | _load_file, saveFile, InitSimMemory, SetValves and 4 more |
| `IndHis` | s_alloc.c:142 | 4 | core | initMapArrays | _load_file, saveFile, InitSimMemory, SetValves and 4 more |
| `MoneyHis` | s_alloc.c:143 | 4 | core | initMapArrays | _load_file, saveFile, InitSimMemory, Take2Census and 2 more |
| `PollutionHis` | s_alloc.c:144 | 4 | core | initMapArrays | _load_file, saveFile, InitSimMemory, Take2Census and 2 more |
| `CrimeHis` | s_alloc.c:145 | 4 | core | initMapArrays | _load_file, saveFile, InitSimMemory, Take2Census and 2 more |
| `MiscHis` | s_alloc.c:146 | 4 | core | initMapArrays | _load_file, loadFile, saveFile, SetValves and 1 more |
| `PowerMap` | s_alloc.c:147 | 4 | core | initMapArrays | DoPowerScan, TestForCond, SimLoadInit, SetZPower |
| `ShakeNow` | s_disast.c:68 | 2 | core | DoEarthQuake, StopEarthquake | sim_update_maps, DoUpdateEditor, DoUpdateMap, DoEarthQuake and 1 more |
| `FloodCnt` | s_disast.c:69 | 2 | core | DoDisasters, MakeFlood | DoDisasters, DoFlood |
| `FloodX` | s_disast.c:70 | 2 | core | MakeFlood | SimCmdFloodX |
| `FloodY` | s_disast.c:70 | 2 | core | MakeFlood | SimCmdFloodY |
| `DisChance` (in DoDisasters) | s_disast.c | 6 | core |  | DoDisasters |
| `Dx` (in DoFlood) | s_disast.c | 8 | core |  | DoFlood |
| `Dx` (in MakeFlood) | s_disast.c | 8 | core |  | MakeFlood |
| `Dy` (in DoFlood) | s_disast.c | 8 | core |  | DoFlood |
| `Dy` (in MakeFlood) | s_disast.c | 8 | core |  | MakeFlood |
| `EvalValid` | s_eval.c:68 | 2 | core | CityEvaluation, EvalInit |  |
| `CityNo` | s_eval.c:69 | 2 | core | DoVotes, EvalInit | DoVotes, doScoreCard |
| `CityYes` | s_eval.c:69 | 2 | core | DoVotes, EvalInit | DoVotes, doScoreCard |
| `ProblemTable` | s_eval.c:70 | 20 | core | DoProblems | GetScore, VoteProblems |
| `ProblemTaken` | s_eval.c:71 | 20 | core | DoProblems | DoProblems |
| `ProblemVotes` | s_eval.c:72 | 20 | core | EvalInit, VoteProblems | DoProblems, VoteProblems, doScoreCard |
| `ProblemOrder` | s_eval.c:73 | 8 | core | DoProblems, EvalInit | doScoreCard |
| `CityPop` | s_eval.c:74 | 4 | core | DoPopNum, EvalInit, InitWillStuff | DoPopNum, GetScore, doScoreCard |
| `deltaCityPop` | s_eval.c:74 | 4 | core | DoPopNum, EvalInit | GetScore, doScoreCard |
| `CityAssValue` | s_eval.c:75 | 4 | core | EvalInit, GetAssValue | doScoreCard |
| `CityClass` | s_eval.c:76 | 2 | core | DoPopNum, EvalInit, SimLoadInit | DoPopNum, DoScenarioScore, SetValves, SimLoadInit and 1 more |
| `AverageCityScore` | s_eval.c:77 | 2 | core |  |  |
| `CityScore` | s_eval.c:77 | 2 | core | EvalInit, GetScore, InitWillStuff, SimLoadInit | DoVotes, GetScore, DoScenarioScore, SetValves and 2 more |
| `deltaCityScore` | s_eval.c:77 | 2 | core | EvalInit, GetScore | doScoreCard |
| `TrafficAverage` | s_eval.c:78 | 2 | core | AverageTrf | AverageTrf, DoScenarioScore, SendMessages |
| `MapX` | s_gen.c:74 | 2 | core | DoRivers, GetRandStart, MakeLakes, MakeNakedIsland and 2 more | DoBRiv, DoSRiv, MoveMap, PutOnMap and 1 more |
| `MapY` | s_gen.c:74 | 2 | core | DoRivers, GetRandStart, MakeLakes, MakeNakedIsland and 2 more | DoBRiv, DoSRiv, MoveMap, PutOnMap and 1 more |
| `XStart` | s_gen.c:74 | 2 | core | GetRandStart | DoRivers, GetRandStart |
| `YStart` | s_gen.c:74 | 2 | core | GetRandStart | DoRivers, GetRandStart |
| `Dir` | s_gen.c:75 | 2 | core | DoBRiv, DoRivers, DoSRiv | DoBRiv, DoSRiv |
| `LastDir` | s_gen.c:75 | 2 | core | DoRivers | DoBRiv, DoRivers, DoSRiv |
| `TreeLevel` | s_gen.c:76 | 4 | core | SimCmdTreeLevel | DoTrees, GenerateMap, TreeSplash, SimCmdTreeLevel |
| `LakeLevel` | s_gen.c:77 | 4 | core | SimCmdLakeLevel | GenerateMap, MakeLakes, SimCmdLakeLevel |
| `CurveLevel` | s_gen.c:78 | 4 | core | SimCmdCurveLevel | DoBRiv, DoSRiv, GenerateMap, SimCmdCurveLevel |
| `CreateIsland` | s_gen.c:79 | 4 | core | SimCmdCreateIsland | GenerateMap, SimCmdCreateIsland |
| `BRMatrix` (in BRivPlop) | s_gen.c | 162 | core |  | BRivPlop |
| `DX` (in SmoothTrees) | s_gen.c | 8 | core |  | SmoothTrees |
| `DX` (in SmoothRiver) | s_gen.c | 8 | core |  | SmoothRiver |
| `DY` (in SmoothTrees) | s_gen.c | 8 | core |  | SmoothTrees |
| `DY` (in SmoothRiver) | s_gen.c | 8 | core |  | SmoothRiver |
| `DirTab` (in MoveMap) | s_gen.c | 32 | core |  | MoveMap |
| `REdTab` (in SmoothRiver) | s_gen.c | 32 | core |  | SmoothRiver |
| `SRMatrix` (in SRivPlop) | s_gen.c | 72 | core |  | SRivPlop |
| `TEdTab` (in SmoothTrees) | s_gen.c | 32 | core |  | SmoothTrees |
| `LastCityPop` | s_msg.c:65 | 4 | core | CheckGrowth | CheckGrowth |
| `LastCategory` | s_msg.c:66 | 2 | core | CheckGrowth | CheckGrowth |
| `LastPicNum` | s_msg.c:67 | 2 | core | ClearMes, SendMes | SendMes |
| `autoGo` | s_msg.c:68 | 2 | core | loadFile, sim_init, SimCmdAutoGoto | saveFile, doMessage, SimCmdAutoGoto, updateOptions |
| `HaveLastMessage` | s_msg.c:69 | 2 | core | SetMessageField, sim_init | SetMessageField |
| `LastMessage` | s_msg.c:70 | 256 | core |  | SetMessageField |
| `PowerStackNum` | s_power.c:68 | 4 | core | PullPowerStack, PushPowerStack, ClearCensus, InitSimMemory | DoPowerScan, PullPowerStack, PushPowerStack |
| `PowerStackX` | s_power.c:69 | 3000 | core | PushPowerStack | PullPowerStack |
| `PowerStackY` | s_power.c:69 | 3000 | core | PushPowerStack | PullPowerStack |
| `MaxPower` | s_power.c:70 | 4 | core | DoPowerScan | DoPowerScan |
| `NumPower` | s_power.c:70 | 4 | core | DoPowerScan | DoPowerScan |
| `NewMap` | s_scan.c:68 | 2 | core | DoSimInit, sim_loop, sim_update_maps, HandleAutoGoto | sim_update_maps, DoUpdateMap |
| `NewMapFlags` | s_scan.c:69 | 30 | core | CrimeScan, FireAnalysis, PTLScan, PopDenScan and 4 more | CrimeScan, FireAnalysis, PTLScan, PopDenScan and 1 more |
| `CCx` | s_scan.c:70 | 2 | core | PopDenScan | MakeEarthquake, PopDenScan, SimCmdCenterX |
| `CCx2` | s_scan.c:70 | 2 | core | PopDenScan | GetDisCC |
| `CCy` | s_scan.c:70 | 2 | core | PopDenScan | MakeEarthquake, PopDenScan, SimCmdCenterY |
| `CCy2` | s_scan.c:70 | 2 | core | PopDenScan | GetDisCC |
| `PolMaxX` | s_scan.c:71 | 2 | core | PTLScan | SimCmdPolMaxX, InitSprite, MakeMonster |
| `PolMaxY` | s_scan.c:71 | 2 | core | PTLScan | SimCmdPolMaxY, InitSprite, MakeMonster |
| `CrimeMaxX` | s_scan.c:72 | 2 | core | CrimeScan | SimCmdCrimeMaxX |
| `CrimeMaxY` | s_scan.c:72 | 2 | core | CrimeScan | SimCmdCrimeMaxY |
| `DonDither` | s_scan.c:73 | 4 | core | SimCmdDonDither | DoSmooth, DoSmooth2, SmoothTerrain, SimCmdDonDither |
| `ValveFlag` | s_sim.c:68 | 2 | core | InitWillStuff, SetValves, UpdateHeads, showValves | UpdateHeads, showValves |
| `CrimeRamp` | s_sim.c:69 | 2 | core | InitSimMemory, SimLoadInit, TakeCensus | SetValves, TakeCensus |
| `PolluteRamp` | s_sim.c:69 | 2 | core | InitSimMemory, SimLoadInit, TakeCensus | SetValves, TakeCensus |
| `CValve` | s_sim.c:70 | 2 | core | InitSimMemory, SetValves, SimLoadInit | GetScore, SetValves, DoCommercial, drawValve |
| `IValve` | s_sim.c:70 | 2 | core | InitSimMemory, SetValves, SimLoadInit | GetScore, SetValves, DoIndustrial, drawValve |
| `RValve` | s_sim.c:70 | 2 | core | InitSimMemory, SetValves, SimLoadInit | GetScore, SetValves, DoResidential, drawValve |
| `ComCap` | s_sim.c:71 | 2 | core | SendMessages, InitSimMemory, SimLoadInit | GetScore, SetValves |
| `IndCap` | s_sim.c:71 | 2 | core | SendMessages, InitSimMemory, SimLoadInit | GetScore, SetValves |
| `ResCap` | s_sim.c:71 | 2 | core | SendMessages, InitSimMemory, SimLoadInit | GetScore, SetValves |
| `CashFlow` | s_sim.c:72 | 2 | core | CollectTax | TakeCensus |
| `EMarket` | s_sim.c:73 | 4 | core | InitSimMemory, SimLoadInit | SetValves, SimLoadInit |
| `DisasterEvent` | s_sim.c:74 | 2 | core | ScenarioDisaster, InitWillStuff, InitSimMemory, SimLoadInit | DoDisasters, ScenarioDisaster, SimLoadInit |
| `DisasterWait` | s_sim.c:75 | 2 | core | ScenarioDisaster, SimLoadInit | ScenarioDisaster |
| `ScoreType` | s_sim.c:76 | 2 | core | InitSimMemory, SimLoadInit | SendMessages |
| `ScoreWait` | s_sim.c:77 | 2 | core | SendMessages, SimLoadInit | SendMessages |
| `PwrdZCnt` | s_sim.c:78 | 2 | core | ClearCensus, DoZone | GetScore, SendMessages, DoZone |
| `unPwrdZCnt` | s_sim.c:79 | 2 | core | ClearCensus, DoZone | GetScore, SendMessages, DoZone |
| `NewPower` | s_sim.c:80 | 2 | core | DoSimInit, InitSimMemory, Simulate | MapScan |
| `AvCityTax` | s_sim.c:81 | 2 | core | CollectTax, SimLoadInit, Simulate | CollectTax, Simulate |
| `Scycle` | s_sim.c:82 | 2 | core | DoSimInit, Simulate | Simulate |
| `Fcycle` | s_sim.c:83 | 2 | core | DoSimInit, SimFrame | SimFrame |
| `Spdcycle` | s_sim.c:84 | 2 | core | SimFrame | SimFrame |
| `DoInitialEval` | s_sim.c:85 | 2 | core | LoadScenario, loadFile, GenerateSomeCity, DoSimInit and 1 more | Simulate |
| `MeltX` | s_sim.c:86 | 2 | core | DoMeltdown | SimCmdMeltX |
| `MeltY` | s_sim.c:86 | 2 | core | DoMeltdown | SimCmdMeltY |
| `DX` (in DoFire) | s_sim.c | 8 | core |  | DoFire |
| `DY` (in DoFire) | s_sim.c | 8 | core |  | DoFire |
| `DenTab` (in DoRoad) | s_sim.c | 6 | core |  | DoRoad |
| `DisTab` (in SimLoadInit) | s_sim.c | 18 | core |  | SimLoadInit |
| `FLevels` (in CollectTax) | s_sim.c | 12 | core |  | CollectTax |
| `HBRTAB` (in DoBridge) | s_sim.c | 14 | core |  | DoBridge |
| `HBRTAB2` (in DoBridge) | s_sim.c | 14 | core |  | DoBridge |
| `HDx` (in DoBridge) | s_sim.c | 14 | core |  | DoBridge |
| `HDy` (in DoBridge) | s_sim.c | 14 | core |  | DoBridge |
| `MltdwnTab` (in DoSPZone) | s_sim.c | 6 | core |  | DoSPZone |
| `RLevels` (in CollectTax) | s_sim.c | 12 | core |  | CollectTax |
| `ScoreWaitTab` (in SimLoadInit) | s_sim.c | 18 | core |  | SimLoadInit |
| `SmTb` (in CoalSmoke) | s_sim.c | 8 | core |  | CoalSmoke |
| `SpdCri` (in Simulate) | s_sim.c | 8 | core |  | Simulate |
| `SpdFir` (in Simulate) | s_sim.c | 8 | core |  | Simulate |
| `SpdPop` (in Simulate) | s_sim.c | 8 | core |  | Simulate |
| `SpdPtl` (in Simulate) | s_sim.c | 8 | core |  | Simulate |
| `SpdPwr` (in Simulate) | s_sim.c | 8 | core |  | Simulate |
| `TaxTable` (in SetValves) | s_sim.c | 42 | core |  | SetValves |
| `VBRTAB` (in DoBridge) | s_sim.c | 14 | core |  | DoBridge |
| `VBRTAB2` (in DoBridge) | s_sim.c | 14 | core |  | DoBridge |
| `VDx` (in DoBridge) | s_sim.c | 14 | core |  | DoBridge |
| `VDy` (in DoBridge) | s_sim.c | 14 | core |  | DoBridge |
| `dx` (in CoalSmoke) | s_sim.c | 8 | core |  | CoalSmoke |
| `dy` (in CoalSmoke) | s_sim.c | 8 | core |  | CoalSmoke |
| `PosStackN` | s_traf.c:70 | 2 | core | MakeTraf, PullPos, PushPos, TryDrive | PullPos, PushPos, SetTrafMem, TryDrive |
| `SMapXStack` | s_traf.c:70 | 62 | core | PushPos | PullPos |
| `SMapYStack` | s_traf.c:70 | 62 | core | PushPos | PullPos |
| `LDir` | s_traf.c:71 | 2 | core | TryDrive, TryGo | TryGo |
| `Zsource` | s_traf.c:72 | 2 | core | MakeTraf | DriveDone |
| `TrafMaxX` | s_traf.c:73 | 2 | core | SetTrafMem | SetTrafMem, SimCmdTrafMaxX |
| `TrafMaxY` | s_traf.c:73 | 2 | core | SetTrafMem | SetTrafMem, SimCmdTrafMaxY |
| `PerimX` (in FindPTele) | s_traf.c | 24 | core |  | FindPTele |
| `PerimX` (in FindPRoad) | s_traf.c | 24 | core |  | FindPRoad |
| `PerimY` (in FindPTele) | s_traf.c | 24 | core |  | FindPTele |
| `PerimY` (in FindPRoad) | s_traf.c | 24 | core |  | FindPRoad |
| `TARGH` (in DriveDone) | s_traf.c | 6 | core |  | DriveDone |
| `TARGL` (in DriveDone) | s_traf.c | 6 | core |  | DriveDone |
| `AniTabA` (in SetSmoke) | s_zone.c | 16 | core |  | SetSmoke |
| `AniTabB` (in SetSmoke) | s_zone.c | 16 | core |  | SetSmoke |
| `AniTabC` (in SetSmoke) | s_zone.c | 16 | core |  | SetSmoke |
| `AniTabD` (in SetSmoke) | s_zone.c | 16 | core |  | SetSmoke |
| `AniThis` (in SetSmoke) | s_zone.c | 16 | core |  | SetSmoke |
| `Brdr` (in DoResOut) | s_zone.c | 18 | core |  | DoResOut |
| `DX` (in EvalLot) | s_zone.c | 8 | core |  | EvalLot |
| `DX1` (in SetSmoke) | s_zone.c | 16 | core |  | SetSmoke |
| `DX2` (unused) | s_zone.c | 16 | core |  |  |
| `DY` (in EvalLot) | s_zone.c | 8 | core |  | EvalLot |
| `DY1` (in SetSmoke) | s_zone.c | 16 | core |  | SetSmoke |
| `DY2` (unused) | s_zone.c | 16 | core |  |  |
| `ZeX` (in BuildHouse) | s_zone.c | 18 | core |  | BuildHouse |
| `ZeY` (in BuildHouse) | s_zone.c | 18 | core |  | BuildHouse |
| `Zx` (in ZonePlop) | s_zone.c | 18 | core |  | ZonePlop |
| `Zy` (in ZonePlop) | s_zone.c | 18 | core |  | ZonePlop |
| `MicropolisVersion` | sim.c:67 | 4 | platform |  | upstream_main, SimCmdVersion |
| `sim` | sim.c:68 | 4 | core | tk_main | ResetEditorState, ResetMapState, GetBoatDis, sim_update_editors and 36 more |
| `sim_loops` | sim.c:69 | 4 | core | sim_init, sim_loop | sim_loop |
| `sim_delay` | sim.c:70 | 4 | core | SimCmdDelay | SimCmdDelay, ReallyStartMicropolisTimer |
| `sim_skips` | sim.c:71 | 4 | core | sim_init, InitGame, setSkips | sim_update_budgets, sim_update_evaluations, DoUpdateEditor, DoUpdateMap and 2 more |
| `sim_skip` | sim.c:72 | 4 | core | sim_init, SimCmdSkip, InitGame, DelayedUpdate and 9 more | sim_init, sim_update_budgets, sim_update_evaluations, DoUpdateEditor and 4 more |
| `sim_paused` | sim.c:73 | 4 | core | sim_init, InitGame, Pause, Resume | InitGame, Pause, Resume, setSpeed |
| `sim_paused_speed` | sim.c:74 | 4 | core | InitGame, Pause, setSpeed | InitGame, Resume |
| `sim_tty` | sim.c:75 | 4 | platform | upstream_main | StdinProc, tk_main |
| `heat_steps` | sim.c:79 | 4 | core | doKeyDown, SimCmdHeatSteps, InitGame | sim_loop, sim_update, DoUpdateEditor, SimCmdHeatSteps and 1 more |
| `heat_flow` | sim.c:80 | 4 | platform | doKeyDown, SimCmdHeatFlow | sim_heat, SimCmdHeatFlow |
| `heat_rule` | sim.c:81 | 4 | platform | doKeyDown, SimCmdHeatRule | sim_heat, SimCmdHeatRule |
| `heat_wrap` | sim.c:82 | 4 | platform |  | sim_heat |
| `beat_time` | sim.c:83 | 8 | core |  | sim_init |
| `last_now_time` | sim.c:83 | 8 | platform | env_init |  |
| `now_time` | sim.c:83 | 8 | core |  | env_init, sim_update, DrawPending |
| `start_time` | sim.c:83 | 8 | core |  | LoadCity, LoadScenario, GenerateSomeCity, sim_init and 1 more |
| `CityFileName` | sim.c:84 | 4 | core | LoadCity, LoadScenario, SaveCityAs, GenerateSomeCity and 1 more | LoadCity, LoadScenario, SaveCity, SaveCityAs and 2 more |
| `Startup` | sim.c:85 | 4 | core | upstream_main | upstream_main, GameStarted |
| `StartupGameLevel` | sim.c:86 | 4 | core | upstream_main | sim_init |
| `StartupName` | sim.c:87 | 4 | core | upstream_main, GameStarted | GameStarted |
| `WireMode` | sim.c:88 | 4 | platform | upstream_main | FindXDisplay |
| `MultiPlayerMode` | sim.c:89 | 4 | platform | upstream_main | SimCmdMultiPlayerMode |
| `SugarMode` | sim.c:90 | 4 | platform | upstream_main | SimCmdSugarMode |
| `TilesAnimated` | sim.c:91 | 4 | core | sim_update, DoUpdateEditor | DoUpdateEditor |
| `DoAnimation` | sim.c:92 | 4 | core | SimCmdDoAnimation | DoUpdateEditor, SimCmdDoAnimation, Destroy, put3x3Rubble and 3 more |
| `DoMessages` | sim.c:93 | 4 | core | SimCmdDoMessages | SimCmdDoMessages, updateOptions |
| `DoNotices` | sim.c:94 | 4 | core | SimCmdDoNotices | SimCmdDoNotices, updateOptions |
| `Displays` | sim.c:95 | 4 | platform | upstream_main | upstream_main, SimCmdDisplays |
| `FirstDisplay` | sim.c:96 | 4 | platform | upstream_main | upstream_main, tk_main |
| `ExitReturn` | sim.c:97 | 4 | platform | sim_exit, sim_init | upstream_main |
| `triedToBailOnce` | sim.c:222 | 4 | platform | SignalExitHandler | SignalExitHandler |
| `CellSrc` | sim.c:371 | 4 | platform | sim_heat | sim_heat |
| `CellDst` | sim.c:372 | 4 | platform | sim_heat | sim_heat |
| `a` (in sim_heat) | sim.c | 4 | platform | sim_heat | sim_heat |
| `roadPercent` | w_budget.c:65 | 4 | core | loadFile, DoBudgetNow, InitFundingLevel, SimCmdRoadFund | saveFile, DoBudgetNow, ReallyDrawCurrPercents, SetBudgetValues and 1 more |
| `policePercent` | w_budget.c:66 | 4 | core | loadFile, DoBudgetNow, InitFundingLevel, SimCmdPoliceFund | saveFile, DoBudgetNow, ReallyDrawCurrPercents, SetBudgetValues and 1 more |
| `firePercent` | w_budget.c:67 | 4 | core | loadFile, DoBudgetNow, InitFundingLevel, SimCmdFireFund | saveFile, DoBudgetNow, ReallyDrawCurrPercents, SetBudgetValues and 1 more |
| `roadValue` | w_budget.c:68 | 4 | core | DoBudgetNow, InitFundingLevel | DoBudgetNow, ReallyDrawBudgetWindow |
| `policeValue` | w_budget.c:69 | 4 | core | DoBudgetNow, InitFundingLevel | DoBudgetNow, ReallyDrawBudgetWindow |
| `fireValue` | w_budget.c:70 | 4 | core | DoBudgetNow, InitFundingLevel | DoBudgetNow, ReallyDrawBudgetWindow |
| `roadMaxValue` | w_budget.c:71 | 4 | core | DoBudgetNow | ReallyDrawCurrPercents, SimCmdRoadFund |
| `policeMaxValue` | w_budget.c:72 | 4 | core | DoBudgetNow | ReallyDrawCurrPercents, SimCmdPoliceFund |
| `fireMaxValue` | w_budget.c:73 | 4 | core | DoBudgetNow | ReallyDrawCurrPercents, SimCmdFireFund |
| `MustDrawCurrPercents` | w_budget.c:74 | 4 | core | UpdateBudgetWindow, drawCurrPercents | UpdateBudgetWindow |
| `MustDrawBudgetWindow` | w_budget.c:75 | 4 | core | UpdateBudgetWindow, drawBudgetWindow | UpdateBudgetWindow |
| `_RoadTable` | w_con.c:65 | 32 | core |  | _FixSingle |
| `_RailTable` | w_con.c:72 | 32 | core |  | _FixSingle |
| `_WireTable` | w_con.c:79 | 32 | core |  | _FixSingle |
| `NewDate` | w_date.c:65 | 2 | platform | DoNewDate |  |
| `DateCmds` | w_date.c:66 | 52 | platform |  | DoDateCmd, date_command_init |
| `DateUpdateTime` | w_date.c:67 | 4 | platform |  | EventuallyRedrawDate |
| `DateConfigSpecs` | w_date.c:80 | 320 | platform |  | ConfigureSimDate, DateCmdconfigure |
| `EditorCmds` | w_editor.c:65 | 52 | platform |  | DoEditorCmd, editor_command_init |
| `DoOverlay` | w_editor.c:66 | 4 | platform | SimCmdDoOverlay | SimCmdDoOverlay |
| `BobHeight` | w_editor.c:67 | 4 | platform | SimCmdBobHeight | DrawPending, SimCmdBobHeight |
| `CursorDashes` | w_editor.c:1015 | 2 | platform |  | DrawCursor |
| `cityClassStr` | w_eval.c:65 | 24 | core |  | doScoreCard |
| `cityLevelStr` | w_eval.c:69 | 12 | core |  | doScoreCard |
| `probStr` | w_eval.c:73 | 40 | core |  | doScoreCard |
| `NewGraph` | w_graph.c:65 | 2 | core | DoSimInit, DoNewGraph, GraphCmdMask, GraphCmdRange and 1 more | graphDoer |
| `AllMax` | w_graph.c:66 | 2 | platform | doAllGraphs | doAllGraphs |
| `History10` | w_graph.c:67 | 24 | platform | DoUpdateGraph, initGraphs | doAllGraphs |
| `History120` | w_graph.c:68 | 24 | platform | DoUpdateGraph, initGraphs | doAllGraphs |
| `HistoryInitialized` | w_graph.c:69 | 4 | platform | initGraphs | initGraphs |
| `Graph10Max` | w_graph.c:70 | 2 | core | TakeCensus, InitGraphMax | TakeCensus, InitGraphMax |
| `Graph120Max` | w_graph.c:70 | 2 | core | Take2Census, InitGraphMax | Take2Census, InitGraphMax |
| `GraphCmds` | w_graph.c:71 | 52 | platform |  | DoGraphCmd, graph_command_init |
| `GraphUpdateTime` | w_graph.c:72 | 4 | platform |  | EventuallyRedrawGraph |
| `GraphConfigSpecs` | w_graph.c:81 | 192 | platform |  | ConfigureSimGraph, GraphCmdconfigure |
| `HistName` | w_graph.c:426 | 24 | platform |  | DoUpdateGraph |
| `HistColor` | w_graph.c:431 | 6 | platform |  | DoUpdateGraph |
| `configSpecs` | w_inter.c:196 | 896 | platform |  | ConfigureInterval, IntervalWidgetCmd |
| `LastKeys` | w_keys.c:65 | 5 | core | ResetLastKeys, doKeyDown | doKeyDown |
| `MapCmds` | w_map.c:65 | 52 | platform |  | DoMapCmd, map_command_init |
| `max_pix` | w_map.c:474 | 4 | platform |  | WireDrawMap |
| `pix` | w_map.c:481 | 2048 | platform | WireDrawMap |  |
| `HaveShape` | w_piem.c:72 | 4 | platform | ShapePieMenu | ShapePieMenu, UpdatePieMenuEntries |
| `entryConfigSpecs` | w_piem.c:154 | 352 | platform |  | ConfigurePieMenuEntry, PieMenuWidgetCmd |
| `configSpecs` | w_piem.c:275 | 832 | platform |  | ConfigurePieMenu, PieMenuWidgetCmd |
| `HomeDir` | w_resrc.c:74 | 4 | platform | env_init | GetObjectXpms, GetViewTiles, env_init, tk_main |
| `HostName` | w_resrc.c:74 | 4 | platform |  | tk_main |
| `KeyDir` | w_resrc.c:74 | 4 | platform |  |  |
| `ResourceDir` | w_resrc.c:74 | 4 | platform | env_init | LoadScenario, env_init, GetResource, tk_main |
| `Resources` | w_resrc.c:76 | 4 | platform | GetResource | GetResource |
| `StringTables` | w_resrc.c:83 | 4 | core | GetIndString | GetIndString |
| `SimCmds` | w_sim.c:65 | 52 | platform |  | SimCmd, sim_command_init |
| `hexDigits` (in SimCmdQuoteURL) | w_sim.c | 4 | platform |  | SimCmdQuoteURL |
| `SoundInitialized` | w_sound.c:68 | 4 | core | InitializeSound, ShutDownSound | MakeSound, MakeSoundOn, ShutDownSound, SoundOff and 2 more |
| `Dozing` | w_sound.c:69 | 2 | core | SoundOff, StartBulldozer, StopBulldozer | StartBulldozer |
| `SpriteCmds` | w_sprite.c:65 | 52 | platform |  | DoSpriteCmd, sprite_command_init |
| `CrashX` | w_sprite.c:66 | 2 | core | FireBomb, SetFire, ExplodeSprite | FireBomb, SimCmdCrashX |
| `CrashY` | w_sprite.c:66 | 2 | core | FireBomb, SetFire, ExplodeSprite | FireBomb, SimCmdCrashY |
| `absDist` | w_sprite.c:67 | 4 | core | GetDir | DoAirplaneSprite, DoCopterSprite, DoMonsterSprite |
| `Cycle` | w_sprite.c:68 | 2 | core | MoveObjects | DoAirplaneSprite, DoCopterSprite, DoExplosionSprite, DoTrainSprite and 1 more |
| `GlobalSprites` | w_sprite.c:70 | 36 | core | DestroySprite, InitSprite, sprite_command_init | DestroySprite, GetSprite, InitSprite, MakeSprite |
| `FreeSprites` | w_sprite.c:246 | 4 | core | DestroySprite, NewSprite | DestroySprite, NewSprite |
| `BDx` (in DoShipSprite) | w_sprite.c | 18 | core |  | DoShipSprite |
| `BDy` (in DoShipSprite) | w_sprite.c | 18 | core |  | DoShipSprite |
| `BPx` (in DoShipSprite) | w_sprite.c | 18 | core |  | DoShipSprite |
| `BPy` (in DoShipSprite) | w_sprite.c | 18 | core |  | DoShipSprite |
| `BtClrTab` (in DoShipSprite) | w_sprite.c | 16 | core |  | DoShipSprite |
| `CDx` (in DoAirplaneSprite) | w_sprite.c | 24 | core |  | DoAirplaneSprite |
| `CDx` (in DoCopterSprite) | w_sprite.c | 18 | core |  | DoCopterSprite |
| `CDx` (in DoTornadoSprite) | w_sprite.c | 18 | core |  | DoTornadoSprite |
| `CDy` (in DoAirplaneSprite) | w_sprite.c | 24 | core |  | DoAirplaneSprite |
| `CDy` (in DoCopterSprite) | w_sprite.c | 18 | core |  | DoCopterSprite |
| `CDy` (in DoTornadoSprite) | w_sprite.c | 18 | core |  | DoTornadoSprite |
| `Cx` (in DoTrainSprite) | w_sprite.c | 8 | core |  | DoTrainSprite |
| `Cy` (in DoTrainSprite) | w_sprite.c | 8 | core |  | DoTrainSprite |
| `Dir2Frame` (in DoBusSprite) | w_sprite.c | 8 | core |  | DoBusSprite |
| `Dx` (in DoBusSprite) | w_sprite.c | 10 | core |  | DoBusSprite |
| `Dx` (in DoTrainSprite) | w_sprite.c | 10 | core |  | DoTrainSprite |
| `Dy` (in DoBusSprite) | w_sprite.c | 10 | core |  | DoBusSprite |
| `Dy` (in DoTrainSprite) | w_sprite.c | 10 | core |  | DoTrainSprite |
| `Gdtab` (in GetDir) | w_sprite.c | 26 | core |  | GetDir |
| `Gx` (in DoMonsterSprite) | w_sprite.c | 10 | core |  | DoMonsterSprite |
| `Gy` (in DoMonsterSprite) | w_sprite.c | 10 | core |  | DoMonsterSprite |
| `ND1` (in DoMonsterSprite) | w_sprite.c | 8 | core |  | DoMonsterSprite |
| `ND2` (in DoMonsterSprite) | w_sprite.c | 8 | core |  | DoMonsterSprite |
| `TrainPic2` (in DoTrainSprite) | w_sprite.c | 10 | core |  | DoTrainSprite |
| `nn1` (in DoMonsterSprite) | w_sprite.c | 8 | core |  | DoMonsterSprite |
| `nn2` (in DoMonsterSprite) | w_sprite.c | 8 | core |  | DoMonsterSprite |
| `TotalFunds` | w_stubs.c:68 | 4 | core | SimCmdFunds, SetFunds, ReallyUpdateFunds | saveFile, DoBudgetNow, ReallyDrawBudgetWindow, ConnecTile and 13 more |
| `PunishCnt` | w_stubs.c:69 | 2 | core | sim_init, ResetLastKeys, doKeyDown | doKeyDown |
| `autoBudget` | w_stubs.c:70 | 2 | core | loadFile, sim_init, DoBudgetNow, SimCmdAutoBudget | saveFile, DoBudgetNow, SimCmdAutoBudget, updateOptions |
| `autoBulldoze` | w_stubs.c:70 | 2 | core | loadFile, sim_init, SimCmdAutoBulldoze | saveFile, ConnecTile, SimCmdAutoBulldoze, check3x3 and 3 more |
| `LastMesTime` | w_stubs.c:71 | 4 | core | doMessage, sim_init | doMessage |
| `GameLevel` | w_stubs.c:72 | 2 | core | SimLoadInit, SetGameLevel | DoDisasters, CollectTax, DoSPZone, SetValves and 4 more |
| `InitSimLoad` | w_stubs.c:73 | 2 | core | LoadScenario, loadFile, GenerateSomeCity, InitSimMemory and 2 more | DoSimInit |
| `ScenarioID` | w_stubs.c:74 | 2 | core | LoadScenario, loadFile, GenerateSomeCity, SimLoadInit and 1 more | SendMessages, SimLoadInit, DoShipSprite |
| `SimSpeed` | w_stubs.c:75 | 2 | core | loadFile, sim_init, setSpeed | loadFile, saveFile, SimFrame, Simulate and 7 more |
| `SimMetaSpeed` | w_stubs.c:76 | 2 | core | setSpeed | Pause, setSpeed |
| `UserSoundOn` | w_stubs.c:77 | 2 | core | loadFile, sim_init, SimCmdSound | saveFile, SimCmdSound, InitializeSound, MakeSound and 4 more |
| `CityName` | w_stubs.c:78 | 4 | core | setAnyCityName | SimCmdCityName, setAnyCityName |
| `NoDisasters` | w_stubs.c:79 | 2 | core | sim_init, SimCmdDisasters | DoDisasters, DoSPZone, SimCmdDisasters, DoAirplaneSprite and 3 more |
| `MesNum` | w_stubs.c:80 | 2 | core | InitWillStuff, doMessage, sim_init | doMessage |
| `EvalChanged` | w_stubs.c:81 | 2 | core | ChangeEval, scoreDoer | scoreDoer |
| `flagBlink` | w_stubs.c:82 | 2 | core | sim_init, sim_update | MemDrawBeegMapRect, WireDrawBeegMapRect |
| `tk_mainInterp` | w_tk.c:72 | 4 | platform | tk_main | date_command_init, editor_command_init, graph_command_init, map_command_init and 7 more |
| `buffer` | w_tk.c:73 | 4 | platform | tk_main | StdinProc, tk_main |
| `sim_timer_token` | w_tk.c:74 | 4 | core | MicropolisTimerProc, ReallyStartMicropolisTimer, StopMicropolisTimer | StopMicropolisTimer |
| `sim_timer_idle` | w_tk.c:75 | 4 | core | StartMicropolisTimer, StopMicropolisTimer | StartMicropolisTimer, StopMicropolisTimer |
| `sim_timer_set` | w_tk.c:76 | 4 | core | MicropolisTimerProc, ReallyStartMicropolisTimer, StopMicropolisTimer | FixMicropolisTimer, StopMicropolisTimer |
| `MainWindow` | w_tk.c:77 | 4 | platform | StructureProc, tk_main | date_command_init, editor_command_init, graph_command_init, map_command_init and 3 more |
| `UpdateDelayed` | w_tk.c:78 | 4 | core | InitWillStuff, DelayedUpdate, Kick | Kick |
| `AutoScrollEdge` | w_tk.c:79 | 4 | platform |  | TileAutoScrollProc, TileViewEventProc |
| `AutoScrollStep` | w_tk.c:80 | 4 | platform |  | TileAutoScrollProc |
| `AutoScrollDelay` | w_tk.c:81 | 4 | platform |  | TileAutoScrollProc, TileViewEventProc |
| `earthquake_timer_token` | w_tk.c:82 | 4 | core |  | DoEarthQuake, StopEarthquake |
| `earthquake_timer_set` | w_tk.c:83 | 4 | core | DoEarthQuake, StopEarthquake | DoEarthQuake, StopEarthquake |
| `earthquake_delay` | w_tk.c:84 | 4 | core |  | DoEarthQuake |
| `PerformanceTiming` | w_tk.c:85 | 4 | platform | SimCmdPerformance |  |
| `FlushTime` | w_tk.c:86 | 8 | platform | SimCmdPerformance |  |
| `NeedRest` | w_tk.c:87 | 4 | core | SimCmdNeedRest, MicropolisTimerProc | SimCmdNeedRest, MicropolisTimerProc, ReallyStartMicropolisTimer |
| `TileViewConfigSpecs` | w_tk.c:92 | 160 | platform |  | EditorCmdconfigure, MapCmdconfigure, ConfigureTileView |
| `gotPartial` (in StdinProc) | w_tk.c | 4 | platform | StdinProc | StdinProc |
| `specialBase` | w_tool.c:65 | 2 | core |  |  |
| `OverRide` | w_tool.c:66 | 4 | core | InitWillStuff, SimCmdOverRide | SimCmdOverRide, check3x3, check4x4, check6x6 |
| `Expensive` | w_tool.c:67 | 4 | core | SimCmdExpensive | SimCmdExpensive, check3x3, check4x4, check6x6 |
| `Players` | w_tool.c:68 | 4 | core | SimCmdPlayers | DrawPending, SimCmdPlayers, check3x3, check4x4 and 1 more |
| `Votes` | w_tool.c:69 | 4 | platform | SimCmdVotes | DrawPending, SimCmdVotes |
| `PendingTool` | w_tool.c:70 | 4 | core | InitWillStuff, SimCmdPendingTool | DoUpdateEditor, DrawPending, SimCmdPendingTool |
| `PendingX` | w_tool.c:71 | 4 | core | SimCmdPendingX | DrawPending, SimCmdPendingX |
| `PendingY` | w_tool.c:72 | 4 | core | SimCmdPendingY | DrawPending, SimCmdPendingY |
| `CostOf` | w_tool.c:75 | 80 | core |  | check3x3, check4x4, check6x6, putDownNetwork and 1 more |
| `toolSize` | w_tool.c:84 | 40 | core |  | DrawCursor, DrawPending, ToolDrag |
| `toolOffset` | w_tool.c:93 | 40 | platform |  | DrawCursor, DrawPending |
| `toolColors` | w_tool.c:102 | 76 | platform |  | DrawCursor |
| `idArray` | w_tool.c:703 | 56 | core |  | doZoneStatus |
| `MustUpdateFunds` | w_update.c:65 | 2 | core | SimCmdFunds, ReallyUpdateFunds, UpdateFunds, UpdateHeads | ReallyUpdateFunds |
| `MustUpdateOptions` | w_update.c:66 | 2 | core | loadFile, sim_init, DoBudgetNow, SimCmdAutoBudget and 8 more | updateOptions |
| `LastCityTime` | w_update.c:67 | 4 | core | InitWillStuff, UpdateHeads, updateDate |  |
| `LastCityYear` | w_update.c:68 | 4 | core | InitWillStuff, UpdateHeads, updateDate | UpdateHeads, updateDate |
| `LastCityMonth` | w_update.c:69 | 4 | core | InitWillStuff, UpdateHeads, updateDate | UpdateHeads, updateDate |
| `LastFunds` | w_update.c:70 | 4 | core | InitWillStuff, ReallyUpdateFunds, UpdateHeads | ReallyUpdateFunds, UpdateHeads |
| `LastC` | w_update.c:71 | 4 | core | InitWillStuff, drawValve | InitWillStuff, drawValve |
| `LastI` | w_update.c:71 | 4 | core | InitWillStuff, drawValve | InitWillStuff, drawValve |
| `LastR` | w_update.c:71 | 4 | core | InitWillStuff, UpdateHeads, drawValve | UpdateHeads, drawValve |
| `dateStr` | w_update.c:73 | 48 | core |  | DoUpdateDate, updateDate |
| `XDisplays` | w_x.c:65 | 4 | platform | FindXDisplay | ReallyStartMicropolisTimer, FindXDisplay, UpdateFlush |
| `DisplayCount` | w_x.c:66 | 4 | platform |  |  |
| `FlushStyle` | w_x.c:68 | 4 | platform | SimCmdFlushStyle | SimCmdFlushStyle, UpdateFlush |
| `GotXError` | w_x.c:72 | 4 | platform | CatchXError, DoResizeView | DoResizeView |
| `ColorIntensities` | w_x.c:75 | 16 | platform |  |  |
| `OldInk` | w_x.c:1442 | 4 | platform | FreeInk, NewInk | FreeInk, NewInk |
