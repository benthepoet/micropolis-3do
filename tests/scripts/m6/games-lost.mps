# A lost scenario ends only that game. Another of each kind starts after a
# loss, and takes the player's events again.
micropolis-script 1
name games-lost
start scenario 3
seed 7
frames 12100
every 100
priority 2
speed 3
option autobudget 1
option autogoto 0
option autobulldoze 1
option disasters 1
option sound 0
option animation 1
option messages 1
option notices 1
answer budget continue

@3000 tax 20
@3834 start scenario 2     # Hamburg was lost in frame 3834
@3900 tax 9
@7668 start city kobe.cty  # and San Francisco in 7668
@7700 tax 9
@7800 start scenario 3
@11634 start generate 2
@11700 tax 9
