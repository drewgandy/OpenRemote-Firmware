#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16
#define LV_COLOR_16_SWAP 0
#define LV_MEM_CUSTOM 1   /* the C library's, so the sanitiser sees misuse */
#define LV_TICK_CUSTOM 0
#define LV_DISP_DEF_REFR_PERIOD 15
#define LV_INDEV_DEF_READ_PERIOD 10
#define LV_USE_LOG 0

/* The device's own fonts, as the firmware builds them. */
#define LV_FONT_MONTSERRAT_10 0
#define LV_FONT_MONTSERRAT_12 0
#define LV_FONT_MONTSERRAT_14 0
#define LV_FONT_MONTSERRAT_16 0
#define LV_FONT_CUSTOM_DECLARE LV_FONT_DECLARE(lv_font_montserrat_10) \
  LV_FONT_DECLARE(lv_font_montserrat_12) LV_FONT_DECLARE(lv_font_montserrat_14) \
  LV_FONT_DECLARE(lv_font_montserrat_16)
#define LV_FONT_DEFAULT &lv_font_montserrat_14

#endif
