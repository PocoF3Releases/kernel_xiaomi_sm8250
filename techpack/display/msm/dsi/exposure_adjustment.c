/*
 * An exposure adjustment driver based on Qcom DSPP for OLED devices
 *
 * Copyright (C) 2012-2014, The Linux Foundation. All rights reserved.
 * Copyright (C) Sony Mobile Communications Inc. All rights reserved.
 * Copyright (C) 2014-2018, AngeloGioacchino Del Regno <kholk11@gmail.com>
 * Copyright (C) 2018, Devries <therkduan@gmail.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 and
 * only version 2 as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 */

#include <linux/workqueue.h>
#include <drm/drm_atomic.h>

#include "dsi_display.h"
#include "dsi_panel.h"
#include "../sde/sde_color_processing.h"
#include "exposure_adjustment.h"

static bool pcc_backlight_enable;

/*
 * The attenuation is programmed with the next frame. Send one if nothing on
 * the screen changes, or the brightness would not follow.
 */
static void ea_panel_commit_work(struct work_struct *work)
{
	struct dsi_display *display = get_main_display();
	struct drm_modeset_acquire_ctx ctx;
	struct drm_crtc_state *crtc_state;
	struct drm_atomic_state *state;
	struct drm_device *dev;
	struct drm_crtc *crtc;
	int rc;

	if (!display || !display->drm_conn)
		return;

	dev = display->drm_conn->dev;
	state = drm_atomic_state_alloc(dev);
	if (!state)
		return;

	drm_modeset_acquire_init(&ctx, 0);
	state->acquire_ctx = &ctx;
retry:
	rc = drm_modeset_lock(&dev->mode_config.connection_mutex, &ctx);
	if (rc)
		goto backoff;

	crtc = display->drm_conn->state ? display->drm_conn->state->crtc : NULL;
	if (!crtc)
		goto out;

	crtc_state = drm_atomic_get_crtc_state(state, crtc);
	if (IS_ERR(crtc_state)) {
		rc = PTR_ERR(crtc_state);
		goto backoff;
	}

	/* A frame from user space may have been faster. */
	if (!crtc_state->active || !sde_cp_crtc_pcc_pending(crtc))
		goto out;

	rc = drm_atomic_commit(state);
backoff:
	if (rc == -EDEADLK) {
		drm_atomic_state_clear(state);
		drm_modeset_backoff(&ctx);
		goto retry;
	}
	if (rc)
		DSI_ERR("failed to apply exposure attenuation, rc=%d\n", rc);
out:
	drm_atomic_state_put(state);
	drm_modeset_drop_locks(&ctx);
	drm_modeset_acquire_fini(&ctx);
}

static DECLARE_WORK(ea_commit_work, ea_panel_commit_work);

static int ea_panel_set_scale(u32 scale)
{
	struct dsi_display *display = get_main_display();
	struct drm_crtc *crtc;
	int rc;

	if (!display || !display->drm_conn || !display->drm_conn->state)
		return -ENODEV;

	crtc = display->drm_conn->state->crtc;
	if (!crtc)
		return -ENODEV;

	rc = sde_cp_crtc_set_pcc_scale(crtc, scale);
	if (rc > 0)
		schedule_work(&ea_commit_work);

	return rc < 0 ? rc : 0;
}

static bool ea_panel_in_low_power(struct dsi_panel *panel)
{
	return panel->power_mode == SDE_MODE_DPMS_LP1 ||
	       panel->power_mode == SDE_MODE_DPMS_LP2;
}

bool ea_panel_is_enabled(void)
{
	return pcc_backlight_enable;
}

void ea_panel_mode_ctrl(struct dsi_display *display, bool enable)
{
	struct dsi_panel *panel = display->panel;

	if (pcc_backlight_enable == enable)
		return;

	pcc_backlight_enable = enable;
	/* The level includes zero, so toggling cannot relight a blanked panel. */
	if (panel->power_mode == SDE_MODE_DPMS_ON)
		dsi_display_set_backlight(display->drm_conn, display,
					  panel->bl_config.bl_level);
}

/* The always-on display has brightness levels of its own. */
void ea_panel_power_mode_changed(struct dsi_display *display)
{
	struct dsi_panel *panel = display->panel;

	if (ea_panel_in_low_power(panel)) {
		if (pcc_backlight_enable)
			ea_panel_set_scale(SDE_CP_PCC_UNITY);
		return;
	}

	/* Leaving low power also turns the high brightness mode off. */
	if (!pcc_backlight_enable && !dsi_panel_has_hbm_range(panel))
		return;

	if (panel->power_mode == SDE_MODE_DPMS_ON &&
		 panel->bl_config.bl_level)
		dsi_display_set_backlight(display->drm_conn, display,
					  panel->bl_config.bl_level);
}

u32 ea_panel_calc_backlight(struct dsi_panel *panel, u32 bl_lvl)
{
	u32 scale;

	/* Keep the attenuation of a blanked panel, or it wakes up too bright. */
	if (!bl_lvl)
		return bl_lvl;

	/* Levels in high brightness mode are on a scale of their own. */
	if (pcc_backlight_enable && bl_lvl < ELVSS_OFF_THRESHOLD &&
	    !panel->mi_cfg.hbm_enabled && !ea_panel_in_low_power(panel)) {
		/*
		 * The light output of the panel is proportional to its level,
		 * and so is the color matrix. Dark shades get lost in a picture
		 * that is attenuated too much, so the panel does the rest.
		 * Never raise the panel brightness if the attenuation could not
		 * be set.
		 */
		scale = max_t(u32, EA_MIN_SCALE,
			      DIV_ROUND_CLOSEST(bl_lvl * SDE_CP_PCC_UNITY,
						ELVSS_OFF_THRESHOLD));
		if (ea_panel_set_scale(scale)) {
			DSI_ERR("failed to set exposure attenuation\n");
			return bl_lvl;
		}
		return DIV_ROUND_CLOSEST(bl_lvl * SDE_CP_PCC_UNITY, scale);
	}

	ea_panel_set_scale(SDE_CP_PCC_UNITY);
	return bl_lvl;
}
