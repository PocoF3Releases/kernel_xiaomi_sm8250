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

#ifndef EXPOSURE_ADJUSTMENT_H
#define EXPOSURE_ADJUSTMENT_H

/*
 * Panel level kept while the picture is attenuated instead. The panel dims by
 * flickering below it.
 */
#define ELVSS_OFF_THRESHOLD        500

/*
 * The picture keeps at least 3/8 of its light, dark shades and their colors
 * get lost below that. The panel level does the rest.
 */
#define EA_MIN_SCALE               (SDE_CP_PCC_UNITY * 3 / 8)

struct dsi_display;
struct dsi_panel;

void ea_panel_mode_ctrl(struct dsi_display *display, bool enable);
bool ea_panel_is_enabled(void);
u32 ea_panel_calc_backlight(struct dsi_panel *panel, u32 bl_lvl);
void ea_panel_power_mode_changed(struct dsi_display *display);
#endif /* EXPOSURE_ADJUSTMENT_H */
