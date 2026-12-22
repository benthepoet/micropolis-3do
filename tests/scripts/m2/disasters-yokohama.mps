# Every disaster in a busy city, one at a time and then together.
# It has a nuclear plant. It has next to no open river, so the monster is
# asked for and never comes; disasters-kamakura has one.
micropolis-script 1
name disasters-yokohama
start city yokohama.cty
seed 7
frames 4000
every 100
priority 2
speed 3
option autobudget 1
option autogoto 1
option autobulldoze 1
option disasters 0
option sound 1
option animation 1
option messages 1
option notices 1
answer budget continue

@50 disaster fire
@450 disaster flood
@850 disaster tornado
@1250 disaster earthquake
@1650 disaster monster
@2050 disaster meltdown
@2450 disaster fire
@2450 disaster flood
@2450 disaster monster
@2450 disaster tornado
@2600 disaster earthquake
@2601 disaster earthquake
