/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __MI_SDE_ENCODER_H
#define __MI_SDE_ENCODER_H
#include <linux/types.h>
struct drm_crtc;
struct sde_encoder_phys;
void mi_sde_encoder_save_vsync_info(struct sde_encoder_phys *phys_enc);
#endif
