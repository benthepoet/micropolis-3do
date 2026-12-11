# M0c smoke test: every supported event kind once, on a generated map.
# Not a coverage script; it checks the runner end to end.
micropolis-script 1
name smoke-tools
start generate 1
seed 42
frames 1200
every 100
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

# The editor starts centred on 960 800, over the river. Pan to dry land
# east of it: centred on tile 92,41, the view shows tiles 84-99 by 33-48.
@5 pan 1480 664
@10 tool road
@10 down 1384 680      # tile 86,42
@11 drag 1528 680      # along to tile 95,42
@12 drag 1528 616      # up to tile 95,38
@12 up 1528 616
@20 tool res
@20 down 1432 632      # 3x3 zone centred on tile 89,39
@20 up 1432 632
@30 tool wire
@30 cdown 1368 712     # constrained drag (Control-click) from tile 85,44
@31 drag 1496 728      # to 93,45: constrained to row 44
@31 up 1496 728
@40 pan 400 400        # tiles 17-32 by 17-32
@40 tool dozer
@41 down 408 408
@41 up 408 408
@45 tool chalk          # StartChalk/StopChalk: sim CollapseMotion
@45 down 400 400
@46 drag 440 424
@46 up 440 424
@50 tax 9
@60 option animation 0
@61 option animation 1
@70 priority 3
@80 pause
@80 resume
@85 speed 0            # speed 0 stops the timer, like pause
@85 resume
@90 speed 1
@100 disaster monster
@400 disaster earthquake
@900 speed 3
