/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * mi_panel_id.h -- reconstructed from msm_drm.ko.
 *
 * [BIN] mi_dsi_display_read_panel_build_id / _read_panel_build_id_info read the panel's
 * build-id command set and compare the result against a table of known ids, each mapped to a
 * display name. The published tree uses this header for exactly one thing: the enum of panel
 * ids (dsi_panel.c:3184 passes panel->mi_cfg.mi_panel_id to a log line, dsi_drm.c and
 * sde_dsc_helper.c consult it).
 *
 * The id list cannot be recovered from .text (the ids are compared as data). Only the
 * *enumeration mechanism* is reconstructed here, plus the "unknown" sentinel the binary
 * tests for. Values must be filled from the panel build-id strings in .rodata -- listed in
 * the report as a remaining item, deliberately not guessed.
 */
#ifndef __MI_PANEL_ID_H
#define __MI_PANEL_ID_H

#include <linux/types.h>

enum mi_panel_id {
	MI_PANEL_ID_UNKNOWN = 0,
	MI_PANEL_ID_MAX,
};

struct mi_panel_id_info {
	enum mi_panel_id id;
	const char *name;
	const char *build_id;
};

enum mi_panel_id mi_get_panel_id_by_build_id(const char *build_id);
const char *mi_get_panel_name_by_id(enum mi_panel_id id);

bool is_use_nt37801_dsc_config(u64 mi_panel_id);

#endif /* __MI_PANEL_ID_H */
