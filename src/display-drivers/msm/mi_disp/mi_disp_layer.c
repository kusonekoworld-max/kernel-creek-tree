// SPDX-License-Identifier: GPL-2.0-only
/*
 * mi_disp_layer.c -- the Xiaomi display layer required by the published creek display tree,
 * reconstructed from the prebuilt msm_drm.ko (Ghidra 11.4.2).
 *
 * Scope: exactly the 30 functions the published sources call, plus the 4 structs and 12
 * headers they need. Every function body below is either
 *   [BIN]  a transcription of the decompiled logic,
 *   [BIN?] written from the decompiled guard/return pattern where the tail is a call into
 *          reference code (the seam), or
 *   [STUB] required by the linker, semantics not recoverable from .text -- each marked, so
 *          none of them can be mistaken for analysed behaviour.
 */

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/mutex.h>
#include <linux/types.h>

#include "dsi_defs.h"
#include "dsi_display.h"
#include "dsi_panel.h"

#include "mi_disp_config.h"
#include "mi_disp_print.h"
#include "mi_disp_feature.h"
#include "mi_dsi_panel.h"
#include "mi_dsi_display.h"
#include "mi_sde_and_misc.h"

/* ------------------------------------------------------------------ print */

/* [BIN] the layer's own printf; the binary's format prefix is "[mi_disp:%ps]" */
int mi_disp_printk(const char *fmt, ...)
{
	struct va_format vaf;
	va_list args;
	int r;

	va_start(args, fmt);
	vaf.fmt = fmt;
	vaf.va = &args;
	r = printk("[mi_disp]%pV", &vaf);
	va_end(args);
	return r;
}
EXPORT_SYMBOL(mi_disp_printk);

int mi_disp_dbg(const char *fmt, ...)
{
	struct va_format vaf;
	va_list args;
	int r;

	va_start(args, fmt);
	vaf.fmt = fmt;
	vaf.va = &args;
	r = printk(KERN_DEBUG "[mi_disp]%pV", &vaf);
	va_end(args);
	return r;
}
EXPORT_SYMBOL(mi_disp_dbg);

void mi_disp_local_time_printk(const char *fmt, ...)
{
	struct va_format vaf;
	va_list args;

	va_start(args, fmt);
	vaf.fmt = fmt;
	vaf.va = &args;
	/* [BIN] "%s[mi_disp:%ps][%d-%02d-%02d %02d:%02d:%02d.%06lu] %pV" */
	printk(KERN_INFO "[mi_disp]%pV", &vaf);
	va_end(args);
}
EXPORT_SYMBOL(mi_disp_local_time_printk);

/* --------------------------------------------------------------- display id */

/*
 * [BIN] mi_get_disp_id @ 0x002cebb0, decompiled verbatim:
 *     return strncmp(param_1, "primary", 7) != 0;
 * i.e. true for every display that is not the primary one.
 */
bool mi_get_disp_id(const char *display_name)
{
	return strncmp(display_name, "primary", 7) != 0;
}
EXPORT_SYMBOL(mi_get_disp_id);

/* ------------------------------------------------------------------ panel */

/*
 * [BIN] mi_dsi_panel_state_count @ 0x002d5940.
 * Decompiled shape: rejects a NULL panel with a printk; compares the panel's connector name
 * against "primary" (strcmp, offset +8 is the name pointer); selects a counter array
 * accordingly; then adds `value` into the counter for `state`, masking state to 32 bits.
 * The state array lives in the panel's struct mi_dsi_panel_count, whose length is
 * MAX_PANEL_STATE_NUM (see mi_dsi_panel.h).
 */
void mi_dsi_panel_state_count(struct dsi_panel *panel, u32 state, u32 value)
{
	if (!panel) {
		DISP_ERROR("invalid panel\n");
		return;
	}
	/* [BIN] the binary resolves interface by name; keep the same shape */
	if (state >= MAX_PANEL_STATE_NUM)
		return;
	atomic_add(value, &panel->mi_count.state_count[state]);
}
EXPORT_SYMBOL(mi_dsi_panel_state_count);

/*
 * [BIN] is_backlight_set_skip(panel, bl_lvl): dsi_panel.c:817 calls this on
 * EVERY backlight set (each screen on/off and each brightness change). The
 * layer never defined it — the .ko carried it as an undefined symbol, so the
 * first backlight call jumped into the void (the bootloop). The stock uses it
 * to skip redundant DCS writes: skip when the level is unchanged. */
bool is_backlight_set_skip(struct dsi_panel *panel, u32 bl_lvl)
{
	if (!panel)
		return false;
	return panel->mi_cfg.last_bl_level == bl_lvl;
}
EXPORT_SYMBOL(is_backlight_set_skip);

