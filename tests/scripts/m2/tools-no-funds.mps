# Level 3's $5,000: a tool that costs too much, then others until
# nothing is left, then more. Map 42's clear land, tiles 94-109 by 39-54.
micropolis-script 1
name tools-no-funds
start generate 3
seed 42
frames 1200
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

@2 pan 1632 752
@20 tool airport
@20 down 1544 664
@20 up 1544 664
@21 tool coal
@21 down 1544 664
@21 up 1544 664
@22 tool police
@22 down 1624 664
@22 up 1624 664
@23 tool police
@23 down 1672 664
@23 up 1672 664
@24 tool police
@24 down 1720 664
@24 up 1720 664
@26 tool fire
@26 down 1544 808
@26 up 1544 808
@27 tool stadium
@27 down 1624 808
@27 up 1624 808
@28 tool park
@28 down 1720 808
@28 up 1720 808
@60 budget open
@60 budget continue
@61 tool road
@61 down 1512 744
@62 drag 1752 744
@62 up 1752 744
@64 tool dozer
@64 down 1720 808
@64 up 1720 808
@65 tool rail
@65 down 1512 776
@66 drag 1752 776
@66 up 1752 776
@68 tool query
@68 down 1720 808
@68 up 1720 808
