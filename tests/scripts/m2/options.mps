# Each option turned over four times while a busy city runs.
micropolis-script 1
name options
start city kobe.cty
seed 7
frames 2200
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

@20 option autobudget 0
@80 option disasters 1
@140 option messages 0
@200 option autogoto 1
@260 option sound 1
@320 option notices 0
@380 option autobulldoze 0
@440 option animation 0
@500 option autobudget 1
@560 option disasters 0
@620 option messages 1
@680 option autogoto 0
@740 option sound 0
@800 option notices 1
@860 option autobulldoze 1
@920 option animation 1
@980 option autobudget 0
@1040 option disasters 1
@1100 option messages 0
@1160 option autogoto 1
@1220 option sound 1
@1280 option notices 0
@1340 option autobulldoze 0
@1400 option animation 0
@1460 option autobudget 1
@1520 option disasters 0
@1580 option messages 1
@1640 option autogoto 0
@1700 option sound 0
@1760 option notices 1
@1820 option autobulldoze 1
@1880 option animation 1
@2000 disaster fire
