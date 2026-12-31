# One game after another, of every kind, each on what the last one left:
# its options, sprites, tool, chalk and level.
micropolis-script 1
name games-kinds
start scenario 2
seed 7
frames 3000
every 100
priority 2
speed 3
option autobudget 1
option autogoto 1
option autobulldoze 1
option disasters 1
option sound 1
option animation 1
option messages 1
option notices 1
answer budget continue

@120 tool chalk
@120 pan 960 800
@120 down 968 808
@121 drag 1000 808
@121 up 1000 808
@130 option autobulldoze 0
@200 tool res
@300 start city kobe.cty
@301 pan 960 800
@301 down 968 808      # with the bulldozer: a new game picks it
@301 up 968 808
@400 disaster monster
@401 disaster tornado
@450 start generate 3
@451 tool road
@451 pan 960 800
@451 down 904 808
@452 drag 1000 808
@452 up 1000 808
@700 start generate 1
@900 tax 20
@900 option disasters 0
@900 start scenario 4
@1100 pause
@1100 tax 3
@1100 start scenario 4  # the same one, and it doesn't stay paused
@1300 speed 1
@1301 start city haight.cty
@1500 start city haight.cty
@1700 priority 4
@1701 start generate 2
@1900 option animation 0
@1900 start scenario 8
@2200 start city nothere.cty  # an empty map, and the game goes on
@2400 start city kobe.cty
@2400 start scenario 1
@2400 start city kobe.cty
@2500 option animation 1
@2600 start scenario 6