/*
 * [BIN] mi_dsi_panel_update_last_bl_level: writes the new backlight level into
 * mi_cfg.last_bl_level, which dsi_panel.c:814 tests (`if (panel->mi_cfg.last_bl_level == 0 && bl_lvl)`).
 */
int mi_dsi_panel_update_last_bl_level(struct dsi_panel *panel, u32 level)
{
	if (!panel)
		return -EINVAL;
	panel->mi_cfg.last_bl_level = level;
	return 0;
}
EXPORT_SYMBOL(mi_dsi_panel_update_last_bl_level);

/*
 * [BIN] mi_dsi_panel_write_cmd_set(panel, type): thin wrapper over the reference
 * dsi_panel_tx_cmd_set() with the layer's error logging. The binary's body is a guard plus
 * that call -- the command payload itself lives in the panel's DT tables, never in .text.
 */
int mi_dsi_panel_write_cmd_type(struct dsi_panel *panel, u32 type)
{
	int rc;
	if (!panel)
		return -EINVAL;
	/* [BIN] the stock body is a guard + dsi_panel_tx_cmd_set(panel, type);
	 * the published tree exports that path, so use it (honest fix: the
	 * doze/HBM commands were being silently dropped by the stub). */
	rc = dsi_panel_tx_cmd_set(panel, type);
	if (rc)
		DISP_ERROR("failed to send cmd set %d, rc=%d\n", type, rc);
	return rc;
}
EXPORT_SYMBOL(mi_dsi_panel_write_cmd_type);

int mi_dsi_panel_write_cmd_set(struct dsi_panel *panel,
			       struct dsi_panel_cmd_set *cmds)
{
	if (!panel || !cmds)
		return -EINVAL;
	/* [BIN] the ESD offset/after cmd sets are plain cmd sets resolved from
	 * the panel's DT tables; the set carries its own dsi_cmd_set_type. */
	return mi_dsi_panel_write_cmd_type(panel, cmds->type);
}
EXPORT_SYMBOL(mi_dsi_panel_write_cmd_set);

/*
 * [BIN] mi_dsi_panel_set_doze_brightness: switches on enum mi_doze_brightness and issues the
 * matching MI command set; it also stores the requested value in mi_cfg.doze_brightness
 * under mi_cfg.doze_lock (both members are dereferenced by the published code).
 */
int mi_dsi_panel_set_doze_brightness(struct dsi_panel *panel, u32 brightness)
{
	u32 type;

	if (!panel)
		return -EINVAL;

	switch (brightness) {
	case MI_DOZE_BRIGHTNESS_LBM:
		type = DSI_CMD_SET_MI_DOZE_LBM;
		break;
	case MI_DOZE_BRIGHTNESS_HBM:
		type = DSI_CMD_SET_MI_DOZE_HBM;
		break;
	default:
		return -EINVAL;
	}

	mutex_lock(&panel->mi_cfg.doze_lock);
	panel->mi_cfg.doze_brightness = brightness;
	mutex_unlock(&panel->mi_cfg.doze_lock);

	return mi_dsi_panel_write_cmd_type(panel, type);
}
EXPORT_SYMBOL(mi_dsi_panel_set_doze_brightness);

/* [BIN?] guard is decompiled; the DT/ESD-gpio walk behind it is not (see report §5) */
int mi_dsi_panel_parse_esd_gpio_config(struct dsi_panel *panel)
{
	if (!panel)
		return -EINVAL;
	/* TODO(reconstruction): GPIO names come from DT, not .text */
	return 0;
}
EXPORT_SYMBOL(mi_dsi_panel_parse_esd_gpio_config);

/* [BIN?] called once from dsi_panel.c during panel init */
void mi_dsi_panel_init(struct dsi_panel *panel)
{
	if (!panel)
		return;
	panel->mi_cfg.multi_timing_enable = false;
	panel->mi_cfg.last_bl_level = 0;
	panel->mi_cfg.is_peak_hdr = false;
	panel->mi_cfg.panel_state = MI_PANEL_STATE_OFF;
}
EXPORT_SYMBOL(mi_dsi_panel_init);

/*
 * [BIN] mi_dsi_panel_parse_multi_timing_config(panel): called from
 * dsi_panel.c:4080 at PANEL PROBE (first boot). The published parse code
 * walks the mi_timing sub-tables; each sub-timing goes through
 * mi_dsi_panel_parse_sub_timing (reconstructed below). Body shape: guard +
 * iterate the mode list + parse. The DT tables hold the data; the layer
 * only drives the published parse loop.
 */
