/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * mi_dsi_display.h -- reconstructed from msm_drm.ko.
 *
 * The published tree calls 7 functions from this header and declares one struct by pointer.
 * [BIN] mi_get_primary_dsi_display() returns a struct dsi_display *; mi_get_disp_id() is a
 * strncmp against "primary" (decompiled verbatim below, 1 line of logic).
 */
#ifndef __MI_DSI_DISPLAY_H
#define __MI_DSI_DISPLAY_H

#include <linux/types.h>
#include <drm/mi_disp.h> /* mi_mode_info */

#include "mi_disp_config.h"

struct dsi_display;
struct dsi_panel;

/* [BIN] decompiled: return strncmp(connector_name, "primary", 7) != 0;  */
bool mi_get_disp_id(const char *display_name);

struct dsi_display *mi_get_primary_dsi_display(void);
char *mi_dsi_display_get_cmdline_panel_info(struct dsi_display *display);
int mi_dsi_display_esd_irq_ctrl(struct dsi_display *display, bool enable);
int mi_dsi_display_wakeup_pending_doze_work(struct dsi_display *display);
bool mi_dsi_display_ramdump_support(void);
int mi_dsi_display_read_panel_build_id(struct dsi_display *display);
int mi_dsi_display_read_panel_build_id_info(struct dsi_display *display);
int mi_dsi_display_read_panel_info(struct dsi_display *display);

/*
 * struct mi_mode_info -- what mi_sde_connector_state_get_mi_mode_info() copies out.
 * [BIN] the function takes (state, out*) and the caller passes a pointer to this; the binary
 * stores 2 x u32 and 1 x u64 into it (offsets +0, +4, +8).
 */

int mi_sde_connector_state_get_mi_mode_info(void *connector_state,
					    struct mi_mode_info *info);

#endif /* __MI_DSI_DISPLAY_H */
