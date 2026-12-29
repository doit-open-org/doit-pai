#ifndef __RESOURCE_POOL_H__
#define __RESOURCE_POOL_H__

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

void resource_pool_init(void);
void resource_pool_deinit(void);

lv_font_t* resource_pool_get_font(const char* name);
void const* resource_pool_get_image(const char* name);
#endif