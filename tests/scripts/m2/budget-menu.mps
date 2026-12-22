# The budget from the menu: changed and kept, reset, cancelled, and
# auto-budget turned over while it is open.
micropolis-script 1
name budget-menu
start city haight.cty
seed 7
frames 1600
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

@100 budget open
@100 fund road 60
@100 fund fire 45
@100 fund police 0
@100 tax 11
@100 budget continue
@300 budget open
@300 fund fire 100
@300 tax 20
@300 budget reset
@300 budget continue
@500 budget open
@500 fund road 5
@500 tax 0
@500 budget cancel
@700 budget open
@700 option autobudget 0
@700 budget continue
@900 budget open
@900 option autobudget 1
@900 budget cancel
