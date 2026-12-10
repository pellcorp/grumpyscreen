#ifndef __ICONS_H__
#define __ICONS_H__

#include "lvgl/lvgl.h"

// Every image the UI can draw, declared once.
//
// The bitmaps are compiled in from assets/ (assets/material at full size,
// assets/material_46 on small screens -- the Makefile picks the directory, the
// symbols are identical either way). Panels refer to them through the named
// constants below rather than declaring `back` for the eleventh time, so
// swapping an icon set is an edit here and nowhere else.
//
// These are extern declarations and constant pointers: an icon nothing
// references links to nothing and costs nothing.

LV_IMG_DECLARE(arrow_down);
LV_IMG_DECLARE(arrow_left);
LV_IMG_DECLARE(arrow_right);
LV_IMG_DECLARE(arrow_up);
LV_IMG_DECLARE(back);
LV_IMG_DECLARE(bed);
LV_IMG_DECLARE(cancel);
LV_IMG_DECLARE(checker);
LV_IMG_DECLARE(clock_img);
LV_IMG_DECLARE(cooldown_img);
LV_IMG_DECLARE(delete_img);
LV_IMG_DECLARE(emergency);
LV_IMG_DECLARE(extrude);
LV_IMG_DECLARE(extrude_img);
LV_IMG_DECLARE(extruder);
LV_IMG_DECLARE(factory_reset_img);
LV_IMG_DECLARE(fan);
LV_IMG_DECLARE(fan_off_img);
LV_IMG_DECLARE(fan_on);
LV_IMG_DECLARE(fine_tune_img);
LV_IMG_DECLARE(firmware_img);
LV_IMG_DECLARE(flow_up_img);
LV_IMG_DECLARE(gui_img);
LV_IMG_DECLARE(heater);
LV_IMG_DECLARE(home);
LV_IMG_DECLARE(home_z);
LV_IMG_DECLARE(hourglass);
LV_IMG_DECLARE(info_img);
LV_IMG_DECLARE(layers_img);
LV_IMG_DECLARE(light_img);
LV_IMG_DECLARE(light_off);
LV_IMG_DECLARE(load_filament_img);
LV_IMG_DECLARE(motor_off_img);
LV_IMG_DECLARE(move);
LV_IMG_DECLARE(nav_bypass);
LV_IMG_DECLARE(nav_console);
LV_IMG_DECLARE(nav_home);
LV_IMG_DECLARE(nav_spool);
LV_IMG_DECLARE(nav_spoolman);
LV_IMG_DECLARE(nav_tools);
LV_IMG_DECLARE(pa_plus_img);
LV_IMG_DECLARE(pause_img);
LV_IMG_DECLARE(print);
LV_IMG_DECLARE(refresh_img);
LV_IMG_DECLARE(restart_img);
LV_IMG_DECLARE(infinity_img);
LV_IMG_DECLARE(resume);
LV_IMG_DECLARE(retract_img);
LV_IMG_DECLARE(sd_img);
LV_IMG_DECLARE(shutdown_img);
LV_IMG_DECLARE(speed_up_img);
LV_IMG_DECLARE(support_zip_img);
LV_IMG_DECLARE(switch_stock_img);
LV_IMG_DECLARE(unload_filament_img);
LV_IMG_DECLARE(update_img);
LV_IMG_DECLARE(z_closer);
LV_IMG_DECLARE(z_farther);

