/* w_tk.c
 *
 * Micropolis, Unix Version.  This game was released for the Unix platform
 * in or about 1990 and has been modified for inclusion in the One Laptop
 * Per Child program.  Copyright (C) 1989 - 2007 Electronic Arts Inc.  If
 * you need assistance with this program, you may contact:
 *   http://wiki.laptop.org/go/Micropolis  or email  micropolis@laptop.org.
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or (at
 * your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.  You should have received a
 * copy of the GNU General Public License along with this program.  If
 * not, see <http://www.gnu.org/licenses/>.
 * 
 *             ADDITIONAL TERMS per GNU GPL Section 7
 * 
 * No trademark or publicity rights are granted.  This license does NOT
 * give you any right, title or interest in the trademark SimCity or any
 * other Electronic Arts trademark.  You may not distribute any
 * modification of this program using the trademark SimCity or claim any
 * affliation or association with Electronic Arts Inc. or its employees.
 * 
 * Any propagation or conveyance of this program must include this
 * copyright notice and these terms.
 * 
 * If you convey this program (or any modifications of it) and assume
 * contractual liability for the program to recipients of it, you agree
 * to indemnify Electronic Arts for any liability that those contractual
 * assumptions impose on Electronic Arts.
 * 
 * You may not misrepresent the origins of this program; modified
 * versions of the program must be marked as such and not identified as
 * the original program.
 * 
 * This disclaimer supplements the one included in the General Public
 * License.  TO THE FULLEST EXTENT PERMISSIBLE UNDER APPLICABLE LAW, THIS
 * PROGRAM IS PROVIDED TO YOU "AS IS," WITH ALL FAULTS, WITHOUT WARRANTY
 * OF ANY KIND, AND YOUR USE IS AT YOUR SOLE RISK.  THE ENTIRE RISK OF
 * SATISFACTORY QUALITY AND PERFORMANCE RESIDES WITH YOU.  ELECTRONIC ARTS
 * DISCLAIMS ANY AND ALL EXPRESS, IMPLIED OR STATUTORY WARRANTIES,
 * INCLUDING IMPLIED WARRANTIES OF MERCHANTABILITY, SATISFACTORY QUALITY,
 * FITNESS FOR A PARTICULAR PURPOSE, NONINFRINGEMENT OF THIRD PARTY
 * RIGHTS, AND WARRANTIES (IF ANY) ARISING FROM A COURSE OF DEALING,
 * USAGE, OR TRADE PRACTICE.  ELECTRONIC ARTS DOES NOT WARRANT AGAINST
 * INTERFERENCE WITH YOUR ENJOYMENT OF THE PROGRAM; THAT THE PROGRAM WILL
 * MEET YOUR REQUIREMENTS; THAT OPERATION OF THE PROGRAM WILL BE
 * UNINTERRUPTED OR ERROR-FREE, OR THAT THE PROGRAM WILL BE COMPATIBLE
 * WITH THIRD PARTY SOFTWARE OR THAT ANY ERRORS IN THE PROGRAM WILL BE
 * CORRECTED.  NO ORAL OR WRITTEN ADVICE PROVIDED BY ELECTRONIC ARTS OR
 * ANY AUTHORIZED REPRESENTATIVE SHALL CREATE A WARRANTY.  SOME
 * JURISDICTIONS DO NOT ALLOW THE EXCLUSION OF OR LIMITATIONS ON IMPLIED
 * WARRANTIES OR THE LIMITATIONS ON THE APPLICABLE STATUTORY RIGHTS OF A
 * CONSUMER, SO SOME OR ALL OF THE ABOVE EXCLUSIONS AND LIMITATIONS MAY
 * NOT APPLY TO YOU.
 */
/* This file is part of a modified version of Micropolis: a port to the
 * 3DO, begun in 2026. It is translated from src/sim/w_tk.c of the original. */

#include "sim.h"
#include "platform_api.h"


/* The original's Tk_TimerToken. The platform's ClockTimer gives it. */
int sim_timer_token = 0;
int sim_timer_idle = 0;
int sim_timer_set = 0;
int UpdateDelayed = 0;
int earthquake_timer_token;
int earthquake_timer_set = 0;
int earthquake_delay = 3000;
int NeedRest = 0;


/* from w_tk.c: StartMicropolisTimer */
/* Split: Tk_DoWhenIdle(ReallyStartMicropolisTimer) is
 * ClockIdle(CLOCK_START_TIMER). */
void
StartMicropolisTimer(void)
{
  if (sim_timer_idle == 0) {
    sim_timer_idle = 1;
    ClockIdle(CLOCK_START_TIMER);
  }
}


