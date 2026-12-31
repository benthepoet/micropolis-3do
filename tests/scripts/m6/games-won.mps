# A game after a scenario that was won: the score's leftovers.
micropolis-script 1
name games-won
start scenario 7
seed 7
frames 4600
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

@3900 start scenario 5
@4200 start generate 1
@4400 start scenario 7
