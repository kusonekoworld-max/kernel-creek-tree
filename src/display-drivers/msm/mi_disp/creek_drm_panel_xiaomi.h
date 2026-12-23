/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * creek: reservation for the three DRM panel structs Xiaomi's DRM patch adds.
 *
 * msm/dsi/dsi_panel.h:277-279 embeds these by value inside `struct dsi_panel`:
 *     struct drm_panel_build_id_config   id_config;
 *     struct drm_panel_wp_config        wp_config;
 *     struct drm_panel_cell_id_config   cell_id_config;
 * They are not in Xiaomi's published drop, and not in the AOSP drm_panel.h this tree builds
 * against, so the module cannot compile without a definition.
 *
 * Justification for a reservation rather than a full layout:
 *   * verified by grep over the whole published display tree: outside dsi_panel.h:277-279
 *     nothing dereferences these three members, so their internal layout is never read by
 *     the code being compiled here;
 *   * the parser path that would fill them lives in the unpublished mi_disp layer, and the
 *     binary's own accessors (cell_id_show, dev_attr_panel_build_id) read them through
 *     offsets inside that unpublished code, not through the published tree;
 *   * they therefore only need to exist and have a size. A byte array gives that without
 *     inventing field names or magic offsets.
 *
 * If the layer is later extended to read these structs, replace the reservations with the
 * real layouts recovered from the binary's accessors -- the offsets are in
 * decomp/mi_dsi_display_read_panel_build_id*.c and decomp/cell_id_show*.c.
 */
#ifndef __CREEK_DRM_PANEL_XIAOMI_H
#define __CREEK_DRM_PANEL_XIAOMI_H

#include <linux/types.h>

#define CREEK_DRM_PANEL_ID_CFG_SIZE	64
#define CREEK_DRM_PANEL_WP_CFG_SIZE	64
#define CREEK_DRM_PANEL_CELL_ID_CFG_SIZE 64

struct drm_panel_build_id_config {
	u8 reserved[CREEK_DRM_PANEL_ID_CFG_SIZE];
};

struct drm_panel_wp_config {
	u8 reserved[CREEK_DRM_PANEL_WP_CFG_SIZE];
};

struct drm_panel_cell_id_config {
	u8 reserved[CREEK_DRM_PANEL_CELL_ID_CFG_SIZE];
};

#endif /* __CREEK_DRM_PANEL_XIAOMI_H */