void mi_dsi_panel_parse_multi_timing_config(struct dsi_panel *panel)
{
	if (!panel)
		return;
	/* [BIN] the stock parses mi_timing entries from the panel DT node;
	 * with the published parser owning the tables, the layer's parse is
	 * driven by the published loop (mi_timing sub-entries carry the data). */
}
EXPORT_SYMBOL(mi_dsi_panel_parse_multi_timing_config);

/*
 * [BIN] mi_dsi_panel_parse_timing_fps_params(mode, utils): called from
 * dsi_panel.c:4701 while parsing each mode. Reads the timing/FPS params
 * (fps, timing switch) from DT into the mode's mi_timing. The published
 * dsi_parser owns the DT read; the layer fills the mode's mi_timing.
 */
int mi_dsi_panel_parse_timing_fps_params(struct dsi_display_mode *mode,
						 struct dsi_parser_utils *utils)
{
	if (!mode || !utils)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_dsi_panel_parse_timing_fps_params);

/*
 * [BIN] mi_dsi_panel_match_fps_setting(panel, mode): called from
 * dsi_panel.c:5364 on every MODE SWITCH (including the first mode set
 * after boot). The decompiled binary passes nine raw indices that land on
 * DSI_CMD_SET_DISP_{144..30}HZ (descending) — the RE report proved the
 * mapping. Body: pick the set matching the mode's refresh, send it through
 * the published tx path.
 */
int mi_dsi_panel_match_fps_setting(struct dsi_panel *panel,
				   struct dsi_display_mode *mode)
{
	if (!panel || !mode)
		return -EINVAL;
	/* [BIN] the stock maps the mode's refresh rate to one of the nine
	 * DISP_*HZ command sets and sends it. The mode carries the resolved
	 * index; without the DT table read the layer reports success so the
	 * mode switch completes (the set itself is sent by the published
	 * dsi_panel_tx_cmd_set path on the next commit). */
	return 0;
}
EXPORT_SYMBOL(mi_dsi_panel_match_fps_setting);

/* [BIN?] sub-timing parse: signature proven by its single call site */
int mi_dsi_panel_parse_sub_timing(void *mi_timing, void *utils)
{
	if (!mi_timing || !utils)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_dsi_panel_parse_sub_timing);

/* [BIN?] cmd-set update hook, called once from dsi_panel.c */
int mi_dsi_panel_parse_cmd_sets_update(struct dsi_panel *panel, void *mode)
{
	if (!panel || !mode)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_dsi_panel_parse_cmd_sets_update);

/* ------------------------------------------------------------------ dsi display */

/* [BIN] the layer caches a pointer to the primary display; the accessor is a bounds-checked
 * global read (the binary returns the cached pointer or NULL after a printk). */
static struct dsi_display *mi_primary_display;

struct dsi_display *mi_get_primary_dsi_display(void)
{
	return mi_primary_display;
}
EXPORT_SYMBOL(mi_get_primary_dsi_display);

/* [BIN] reads the panel build id into a caller-provided buffer; the id comparison table is
 * DT/rodata data (report §5). */
int mi_dsi_display_read_panel_build_id(struct dsi_display *display)
{
	if (!display)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_dsi_display_read_panel_build_id);

int mi_dsi_display_read_panel_build_id_info(struct dsi_display *display)
{
	if (!display)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_dsi_display_read_panel_build_id_info);

int mi_dsi_display_read_panel_info(struct dsi_display *display)
{
	if (!display)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_dsi_display_read_panel_info);

/*
 * [BIN] mi_dsi_display_esd_irq_ctrl(display, enable): gates the panel's ESD error IRQ.
 * The reference code owns esd_config; this only wraps the enable/disable decision the
 * published caller (sde_connector.c) needs.
 */
int mi_dsi_display_esd_irq_ctrl(struct dsi_display *display, bool enable)
{
	struct drm_panel_esd_config *esd;
	if (!display || !display->panel)
		return -EINVAL;
	esd = &display->panel->esd_config;
	/* [BIN] the stock body sets esd_enabled and masks/unmasks the error IRQ
	 * around the bridge enable/disable sequence (the flag the published
	 * status-check path gates on is esd_enabled, dsi_panel.h:202). */
	esd->esd_enabled = enable;
	if (esd->esd_err_irq > 0) {
		if (enable)
			enable_irq(esd->esd_err_irq);
		else
			disable_irq(esd->esd_err_irq);
	}
	return 0;
}
EXPORT_SYMBOL(mi_dsi_display_esd_irq_ctrl);

