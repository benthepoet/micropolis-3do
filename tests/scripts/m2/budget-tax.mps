# The tax rate at both ends and between, over more than four years.
micropolis-script 1
name budget-tax
start city yokohama.cty
seed 7
frames 3500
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

@10 tax 20
@800 tax 0
@1600 tax 7
@1601 tax 20
@2400 tax 1
