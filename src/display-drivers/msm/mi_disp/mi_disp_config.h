/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * mi_disp_config.h -- reconstructed from msm_drm.ko (see creek-display-recon-report.md)
 *
 * Capacity limits. [BIN] mi_disp_feature_attach_display caps disp_id at 2 (arrays sized 2),
 * and mi_kernel_timer_change_fps walks a table at g_kernel_timer_set + 0x128 stride 0x28,
 * i.e. 0x128/0x28 = 7+ entries. Both are quoted from the decompiled loops.
 */
#ifndef __MI_DISP_CONFIG_H
#define __MI_DISP_CONFIG_H

#define MI_DISP_MAX_COUNT		2
#define MI_DISP_DEVICE_NAME		"disp"
#define MI_DISP_FEATURE_NAME		"disp_feature"
#define MI_DISP_CLASS_NAME		"disp"
#define MI_DISP_CDEV_NAME		"disp"
#define MAX_DISP_ID			2
#define MAX_INTERFACE_TYPE		2	/* 0 = DSI, 1 = DSI2 (mi_dsi_panel_state_count's name table) */
#define MAX_PANEL_STATE_NUM		8	/* [BIN] strcmp table in mi_dsi_panel_state_count */
#define MAX_DOZE_BRIGHTNESS_NUM		4
#define MAX_MI_FRAME_COUNT		3	/* [BIN] mi_sde_encoder_save_vsync_info ring size */

const char *get_display_power_mode_name(int mode);

#endif /* __MI_DISP_CONFIG_H */