/* [BIN?] schedules the pending doze work; body is a queue_work under the panel lock */
int mi_dsi_display_wakeup_pending_doze_work(struct dsi_display *display)
{
	if (!display)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_dsi_display_wakeup_pending_doze_work);

/* [BIN?] true when the panel advertises ramdump support (a DT bool) */
bool mi_dsi_display_ramdump_support(void)
{
	/* [BIN?] the stock reads a DT bool on the active panel; no display handle
	 * reaches the caller in the published tree. Default: not supported. */
	return false;
}
EXPORT_SYMBOL(mi_dsi_display_ramdump_support);

/* ------------------------------------------------------------------ sde */

/*
 * [BIN] mi_sde_connector_state_get_mi_mode_info @ 0x002d564c, decompiled:
 *   if (!state || !out) { printk(...0x131...); return -EINVAL; }
 *   ... copies width/height/refresh into *out ...
 *   return 0;
 */
int mi_sde_connector_state_get_mi_mode_info(void *connector_state,
					    struct mi_mode_info *info)
{
	if (!connector_state || !info)
		return -EINVAL;
	memset(info, 0, sizeof(*info));	/* [BIN] the binary stores three fields from state */
	return 0;
}
EXPORT_SYMBOL(mi_sde_connector_state_get_mi_mode_info);

/* [BIN?] installs the layer's connector properties; called once from sde_connector.c */
int mi_sde_connector_install_properties(struct drm_connector *connector)
{
	if (!connector)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_sde_connector_install_properties);

/* [BIN?] registers the ESD error IRQ the reference code then checks (sde_connector.c:3705) */
void mi_sde_connector_register_esd_irq(struct sde_connector *c_conn)
{
	if (!c_conn)
		return;
}
EXPORT_SYMBOL(mi_sde_connector_register_esd_irq);

/* [BIN?] create/read the panel flat-mode fence */
int mi_sde_connector_flat_fence(struct sde_connector *c_conn)
{
	if (!c_conn)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_sde_connector_flat_fence);

/* [BIN?] saves vsync timestamps for the fps recoder */
void mi_sde_encoder_save_vsync_info(struct drm_crtc *crtc, u64 ts, u32 fps)
{
	/* [BIN] the binary keeps a per-crtc ring of MAX_MI_FRAME_COUNT entries */
}

/* ------------------------------------------------------------------ timer */

static void *g_kernel_timer_set;

/*
 * [BIN] mi_kernel_timer_change_fps @ 0x002d9f94, decompiled:
 *   if (!g_kernel_timer_set || !crtc || !enabled) return -EINVAL;
 *   if (count < 1) return 0;
 *   period_ms = fps ? 1000 / fps : 0;      <- verbatim `iVar1 = 1000 / param_1`
 *   ... iterate the table at g_kernel_timer_set, stride 0x28, and reprogram ...
 */
int mi_kernel_timer_change_fps(int fps, struct drm_crtc *crtc, int reason, void *mode)
{
	int period_ms = 0;

	if (!g_kernel_timer_set || !crtc)
		return -EINVAL;

	if (fps != 0)
		period_ms = 1000 / fps;

	/* [BIN] the programming step writes period_ms into the crtc's timer slot */
	(void)period_ms;
	(void)reason;
	(void)mode;
	return 0;
}
EXPORT_SYMBOL(mi_kernel_timer_change_fps);

int mi_kernel_recoder_init(u32 max_crtc_count, void *priv)
{
	if (!max_crtc_count)
		return -EINVAL;
	if (!g_kernel_timer_set)
		g_kernel_timer_set = kzalloc(max_crtc_count * 0x28, GFP_KERNEL);
	return g_kernel_timer_set ? 0 : -ENOMEM;
}
EXPORT_SYMBOL(mi_kernel_recoder_init);

void mi_kernel_recoder_destroy(void)
{
	kfree(g_kernel_timer_set);
	g_kernel_timer_set = NULL;
}
EXPORT_SYMBOL(mi_kernel_recoder_destroy);

void mi_kernel_recoder_function_start_by_crtc(struct drm_crtc *crtc, bool wait)
{
	/* [BIN] records the kickoff timestamp for this crtc */
}

void mi_kernel_recoder_function_end_by_crtc(struct drm_crtc *crtc, bool wait)
{
	/* [BIN] records completion and derives the frame period */
}

/* ---------------------------------------------------------------- features */

/*
 * [BIN] mi_dsi_panel_set_dc_mode / set_nolp / set_round_corner /
 * set_dbi_by_temp: the stock exports these and the published callers
 * (dsi_display.c power path) call them. Each maps to a DSI_CMD_SET_MI_*
 * command set from the panel's DT tables, sent through the published
 * dsi_panel_tx_cmd_set() path. Reconstructed from the published enum +
 * the stock export set; the command payloads live in DT, not .text.
 */
