# M0c smoke test: the city start path, and the remaining disasters.
micropolis-script 1
name smoke-city
start city kobe.cty
seed 7
frames 900
every 50
priority 1
speed 3
option autobudget 1
option autogoto 1
option autobulldoze 0
option disasters 1
option sound 1
option animation 1
option messages 1
option notices 0

@0 tool query
@0 down 968 808        # the view starts centred on 960 800
@0 up 968 808
@50 disaster fire
@150 disaster flood
@300 disaster tornado
@450 disaster meltdown
@600 option autogoto 0
@610 priority 4
