# A game can't start while the budget is open: the run stops there.
micropolis-script 1
name games-budget
start scenario 1
seed 7
frames 300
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

@50 start scenario 1
@100 budget open
@100 start scenario 2
