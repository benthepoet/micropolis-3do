# SPDX-License-Identifier: GPL-3.0-or-later
# Headless reference: stand-in for res/micropolis.tcl.
#
# Part of the reviewed patch layer (ref/patches/README.md).
#
# The pinned game's UI is Tcl. Some UI procs call back into the
# simulation with `sim ...` commands, and those calls change state (for
# example `sim UpdateHeads` runs doMessage(), and `sim Rand` steps the
# generator). This script mirrors each such proc with the same `sim`
# calls in the same order. Procs and commands that only touch windows
# fall through to `unknown` and do nothing.
#
# Each mirrored proc names its source in res/micropolis.tcl. Any
# difference from the original is marked HEADLESS with the reason.
# docs/STUB_SPEC.md (M0b) takes over as the owner-signed spec.
#
# Supported start paths: scenario (-s), load city (-l), generate (-g).
# Not yet: the splash/scenario picker (Startup 0), the budget dialog's
# answers, and end-of-scenario choices. Those pause the simulation and
# the driver stops with "waiting on UI".

# Anything not mirrored is a pure UI command.
proc unknown {args} {
  return ""
}

# micropolis.tcl globals read by the mirrored procs (lines 98-101).
set Priority 2
set Time 3
set AutoGoto 1
set State uninitialized
set Scenario -1
set GameLevel 0
set MapHistory {}
set MapHistoryNum -1
set OldBudget 0
set HeadWindows {}
set EditorWindows {}
set MapWindows {}


# micropolis.tcl: UIStartMicropolis
proc UIStartMicropolis {homedir resourcedir hostname} {
  global HomeDir ResourceDir HostName HeadWindows
  set HomeDir $homedir
  set ResourceDir $resourcedir
  set HostName $hostname
  sim InitGame
  sim GameStarted
  update
  # HEADLESS: one player on one display (upstream loops over
  # [sim Displays], which is the single $DISPLAY by default).
  AddPlayer :0
}

# micropolis.tcl: AddPlayer
proc AddPlayer {display} {
  global HeadWindows
  # HEADLESS: MakeWindow.head creates no window; the head is a name.
  set head .head0
  lappend HeadWindows $head
  PrepHead $head
  UpdatePlayers
  return $head
}

# micropolis.tcl: UpdatePlayers (returns at once upstream: "TODO:
# Disabled for new scenario window.")
proc UpdatePlayers {} {
  return
}

# micropolis.tcl: PrepHead
proc PrepHead {head} {
  global State
  InitHeadMenus $head
  case $State {
    uninitialized {
    }
    splash {
      # HEADLESS: splash screen not supported (Startup 0).
    }
    scenario {
      # HEADLESS: scenario picker not supported.
      sim UpdateMaps
    }
    play {
      ShowEditorOf $head
      ShowMapOf $head
      InitHead $head
      InitHeadMenus $head
    }
  }
}

# micropolis.tcl: InitHeadMenus - only `sim MultiPlayerMode` reads.
proc InitHeadMenus {win} {
  sim MultiPlayerMode
  sim MultiPlayerMode
}

# micropolis.tcl: InitHead
proc InitHead {win} {
  sim MultiPlayerMode
  sim UpdateHeads
}

# micropolis.tcl: InitHeads
proc InitHeads {} {
  global HeadWindows
  foreach win $HeadWindows {
    InitHead $win
  }
}

# micropolis.tcl: InitAllHeadMenus
proc InitAllHeadMenus {} {
  global HeadWindows
  foreach win $HeadWindows {
    InitHeadMenus $win
  }
}

# micropolis.tcl: ShowEditorOf
proc ShowEditorOf {head} {
  global EditorWindows
  set found 0
  foreach win $EditorWindows {
    if {"$win" == "$head.editor"} {
      set found 1
    }
  }
  if {$found == 0} {
    NewEditorOf $head
  } else {
    update idletasks
    sim UpdateEditors
    sim UpdateMaps
  }
}

# micropolis.tcl: NewEditorOf
proc NewEditorOf {head} {
  global EditorWindows
  # HEADLESS: MakeWindow.editor -> one fake visible SimView (driver.c).
  # weditor.tcl:521 creates editors with AutoGoto 0, as InitNewView does.
  headless_new_editor
  lappend EditorWindows $head.editor
  update idletasks
  sim UpdateEditors
  sim UpdateMaps
}

# micropolis.tcl: ShowMapOf
proc ShowMapOf {head} {
  global MapWindows
  set found 0
  foreach win $MapWindows {
    if {"$win" == "$head.map"} {
      set found 1
    }
  }
  if {$found == 0} {
    NewMapOf $head
  } else {
    update idletasks
    sim UpdateMaps
  }
}

# micropolis.tcl: NewMapOf
proc NewMapOf {head} {
  global MapWindows
  # HEADLESS: MakeWindow.map -> one fake visible SimView (driver.c).
  headless_new_map
  lappend MapWindows $head.map
  sim UpdateMaps
}

