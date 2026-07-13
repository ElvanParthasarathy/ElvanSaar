/*
 * SAAR — Graphics Rendering API (Android Canvas -> Win32 GDI Bridge)
 *
 * This shim avoids compiling the entire Skia engine (~5GB) by directly
 * translating Android's Canvas, Bitmap, and Paint concepts into native
 * Windows GDI/Direct2D commands. 
 *
 * A Win32 Window (HWND) acts as the Android "Surface".
 */

#ifndef SAAR_GRAPHICS_SHIM_H
#define SAAR_GRAPHICS_SHIM_H

#include <windows.h>
#include <stdint.h>
#include "saar/art_runtime.h"

#ifdef _WIN32
    #define GFX_API
#else
    #define GFX_API
#endif

/* ──────────────────────────────────────────────
 * Android Surface -> Win32 Window Bridge
 * ────────────────────────────────────────────── */

typedef struct saar_surface {
    HWND    hwnd;
    HDC     hdc;
    int     width;
    int     height;
    char    title[256];
    int     is_active;
} saar_surface_t;

/* Create the main app window that holds the Android View hierarchy */
GFX_API saar_surface_t* saar_surface_create(const char* title, int width, int height);

/* Run the Win32 message loop for this surface (blocking) */
GFX_API void saar_surface_loop(saar_surface_t* surface);

/* Process a single message pump tick (non-blocking) - returns 1 if running, 0 if closed */
GFX_API int saar_surface_tick(saar_surface_t* surface);

/* Destroy the surface */
GFX_API void saar_surface_destroy(saar_surface_t* surface);

/* ──────────────────────────────────────────────
 * Android Bitmap -> Win32 DIB Section
 * ────────────────────────────────────────────── */

typedef struct saar_bitmap {
    HBITMAP hbitmap;
    void*   pixels;
    int     width;
    int     height;
    int     stride;
} saar_bitmap_t;

GFX_API saar_bitmap_t* saar_bitmap_create(int width, int height);
GFX_API void saar_bitmap_destroy(saar_bitmap_t* bmp);
GFX_API void saar_bitmap_fill(saar_bitmap_t* bmp, uint32_t argb);

/* ──────────────────────────────────────────────
 * Android Canvas & Paint -> Win32 HDC Drawing
 * ────────────────────────────────────────────── */

typedef struct saar_paint {
    uint32_t    color;
    int         stroke_width;
    int         style; /* 0=FILL, 1=STROKE, 2=FILL_AND_STROKE */
    int         text_size;
} saar_paint_t;

typedef struct saar_canvas {
    HDC             hdc;
    saar_surface_t* surface;
    saar_bitmap_t*  bitmap;
} saar_canvas_t;

GFX_API void saar_paint_init(saar_paint_t* paint);

/* Create a canvas targeting a screen surface */
GFX_API saar_canvas_t* saar_canvas_create_for_surface(saar_surface_t* surface);

/* Create an offscreen canvas targeting a bitmap */
GFX_API saar_canvas_t* saar_canvas_create_for_bitmap(saar_bitmap_t* bitmap);
GFX_API void saar_canvas_destroy(saar_canvas_t* canvas);

/* Drawing Commands */
GFX_API void saar_canvas_draw_rect(saar_canvas_t* canvas, int left, int top, int right, int bottom, const saar_paint_t* paint);
GFX_API void saar_canvas_draw_circle(saar_canvas_t* canvas, int cx, int cy, int radius, const saar_paint_t* paint);
GFX_API void saar_canvas_draw_bitmap(saar_canvas_t* canvas, saar_bitmap_t* bitmap, int left, int top, const saar_paint_t* paint);
GFX_API void saar_canvas_draw_text(saar_canvas_t* canvas, const char* text, int x, int y, const saar_paint_t* paint);

/* Display */
GFX_API void saar_surface_present(saar_surface_t* surface, saar_canvas_t* canvas);

/* ──────────────────────────────────────────────
 * JNI Registration
 * ────────────────────────────────────────────── */

GFX_API int saar_graphics_init(saar_runtime_t* rt);
GFX_API int saar_shim_canvas_register(saar_class_loader_t* cl);
GFX_API int saar_shim_bitmap_register(saar_class_loader_t* cl);

#endif /* SAAR_GRAPHICS_SHIM_H */
