# Save sizes

How small a saved city gets, measured on real and aged cities with the
compressor in `platform/save/`. This is the M0b save-size measurement
(`docs/PORT_PLAN.md`, "Saves"). The save format around it (header,
checksum, slots and NVRAM files) is M8's.

## Result

**Every city fits the 8 KB target.** The original's city file is 27,120
bytes. Packed, the 224 test cities average 3,685 bytes, and the largest
takes 7,174.

| Cities | Count | Average | Largest, without `bluebird` | `bluebird` |
| --- | --- | --- | --- | --- |
| As bundled (24 cities, 8 scenario maps) | 32 | 3,871 | 5,702 (`badnews`) | 7,174 |
| After 20 years | 32 | 3,679 | 5,413 (`yokohama`) | 7,137 |
| After 20 years, with disasters | 32 | 3,778 | 5,552 (`yokohama`) | 7,173 |
| After 50 years | 32 | 3,643 | 5,381 (`yokohama`) | 7,112 |
| After 50 years, with disasters | 32 | 3,680 | 5,449 (`haight`) | 6,032 |
| After 100 years | 32 | 3,580 | 5,514 (`yokohama`) | 7,109 |
| After 100 years, with disasters | 32 | 3,566 | 5,733 (`yokohama`) | 4,422 |

`bluebird` is mostly a picture, painted with radar, fountain and other odd
tiles. Every other city stays under 6 KB.

For comparison, with no knowledge of the city, zlib leaves 8 of the 32
bundled files over 8 KB (largest 10,354 bytes), and LZMA tuned for
16-bit data leaves one (8,246).

**Time on the 3DO, estimated in Opera.** It hasn't been run on the FZ-1.
Opera was within about 3% of the FZ-1 on the simulation
(`docs/M0A_RESULTS.md`), but this is different code. M8 measures it on the
console.

| City | Packed | Pack | Unpack |
| --- | --- | --- | --- |
| `kobe` | 3,912 | 1.8 s | 1.9 s |
| Boston scenario, `snro.777` | 4,691 | 1.9 s | 2.0 s |
| `haight` | 5,356 | 2.3 s | 2.4 s |
| `bluebird` | 7,174 | 2.7 s | 2.8 s |

So saving holds the game for two to three seconds, plus the NVRAM writes
and the read-back check, which aren't measured. The save screen needs a
"Saving" notice.

**Memory:** 36 KB of working memory, needed only while saving or loading.

## What it doesn't show

- **No city built by a player on the port exists yet.** The aged cities
  had nobody building in them. The densest bundled cities stand in for a
  large late-game city.
- **A worst case has no limit that helps.** Random data takes 28,272
  bytes, more than it started with. The plan already covers a city that
  doesn't fit: the player is told the size and the free space.
- **NVRAM's own overhead** isn't included. How many saves fit in the 32 KB
  depends on the file system and on other games. M8 measures it.

## How it works

The plan describes separate streams with run-length coding. This does the
same job with one stream of predictions, which is smaller and simpler:

1. Each tile is guessed whole: tile number, traffic or animation frame,
   flags and power. Inside a building the next tile is known. Elsewhere
   the guess is the tile last seen between the same three neighbours.
2. One yes/no decision says whether the guess was right. Only wrong
   guesses are spelled out.
3. Histories are stored as differences from one entry to the next.
4. An arithmetic coder stores the decisions. Each keeps a running chance,
   so a guess that's nearly always right costs a small part of a bit.

The decoder makes the same guesses, so no tables are stored. One routine
does both directions, so the two can't drift apart.

A first version mixed up to six predictions for each decision. It was no
better on average (3,719 bytes), did better on `bluebird` (5,898), and
took 17 to 26 seconds on the 3DO.

## Checks

| Command | What it checks |
| --- | --- |
| `container/run.sh make -C tools/savesize check` | The 32 bundled cities pack under 8,192 bytes and come back exactly, with the same sizes from 32-bit and 64-bit builds. Random, repeated and altered data also come back exactly. Damaged and cut-off saves stay inside the buffers (address and undefined-behaviour sanitizers). CI, Tier 1. |
| `container/run.sh make -C tools/savesize time` | The Norcroft build in Opera packs four cities to the same bytes as the PC, unpacks them exactly, and prints the times. CI, Tier 2. |
| `container/run.sh make -C tools/savesize mature` | All 224 cities. `corpus.py` runs each bundled one in the reference for 20, 50 and 100 years, with disasters off and on. About 3 minutes; not in CI. |

A damaged save unpacks to a wrong city, not an error. The save's own
checksum must be checked first (`docs/STUB_SPEC.md`, section 5).
