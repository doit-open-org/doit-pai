/**
 * @file lv_port_disp_templ.c
 *
 */

/*Copy this file as "lv_port_disp.c" and set this value to "1" to enable content*/
#include "SDL3/SDL_init.h"
#include "SDL3/SDL_log.h"
#include "SDL3/SDL_pixels.h"
#include "SDL3/SDL_rect.h"
#include "SDL3/SDL_render.h"
#include "SDL3/SDL_surface.h"
#include "SDL3/SDL_video.h"
#include "sdl_port_event.h"
#include <src/display/lv_display.h>
#include <src/misc/lv_color.h>
#include <stdint.h>
#include <stdio.h>
#if 1

/*********************
 *      INCLUDES
 *********************/
#include "lv_port_disp.h"
#include <stdbool.h>

/*********************
 *      DEFINES
 *********************/


/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void disp_init(void);

static void disp_flush(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map);

/**********************
 *  STATIC VARIABLES
 **********************/
 static SDL_Renderer *renderer;
 static SDL_Texture *texture;
 SDL_Window *window;
/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_port_disp_init(void)
{
    /*-------------------------
     * Initialize your display
     * -----------------------*/
    disp_init();

    /*------------------------------------
     * Create a display and set a flush_cb
     * -----------------------------------*/
    lv_display_t * disp = lv_display_create(MY_DISP_HOR_RES, MY_DISP_VER_RES);
    lv_display_set_flush_cb(disp, disp_flush);



    // /* Example 1
    //  * One buffer for partial rendering*/
    // static lv_color_t buf_1_1[MY_DISP_HOR_RES * 10];                          /*A buffer for 10 rows*/
    // lv_display_set_buffers(disp, buf_1_1, NULL, sizeof(buf_1_1), LV_DISPLAY_RENDER_MODE_PARTIAL);

    // /* Example 2
    //  * Two buffers for partial rendering
    //  * In flush_cb DMA or similar hardware should be used to update the display in the background.*/
    // static lv_color_t buf_2_1[MY_DISP_HOR_RES * 10];
    // static lv_color_t buf_2_2[MY_DISP_HOR_RES * 10];
    // lv_display_set_buffers(disp, buf_2_1, buf_2_2, sizeof(buf_2_1), LV_DISPLAY_RENDER_MODE_PARTIAL);

    /* Example 3
     * Two buffers screen sized buffer for double buffering.
     * Both LV_DISPLAY_RENDER_MODE_DIRECT and LV_DISPLAY_RENDER_MODE_FULL works, see their comments*/
    static lv_color32_t buf_3_1[MY_DISP_HOR_RES * MY_DISP_VER_RES];
    static lv_color32_t buf_3_2[MY_DISP_HOR_RES * MY_DISP_VER_RES];
    lv_display_set_buffers(disp, buf_3_1, buf_3_2, sizeof(buf_3_1), LV_DISPLAY_RENDER_MODE_FULL);

}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/*Initialize your display and the required peripherals.*/
static void disp_init(void)
{
  if(SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS)!=0)SDL_Log("%s", SDL_GetError());
#ifdef ANDROID
  window = SDL_CreateWindow("lvgl-screen",MY_DISP_HOR_RES, MY_DISP_VER_RES, SDL_WINDOW_FULLSCREEN);
#else
  window = SDL_CreateWindow("lvgl-screen",MY_DISP_HOR_RES, MY_DISP_VER_RES, SDL_WINDOW_RESIZABLE);
#endif
  if(window==NULL)SDL_Log("%s", SDL_GetError());
  renderer = SDL_CreateRenderer(window,NULL);
  if(renderer==NULL)SDL_Log("%s", SDL_GetError());
  if(SDL_ShowWindow(window)!=0)SDL_Log("%s", SDL_GetError());
  if(SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255))SDL_Log("%s", SDL_GetError());
  if(SDL_RenderClear(renderer))SDL_Log("%s", SDL_GetError());
  texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, MY_DISP_HOR_RES, MY_DISP_VER_RES);
  SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);//缩放模式为临近取样
  if(texture==NULL)SDL_Log("%s", SDL_GetError());
}

volatile bool disp_flush_enabled = true;

/* Enable updating the screen (the flushing process) when disp_flush() is called by LVGL
 */
void disp_enable_update(void)
{
    SDL_Log("enable update");
    disp_flush_enabled = true;
}

/* Disable updating the screen (the flushing process) when disp_flush() is called by LVGL
 */
void disp_disable_update(void)
{
    SDL_Log("disable update");
    disp_flush_enabled = false;
}

/*Flush the content of the internal buffer the specific area on the display.
 *`px_map` contains the rendered image as raw pixel map and it should be copied to `area` on the display.
 *You can use DMA or any hardware acceleration to do this operation in the background but
 *'lv_display_flush_ready()' has to be called when it's finished.*/
static void disp_flush(lv_display_t * disp_drv, const lv_area_t * area, uint8_t * px_map)
{
    
    if(disp_flush_enabled) {
        /*The most simple case (but also the slowest) to put all pixels to the screen one-by-one*/
        // int32_t x;
        // int32_t y;
        // SDL_RenderClear(renderer);
        // for(y = area->y1; y <= area->y2; y++) {
        //     for(x = area->x1; x <= area->x2; x++) {
        //         /*Put a pixel to the display. For example:*/
        //         lv_color32_t px = *((lv_color32_t *)px_map + (y * MY_DISP_HOR_RES + x));
        //         SDL_SetRenderDrawColor(renderer, px.red, px.green, px.blue,
        //                                px.alpha);
        //         SDL_RenderPoint(renderer, x, y);
        //     }
        // }
        float scale_x = sdl_port_event_get_window_scale_x();
        float scale_y = sdl_port_event_get_window_scale_y();
        SDL_Rect rect = {0,0,area->x2-area->x1 + 1,area->y2-area->y1 + 1};
        SDL_UpdateTexture(texture, &rect, px_map, (area->x2-area->x1+1)*2);
        SDL_FRect frect = {0,0,area->x2-area->x1 + 1,area->y2-area->y1 + 1};
        SDL_FRect frect1 = {area->x1,area->y1,(area->x2-area->x1 + 1)*scale_x,(area->y2-area->y1 + 1)*scale_y};
        SDL_RenderTexture(renderer, texture, &frect, &frect1);
        SDL_RenderPresent(renderer);
    }

    /*IMPORTANT!!!
     *Inform the graphics library that you are ready with the flushing*/
    lv_display_flush_ready(disp_drv);
}

#else /*Enable this file at the top*/

/*This dummy typedef exists purely to silence -Wpedantic.*/
typedef int keep_pedantic_happy;
#endif
