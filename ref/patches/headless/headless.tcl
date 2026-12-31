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
# docs/STUB_SPEC.md is the owner-signed spec for these choices.
#
# Supported start paths: scenario (-s), load city (-l), generate (-g).
# A script answers the budget dialog (`budget` events) and can start another
# game (`start` events). Losing a scenario has no other answer: without one
# the simulation stays paused and the run stops there (STUB_SPEC, section 4). Not supported: the splash screen and scenario
# picker (Startup 0), which the port replaces (STUB_SPEC, section 5).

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
set Pause 0
set MapHistoryNum -1
set OldBudget 0
set BudgetsVisible 0
set HeadlessLost 0
set HeadWindows {}
set EditorWindows {}
set MapWindows {}
set UniqueID 0

# micropolis.tcl: Unique, LinkWindow, WindowLink
proc Unique {} {
  global UniqueID
  set id $UniqueID
  incr UniqueID
  return $id
}

proc LinkWindow {fromname to} {
  global WindowLinks
  set WindowLinks($fromname) $to
}

proc WindowLink {fromname} {
  global WindowLinks
  set to ""
  catch {set to $WindowLinks($fromname)}
  return $to
}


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
  # HEADLESS: MakeWindow.head creates no window. whead.tcl takes the
  # head's number from Unique (whead.tcl:62-63) and links the frames the
  # editor and map scripts look up.
  set head .head[Unique]
  LinkWindow $head.col2 $head.col2
  LinkWindow $head.w2 $head.col1.w2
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
    if {[WindowLink $win.head] == $head} {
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
  set win [MakeWindow.editor $head]
  update idletasks
  sim UpdateEditors
  sim UpdateMaps
}

