# The tools that cost little, each used once, with crossings of road,
# rail and wire, then the bulldozer on a zone and along a road. Map 42's dry land, tiles 84-99 by 33-48.
micropolis-script 1
name tools-small
start generate 1
seed 42
frames 1500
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

@2 pan 1480 664
@5 tool road
@5 down 1368 648
@6 drag 1576 648
@6 up 1576 648
@8 tool rail
@8 down 1368 680
@9 drag 1576 680
@9 up 1576 680
@11 tool wire
@11 down 1368 712
@12 drag 1576 712
@12 up 1576 712
@14 tool road
@14 down 1448 552
@15 drag 1448 760
@15 up 1448 760
@17 tool rail
@17 down 1480 552
@18 drag 1480 760
@18 up 1480 760
@20 tool wire
@20 down 1512 552
@21 drag 1512 760
@21 up 1512 760
@23 tool res
@23 down 1400 616
@23 up 1400 616
@24 tool com
@24 down 1560 616
@24 up 1560 616
@25 tool ind
@25 down 1400 744
@25 up 1400 744
@26 tool fire
@26 down 1560 744
@26 up 1560 744
@27 tool police
@27 down 1400 568
@27 up 1400 568
@28 tool park
@28 down 1544 568
@28 up 1544 568
@29 tool query
@29 down 1400 616
@29 up 1400 616
@30 tool query
@30 down 1448 648
@30 up 1448 648
@31 tool query
@31 down 1368 776
@31 up 1368 776
@300 tool dozer
@300 down 1400 616
@300 up 1400 616
@301 tool dozer
@301 down 1448 648
@301 up 1448 648
@302 tool dozer
@302 down 1576 648
@303 drag 1368 648
@303 up 1368 648
@400 tool query
@400 down 1400 616
@400 up 1400 616
