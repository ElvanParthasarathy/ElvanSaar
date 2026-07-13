#include "saar/graphics_shim.h"
#include <stdio.h>
#include <string.h>

#define ASSERT(cond, msg) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "FAIL: %s\n", msg); \
            exit(1); \
        } \
    } while (0)
#define TEST(name) printf("  TEST: %-40s ", #name); fflush(stdout)
#define PASS() printf("[PASS]\n")

void test_graphics_drawing() {
    printf("\n=== Graphics Rendering Test ===\n");
    TEST(surface_create);
    saar_surface_t* surface = saar_surface_create("SAAR Graphics Engine (GDI)", 800, 600);
    ASSERT(surface != NULL, "Failed to create Win32 host surface");
    PASS();

    TEST(bitmap_create);
    saar_bitmap_t* bmp = saar_bitmap_create(800, 600);
    ASSERT(bmp != NULL, "Failed to create DIB section");
    PASS();

    TEST(canvas_create);
    saar_canvas_t* canvas = saar_canvas_create_for_bitmap(bmp);
    ASSERT(canvas != NULL, "Failed to create canvas over bitmap");
    PASS();

    /* Let's draw something mimicking what Android apps typically draw */
    saar_paint_t bg_paint;
    saar_paint_init(&bg_paint);
    bg_paint.color = 0xFFECE5DD; /* WhatsApp-like chat background */
    bg_paint.style = 0; /* FILL */
    
    saar_paint_t chat_bubble;
    saar_paint_init(&chat_bubble);
    chat_bubble.color = 0xFFDCF8C6; /* WhatsApp outgoing green bubble */
    chat_bubble.style = 0; /* FILL */
    
    saar_paint_t text_paint;
    saar_paint_init(&text_paint);
    text_paint.color = 0xFF000000;
    text_paint.text_size = 24;

    /* Fill background */
    saar_canvas_draw_rect(canvas, 0, 0, 800, 600, &bg_paint);

    /* Draw chat bubble */
    saar_canvas_draw_rect(canvas, 100, 100, 400, 200, &chat_bubble);
    
    /* Draw text */
    saar_canvas_draw_text(canvas, "Hello from Android Canvas -> Win32 GDI Bridge!", 120, 140, &text_paint);

    /* Present the bitmap to the surface */
    saar_surface_present(surface, canvas);
    printf("  -> Visual check: You should see a WhatsApp-style green chat bubble on a beige background.\n");

    /* Wait for user to close window (or just close after 3 seconds for automated test) */
    printf("  -> Pumping messages for 2 seconds...\n");
    int frames = 0;
    while (saar_surface_tick(surface) && frames < 80) { // ~2 seconds at 40 FPS
        Sleep(25);
        frames++;
    }

    /* Cleanup */
    saar_canvas_destroy(canvas);
    saar_bitmap_destroy(bmp);
    saar_surface_destroy(surface);
    printf("  [PASS]\n");
}

int main(void) {
    printf("\n");
    printf("+==================================================+\n");
    printf("|  SAAR Graphics Engine UI Test Suite               |\n");
    printf("+==================================================+\n");
    
    test_graphics_drawing();

    printf("\n==================================================\n");
    printf("Results: All tests passed cleanly.\n");
    printf("==================================================\n\n");
    
    return 0;
}
