#include "saar/graphics_shim.h"
#include <stdio.h>
#include <stdlib.h>

GFX_API void saar_paint_init(saar_paint_t* paint) {
    if (!paint) return;
    paint->color = 0xFF000000; /* Black */
    paint->stroke_width = 1;
    paint->style = 0; /* FILL */
    paint->text_size = 12;
}

GFX_API saar_canvas_t* saar_canvas_create_for_surface(saar_surface_t* surface) {
    if (!surface) return NULL;
    
    saar_canvas_t* canvas = (saar_canvas_t*)calloc(1, sizeof(saar_canvas_t));
    if (!canvas) return NULL;
    
    canvas->surface = surface;
    canvas->hdc = surface->hdc;
    canvas->bitmap = NULL;
    return canvas;
}

GFX_API saar_canvas_t* saar_canvas_create_for_bitmap(saar_bitmap_t* bitmap) {
    if (!bitmap) return NULL;

    saar_canvas_t* canvas = (saar_canvas_t*)calloc(1, sizeof(saar_canvas_t));
    if (!canvas) return NULL;
    
    canvas->surface = NULL;
    canvas->bitmap = bitmap;

    HDC screen_dc = GetDC(NULL);
    canvas->hdc = CreateCompatibleDC(screen_dc);
    ReleaseDC(NULL, screen_dc);

    SelectObject(canvas->hdc, bitmap->hbitmap);
    return canvas;
}

GFX_API void saar_canvas_destroy(saar_canvas_t* canvas) {
    if (!canvas) return;
    
    if (canvas->bitmap && canvas->hdc) {
        DeleteDC(canvas->hdc);
    }
    
    free(canvas);
}

/* Helper to convert Android ARGB to Windows COLORREF (0x00bbggrr) */
static COLORREF argb_to_colorref(uint32_t argb) {
    uint8_t a = (argb >> 24) & 0xFF;
    uint8_t r = (argb >> 16) & 0xFF;
    uint8_t g = (argb >> 8) & 0xFF;
    uint8_t b = argb & 0xFF;
    return RGB(r, g, b);
}

GFX_API void saar_canvas_draw_rect(saar_canvas_t* canvas, int left, int top, int right, int bottom, const saar_paint_t* paint) {
    if (!canvas || !canvas->hdc || !paint) return;

    COLORREF color = argb_to_colorref(paint->color);
    RECT r = { left, top, right, bottom };

    if (paint->style == 0 || paint->style == 2) { /* FILL */
        HBRUSH brush = CreateSolidBrush(color);
        FillRect(canvas->hdc, &r, brush);
        DeleteObject(brush);
    }
    
    if (paint->style == 1 || paint->style == 2) { /* STROKE */
        HPEN pen = CreatePen(PS_SOLID, paint->stroke_width, color);
        HPEN old_pen = (HPEN)SelectObject(canvas->hdc, pen);
        HBRUSH old_brush = (HBRUSH)SelectObject(canvas->hdc, GetStockObject(NULL_BRUSH));
        
        Rectangle(canvas->hdc, left, top, right, bottom);
        
        SelectObject(canvas->hdc, old_brush);
        SelectObject(canvas->hdc, old_pen);
        DeleteObject(pen);
    }
}

GFX_API void saar_canvas_draw_circle(saar_canvas_t* canvas, int cx, int cy, int radius, const saar_paint_t* paint) {
    if (!canvas || !canvas->hdc || !paint) return;

    COLORREF color = argb_to_colorref(paint->color);
    
    HPEN pen = (paint->style == 0) ? (HPEN)GetStockObject(NULL_PEN) : CreatePen(PS_SOLID, paint->stroke_width, color);
    HBRUSH brush = (paint->style == 1) ? (HBRUSH)GetStockObject(NULL_BRUSH) : CreateSolidBrush(color);
    
    HPEN old_pen = (HPEN)SelectObject(canvas->hdc, pen);
    HBRUSH old_brush = (HBRUSH)SelectObject(canvas->hdc, brush);

    Ellipse(canvas->hdc, cx - radius, cy - radius, cx + radius, cy + radius);

    SelectObject(canvas->hdc, old_brush);
    SelectObject(canvas->hdc, old_pen);
    
    if (paint->style != 0) DeleteObject(pen);
    if (paint->style != 1) DeleteObject(brush);
}

GFX_API void saar_canvas_draw_text(saar_canvas_t* canvas, const char* text, int x, int y, const saar_paint_t* paint) {
    if (!canvas || !canvas->hdc || !text || !paint) return;

    COLORREF color = argb_to_colorref(paint->color);
    SetTextColor(canvas->hdc, color);
    SetBkMode(canvas->hdc, TRANSPARENT);

    HFONT font = CreateFontA(
        paint->text_size, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, VARIABLE_PITCH, "Segoe UI"
    );

    HFONT old_font = (HFONT)SelectObject(canvas->hdc, font);
    TextOutA(canvas->hdc, x, y, text, strlen(text));
    
    SelectObject(canvas->hdc, old_font);
    DeleteObject(font);
}

GFX_API void saar_canvas_draw_bitmap(saar_canvas_t* canvas, saar_bitmap_t* bitmap, int left, int top, const saar_paint_t* paint) {
    if (!canvas || !canvas->hdc || !bitmap || !bitmap->hbitmap) return;

    HDC mem_dc = CreateCompatibleDC(canvas->hdc);
    HBITMAP old_bmp = (HBITMAP)SelectObject(mem_dc, bitmap->hbitmap);

    BitBlt(canvas->hdc, left, top, bitmap->width, bitmap->height, mem_dc, 0, 0, SRCCOPY);

    SelectObject(mem_dc, old_bmp);
    DeleteDC(mem_dc);
}

GFX_API void saar_surface_present(saar_surface_t* surface, saar_canvas_t* canvas) {
    /* If the canvas is an off-screen bitmap, we present it to the surface by blitting it */
    if (surface && canvas && canvas->bitmap && canvas->hdc) {
        HDC win_dc = GetDC(surface->hwnd);
        BitBlt(win_dc, 0, 0, canvas->bitmap->width, canvas->bitmap->height, canvas->hdc, 0, 0, SRCCOPY);
        ReleaseDC(surface->hwnd, win_dc);
    }
}
