// SPDX-License-Identifier: GPL-2.0-only
/*
 * mi_disp_layer.c -- the Xiaomi display layer required by the published creek display tree,
 * reconstructed from the prebuilt msm_drm.ko (Ghidra 11.4.2).
 *
 * Scope: exactly the 30 functions the published sources call, plus the structs and headers
 * they need. Each function is tagged [BIN] (transcribed from the decompilation), [BIN?]
 * (guard/return shape known, tail is a call into reference code) or [STUB] (linker-only;
 * semantics not recoverable from .text).
 *
 * Include order matters and is deliberate: the DSI headers that DEFINE struct dsi_panel and
 * enum dsi_cmd_set_type come first, because msm/dsi/dsi_panel.h includes mi_dsi_panel.h at
 * line 27, before the struct exists at line 242.
 */

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/mutex.h>
#include <linux/types.h>
#include <linux/atomic.h>
#include <linux/printk.h>

#include "dsi_defs.h"
#include "dsi_display.h"
#include "dsi_panel.h"

#include "mi_disp_config.h"
#include "mi_disp_print.h"
#include "mi_disp_feature.h"
#include "mi_dsi_panel.h"
#include "mi_dsi_display.h"
#include "mi_sde_and_misc.h"