# micropolis.tcl: ShowEditors, ShowMaps, ShowInitial
proc ShowEditors {} {
  global HeadWindows
  foreach win $HeadWindows {
    ShowEditorOf $win
  }
}

proc ShowMaps {} {
  global HeadWindows
  foreach win $HeadWindows {
    ShowMapOf $win
  }
}

proc ShowInitial {} {
  ShowEditors
  ShowMaps
}

# micropolis.tcl: SetPriority
proc SetPriority {index} {
  case $index { \
    {0} {
      sim Delay 500000
      sim Skips 0
    } \
    {1} {
      sim Delay 100000
      sim Skips 0
    } \
    {2} {
      sim Delay 25000
      sim Skips 0
    } \
    {3} {
      sim Delay 5000
      sim Skips 20
    } \
    {4} {
      sim Delay 5
      sim Skips 500
    }
  }
}

# micropolis.tcl: UIPlayGame
proc UIPlayGame {} {
  global State
  global Priority
  set State play
  sim Resume
  sim Speed 3
  sim AutoGoto 1
  SetPriority $Priority
  InitHeads
  InitAllHeadMenus
  ShowInitial
  sim NeedRest 10
}

# micropolis.tcl: MakeHistory, GotoHistory
proc MakeHistory {cmd} {
  global MapHistory
  set len [llength $MapHistory]
  if {($len == 0) ||
      ($cmd != [lindex $MapHistory [expr $len-1]])} {
    lappend MapHistory $cmd
  } else {
    incr len -1
  }
  GotoHistory $len
}

proc GotoHistory {i} {
  global MapHistory
  global MapHistoryNum
  if {$i != $MapHistoryNum} {
    set MapHistoryNum $i
    set cmd [lindex $MapHistory $i]
    eval $cmd
  }
}

# micropolis.tcl: UIStartScenario, UILoadScenario, DoScenario
proc UIStartScenario {id} {
  global Scenario
  set Scenario $id
  UILoadScenario $id
  UIPlayGame
}

proc UILoadScenario {scen} {
  MakeHistory "DoScenario $scen"
}

proc DoScenario {scen} {
  global Scenario
  set Scenario $scen
  sim LoadScenario $scen
}

# micropolis.tcl: UIStartLoad, UIDidLoadCity
proc UIStartLoad {} {
  UIPlayGame
}

proc UIDidLoadCity {} {
  global State GameLevel Scenario
  set Scenario -1
  set GameLevel -1
  if {$State == "play"} {
    UIPlayGame
  } else {
    sim CityFileName
  }
}

# micropolis.tcl: UIPlayNewCity, UIGenerateNewCity, DoNewCity,
# UIDidGenerateNewCity
proc UIPlayNewCity {} {
  UIGenerateNewCity
  UIPlayGame
}

proc UIGenerateNewCity {} {
  global CityName GameLevel
  if {$GameLevel == -1} {
    set GameLevel 0
  }
  MakeHistory "DoNewCity NowHere $GameLevel [sim Rand] [sim TreeLevel] [sim LakeLevel] [sim CurveLevel] [sim CreateIsland]"
}

proc DoNewCity {name level {r ""} {tl -1} {ll -1} {cl -1} {ci -1}} {
  global Scenario
  set Scenario -1
  sim TreeLevel $tl
  sim LakeLevel $ll
  sim CurveLevel $cl
  sim CreateIsland $ci
  if {"$r" == ""} {
    sim GenerateNewCity
  } else {
    sim GenerateSomeCity $r
  }
  sim CityName $name
  sim GameLevel $level
}

proc UIDidGenerateNewCity {} {
  sim Update
}

# micropolis.tcl: UIAutoGoto. Editors are created with AutoGoto 0
# (weditor.tcl:521), so no editor takes the goal and `sim UpdateMaps`
# is not called.
proc UIAutoGoto {x y {except {}}} {
  return
}

# micropolis.tcl: DropFireBombs, FireBomb. `after` uses the virtual clock.
proc DropFireBombs {} {
  FireBomb
  after 300 FireBomb
  after 600 FireBomb
  after 900 FireBomb
}

proc FireBomb {} {
  sim FireBomb
}

# micropolis.tcl: UIShowBudgetAndWait. The `sim` calls are mirrored; the
# dialog's answer is not modelled yet, so the simulation stays paused.
proc UIShowBudgetAndWait {} {
  global OldBudget BudgetRoadFund BudgetFireFund BudgetPoliceFund BudgetTaxRate
  if {$OldBudget == 0} {
    set BudgetRoadFund [sim RoadFund]
    set BudgetFireFund [sim FireFund]
    set BudgetPoliceFund [sim PoliceFund]
    set BudgetTaxRate [sim TaxRate]
    set OldBudget 1
  }
  sim Pause
  sim UpdateBudget
  sim UpdateBudgetWindow
}

# micropolis.tcl: UILoseGame. The question dialog is not modelled; the
# simulation stays paused.
proc UILoseGame {} {
  sim Pause
}
