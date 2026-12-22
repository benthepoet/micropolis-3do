# Constrained drags that start across, down and back on themselves, then
# free diagonal drags. Map 42's dry land, tiles 84-99 by 33-48.
micropolis-script 1
name tools-drags
start generate 1
seed 42
frames 400
every 20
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
@4 tool road
@5 cdown 1368 648
@6 drag 1576 712
@7 drag 1384 760
@8 up 1384 760
@11 cdown 1576 744
@12 drag 1384 728
@13 drag 1448 552
@14 up 1448 552
@17 cdown 1480 552
@18 drag 1496 760
@19 drag 1368 648
@20 up 1368 648
@23 cdown 1416 648
@24 drag 1416 552
@25 drag 1560 664
@26 up 1560 664
@29 tool rail
@29 down 1368 776
@30 drag 1592 536
@30 up 1592 536
@32 tool wire
@32 down 1592 776
@33 drag 1352 536
@33 up 1352 536
@35 tool dozer
@35 down 1352 648
@36 drag 1592 664
@36 up 1592 664
