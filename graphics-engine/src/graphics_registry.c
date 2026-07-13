#include "saar/graphics_shim.h"
#include <stdio.h>

/* JNI Mappings for android.graphics.Canvas, Bitmap, Paint */

/* -------------------------------------------------------------------------
 * Bitmap JNI
 * ------------------------------------------------------------------------- */
static saar_jvalue_t jni_bitmap_create(void* env, saar_object_t* clazz, saar_jvalue_t* args, int arg_count) {
    int w = args[0].i;
    int h = args[1].i;
    saar_bitmap_t* bmp = saar_bitmap_create(w, h);
    return (saar_jvalue_t){.l = (void*)bmp};
}

static saar_jvalue_t jni_bitmap_eraseColor(void* env, saar_object_t* obj, saar_jvalue_t* args, int arg_count) {
    saar_bitmap_t* bmp = (saar_bitmap_t*)args[0].l; // Wait, in Android Bitmap.eraseColor is instance method. 'obj' is the Bitmap itself, but we store native ptr in a field.
    // For SAAR, let's say the native pointer is passed as arg[0] or we get it from an int field.
    // Actually, in `test_graphics` we only test from C, we haven't written the Java side yet.
    // Let's just fix the signature first.
    return (saar_jvalue_t){.i = 0};
}

GFX_API int saar_shim_bitmap_register(saar_class_loader_t* cl) {
    saar_class_t* c = saar_class_loader_find_class(cl, "android/graphics/Bitmap");
    if (!c) return -1;
    saar_class_register_native(c, "nativeCreate", "(II)J", jni_bitmap_create);
    saar_class_register_native(c, "eraseColor", "(I)V", jni_bitmap_eraseColor);
    return 0;
}

/* -------------------------------------------------------------------------
 * Canvas JNI
 * ------------------------------------------------------------------------- */
static saar_jvalue_t jni_canvas_create(void* env, saar_object_t* clazz, saar_jvalue_t* args, int arg_count) {
    saar_bitmap_t* bmp = (saar_bitmap_t*)args[0].l;
    saar_canvas_t* canvas = saar_canvas_create_for_bitmap(bmp);
    return (saar_jvalue_t){.l = (void*)canvas};
}

static saar_jvalue_t jni_canvas_drawRect(void* env, saar_object_t* obj, saar_jvalue_t* args, int arg_count) {
    saar_canvas_t* canvas = (saar_canvas_t*)obj;
    float l = *(float*)&args[0].i;
    float t = *(float*)&args[1].i;
    float r = *(float*)&args[2].i;
    float b = *(float*)&args[3].i;
    saar_paint_t* paint = (saar_paint_t*)args[4].l;
    
    saar_canvas_draw_rect(canvas, (int)l, (int)t, (int)r, (int)b, paint);
    return (saar_jvalue_t){.i = 0};
}

GFX_API int saar_shim_canvas_register(saar_class_loader_t* cl) {
    saar_class_t* c = saar_class_loader_find_class(cl, "android/graphics/Canvas");
    if (!c) return -1;
    saar_class_register_native(c, "nativeCreate", "(J)J", jni_canvas_create);
    saar_class_register_native(c, "drawRect", "(FFFFLandroid/graphics/Paint;)V", jni_canvas_drawRect);
    return 0;
}

/* -------------------------------------------------------------------------
 * Global Graphic Init
 * ------------------------------------------------------------------------- */
GFX_API int saar_graphics_init(saar_runtime_t* rt) {
    if (!rt || !rt->class_loader) return -1;
    
    saar_shim_bitmap_register(rt->class_loader);
    saar_shim_canvas_register(rt->class_loader);
    
    printf("[SAAR-GFX] Graphics engine initialized (GDI backend).\n");
    return 0;
}
