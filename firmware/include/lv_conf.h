/* LVGL for every environment that draws the touchscreen view: only the parts it uses. */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565
#define LV_MEM_SIZE (128U * 1024U)
/* On the Device the pool is in PSRAM: internal memory is what WiFi and TLS need. */
#ifdef ESP_PLATFORM
#define LV_MEM_POOL_INCLUDE <esp32-hal-psram.h>
#define LV_MEM_POOL_ALLOC ps_malloc
#endif
#define LV_FONT_MONTSERRAT_14 0
#define LV_FONT_CUSTOM_DECLARE       \
  LV_FONT_DECLARE(inter_regular_16)  \
  LV_FONT_DECLARE(inter_regular_20)  \
  LV_FONT_DECLARE(inter_regular_22)  \
  LV_FONT_DECLARE(inter_semibold_20) \
  LV_FONT_DECLARE(inter_semibold_22) \
  LV_FONT_DECLARE(inter_semibold_24)
#define LV_FONT_DEFAULT &inter_regular_20
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO 0
#define LV_USE_LOG 0
#define LV_USE_LODEPNG 1

#ifndef LV_USE_TEST
#define LV_USE_TEST 0
#endif
#define LV_USE_TEST_SCREENSHOT_COMPARE LV_USE_TEST
/* Screenshot and snapshot buffers are ~614 KB, larger than LV_MEM_SIZE: use the C heap there. */
#if LV_USE_TEST || LV_USE_SDL
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_FS_STDIO 1 /* lodepng reads and writes PNG through lv_fs */
#define LV_FS_STDIO_LETTER 'S'
#define LV_FS_STDIO_PATH ""
#endif
/* 1 only to regenerate references: LVGL then passes even if the write fails. */
#ifndef LV_TEST_SCREENSHOT_CREATE_REFERENCE_IMAGE
#define LV_TEST_SCREENSHOT_CREATE_REFERENCE_IMAGE 0
#endif

#define LV_USE_LABEL 1
#define LV_USE_BUTTONMATRIX 1
#define LV_USE_KEYBOARD 0
#define LV_USE_TEXTAREA 0
#define LV_USE_IMAGE 0
#define LV_USE_BUTTON 0
#define LV_USE_ANIMIMG 0
#define LV_USE_ARC 0
#define LV_USE_ARCLABEL 0
#define LV_USE_BAR 0
#define LV_USE_CALENDAR 0
#define LV_USE_CANVAS 0
#define LV_USE_CHART 0
#define LV_USE_CHECKBOX 0
#define LV_USE_DROPDOWN 0
#define LV_USE_IMAGEBUTTON 0
#define LV_USE_LED 0
#define LV_USE_LINE 1
#define LV_USE_LIST 0
#define LV_USE_MENU 0
#define LV_USE_MSGBOX 0
#define LV_USE_ROLLER 0
#define LV_USE_SCALE 0
#define LV_USE_SLIDER 0
#define LV_USE_SPAN 0
#define LV_USE_SPINBOX 0
#define LV_USE_SPINNER 0
#define LV_USE_SWITCH 0
#define LV_USE_TABLE 0
#define LV_USE_TABVIEW 0
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0

#endif /*LV_CONF_H*/
