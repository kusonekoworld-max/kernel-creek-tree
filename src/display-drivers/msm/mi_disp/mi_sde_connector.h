/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __MI_SDE_CONNECTOR_H
#define __MI_SDE_CONNECTOR_H
#include <linux/types.h>
struct sde_connector;
struct sde_connector_state;
struct drm_connector;
struct sde_connector;
int mi_sde_connector_install_properties(struct sde_connector *c_conn);
void mi_sde_connector_register_esd_irq(void *c_conn);
int mi_sde_connector_flat_fence(struct drm_connector *connector);
#endif
