# Float inventory

Every place the port uses `float` or `double`, and the precision each step
has in the reference. PORT_PLAN ("Floating point") asks for this list.

`tools/fmap/floats.py` checks it in CI: it reads the reference's gcc -O0
objects and fails if a function that `FUNCTION_MAP.md` ports uses floating
point and isn't listed here, if one listed here doesn't, or if a ported
function calls the C math library.

## Findings

1. **No ported function calls the math library**, not even `sqrt`. Only
   the view's glide (`HandleAutoGoto`) and the pie menu do, and neither is
   ported. So the shared transcendental implementation PORT_PLAN allows
   for isn't needed.
2. **Only `+ - * /`, comparisons and conversions are used**, which
   `platform/softfp` matches to SSE2 bit for bit.
3. **Stored state holds four floats:** `roadPercent`, `policePercent`,
   `firePercent` and `EMarket`. The state hash covers the three percents
   by their bits. `EMarket` isn't hashed. It is set to 6, to a whole
   number from `MiscHis[1]`, or to 4 when that is 0, and `SetValves`
   writes it back into `MiscHis[1]`, which is hashed.
4. **A loaded city's funding percents are lost.** `loadFile` works them
   out from the file, then `InitFundingLevel` sets all three to 1.0. The
   port keeps this, as it keeps everything.
5. **`SetValves` is the heaviest user.** Its compiled code has 85
   floating-point steps: 33 arithmetic, 34 conversions and 18
   comparisons. It runs on every second phase-0 step and when a city starts, and some steps are
   in branches that don't run. At the average of 3,200 cycles measured in
   the ARMulator, all 85 would take 272,000 cycles, or 22 ms at 12.5 MHz.
   That is an estimate, not a measurement: conversions and comparisons
   should cost less than the average, but the ARMulator has no memory
   waits. M2 should time it on the FZ-1 before the time-slicing design
   relies on phase 0 being cheap.

## How the reference evaluates

The reference is gcc `-msse2 -mfpmath=sse -ffp-contract=off`, so each
operation rounds at once to the type C gives it:

- `float` with `float` or an integer is done in `float`. An integer is
  first converted to `float`, which rounds when it is above 2^24
  (16,777,216).
- A constant such as `.7` is a `double`, so the other operand is widened
  and the operation is done in `double`. `.7f` would give other results.
- Assigning to a `float` variable rounds to `float`.
- A conversion to `int` truncates toward zero. A conversion to `short`
  goes through `int` and keeps the low 16 bits.

C89 lets a compiler keep more precision than this. So in `core/`, as
CLAUDE.md requires:

- every intermediate result gets a cast or a temporary of the type in the
  tables below;
- every conversion to `short` is written `(short)(int)`;
- constants keep the original's spelling, without an `f`.

## The port's uses

**Precision** gives the type of each operation, in order.

### Simulation

