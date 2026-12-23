/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __MI_KERNEL_TIMER_H
#define __MI_KERNEL_TIMER_H
#include <linux/types.h>
struct drm_crtc;
enum mi_mode_change_reason {
	Mode_change = 0,
	Fps_change = 1,
	Wait_for_commit_done = 2,
};

int mi_kernel_timer_change_fps(int fps, struct drm_crtc *crtc, int reason, int mode);

int mi_kernel_recoder_init(u32 max_crtc_count, void *priv);
void mi_kernel_recoder_destroy(void);
void mi_kernel_recoder_function_start_by_crtc(struct drm_crtc *crtc, bool wait);
void mi_kernel_recoder_function_end_by_crtc(struct drm_crtc *crtc, bool wait);
#endif