# micropolis.tcl: ShowMapOf
proc ShowMapOf {head} {
  global MapWindows
  set found 0
  foreach win $MapWindows {
    if {"[WindowLink $win.head]" == "$head"} {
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
  set win [MakeWindow.map $head]
  sim UpdateMaps
}

# weditor.tcl, sourced by micropolis.tcl: MakeWindow.editor. Only the
# lines that reach `sim` or the view are kept, in order. Frames, menus,
# bindings and packing are windows only.
proc MakeWindow.editor {head} {
  global EditorWindows
  set n [Unique]
  set parent [WindowLink $head.col2]
  set win $parent.editor$n
  set EditorWindows [linsert $EditorWindows 0 $win]
  LinkWindow $head.editor $win
  LinkWindow $win.head $head
  LinkWindow $win.parent $parent
  LinkWindow $win.top $win
  # weditor.tcl:178-181. HEADLESS: one fake SimView (driver.c), made
  # visible at once; its -font option only sets the window's font.
  headless_new_editor $win.centerframe.view
  LinkWindow $win.view $win.centerframe.view
  LinkWindow $win.centerframe.view.top $win
  # weditor.tcl:187
  sim MultiPlayerMode
  # weditor.tcl:521-526
  SetEditorAutoGoto $win 0
  SetEditorControls $win 1
  SetEditorOverlay $win 1
  SetEditorDynamicFilter $win 0
  InitEditor $win
  # weditor.tcl:528-531 (UISetCityName only sets window titles)
  update idletasks
  return $win
}

# wmap.tcl, sourced by micropolis.tcl: MakeWindow.map. As above.
proc MakeWindow.map {head} {
  global MapWindows
  set n [Unique]
  set parent [WindowLink $head.w2]
  set win $parent.map$n
  set MapWindows [linsert $MapWindows 0 $win]
  LinkWindow $head.map $win
  LinkWindow $win.head $head
  LinkWindow $win.parent $parent
  LinkWindow $win.top $win
  # wmap.tcl:90-96. HEADLESS: one fake SimView (driver.c), made
  # visible at once; its -font option only sets the window's font.
  headless_new_map $win.centerframe.view
  $win.centerframe.view size [expr "[sim WorldX] * 3"] [expr "[sim WorldY] * 3"]
  LinkWindow $win.view $win.centerframe.view
  LinkWindow $win.centerframe.view.pallet $win.topframe
  LinkWindow $win.centerframe.view.win $win
  # wmap.tcl: end
  InitMap $win
  update idletasks
  return $win
}

# micropolis.tcl: SetEditorAutoGoto
proc SetEditorAutoGoto {win val} {
  global AutoGoto.$win
  set AutoGoto.$win $val
  set e [WindowLink $win.view]
  $e AutoGoto $val
}

# micropolis.tcl: SetEditorControls (packs a frame only)
proc SetEditorControls {win val} {
  global Controls.$win
  set Controls.$win $val
}

# micropolis.tcl: SetEditorOverlay
proc SetEditorOverlay {win val} {
  global Overlay.$win
  set Overlay.$win $val
  set e [WindowLink $win.view]
  $e ShowOverlay $val
}

# micropolis.tcl: SetEditorDynamicFilter. $val is 0 here, so
# ShowFrobOf is never reached.
proc SetEditorDynamicFilter {win val} {
  global DynamicFilter.$win
  set DynamicFilter.$win $val
  set e [WindowLink $win.view]
  $e DynamicFilter $val
}

# micropolis.tcl: InitEditor. UISetToolState only sets palette buttons.
proc InitEditor {win} {
  set e [WindowLink $win.view]
  UISetToolState $win 7
  $e ToolState 7
  set size [$e size]
  $e Pan 960 800
  $e AutoGoing 0
  global $e.TrackState
  set $e.TrackState {}
}

# micropolis.tcl: InitMap, SetMapState. $state is 0 here, so ShowFrobOf
# is never reached.
proc InitMap {win} {
  SetMapState $win 0
}

proc SetMapState {win state} {
  set m [WindowLink $win.view]
  $m MapState $state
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

# micropolis.tcl: UINewGame, InitEditors, InitMaps. DoNewGame (w_util.c)
# evaluates it from InitWillStuff: at startup, and on every load, scenario
# and new city. HEADLESS: InitGraphs is left out, because there are no
# graph windows.
proc UINewGame {} {
  global OldBudget
  set OldBudget 0
  sim InitGame
  sim EraseOverlay
  InitEditors
  InitMaps
  update
  sim UpdateMaps
}

proc InitEditors {} {
  global EditorWindows
  foreach win $EditorWindows {
    InitEditor $win
  }
}

proc InitMaps {} {
  global MapWindows
  foreach win $MapWindows {
    InitMap $win
  }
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

# micropolis.tcl: UIDidntLoadCity. Its message, sound and picture are Tcl
# calls, which change nothing in the simulation.
proc UIDidntLoadCity {msg} {
  sim Fill 0
  sim UpdateMaps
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

# micropolis.tcl: UISetGameLevel. UIGenerateNewCity passes GameLevel on to
# the new city, so without this every new city started at level 0,
# whatever level the program was started with (-L). HEADLESS: the
# scenario windows' level buttons (UpdateLevelSelection) are left out.
proc UISetGameLevel {level} {
  global GameLevel
  set GameLevel $level
}

# micropolis.tcl: UIAutoGoto. Editors are created with AutoGoto 0
# (weditor.tcl:521), so this does nothing until `option autogoto 1`.
# HEADLESS: `$view AutoGoal $x $y` is left out. It sends the editor's
# camera gliding to the tile (HandleAutoGoto), and the camera belongs to
# the platform (FUNCTION_MAP; STUB_SPEC, section 7). Nothing hashed
# depends on it. The view stays where the script put it, and the camera's
# own UIDidStopPan is never called.
proc UIAutoGoto {x y {except {}}} {
  global EditorWindows
  set didOne 0
  foreach win $EditorWindows {
    if {"$win" != "$except"} {
      set view [WindowLink $win.view]
      if {[$view AutoGoto]} {
        set didOne 1
      }
    }
  }
  if {$didOne} {
    sim UpdateMaps
  }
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

# micropolis.tcl: UIShowBudgetAndWait. The simulation stays paused until a
# script event or the header's standing answer runs BudgetContinue or
# BudgetCancel. HEADLESS (STUB_SPEC, section 3): ShowBudgets creates no
# window, so only its BudgetsVisible is kept. There is no 30-second timer
# and no vote.
proc UIShowBudgetAndWait {} {
  global OldBudget BudgetRoadFund BudgetFireFund BudgetPoliceFund BudgetTaxRate
  if {$OldBudget == 0} {
    set BudgetRoadFund [sim RoadFund]
    set BudgetFireFund [sim FireFund]
    set BudgetPoliceFund [sim PoliceFund]
    set BudgetTaxRate [sim TaxRate]
    set OldBudget 1
  }
  ShowBudgets
  UISetMessage "Pausing to set the budget ..."
  sim Pause
  MakeRunningSound
  sim UpdateBudget
  sim UpdateBudgetWindow
}

# micropolis.tcl: ShowBudgets, WithdrawBudgets. driver.c reads
# BudgetsVisible to know whether the dialog is open.
proc ShowBudgets {} {
  global BudgetsVisible
  set BudgetsVisible 1
}

proc WithdrawBudgets {} {
  global BudgetsVisible
  set BudgetsVisible 0
}

# micropolis.tcl: BudgetContinue, BudgetReset, BudgetCancel.
# UISetMessage is a Tcl call here, so its text is not in the call log.
proc BudgetContinue {{win ""}} {
  global OldBudget BudgetRoadFund BudgetFireFund BudgetPoliceFund BudgetTaxRate
  set OldBudget 0
  if {([sim RoadFund] != $BudgetRoadFund) ||
      ([sim FireFund] != $BudgetFireFund) ||
      ([sim PoliceFund] != $BudgetPoliceFund) ||
      ([sim TaxRate] != $BudgetTaxRate)} {
    UISetMessage "The budget was changed."
  } else {
    UISetMessage "The budget wasn't changed."
  }
  WithdrawBudgets
  sim Resume
  MakeRunningSound
}

# HEADLESS: the original compares the values first, only to choose whether
# to play a sound for several players.
proc BudgetReset {{win ""}} {
  global OldBudget BudgetRoadFund BudgetFireFund BudgetPoliceFund BudgetTaxRate
  UISetMessage "The budget was reset."
  sim RoadFund $BudgetRoadFund
  sim FireFund $BudgetFireFund
  sim PoliceFund $BudgetPoliceFund
  sim TaxRate $BudgetTaxRate
  set OldBudget 0
  ChangeBudget
}

proc BudgetCancel {{win ""}} {
  BudgetReset
  WithdrawBudgets
  sim Resume
  MakeRunningSound
}

# micropolis.tcl: BudgetSetRoadFund, BudgetSetFireFund,
# BudgetSetPoliceFund, ChangeBudget (restarts the vote and the timer, which
# are left out).
proc BudgetSetRoadFund {percent} {
  sim RoadFund $percent
  ChangeBudget
}

proc BudgetSetFireFund {percent} {
  sim FireFund $percent
  ChangeBudget
}

proc BudgetSetPoliceFund {percent} {
  sim PoliceFund $percent
  ChangeBudget
}

proc ChangeBudget {} {
  return
}

# micropolis.tcl: UILoseGame. The question's one answer leaves the game
# (STUB_SPEC, section 4), so the simulation stays paused. HEADLESS:
# HeadlessLost tells driver.c to allow no event but another game.
proc UILoseGame {} {
  global HeadlessLost
  set HeadlessLost 1
  sim Pause
}


# ---- Script events (docs/SCRIPT_FORMAT.md) ------------------------------
#
# A script event replays a UI action. The procedures below mirror the ones
# those actions run, with the same `sim` and view commands in the same
# order. Sounds and widget changes fall through to `unknown`. driver.c
# runs each event at a frame boundary with Tcl_GlobalEval, which is not a
# game Tcl_Eval, so the event itself is not in the call log; the
# callbacks it causes are.

# TclX's `min`, which upstream's extended interpreter provides.
proc min {a b} {
  if {$a < $b} then {return $a} else {return $b}
}

# Tk's `winfo toplevel`. Every view lives inside its head window, so its
# toplevel is the first component of its path. Other `winfo` uses are
# windows only.
proc winfo {cmd args} {
  if {"$cmd" == "toplevel"} {
    set path [lindex $args 0]
    return ".[lindex [split $path .] 1]"
  }
  return ""
}

# micropolis.tcl: EditorSetTool. ExclusivePallet only restyles the palette
# buttons, then evals "$win.centerframe.view ToolState $state"
# (micropolis.tcl:4579-4596). EditorPallet, the palette buttons' command,
# plays a sound and calls this.
proc EditorSetTool {win state} {
  $win.centerframe.view ToolState $state
}

# micropolis.tcl: FollowView, PanView
proc FollowView {view id} {
  $view Follow $id

  set skips 999999
  if {[sim DoAnimation]} {
    set head [WindowLink [winfo toplevel $view].head]
    global EditorWindows
    foreach win $EditorWindows {
      if {"[WindowLink $win.head]" == "$head"} {
        set s [[WindowLink $win.view] Skip]
        set skips [min $skips $s]
      }
    }

    if {$skips == 999999} {
      set skips 0
    }
  }

  $view Skip $skips
  $view Update
}

proc PanView {view x y} {
  FollowView $view ""
  $view Pan $x $y
}

# micropolis.tcl: EditorToolDown, EditorToolDrag, EditorToolUp,
# EditorTool, StartChalk, StopChalk. UIMakeSoundOn and UIStopSoundOn only
# play sounds.
proc EditorToolDown {mod w x y} {
  global [set var $w.TrackState]

  $w ToolMode 1

  case [$w ToolState] in \
    7 { # bulldozer
      UIMakeSoundOn $w edit Rumble "-repeat 4"
    } \
    10 { # chalk
      StartChalk $w
    }

  case $mod in \
    constrain {
      set $var [list constrain_start $x $y]
      $w ToolConstrain $x $y
    } \
    default {
      set $var none
    }
  EditorTool ToolDown $w $x $y
  sim NeedRest 5
}

proc EditorToolDrag {w x y} {
  EditorTool ToolDrag $w $x $y
  sim NeedRest 5
}

proc EditorToolUp {w x y} {
  global [set var $w.TrackState]
  $w ToolMode 0

  case [$w ToolState] in \
    7 { # bulldozer
     UIStopSoundOn $w edit 1
    } \
    10 { # chalk
      StopChalk $w
    }

  EditorTool ToolUp $w $x $y
  set $var {}
  $w ToolConstrain -1 -1
  sim UpdateMaps
  sim UpdateEditors
  sim NeedRest 5
}

proc EditorTool {action w x y} {
  global [set var $w.TrackState]
  set state [eval ident "\$\{$var\}"]
  case [lindex $state 0] in \
    constrain_start {
      set x0 [lindex $state 1]
      set y0 [lindex $state 2]
      set dx [expr "$x - $x0"]
      set dy [expr "$y - $y0"]
      if [expr "($dx > 16) || ($dx < -16)"] then {
        $w ToolConstrain -1 $y0
        set $var none
      } else {
	if [expr "($dy > 16) || ($dy < -16)"] then {
	  $w ToolConstrain $x0 -1
	  set $var none
	}
      }
    }
  $w $action $x $y
}

proc StartChalk {w} {
  sim CollapseMotion 0
}

proc StopChalk {w} {
  sim CollapseMotion 1
}

# micropolis.tcl: ident
proc ident {i} {
  return "$i"
}

# micropolis.tcl: SetTaxRate (the head window's tax slider, whead.tcl:525)
proc SetTaxRate {rate} {
  sim TaxRate $rate
}

# micropolis.tcl: SetSpeedTime, TogglePause, MakeRunningSound.
# UIMakeSound only plays a sound.
proc SetSpeedTime {time} {
  sim Speed $time
  MakeRunningSound
}

proc TogglePause {} {
  global State Pause

  if {"$State" != "play" || [sim Speed]} {
    sim Speed 0
    set Pause 1
  } else {
    sim Speed 3
    set Pause 0
  }
  MakeRunningSound
}

proc MakeRunningSound {} {
  global State

  if {"$State" == "play" && [sim Speed]} {
    UIMakeSound edit Boing "-speed 1[sim Speed]0"
  } else {
    UIMakeSound edit Boing "-speed 90"
  }
}

# micropolis.tcl: MonsterSpeed. The simulation's roar is
# `UIMakeSound "city" "Monster -speed [MonsterSpeed]"` (s_msg.c:343,
# w_sprite.c:1005), so evaluating it steps the generator when sound is on.
proc MonsterSpeed {} {
  return [expr "[sim Rand 40] + 70"]
}

# micropolis.tcl: UIMakeMonster
proc UIMakeMonster {} {
  sim MakeMonster [sim Rand 120] [sim Rand 100]
}

# HEADLESS: the menu entries script events stand for. A Tk checkbutton or
# radiobutton sets its -variable, then runs its -command.

# Options menu (whead.tcl:220-247); Auto Goto is in the editor's options
# menu (weditor.tcl:134-137).
proc HeadlessOption {opt val} {
  case $opt in \
    autobudget {
      global AutoBudget; set AutoBudget $val; sim AutoBudget $AutoBudget
    } \
    autogoto {
      set win [WindowLink .head0.editor]
      global AutoGoto.$win; set AutoGoto.$win $val
      SetEditorAutoGoto $win [set AutoGoto.$win]
    } \
    autobulldoze {
      global AutoBulldoze; set AutoBulldoze $val
      sim AutoBulldoze $AutoBulldoze
    } \
    disasters {
      global Disasters; set Disasters $val; sim Disasters $Disasters
    } \
    sound {
      global Sound; set Sound $val; sim Sound $Sound
    } \
    animation {
      global DoAnimation; set DoAnimation $val; sim DoAnimation $DoAnimation
    } \
    messages {
      global DoMessages; set DoMessages $val; sim DoMessages $DoMessages
    } \
    notices {
      global DoNotices; set DoNotices $val; sim DoNotices $DoNotices
    } \
    default {
      error "HeadlessOption: unknown option $opt"
    }
}

# Priority menu (whead.tcl:313-337).
proc HeadlessPriority {n} {
  global Priority
  set Priority $n
  SetPriority $n
}

# Disasters menu (whead.tcl:268-291): the "I guess so." answer to
# UIDisaster's question runs "WithdrawAsks ; $cmd". WithdrawAsks only
# hides windows.
proc HeadlessDisaster {name} {
  case $name in \
    fire       { sim MakeFire } \
    flood      { sim MakeFlood } \
    meltdown   { sim MakeMeltdown } \
    tornado    { sim MakeTornado } \
    earthquake { sim MakeEarthquake } \
    monster    { UIMakeMonster } \
    default    { error "HeadlessDisaster: unknown disaster $name" }
}

# Budget sliders, the menu's Budget entry (whead.tcl:365) and the budget
# window's buttons.
proc HeadlessFund {name percent} {
  case $name in \
    road    { BudgetSetRoadFund $percent } \
    fire    { BudgetSetFireFund $percent } \
    police  { BudgetSetPoliceFund $percent } \
    default { error "HeadlessFund: unknown fund $name" }
}

proc HeadlessBudget {action} {
  case $action in \
    open     { UIShowBudgetAndWait } \
    continue { BudgetContinue } \
    reset    { BudgetReset } \
    cancel   { BudgetCancel } \
    default  { error "HeadlessBudget: unknown action $action" }
}

# Another game after the first (STUB_SPEC, section 5). HEADLESS: a scenario
# or a new city is reached through UIPickScenarioMode, which empties the map
# history (InitHistory), so the same one can be chosen again. The rest of
# the picker is left out: the city it generates to show behind itself, its
# pause, and its windows. A city is loaded from the menu, as UIDoLoadCity
# does without its file dialog. The history is emptied there too, because
# the original does nothing when the city that was loaded last is asked for
# again, and the port always loads. The level is what the picker's level
# buttons leave in GameLevel.
proc HeadlessStart {kind what} {
  global HeadlessLost GameLevel
  set HeadlessLost 0
  InitHistory
  case $kind in \
    scenario { UIStartScenario $what } \
    city     { MakeHistory "DoLoadCity {$what}" } \
    generate { set GameLevel $what; UIPlayNewCity } \
    default  { error "HeadlessStart: unknown start $kind" }
}

# micropolis.tcl: InitHistory, DoLoadCity
proc InitHistory {} {
  global MapHistory MapHistoryNum
  set MapHistory {}
  set MapHistoryNum -1
}

proc DoLoadCity {filename} {
  sim LoadCity $filename
}

# The editor view's widget path, for driver.c.
proc HeadlessEditorView {} {
  return [WindowLink [WindowLink .head0.editor].view]
}
