/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * mi_sde_*, mi_disp_debugfs.h, mi_kernel_timer.h -- reconstructed from msm_drm.ko.
 *
 * These four headers are small: each is included by exactly one published file and declares
 * the handful of functions that file calls. Grouped in one file for review; in the tree they
 * are four headers with these contents.
 */
#ifndef __MI_SDE_AND_MISC_H
#define __MI_SDE_AND_MISC_H

#include <linux/types.h>

struct sde_connector;
struct sde_connector_state;
struct drm_connector;
struct drm_crtc;
struct dsi_display;

/* ---------- mi_sde_connector.h ---------- */
int mi_sde_connector_install_properties(struct drm_connector *connector);
void mi_sde_connector_register_esd_irq(struct sde_connector *c_conn);
int mi_sde_connector_flat_fence(struct sde_connector *c_conn);

/* ---------- mi_sde_encoder.h ---------- */
/* [BIN] mi_sde_encoder_save_vsync_info(crtc, ...) records vsync/fps for the kernel timer */
void mi_sde_encoder_save_vsync_info(struct drm_crtc *crtc, u64 ts, u32 fps);

/* ---------- mi_kernel_timer.h ---------- */
/*
 * [BIN] the recoder keeps a table at g_kernel_timer_set, stride 0x28, and
 * mi_kernel_timer_change_fps(fps, crtc, reason, mode) iterates it; 1000/fps is the
 * frame period in ms (decompiled: `iVar1 = 1000 / param_1`).
 */
int mi_kernel_recoder_init(u32 max_crtc_count, void *priv);
void mi_kernel_recoder_destroy(void);
void mi_kernel_recoder_function_start_by_crtc(struct drm_crtc *crtc, bool wait);
void mi_kernel_recoder_function_end_by_crtc(struct drm_crtc *crtc, bool wait);
int mi_kernel_timer_change_fps(int fps, struct drm_crtc *crtc, int reason, void *mode);

/* ---------- mi_disp_debugfs.h ---------- */
int mi_disp_debugfs_init(void);
void mi_disp_debugfs_deinit(void);

#endif /* __MI_SDE_AND_MISC_H */
