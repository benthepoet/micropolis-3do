# Micropolis for the 3DO

A port of Micropolis, the open-source release of the classic city-building
game, to the 3DO console. The goal is a full game on a real 3DO, played
with a controller, whose simulation behaves exactly like the original's,
bugs included.

**It isn't playable yet.** The whole simulation is ported and matches the
original in every test, with a smaller set of them run on a real FZ-1. Making
it a game you can see and play comes next. See [Status](#status).

| | |
| --- | --- |
| ![Title screen](docs/images/00-title.png) | ![City map with the date, funds and selected tool](docs/images/03-map.png) |
| ![Tool selection](docs/images/06-tools.png) | ![Graphs of the city's history](docs/images/12-graphs.png) |

*These are design mockups at the 3DO's 320x240, drawn with the original's
artwork. They show how the game is meant to look, not a running game.*

## How it works

- **The simulation is translated, not rewritten.** It follows the C source
  line by line and keeps the original's functions, integer maths and quirks.
  Bugs we find are kept too, and listed in the
  [bug register](docs/BUG_REGISTER.md).
- **The original is the test.** The original code also runs on a PC without
  its interface. Both versions will play the same scripted games, and their
  complete state is compared after every frame.
- **Only the outside is new.** Graphics, controls, sound and saving are
  written for the 3DO.

The main test console is a Panasonic FZ-1. Day-to-day testing uses the
Opera emulator.

## Status

As of December 2026:

| Milestone | State |
| --- | --- |
| Feasibility: the original's code runs correctly on a real FZ-1 | Done |
| A scrolling city map on the console | Done |
| Design of every screen | Done |
| Test scripts and automatic checks on PC and in the emulator | In use |
| Specifications: timing, hidden state, what each screen does | Done |
| The simulation, ported and proven on PC, in the emulator and on the FZ-1 | Done |
| **Moving traffic and sprites, zoom, tools and controls** | **Next** |
| Scenarios, information screens, new cities and saves | Planned |
| Sound, polish and release | Planned |

In the feasibility test, the simulation of the largest bundled city averaged
24 ms a frame on the FZ-1, at the original's fastest setting and with nothing
drawn. A 60 Hz screen frame is 16.7 ms, so keeping big cities at full speed
is the main technical risk.
[The results](docs/M0A_RESULTS.md) and
[the full plan](docs/PORT_PLAN.md) have the details.

## Building

You need Linux, Git and Docker. Every tool, including the 3DO compiler, is
in a container image that takes about 1.7 GB.

```sh
git clone https://github.com/benthepoet/micropolis-3do.git
cd micropolis-3do
container/build.sh                        # once: builds the image
container/run.sh make -C platform/m1      # the scrolling map
container/run.sh make -C platform/uimock  # the screen mockups
```

This makes two disc images, which start in Opera:

- `build/m1/micropolis-m1.iso`: scroll around the bundled cities.
  [Its controls](platform/m1/README.md).
- `build/uimock/micropolis-uimock.iso`: L and R page through the mockups.

To run the original simulation on the PC and check that four compiler
setups agree, which takes a few minutes:

```sh
container/run.sh ref/build/crosscheck.sh
```

## Finding your way around

| Path | What's there |
| --- | --- |
| `ref/` | The original source, never edited, and what's needed to run it without its interface |
| `core/` | The ported simulation (not started) |
| `platform/` | The 3DO side: map drawing, test discs, floating-point maths |
| `tests/` | Test scripts, the expected results and the tools that compare them |
| `spike/` | Experiments that answered early questions |
| `tools/` | Converters, emulator runner, mockup renderer and CI checks |
| `docs/` | The plan and the specifications |

Good places to start reading:

- [PORT_PLAN](docs/PORT_PLAN.md): the goals, rules and milestones.
- [INTERFACE](docs/INTERFACE.md): the screens and controls.
- [TIMEBASE](docs/TIMEBASE.md): how time passes in the original.
- [STUB_SPEC](docs/STUB_SPEC.md): what replaces the original's windows.
- [FUNCTION_MAP](docs/FUNCTION_MAP.md): every original function, and where
  it goes.

Much of the code and documentation is written with AI assistance (Claude
Code). Every change is reviewed and goes through the checks above.

## Licence and credits

Micropolis was designed and first written by Will Wright. Don Hopkins did
the Unix port and its interface, which this port follows. Electronic Arts
released it as free software, from
[SimHacker/micropolis](https://github.com/SimHacker/micropolis).

This project is under the [GNU GPL, version 3](ref/micropolis-activity/COPYING),
with the additional terms in
[the original's README](ref/micropolis-activity/README). It comes with no
warranty. Some parts have their own notices; [LICENSES](docs/LICENSES.md)
lists everything.

The 3DO tools come from trapexit's
[3do-devkit](https://github.com/trapexit/3do-devkit). Its proprietary parts
are downloaded when the image is built and aren't in this repository.

This project isn't affiliated with or endorsed by Electronic Arts. 3DO and
Panasonic are trademarks of their owners.
