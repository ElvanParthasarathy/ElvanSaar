#include "saar/graphics_shim.h"
#include <stdio.h>
#include <stdlib.h>

/* Window procedure for the SAAR Native Surface */
LRESULT CALLBACK SurfaceWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CLOSE:
            PostQuitMessage(0);
            return 0;
        case WM_DESTROY:
            return 0;
        default:
            return DefWindowProc(hwnd, msg, wParam, lParam);
    }
}

GFX_API saar_surface_t* saar_surface_create(const char* title, int width, int height) {
    static int wndclass_registered = 0;
    const char* class_name = "SaarSurfaceClass";

    if (!wndclass_registered) {
        WNDCLASSA wc = {0};
        wc.lpfnWndProc   = SurfaceWndProc;
        wc.hInstance     = GetModuleHandle(NULL);
        wc.lpszClassName = class_name;
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
        
        if (!RegisterClassA(&wc)) {
            fprintf(stderr, "[SAAR-GFX] Failed to register window class\n");
            return NULL;
        }
        wndclass_registered = 1;
    }

    saar_surface_t* surface = (saar_surface_t*)calloc(1, sizeof(saar_surface_t));
    if (!surface) return NULL;

    surface->width = width;
    surface->height = height;
    strncpy(surface->title, title, sizeof(surface->title) - 1);

    /* Compute full window size including borders */
    RECT rect = {0, 0, width, height};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

    surface->hwnd = CreateWindowA(
        class_name,
        title,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left,
        rect.bottom - rect.top,
        NULL, NULL,
        GetModuleHandle(NULL),
        NULL
    );

    if (!surface->hwnd) {
        free(surface);
        return NULL;
    }

    surface->hdc = GetDC(surface->hwnd);
    surface->is_active = 1;

    ShowWindow(surface->hwnd, SW_SHOW);
    UpdateWindow(surface->hwnd);

    return surface;
}

GFX_API void saar_surface_loop(saar_surface_t* surface) {
    if (!surface || !surface->is_active) return;
    
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    surface->is_active = 0;
}

GFX_API int saar_surface_tick(saar_surface_t* surface) {
    if (!surface || !surface->is_active) return 0;

    MSG msg;
    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            surface->is_active = 0;
            return 0;
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 1;
}

GFX_API void saar_surface_destroy(saar_surface_t* surface) {
    if (!surface) return;
    
    if (surface->hdc && surface->hwnd) {
        ReleaseDC(surface->hwnd, surface->hdc);
    }
    if (surface->hwnd) {
        DestroyWindow(surface->hwnd);
    }
    free(surface);
}
