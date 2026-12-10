# SPDX-License-Identifier: GPL-3.0-or-later
# Source lists for the Norcroft refsim builds: spike/armrefsim (ARMulator)
# and spike/fz1speed (FZ-1). The sim and Tcl lists are ref/build/Makefile's.

SIM_SRCS := sim.c s_alloc.c s_disast.c s_eval.c s_gen.c s_init.c s_msg.c \
  s_power.c s_scan.c s_sim.c s_traf.c s_zone.c s_fileio.c g_setup.c g_ani.c \
  g_bigmap.c g_map.c g_smmaps.c w_stubs.c w_sound.c w_resrc.c w_keys.c \
  w_util.c w_con.c w_eval.c w_budget.c w_graph.c w_date.c w_update.c \
  w_tool.c w_x.c w_tk.c w_sim.c w_editor.c w_map.c w_sprite.c w_piem.c \
  w_inter.c w_cam.c g_cam.c w_net.c rand.c random.c

TCL_SRCS := regexp.c tclassem.c tclbasic.c tclckall.c tclcmdah.c tclcmdil.c \
  tclcmdmz.c tclexpr.c tclget.c tclhash.c tclhist.c tclparse.c tclproc.c \
  tclutil.c tclvar.c panic.c tclenv.c tclglob.c tclunxaz.c tclunxst.c \
  tclunxut.c

HL_SRCS := toolkit_stubs.c tk_events.c driver.c statehash.c
RT_C    := rt_core.c rt_string.c rt_malloc.c rt_stdio.c rt_stdlib.c rt_posix.c
RT_S    := rt_arm.s rt_div.s rt_ctype.s
