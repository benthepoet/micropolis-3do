# Auto-budget off: the budget opens every year and is cancelled, which
# lowers the funding a little each time (BUG-004).
micropolis-script 1
name budget-year-cancel
start city haight.cty
seed 7
frames 4000
every 100
priority 2
speed 3
option autobudget 0
option autogoto 0
option autobulldoze 1
option disasters 0
option sound 0
option animation 1
option messages 1
option notices 1
answer budget cancel

@1000 tax 15
