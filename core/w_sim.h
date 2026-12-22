/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README. */
#ifndef W_SIM_H
#define W_SIM_H

/* The original's "sim" commands that set something (w_sim.c), as setters
 * the interface and the scripts call. Each SimCmd function here is the
 * command's setting branch, with its checks, taking the value as an int
 * (a text for the city's file name):
 * it returns TCL_OK, or TCL_ERROR where the command refused the value and
 * changed nothing. They keep the commands' names (the comparison engine
 * pairs each with its original); the names the platform calls them by,
 * which docs/FUNCTION_MAP.md and docs/STUB_SPEC.md fix, are the macros. */

#define TCL_OK 0
#define TCL_ERROR 1

int SimCmdLakeLevel(int val);
int SimCmdTreeLevel(int val);
int SimCmdCurveLevel(int val);
int SimCmdCreateIsland(int val);
int SimCmdOverRide(int val);
int SimCmdPendingTool(int val);
int SimCmdPendingX(int val);
int SimCmdPendingY(int val);
int SimCmdSkip(int skip);
int SimCmdDelay(int delay);
int SimCmdFunds(int funds);
int SimCmdTaxRate(int tax);
int SimCmdFireFund(int percent);
int SimCmdPoliceFund(int percent);
int SimCmdRoadFund(int percent);
int SimCmdAutoBudget(int val);
int SimCmdAutoGoto(int val);
int SimCmdAutoBulldoze(int val);
int SimCmdDisasters(int val);
int SimCmdSound(int val);
int SimCmdFill(int tile);
int SimCmdDoAnimation(int val);
int SimCmdDoMessages(int val);
int SimCmdDoNotices(int val);
int SimCmdNeedRest(int needRest);
int SimCmdCityFileName(char *name);
int SimCmdDynamicData(int index, int val);
int SimCmdResetDynamic(void);

#define SetLakeLevel(val) SimCmdLakeLevel(val)
#define SetTreeLevel(val) SimCmdTreeLevel(val)
#define SetCurveLevel(val) SimCmdCurveLevel(val)
#define SetCreateIsland(val) SimCmdCreateIsland(val)
#define SetOverRide(val) SimCmdOverRide(val)
#define SetPendingTool(val) SimCmdPendingTool(val)
#define SetPendingX(val) SimCmdPendingX(val)
#define SetPendingY(val) SimCmdPendingY(val)
#define SetSkip(skip) SimCmdSkip(skip)
#define SetDelay(delay) SimCmdDelay(delay)
#define SetFundsTo(funds) SimCmdFunds(funds)
#define SetTaxRate(tax) SimCmdTaxRate(tax)
#define SetFireFund(percent) SimCmdFireFund(percent)
#define SetPoliceFund(percent) SimCmdPoliceFund(percent)
#define SetRoadFund(percent) SimCmdRoadFund(percent)
#define SetAutoBudget(val) SimCmdAutoBudget(val)
#define SetAutoGoto(val) SimCmdAutoGoto(val)
#define SetAutoBulldoze(val) SimCmdAutoBulldoze(val)
#define SetDisasters(val) SimCmdDisasters(val)
#define SetSound(val) SimCmdSound(val)
#define FillMap(tile) SimCmdFill(tile)
#define SetDoAnimation(val) SimCmdDoAnimation(val)
#define SetDoMessages(val) SimCmdDoMessages(val)
#define SetDoNotices(val) SimCmdDoNotices(val)
#define SetCityFileName(name) SimCmdCityFileName(name)
#define SetNeedRest(needRest) SimCmdNeedRest(needRest)
#define SetDynamicData(index, val) SimCmdDynamicData(index, val)
#define ResetDynamicData() SimCmdResetDynamic()

#endif
