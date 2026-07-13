/*
 * SAAR — Object Model Implementation
 *
 * Allocates and manages Java objects, strings, and arrays.
 * Uses a simple malloc-based allocator (no GC in v1).
 */

#include "saar/object_model.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ──────────────────────────────────────────────
 * Object Allocation
 * ────────────────────────────────────────────── */

ART_API saar_object_t* saar_object_alloc(saar_class_t* klass) {
    if (!klass) return NULL;
    
    size_t total_size = sizeof(saar_object_t) + klass->instance_size;
    saar_object_t* obj = (saar_object_t*)calloc(1, total_size);
    if (!obj) return NULL;
    
    obj->magic = SAAR_OBJ_MAGIC;
    obj->klass = klass;
    obj->lock_word = 0;
    
    return obj;
}

/* ──────────────────────────────────────────────
 * String Allocation
 * ────────────────────────────────────────────── */

ART_API saar_string_t* saar_string_alloc(const char* utf8) {
    if (!utf8) return NULL;
    
    /* Convert UTF-8 to UTF-16 */
    int32_t len = 0;
    const uint8_t* p = (const uint8_t*)utf8;
    while (*p) {
        if (*p < 0x80) { p++; len++; }
        else if (*p < 0xE0) { p += 2; len++; }
        else if (*p < 0xF0) { p += 3; len++; }
        else { p += 4; len += 2; } /* Surrogate pair */
    }
    
    size_t total = sizeof(saar_string_t) + (size_t)(len + 1) * sizeof(uint16_t);
    saar_string_t* str = (saar_string_t*)calloc(1, total);
    if (!str) return NULL;
    
    str->header.magic = SAAR_OBJ_MAGIC;
    str->header.klass = NULL; /* Set by class loader when available */
    str->length = len;
    
    /* Convert UTF-8 → UTF-16 */
    uint16_t* chars = STRING_CHARS(str);
    p = (const uint8_t*)utf8;
    int32_t i = 0;
    while (*p && i < len) {
        if (*p < 0x80) {
            chars[i++] = *p++;
        } else if (*p < 0xE0) {
            chars[i++] = (uint16_t)(((p[0] & 0x1F) << 6) | (p[1] & 0x3F));
            p += 2;
        } else if (*p < 0xF0) {
            chars[i++] = (uint16_t)(((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F));
            p += 3;
        } else {
            /* Surrogate pair for code points > U+FFFF */
            uint32_t cp = ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) |
                          ((p[2] & 0x3F) << 6)  | (p[3] & 0x3F);
            cp -= 0x10000;
            chars[i++] = (uint16_t)(0xD800 | (cp >> 10));
            if (i < len) chars[i++] = (uint16_t)(0xDC00 | (cp & 0x3FF));
            p += 4;
        }
    }
    chars[i] = 0; /* Null terminate */
    
    /* Compute hash (same as java.lang.String.hashCode()) */
    uint32_t hash = 0;
    for (i = 0; i < len; i++) {
        hash = hash * 31 + chars[i];
    }
    str->hash = hash;
    
    return str;
}

ART_API saar_string_t* saar_string_alloc_utf16(const uint16_t* chars, int32_t len) {
    if (!chars || len < 0) return NULL;
    
    size_t total = sizeof(saar_string_t) + (size_t)(len + 1) * sizeof(uint16_t);
    saar_string_t* str = (saar_string_t*)calloc(1, total);
    if (!str) return NULL;
    
    str->header.magic = SAAR_OBJ_MAGIC;
    str->header.klass = NULL;
    str->length = len;
    
    uint16_t* dest = STRING_CHARS(str);
    memcpy(dest, chars, (size_t)len * sizeof(uint16_t));
    dest[len] = 0;
    
    uint32_t hash = 0;
    for (int32_t i = 0; i < len; i++) {
        hash = hash * 31 + dest[i];
    }
    str->hash = hash;
    
    return str;
}

ART_API const char* saar_string_to_utf8(const saar_string_t* str) {
    static __declspec(thread) char buf[4096];
    if (!str) return "";
    
    const uint16_t* chars = STRING_CHARS(str);
    int j = 0;
    
    for (int32_t i = 0; i < str->length && j < 4090; i++) {
        uint16_t c = chars[i];
        if (c < 0x80) {
            buf[j++] = (char)c;
        } else if (c < 0x800) {
            buf[j++] = (char)(0xC0 | (c >> 6));
            buf[j++] = (char)(0x80 | (c & 0x3F));
        } else {
            buf[j++] = (char)(0xE0 | (c >> 12));
            buf[j++] = (char)(0x80 | ((c >> 6) & 0x3F));
            buf[j++] = (char)(0x80 | (c & 0x3F));
        }
    }
    buf[j] = '\0';
    return buf;
}

/* ──────────────────────────────────────────────
 * Array Allocation
 * ────────────────────────────────────────────── */

ART_API saar_array_t* saar_array_alloc(saar_class_t* element_class,
                                        int32_t length, int element_size) {
    if (length < 0) return NULL;
    (void)element_class;
    
    size_t total = sizeof(saar_array_t) + (size_t)length * (size_t)element_size;
    saar_array_t* arr = (saar_array_t*)calloc(1, total);
    if (!arr) return NULL;
    
    arr->header.magic = SAAR_OBJ_MAGIC;
    arr->header.klass = NULL; /* Array class */
    arr->length = length;
    
    return arr;
}

/* ──────────────────────────────────────────────
 * Type Checking
 * ────────────────────────────────────────────── */

ART_API int saar_instanceof(const saar_object_t* obj, const saar_class_t* klass) {
    if (!obj || !klass) return 0;
    
    const saar_class_t* cls = obj->klass;
    while (cls) {
        if (cls == klass) return 1;
        
        /* Check interfaces */
        for (int i = 0; i < cls->interface_count; i++) {
            if (cls->interfaces[i] == klass) return 1;
        }
        
        cls = cls->super_class;
    }
    return 0;
}
