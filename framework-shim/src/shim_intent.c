/*
 * SAAR — Intent & Bundle Shim
 *
 * Implements android.content.Intent and android.os.Bundle.
 * Intents are the primary IPC mechanism in Android.
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ── Bundle ── */

FW_API saar_bundle_t* saar_bundle_create(void) {
    return (saar_bundle_t*)calloc(1, sizeof(saar_bundle_t));
}

FW_API void saar_bundle_destroy(saar_bundle_t* b) { free(b); }

static saar_bundle_entry_t* bundle_find(saar_bundle_t* b, const char* key) {
    for (int i = 0; i < b->count; i++) {
        if (strcmp(b->entries[i].key, key) == 0) return &b->entries[i];
    }
    return NULL;
}

FW_API void saar_bundle_put_string(saar_bundle_t* b, const char* key, const char* val) {
    if (!b || b->count >= SAAR_BUNDLE_MAX_ENTRIES) return;
    saar_bundle_entry_t* e = bundle_find(b, key);
    if (!e) e = &b->entries[b->count++];
    strncpy(e->key, key, 127);
    strncpy(e->str_value, val ? val : "", 511);
    e->type = 2;
}

FW_API void saar_bundle_put_int(saar_bundle_t* b, const char* key, int val) {
    if (!b || b->count >= SAAR_BUNDLE_MAX_ENTRIES) return;
    saar_bundle_entry_t* e = bundle_find(b, key);
    if (!e) e = &b->entries[b->count++];
    strncpy(e->key, key, 127);
    e->value.i = val;
    e->type = 0;
}

FW_API const char* saar_bundle_get_string(saar_bundle_t* b, const char* key, const char* def) {
    if (!b) return def;
    saar_bundle_entry_t* e = bundle_find(b, key);
    return (e && e->type == 2) ? e->str_value : def;
}

FW_API int saar_bundle_get_int(saar_bundle_t* b, const char* key, int def) {
    if (!b) return def;
    saar_bundle_entry_t* e = bundle_find(b, key);
    return (e && e->type == 0) ? e->value.i : def;
}

/* ── Intent JNI Methods ── */

static saar_jvalue_t native_intent_getAction(void* env, saar_object_t* thiz,
                                              saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = (saar_object_t*)saar_string_alloc("android.intent.action.MAIN");
    return r;
}

static saar_jvalue_t native_intent_getExtras(void* env, saar_object_t* thiz,
                                              saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = NULL;
    return r;
}

static saar_jvalue_t native_intent_getStringExtra(void* env, saar_object_t* thiz,
                                                    saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.l = NULL;
    return r;
}

static saar_jvalue_t native_intent_hasExtra(void* env, saar_object_t* thiz,
                                             saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r;
    r.i = 0;
    return r;
}

FW_API int saar_shim_intent_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    /* Intent */
    saar_class_t* intent = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    intent->descriptor = "Landroid/content/Intent;";
    intent->status = CLASS_INITIALIZED;
    intent->access_flags = ACC_PUBLIC;
    intent->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    intent->methods = (saar_method_t*)calloc(4, sizeof(saar_method_t));
    intent->method_count = 4;
    intent->methods[0] = (saar_method_t){.name="getAction", .type=METHOD_NATIVE, .native_impl=native_intent_getAction, .declaring_class=intent};
    intent->methods[1] = (saar_method_t){.name="getExtras", .type=METHOD_NATIVE, .native_impl=native_intent_getExtras, .declaring_class=intent};
    intent->methods[2] = (saar_method_t){.name="getStringExtra", .type=METHOD_NATIVE, .native_impl=native_intent_getStringExtra, .declaring_class=intent};
    intent->methods[3] = (saar_method_t){.name="hasExtra", .type=METHOD_NATIVE, .native_impl=native_intent_hasExtra, .declaring_class=intent};
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = intent;
    
    /* Bundle */
    saar_class_t* bundle = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    bundle->descriptor = "Landroid/os/Bundle;";
    bundle->status = CLASS_INITIALIZED;
    bundle->access_flags = ACC_PUBLIC;
    bundle->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    bundle->method_count = 0;
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = bundle;
    
    printf("[SAAR-FW] Intent/Bundle shim registered.\n");
    return 0;
}
