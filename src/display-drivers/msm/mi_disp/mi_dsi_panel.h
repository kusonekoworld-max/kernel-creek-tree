/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * mi_dsi_panel.h -- reconstructed from msm_drm.ko.
 *
 * This header is the one the published tree needs most: msm/dsi/dsi_panel.h includes it
 * unconditionally inside `#ifdef MI_DISPLAY_MODIFY` and embeds two of its structs by value:
 *
 *   struct mi_dsi_panel_cfg   mi_cfg;      (dsi_panel.h:318)
 *   struct mi_dsi_panel_count mi_count;    (dsi_panel.h:320)
 *
 * The member list below is not invented: 90-needs.py enumerated every member the published
 * code dereferences (9 for mi_cfg) and the decompiler supplied the rest of the layout from
 * the offsets the binary uses. Offsets are quoted where known.
 */
#ifndef __MI_DSI_PANEL_H
#define __MI_DSI_PANEL_H
struct dsi_panel;
struct dsi_display_mode;
struct dsi_parser_utils;

#include <linux/types.h>
#include <linux/mutex.h>
#include <linux/ktime.h>

#include "mi_disp_config.h"

/* [BIN] mi_dsi_panel_set_doze_brightness switches on these */
enum mi_doze_brightness {
	MI_DOZE_BRIGHTNESS_OFF = 0,
	MI_DOZE_BRIGHTNESS_LBM,
	MI_DOZE_BRIGHTNESS_HBM,
	MI_DOZE_BRIGHTNESS_MAX,
};

/* [BIN] mi_dsi_panel_state_count / mi_panel_state_name table */
enum mi_panel_state {
	MI_PANEL_STATE_OFF = 0,
	MI_PANEL_STATE_ON,
	MI_PANEL_STATE_DOZE,
	MI_PANEL_STATE_DOZE_SUSPEND,
	MI_PANEL_STATE_MAX,
};

/* [BIN] the stock tree's dsi_panel.c uses these names for the same states */
/* [BIN] the stock tree's dsi_panel.c uses these names for the same states */
#define PANEL_POWERON_COST	(MI_PANEL_STATE_MAX + 1)
#define PANEL_STATE_DOZE_HIGH	(MI_PANEL_STATE_MAX + 2)
#define PANEL_STATE_DOZE_LOW	(MI_PANEL_STATE_MAX + 3)
#define STATE_NONE		0
#define PANEL_STATE_OFF		MI_PANEL_STATE_OFF
#define PANEL_ESD			(MI_PANEL_STATE_MAX + 4)

bool is_backlight_set_skip(struct dsi_panel *panel, u32 bl_lvl);
#define FEATURE_OFF		0

/* [BIN] the feature indexes are the uapi enum values (mi_disp.h:
 * HBM=1, FLAT_MODE=6, ... DISP_FEATURE_MAX=59). Pulled in via the uapi
 * header where the callers include it. */
#define PANEL_ACTIVE		MI_PANEL_STATE_ON
#define PANEL_FPS		MI_PANEL_STATE_MAX
#define PANEL_DOZE_ACTIVE	MI_PANEL_STATE_DOZE

/*
 * struct mi_dsi_panel_count -- per-panel state counters.
 *
 * [BIN] mi_dsi_panel_state_count() takes (panel, state, value) and adds `value` into one of
 * a small array of counters, after resolving the panel's interface name ("primary" vs the
 * rest) by strcmp on panel->mi_cfg.<name>. The array length is MAX_PANEL_STATE_NUM.
 */
struct mi_dsi_panel_count {
	atomic_t state_count[MAX_PANEL_STATE_NUM];
	struct class *class;
};

/*
 * struct mi_dsi_panel_cfg -- the Xiaomi panel configuration embedded in struct dsi_panel.
 *
 * Members proven by the published tree (90-needs.py):
 *   dimming_state, doze_brightness, doze_lock, feature_val, is_peak_hdr,
 *   last_bl_level, mi_panel_id, multi_timing_enable, panel_state
 * The trailing timing tables are the ones mi_dsi_panel_parse_multi_timing_config fills and
 * mi_dsi_panel_match_fps_setting switches on; their contents come from DT, so only the
 * presence and the "enabled" flag the binary tests are represented here.
 */
struct mi_dsi_panel_cfg {
	/* --- members the published code names --- */
	u32 feature_val[DISP_FEATURE_MAX];	/* [BIN] indexed by the uapi DISP_FEATURE_* enum (mi_disp.h) */
	u32 dimming_state;		/* [BIN] DIMMINGON/DIMMINGOFF switch */
	u32 doze_brightness;		/* enum mi_doze_brightness          */
	u32 panel_state;		/* enum mi_panel_state              */
	u32 last_bl_level;		/* [BIN] compared at dsi_panel.c:814*/
	u32 mi_panel_id;		/* enum mi_panel_id (dsi_panel.c:3184)*/
	bool is_peak_hdr;		/* HDR mode flag                    */
	bool multi_timing_enable;	/* [BIN] the 0x2c0 flag match_fps_setting tests */
	struct mutex doze_lock;

	/* --- timing tables filled from DT (contents are DT, not binary) --- */
	u32 timing_fps[MAX_DOZE_BRIGHTNESS_NUM];
	int timing_count;
};

void mi_dsi_panel_init(struct dsi_panel *panel);
void mi_dsi_panel_parse_multi_timing_config(struct dsi_panel *panel);
int mi_dsi_panel_parse_sub_timing(void *mi_timing, void *utils);
int mi_dsi_panel_parse_timing_fps_params(struct dsi_display_mode *mode,
					 struct dsi_parser_utils *utils);
int mi_dsi_panel_parse_cmd_sets_update(struct dsi_panel *panel, void *mode);
int mi_dsi_panel_parse_esd_gpio_config(struct dsi_panel *panel);
int mi_dsi_panel_match_fps_setting(struct dsi_panel *panel,
				   struct dsi_display_mode *mode);
struct dsi_panel_cmd_set;
int mi_dsi_panel_write_cmd_set(struct dsi_panel *panel, struct dsi_panel_cmd_set *cmds);
int mi_dsi_panel_update_last_bl_level(struct dsi_panel *panel, u32 level);
int mi_dsi_panel_set_doze_brightness(struct dsi_panel *panel, u32 brightness);
void mi_dsi_panel_state_count(struct dsi_panel *panel, u32 state, u32 value);

#endif /* __MI_DSI_PANEL_H */
