/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * mi_disp_parser.h -- reconstructed from msm_drm.ko.
 *
 * [BIN] mi_dsi_panel_parse_multi_timing_config walks the panel's DT node counting sub-nodes
 * whose names end in "fps"; mi_disp_parse_ulong() / mi_disp_parse_string() are the helpers it
 * uses (rodata-adjacent call cluster). Signatures are taken from the call shapes.
 */
#ifndef __MI_DISP_PARSER_H
#define __MI_DISP_PARSER_H

#include <linux/types.h>

struct device_node;

int mi_disp_parse_ulong(struct device_node *np, const char *name, unsigned long *out);
int mi_disp_parse_string(struct device_node *np, const char *name, char **out, int len);
int mi_disp_parse_int(struct device_node *np, const char *name, int *out);

#endif /* __MI_DISP_PARSER_H */
