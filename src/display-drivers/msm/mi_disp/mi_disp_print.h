/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * mi_disp_print.h -- reconstructed from msm_drm.ko.
 *
 * [BIN] mi_disp_local_time_printk @ 0x002dxxxx uses the format
 *   "%s[mi_disp:%ps][%d-%02d-%02d %02d:%02d:%02d.%06lu] %pV"
 * and mi_disp_printk() is called from every other function in the layer as
 *   mi_disp_printk(&DAT_xxx, "text")  -> so it is a (fmt, ...) wrapper.
 * mi_disp_dbg() is the debug-level entry used by the *_dbg macros.
 */
#ifndef __MI_DISP_PRINT_H
#define __MI_DISP_PRINT_H

#include <linux/kernel.h>
#include <linux/printk.h>

int mi_disp_printk(const char *fmt, ...);
int mi_disp_dbg(const char *fmt, ...);
void mi_disp_local_time_printk(const char *fmt, ...);

#define DISP_INFO(fmt, ...)	mi_disp_printk("[I]" fmt, ##__VA_ARGS__)
#define DISP_ERROR(fmt, ...)	mi_disp_printk("[E]" fmt, ##__VA_ARGS__)
#define DISP_WARN(fmt, ...)	mi_disp_printk("[W]" fmt, ##__VA_ARGS__)
#define DISP_DEBUG(fmt, ...)	mi_disp_dbg("[D]" fmt, ##__VA_ARGS__)
/* [BIN] the binary's log prefix is "mi_disp:" -- see mi_disp_local_time_printk */
#define DISP_TIME_INFO(fmt, ...)	mi_disp_local_time_printk(fmt, ##__VA_ARGS__)

#endif /* __MI_DISP_PRINT_H */
