# M0c smoke test: the scenario start path, and pausing at a boundary.
micropolis-script 1
name smoke-scenario
start scenario 5
seed 99
frames 400
priority 2
speed 2
option autobudget 0
option autogoto 0
option autobulldoze 1
option disasters 1
option sound 0
option animation 0
option messages 0
option notices 1

@100 pause
@100 tax 3
@100 resume
@101 speed 3
@200 priority 0
