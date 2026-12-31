# Games that start while the last one's timers wait: Hamburg's bombs, an
# earthquake, a drag, and a scenario's own disaster.
micropolis-script 1
name games-timers
start scenario 3
seed 7
frames 1500
every 100
priority 3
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

@15 start scenario 2    # between two bombs; San Francisco has its own quake
@200 disaster earthquake
@201 start city kamakura.cty
@300 disaster earthquake
@320 start scenario 3
@335 start scenario 3   # with more bombs due
@500 disaster monster
@510 disaster flood
@520 disaster meltdown
@530 start scenario 5
@700 tool chalk
@700 pan 960 800
@700 down 968 808
@701 start city kyoto.cty
@702 drag 1000 808      # what the last game's press began
@702 up 1000 808
@800 option autobudget 0
@800 start scenario 6
@800 tax 9
@800 budget open
@800 fund road 40
@800 budget cancel
@801 start scenario 7
@802 budget open
@802 budget cancel
@1000 disaster earthquake
@1001 pause
@1001 start generate 2
