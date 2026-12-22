# An airport with power, a second on top of it, then the bulldozer.
# Map 42's clear land, tiles 94-109 by 39-54.
micropolis-script 1
name tools-airport
start generate 1
seed 42
frames 3000
every 100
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
@5 tool airport
@5 down 1544 664
@5 up 1544 664
@6 tool coal
@6 down 1672 664
@6 up 1672 664
@7 tool wire
@7 down 1640 696
@8 drag 1640 728
@8 up 1640 728
@13 tool airport
@13 down 1544 664
@13 up 1544 664
@2000 tool dozer
@2000 down 1544 664
@2000 up 1544 664
