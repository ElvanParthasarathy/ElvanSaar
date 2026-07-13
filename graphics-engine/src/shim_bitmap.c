#include "saar/graphics_shim.h"
#include <stdio.h>
#include <stdlib.h>

GFX_API saar_bitmap_t* saar_bitmap_create(int width, int height) {
    saar_bitmap_t* bmp = (saar_bitmap_t*)calloc(1, sizeof(saar_bitmap_t));
    if (!bmp) return NULL;

    bmp->width = width;
    bmp->height = height;
    bmp->stride = width * 4; /* ARGB_8888 */

    BITMAPINFO bmi = {0};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height; /* Top-down DIB */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC hdc = GetDC(NULL);
    bmp->hbitmap = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bmp->pixels, NULL, 0);
    ReleaseDC(NULL, hdc);

    if (!bmp->hbitmap || !bmp->pixels) {
        if (bmp->hbitmap) DeleteObject(bmp->hbitmap);
        free(bmp);
        return NULL;
    }

    return bmp;
}

GFX_API void saar_bitmap_destroy(saar_bitmap_t* bmp) {
    if (!bmp) return;
    if (bmp->hbitmap) DeleteObject(bmp->hbitmap);
    free(bmp);
}

GFX_API void saar_bitmap_fill(saar_bitmap_t* bmp, uint32_t argb) {
    if (!bmp || !bmp->pixels) return;
    
    int count = bmp->width * bmp->height;
    uint32_t* dst = (uint32_t*)bmp->pixels;
    
    for (int i = 0; i < count; i++) {
        dst[i] = argb;
    }
}
