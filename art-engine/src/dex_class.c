/*
 * SAAR — DEX Class Helper
 *
 * Helper functions for working with classes from DEX files.
 * Handles descriptor parsing and class hierarchy utilities.
 */

#include "saar/class_loader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Reserved for additional class helper utilities */

/* Convert a Java-style class name to DEX descriptor */
/* "com.whatsapp.Main" → "Lcom/whatsapp/Main;" */
void saar_class_name_to_descriptor(const char* class_name, char* out, size_t out_size) {
    if (!class_name || !out || out_size < 4) return;
    
    out[0] = 'L';
    size_t j = 1;
    for (size_t i = 0; class_name[i] && j < out_size - 2; i++) {
        out[j++] = (class_name[i] == '.') ? '/' : class_name[i];
    }
    out[j++] = ';';
    out[j] = '\0';
}

/* Convert a DEX descriptor to Java-style class name */
/* "Lcom/whatsapp/Main;" → "com.whatsapp.Main" */
void saar_descriptor_to_class_name(const char* descriptor, char* out, size_t out_size) {
    if (!descriptor || !out || out_size == 0) return;
    
    if (descriptor[0] == 'L') {
        size_t len = strlen(descriptor);
        size_t copy_len = len - 2; /* Skip L and ; */
        if (copy_len >= out_size) copy_len = out_size - 1;
        memcpy(out, descriptor + 1, copy_len);
        out[copy_len] = '\0';
        for (size_t i = 0; out[i]; i++) {
            if (out[i] == '/') out[i] = '.';
        }
    } else {
        strncpy(out, descriptor, out_size - 1);
        out[out_size - 1] = '\0';
    }
}