namespace Icons {

inline constexpr const lv_img_dsc_t *ARROW_DOWN = &arrow_down;
inline constexpr const lv_img_dsc_t *ARROW_LEFT = &arrow_left;
inline constexpr const lv_img_dsc_t *ARROW_RIGHT = &arrow_right;
inline constexpr const lv_img_dsc_t *ARROW_UP = &arrow_up;
inline constexpr const lv_img_dsc_t *BACK = &back;
inline constexpr const lv_img_dsc_t *BED = &bed;
inline constexpr const lv_img_dsc_t *CANCEL = &cancel;
inline constexpr const lv_img_dsc_t *CHECKER = &checker;
inline constexpr const lv_img_dsc_t *CLOCK_IMG = &clock_img;
inline constexpr const lv_img_dsc_t *COOLDOWN_IMG = &cooldown_img;
inline constexpr const lv_img_dsc_t *DELETE_IMG = &delete_img;
inline constexpr const lv_img_dsc_t *EMERGENCY = &emergency;
inline constexpr const lv_img_dsc_t *EXTRUDE = &extrude;
inline constexpr const lv_img_dsc_t *EXTRUDE_IMG = &extrude_img;
inline constexpr const lv_img_dsc_t *EXTRUDER = &extruder;
inline constexpr const lv_img_dsc_t *FACTORY_RESET_IMG = &factory_reset_img;
inline constexpr const lv_img_dsc_t *FAN = &fan;
inline constexpr const lv_img_dsc_t *FAN_OFF_IMG = &fan_off_img;
inline constexpr const lv_img_dsc_t *FAN_ON = &fan_on;
inline constexpr const lv_img_dsc_t *FINE_TUNE_IMG = &fine_tune_img;
inline constexpr const lv_img_dsc_t *FIRMWARE_IMG = &firmware_img;
inline constexpr const lv_img_dsc_t *FLOW_UP_IMG = &flow_up_img;
inline constexpr const lv_img_dsc_t *GUI_IMG = &gui_img;
inline constexpr const lv_img_dsc_t *HEATER = &heater;
inline constexpr const lv_img_dsc_t *HOME = &home;
inline constexpr const lv_img_dsc_t *HOME_Z = &home_z;
inline constexpr const lv_img_dsc_t *HOURGLASS = &hourglass;
inline constexpr const lv_img_dsc_t *INFO_IMG = &info_img;
inline constexpr const lv_img_dsc_t *LAYERS_IMG = &layers_img;
inline constexpr const lv_img_dsc_t *LIGHT_IMG = &light_img;
inline constexpr const lv_img_dsc_t *LIGHT_OFF = &light_off;
inline constexpr const lv_img_dsc_t *LOAD_FILAMENT_IMG = &load_filament_img;
inline constexpr const lv_img_dsc_t *MOTOR_OFF_IMG = &motor_off_img;
inline constexpr const lv_img_dsc_t *MOVE = &move;
inline constexpr const lv_img_dsc_t *NAV_BYPASS = &nav_bypass;
inline constexpr const lv_img_dsc_t *NAV_CONSOLE = &nav_console;
inline constexpr const lv_img_dsc_t *NAV_HOME = &nav_home;
inline constexpr const lv_img_dsc_t *NAV_SPOOL = &nav_spool;
inline constexpr const lv_img_dsc_t *NAV_SPOOLMAN = &nav_spoolman;
inline constexpr const lv_img_dsc_t *NAV_TOOLS = &nav_tools;
inline constexpr const lv_img_dsc_t *PA_PLUS_IMG = &pa_plus_img;
inline constexpr const lv_img_dsc_t *PAUSE_IMG = &pause_img;
inline constexpr const lv_img_dsc_t *PRINT = &print;
inline constexpr const lv_img_dsc_t *REFRESH_IMG = &refresh_img;
inline constexpr const lv_img_dsc_t *RESTART_IMG = &restart_img;
inline constexpr const lv_img_dsc_t *INFINITY_IMG = &infinity_img;
inline constexpr const lv_img_dsc_t *RESUME = &resume;
inline constexpr const lv_img_dsc_t *RETRACT_IMG = &retract_img;
inline constexpr const lv_img_dsc_t *SD_IMG = &sd_img;
inline constexpr const lv_img_dsc_t *SHUTDOWN_IMG = &shutdown_img;
inline constexpr const lv_img_dsc_t *SPEED_UP_IMG = &speed_up_img;
inline constexpr const lv_img_dsc_t *SUPPORT_ZIP_IMG = &support_zip_img;
inline constexpr const lv_img_dsc_t *SWITCH_STOCK_IMG = &switch_stock_img;
inline constexpr const lv_img_dsc_t *UNLOAD_FILAMENT_IMG = &unload_filament_img;
inline constexpr const lv_img_dsc_t *UPDATE_IMG = &update_img;
inline constexpr const lv_img_dsc_t *Z_CLOSER = &z_closer;
inline constexpr const lv_img_dsc_t *Z_FARTHER = &z_farther;

}  // namespace Icons

#endif  // __ICONS_H__
