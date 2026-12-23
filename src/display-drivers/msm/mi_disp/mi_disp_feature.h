/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * mi_disp_feature.h -- reconstructed from msm_drm.ko.
 *
 * The published tree's event path. [BIN] mi_disp_feature_event_notify_by_type is the only
 * one called, with (disp_id, event_type, payload, len); its body rejects an out-of-range
 * disp_id (>= MAX_DISP_ID) or event_type and then forwards to mi_disp_feature_event_notify.
 */
#ifndef __MI_DISP_FEATURE_H
#define __MI_DISP_FEATURE_H

#include <linux/types.h>

#include "mi_disp_config.h"

struct dsi_display;

/* the event enum comes from the public Xiaomi uapi header */
#include <drm/mi_disp.h>

const char *get_display_power_mode_name(int mode);

#ifndef BACKLIGHT_LOG_ENABLE
#define BACKLIGHT_LOG_ENABLE	0x1
#endif

enum mi_disp_intf {
	MI_INTF_DSI = 0,
	MI_INTF_DSI2 = 1,
};

const char *get_disp_intf_type_name(int intf);

int mi_disp_feature_attach_display(void *display, u32 disp_id, u32 intf);
int mi_disp_feature_event_notify(void *disp_feature, u32 disp_id, u32 event_type,
				 void *payload, u32 len);
int mi_disp_feature_event_notify_by_type(u32 disp_id, u32 event_type,
					 u32 len, void *payload);
int mi_disp_feature_sysfs_notify(u32 disp_id, u32 sysfs_node, void *payload, u32 len);

int mi_get_backlight_log_mask(void);
u32 mi_get_disp_id_from_name(const char *name);

#endif /* __MI_DISP_FEATURE_H */
