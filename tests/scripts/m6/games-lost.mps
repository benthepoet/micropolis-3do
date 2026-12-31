# A lost scenario ends only that game: another starts, and that one can be
# lost too, which ends the run.
micropolis-script 1
name games-lost
start scenario 3
seed 7
frames 8000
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
@3833 start scenario 2
