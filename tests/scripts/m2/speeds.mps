# Every priority with every speed, then pausing, with settings changed
# while paused, and speed 0.
micropolis-script 1
name speeds
start city radial.cty
seed 7
frames 1620
every 50
priority 2
speed 3
option autobudget 1
option autogoto 0
option autobulldoze 1
option disasters 0
option sound 0
option animation 1
option messages 1
option notices 1
answer budget continue

@20 priority 0
@80 speed 1
@140 speed 2
@200 speed 3
@260 priority 1
@320 speed 1
@380 speed 2
@440 speed 3
@500 priority 2
@560 speed 1
@620 speed 2
@680 speed 3
@740 priority 3
@800 speed 1
@860 speed 2
@920 speed 3
@980 priority 4
@1040 speed 1
@1100 speed 2
@1160 speed 3
@1220 pause
@1220 tax 12
@1220 option messages 0
@1220 resume
@1280 speed 1
@1310 pause
@1310 resume
@1370 speed 0
@1370 speed 2