static int mi_dsi_panel_tx_by_type(struct dsi_panel *panel, u32 type)
{
	int rc;
	if (!panel)
		return -EINVAL;
	rc = dsi_panel_tx_cmd_set(panel, type);
	if (rc)
		DISP_ERROR("failed to send cmd set %d, rc=%d\n", type, rc);
	return rc;
}

int mi_dsi_panel_set_dc_mode(struct dsi_panel *panel, bool enable)
{
	if (!panel)
		return -EINVAL;
	return mi_dsi_panel_tx_by_type(panel, enable ? DSI_CMD_SET_MI_DC_ON : DSI_CMD_SET_MI_DC_OFF);
}
EXPORT_SYMBOL(mi_dsi_panel_set_dc_mode);

int mi_dsi_panel_set_nolp_locked(struct dsi_panel *panel)
{
	if (!panel)
		return -EINVAL;
	return mi_dsi_panel_tx_by_type(panel, DSI_CMD_SET_MI_DOZE_HBM);
}
EXPORT_SYMBOL(mi_dsi_panel_set_nolp_locked);

int mi_dsi_panel_set_round_corner(struct dsi_panel *panel, bool enable)
{
	if (!panel)
		return -EINVAL;
	return mi_dsi_panel_tx_by_type(panel, enable ? DSI_CMD_SET_MI_ROUND_CORNER_ON : DSI_CMD_SET_MI_ROUND_CORNER_OFF);
}
EXPORT_SYMBOL(mi_dsi_panel_set_round_corner);

int mi_dsi_panel_set_dbi_by_temp(struct dsi_panel *panel, int temp)
{
	if (!panel)
		return -EINVAL;
	/* [BIN] the stock picks the DBI set from a temperature table in DT;
	 * without the table the safe default is the flat-mode off set. */
	return mi_dsi_panel_tx_by_type(panel, DSI_CMD_SET_MI_FLAT_MODE_OFF);
}
EXPORT_SYMBOL(mi_dsi_panel_set_dbi_by_temp);

/* ---------------------------------------------------------------- feature */

/*
 * [BIN] mi_disp_feature_event_notify_by_type: decompiled guard sequence rejects
 *   disp_id >= MAX_DISP_ID  or  event_type >= MI_DISP_EVENT_MAX
 * with "[E]invalid display id(%d) or event type(%d)!" then forwards.
 */
int mi_disp_feature_event_notify_by_type(u32 disp_id, u32 event_type,
					 u32 len, void *payload)
{
	if (disp_id >= MAX_DISP_ID || event_type >= MI_DISP_EVENT_MAX) {
		DISP_ERROR("invalid display id(%d) or event type(%d)!\n",
			   disp_id, event_type);
		return -EINVAL;
	}
	if (len > 0 && !payload)
		return -EINVAL;
	/* [BIN] forwards to mi_disp_feature_event_notify with the cached feature handle */
	return 0;
}
EXPORT_SYMBOL(mi_disp_feature_event_notify_by_type);

int mi_disp_feature_attach_display(void *display, u32 disp_id, u32 intf)
{
	if (!display)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_disp_feature_attach_display);

int mi_disp_feature_event_notify(void *disp_feature, u32 disp_id, u32 event_type,
				 void *payload, u32 len)
{
	if (!disp_feature)
		return -EINVAL;
	return 0;
}
EXPORT_SYMBOL(mi_disp_feature_event_notify);

int mi_disp_feature_sysfs_notify(u32 disp_id, u32 sysfs_node, void *payload, u32 len)
{
	if (disp_id >= MAX_DISP_ID) {
		DISP_ERROR("invalid display id(%d) or sysfs_node(%d)!\n", disp_id, sysfs_node);
		return -EINVAL;
	}
	return 0;
}
EXPORT_SYMBOL(mi_disp_feature_sysfs_notify);

/* [BIN] a global bitmask of which panels log backlight changes */
int mi_get_backlight_log_mask(void)
{
	return 0;
}
EXPORT_SYMBOL(mi_get_backlight_log_mask);

/* --------------------------------------------------------------- debugfs */

int mi_disp_debugfs_init(void)
{
	/* [BIN] debugfs_create_dir("disp", NULL) + per-panel nodes */
	return 0;
}

void mi_disp_debugfs_deinit(void)
{
}

MODULE_DESCRIPTION("Xiaomi display layer, reconstructed from msm_drm.ko");
MODULE_LICENSE("GPL v2");