/* from w_tk.c: StopMicropolisTimer */
/* Split: Tk_CancelIdleCall is ClockIdleCancel, Tk_DeleteTimerHandler is
 * ClockCancel. */
void
StopMicropolisTimer(void)
{
  if (sim_timer_idle != 0) {
    sim_timer_idle = 0;
    ClockIdleCancel(CLOCK_START_TIMER);
  }

  if (sim_timer_set) {
    if (sim_timer_token != 0) {
      ClockCancel(sim_timer_token);
      sim_timer_token = 0;
    }
    sim_timer_set = 0;
  }
}


/* from w_tk.c: Kick */
/* Split: Tk_DoWhenIdle(DelayedUpdate) is ClockIdle(CLOCK_DELAYED_UPDATE). */
void
Kick(void)
{
  if (!UpdateDelayed) {
    UpdateDelayed = 1;
    ClockIdle(CLOCK_DELAYED_UPDATE);
  }
}


/* from w_tk.c: StopEarthquake */
/* Split: Tk_DeleteTimerHandler is ClockCancel. */
void
StopEarthquake(void)
{
  ShakeNow = 0;
  if (earthquake_timer_set) {
    ClockCancel(earthquake_timer_token);
  }
  earthquake_timer_set = 0;
}


/* from w_tk.c: DoEarthQuake */
/* Split: Eval("UIEarthQuake") is UIEarthQuake, Tk_DeleteTimerHandler is
 * ClockCancel, Tk_CreateTimerHandler(earthquake_delay, StopEarthquake) is
 * ClockTimer with the delay in microseconds. As in the original, the
 * token is not kept, so earthquake_timer_token stays 0 (BUG-013). */
void
DoEarthQuake(void)
{
  MakeSound("city", "Explosion-Low");
  UIEarthQuake();
  ShakeNow++;
  if (earthquake_timer_set) {
    ClockCancel(earthquake_timer_token);
  }
  ClockTimer(earthquake_delay * 1000L, CLOCK_STOP_EARTHQUAKE);
  earthquake_timer_set = 1;
}


/* from w_tk.c: InvalidateEditors */
void
InvalidateEditors(void)
{
  SimView *view;

  for (view = sim->editor; view != NULL; view = view->next) {
    view->invalid = 1;
    view->skip = 0;
    ViewRedraw(view);
  }
  sim_skip = 0;
}


/* from w_tk.c: InvalidateMaps */
void
InvalidateMaps(void)
{
  SimView *view;

  for (view = sim->map; view != NULL; view = view->next) {
    view->invalid = 1;
    view->skip = 0;
    ViewRedraw(view);
  }
  sim_skip = 0;
}


/* from w_tk.c: RedrawMaps */
void
RedrawMaps(void)
{
  SimView *view;

  for (view = sim->map; view != NULL; view = view->next) {
    view->skip = 0;
    ViewRedraw(view);
  }
  sim_skip = 0;
}


/* from w_tk.c: RedrawEditors */
void
RedrawEditors(void)
{
  SimView *view;

  for (view = sim->editor; view != NULL; view = view->next) {
    view->skip = 0;
    ViewRedraw(view);
  }
  sim_skip = 0;
}


/* from w_tk.c: MicropolisTimerProc */
/* Static in the original. Here the platform calls it, for
 * CLOCK_SIM_TIMER. */
void
MicropolisTimerProc(void)
{
  sim_timer_token = 0;
  sim_timer_set = 0;

  if (NeedRest > 0) {
    NeedRest--;
  }

  if (SimSpeed) {
    sim_loop(1);
    StartMicropolisTimer();
  } else {
    StopMicropolisTimer();
  }
}


/* from w_tk.c: ReallyStartMicropolisTimer */
/* Split: Tk_CreateMicroTimerHandler(0, delay, MicropolisTimerProc) is
 * ClockTimer. The original tests this once for each X display, and also
 * for a mouse button held or a window that has grabbed the mouse. Those
 * change nothing: the delay then depends on ShakeNow and NeedRest again,
 * and NeedRest is never below 0. The core has one display. */
void
ReallyStartMicropolisTimer(void)
{
  int delay = sim_delay;

  StopMicropolisTimer();

  if ((NeedRest > 0) ||
      ShakeNow) {
    if (ShakeNow || NeedRest) {
      if (delay < 50000) delay = 50000;
    }
  }

  sim_timer_token = ClockTimer((long)delay, CLOCK_SIM_TIMER);

  sim_timer_set = 1;
}


/* from w_tk.c: DelayedUpdate */
/* Static in the original. Here the platform calls it, for
 * CLOCK_DELAYED_UPDATE. */
void
DelayedUpdate(void)
{
  UpdateDelayed = 0;
  sim_skip = 0;
  sim_update();
}
