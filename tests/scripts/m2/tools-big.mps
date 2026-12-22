# Stadium, seaport and both power plants, then two of them bulldozed.
# Map 42's clear land, tiles 94-109 by 39-54.
micropolis-script 1
name tools-big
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
@5 tool stadium
@5 down 1544 664
@5 up 1544 664
@6 tool seaport
@6 down 1624 664
@6 up 1624 664
@7 tool coal
@7 down 1544 808
@7 up 1544 808
@8 tool nuclear
@8 down 1624 808
@8 up 1624 808
@9 tool wire
@9 down 1576 696
@10 drag 1576 792
@10 up 1576 792
@12 tool query
@12 down 1544 808
@12 up 1544 808
@13 tool query
@13 down 1624 808
@13 up 1624 808
@1500 tool dozer
@1500 down 1624 808
@1500 up 1624 808
@1501 tool dozer
@1501 down 1544 664
@1501 up 1544 664