| Function | Expression | Precision |
| --- | --- | --- |
| `SetValves` (`s_sim.c:414`) | `NormResPop = ResPop / 8` | The division is in integers; then `float` |
| | `TotalPop = NormResPop + ComPop + IndPop` | `float` adds, then `short` |
| | `Employment = (ComHis[1] + IndHis[1]) / NormResPop` | Integer add; `float` divide |
| | `Migration = NormResPop * (Employment - 1)` | `float` |
| | `Births = NormResPop * (.02)` | `double` multiply, rounded to `float` |
| | `PjResPop = NormResPop + Migration + Births` | `float`, left to right |
| | `LaborBase = ResHis[1] / temp` | `float` |
| | `LaborBase > 1.3`, then `LaborBase = 1.3` | `double` compare; the constant is rounded to `float` |
| | `temp = ResHis[z] + ComHis[z] + IndHis[z]` | Integer adds, then `float`; the value is overwritten unused |
| | `IntMarket = (NormResPop + ComPop + IndPop) / 3.7` | `float` adds; `double` divide, rounded to `float` |
| | `PjComPop = IntMarket * LaborBase` | `float` |
| | `temp = 1.2`, `1.1` or `.98` | Rounded to `float` |
| | `PjIndPop = IndPop * LaborBase * temp` | `float`, left to right |
| | `Rratio`, `Cratio`, `Iratio`: the three divisions, and `1.3` | `float` |
| | `((Rratio - 1) * 600) + TaxTable[z]`, and the other two | `float` throughout |
| | `RValve += Rratio`, and the other two | `(float)RValve + Rratio`, then `short` |
| | `MiscHis[1] = (short)EMarket` | Exact |
| `SimLoadInit` (`s_sim.c:333`) | `EMarket = (float)MiscHis[1]`; `!EMarket`; `4.0` | Exact |
| `InitSimMemory` (`s_sim.c:295`) | `EMarket = 6.0` | Exact |
| `CollectTax` (`s_sim.c:641`) | `RoadFund = (RoadTotal + RailTotal * 2) * RLevels[GameLevel]` | Integers, converted to `float`; `float` multiply; `int` |
| | The tables `RLevels` (0.7, 0.9, 1.2) and `FLevels` (1.4, 1.2, 0.8) | `double` constants rounded to `float`; the tables must stay `float` |
| | `TaxFund = (TotalPop * LVAverage / 120) * CityTax * FLevels[GameLevel]` | Integers up to `CityTax`, converted to `float`; `float` multiply; `int` |
| `UpdateFundEffects` (`s_sim.c:670`) | `(float)RoadSpend / (float)RoadFund * 32.0`, and police and fire with `1000.0` | `float` divide; `double` multiply; `short` |
| `DoBudgetNow` (`w_budget.c:105`) | `(int)((float)FireFund * firePercent)`, and police and road | `float` multiply; `int` |
| | `policePercent = (float)yumDuckets / (float)PoliceFund`, and fire and road | `float` |
| `InitFundingLevel` (`w_budget.c:80`) | The three percents set to `1.0` | Exact |
| `DoProblems` (`s_eval.c:163`) | `LVAverage * .7` | `double` multiply; `short` |
| `AverageTrf` (`s_eval.c:224`) | `(TrfTotal / count) * 2.4` | Integer divide; `double` multiply; `short` |
| `GetUnemployment` (`s_eval.c:244`) | `r = (float)ResPop / b` | `float` |
| | `b = (r - 1) * 255` | `float`; `short` |
| `GetScore` (`s_eval.c:276`) | `z = z * .85`, up to six times | `double` multiply, then `int` each time |
| | `z * (.9 + (PoliceEffect / 10000.1))`, and fire | `double` throughout; `int` |
| | `SM = (float)deltaCityPop / CityPop + 1.0` | `float` divide; `double` add, rounded to `float` |
| | `SM = .95 + (float)deltaCityPop / (CityPop - deltaCityPop)` | As above |
| | `SM = PwrdZCnt / TM`; `z = z * SM`, twice | `float`; `int` |
| `SendMessages` (`s_msg.c:75`) | `(PwrdZCnt / TM) < .7` | `float` divide; `double` compare |
| `ToolDrag` (`w_tool.c:1605`) | `step = .3 / adx` | `double` divide, rounded to `float` |
| | `i <= 1 + step; i += step` | `float`. The rounding of `i` decides how many steps the loop takes, so which cells get a tool call |
| | `tx = (view->last_x >> 4) + i * dx`; `dtx = ABS(tx - lx)`; `(int)(tx + rx)`, and the `y` ones | `float`; `int` |

### Settings, files and display text

Their results reach the call log or a saved city, so they must match too.

| Function | Expression | Precision |
| --- | --- | --- |
| `SimCmdFireFund`, `SimCmdPoliceFund`, `SimCmdRoadFund` (`w_sim.c:532-600`) | `firePercent = percent / 100.0` | `double` divide, rounded to `float` |
| | `(int)(firePercent * 100.0)` | `double` multiply; `int` |
| `loadFile` (`s_fileio.c:239`) | `policePercent = l / 65536.0`, and the others | `double` divide, rounded to `float`; then overwritten (finding 4) |
| | `policePercent = (*(QUAD*)(MiscHis + 58)) / 65536.0`, and the others: a second assignment (`s_fileio.c:282-284`), from the words before `HALF_SWAP_LONGS` | As above |
| `saveFile` (`s_fileio.c:311`) | `(int)(policePercent * 65536)`, and the others | `float` multiply; `int` |
| `ReallyDrawCurrPercents` (`w_budget.c:266`) | `(int)(fireMaxValue * firePercent)`, and the others | `float` multiply; `int` |
| `SetBudgetValues` (`w_budget.c:336`) | `(int)(roadPercent * 100)`, and the others | `float` multiply; `int`. The setters use `100.0`, which is `double` |
| `drawValve` (`w_update.c:203`) | The three valves clamped to ±1500 and compared | `double`; all exact |
| `SetDemand` (`w_update.c:230`) | `(int)(r / 100)`, and the others | `double` divide; `int` |

`InitNewView` sets three `double` timing fields to 0. Nothing in the
simulation reads them, so the port drops them.

## Not ported

`HandleAutoGoto`, `DrawPending`, `drawMonth`, `doAllGraphs`,
`DoUpdateGraph`, `SimCmdPerformance` and the pie menu also use floats.
They only draw or move the view, so the platform layer may do the same
job in integers.
