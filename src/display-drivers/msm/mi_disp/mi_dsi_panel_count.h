/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * mi_dsi_panel_count.h -- reconstructed from msm_drm.ko.
 *
 * Required by msm/dsi/dsi_panel.h:28 (`#include "mi_dsi_panel_count.h"`) and by the
 * `struct mi_dsi_panel_count mi_count;` member at :320. The struct itself lives in
 * mi_dsi_panel.h; this header is the one the published code includes, so it re-exports it.
 *
 * [BIN] mi_dsi_panel_state_count's callees live in this TU: the counter update and the
 * sysfs/class creation for the hwmon-style "disp" node.
 */
#ifndef __MI_DSI_PANEL_COUNT_H
#define __MI_DSI_PANEL_COUNT_H

#include "mi_dsi_panel.h"

#define MI_PANEL_COUNT_CLASS_NAME	"disp"

int mi_dsi_panel_count_init(struct mi_dsi_panel_count *count);
void mi_dsi_panel_count_deinit(struct mi_dsi_panel_count *count);

#endif /* __MI_DSI_PANEL_COUNT_H */
