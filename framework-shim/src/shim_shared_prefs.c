/*
 * SAAR — SharedPreferences Shim
 *
 * Implements android.content.SharedPreferences backed by
 * Windows INI-style files in %LOCALAPPDATA%/SAAR/data/<pkg>/shared_prefs/
 *
 * WhatsApp uses SharedPreferences EXTENSIVELY for:
 *   - Registration state
 *   - User preferences
 *   - Feature flags
 *   - Encryption keys
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ──────────────────────────────────────────────
 * Preferences File I/O
 * ────────────────────────────────────────────── */

static void build_prefs_path(const char* name, char* out, size_t out_size) {
    const char* data_dir = saar_context_get_data_dir();
    if (!data_dir || data_dir[0] == '\0') {
        snprintf(out, out_size, "%s.xml", name);
    } else {
        snprintf(out, out_size, "%s\\shared_prefs\\%s.xml", data_dir, name);
    }
}

static void prefs_load(saar_prefs_t* prefs) {
    FILE* fp = fopen(prefs->file_path, "r");
    if (!fp) return;
    
    char line[SAAR_PREFS_MAX_KEY + SAAR_PREFS_MAX_VALUE + 10];
    while (fgets(line, sizeof(line), fp) && prefs->count < SAAR_PREFS_MAX_KEYS) {
        /* Format: type|key=value */
        char* eq = strchr(line, '=');
        if (!eq) continue;
        
        /* Remove newline */
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') line[len - 1] = '\0';
        if (len > 1 && line[len - 2] == '\r') line[len - 2] = '\0';
        
        *eq = '\0';
        const char* key_part = line;
        const char* val_part = eq + 1;
        
        /* Parse type prefix */
        int type = 0;
        const char* actual_key = key_part;
        if (key_part[0] && key_part[1] == '|') {
            type = key_part[0] - '0';
            actual_key = key_part + 2;
        }
        
        saar_prefs_entry_t* e = &prefs->entries[prefs->count++];
        strncpy(e->key, actual_key, SAAR_PREFS_MAX_KEY - 1);
        strncpy(e->value, val_part, SAAR_PREFS_MAX_VALUE - 1);
        e->type = type;
    }
    
    fclose(fp);
}

static void prefs_save(saar_prefs_t* prefs) {
    FILE* fp = fopen(prefs->file_path, "w");
    if (!fp) {
        fprintf(stderr, "[SAAR-FW] Cannot write prefs: %s\n", prefs->file_path);
        return;
    }
    
    for (int i = 0; i < prefs->count; i++) {
        fprintf(fp, "%d|%s=%s\n",
                prefs->entries[i].type,
                prefs->entries[i].key,
                prefs->entries[i].value);
    }
    
    fclose(fp);
    prefs->dirty = 0;
}

/* ──────────────────────────────────────────────
 * SharedPreferences API
 * ────────────────────────────────────────────── */

FW_API saar_prefs_t* saar_prefs_open(const char* name) {
    saar_prefs_t* prefs = (saar_prefs_t*)calloc(1, sizeof(saar_prefs_t));
    if (!prefs) return NULL;
    
    strncpy(prefs->name, name, sizeof(prefs->name) - 1);
    build_prefs_path(name, prefs->file_path, sizeof(prefs->file_path));
    
    prefs_load(prefs);
    return prefs;
}

FW_API void saar_prefs_close(saar_prefs_t* prefs) {
    if (!prefs) return;
    if (prefs->dirty) prefs_save(prefs);
    free(prefs);
}

static saar_prefs_entry_t* find_entry(saar_prefs_t* prefs, const char* key) {
    for (int i = 0; i < prefs->count; i++) {
        if (strcmp(prefs->entries[i].key, key) == 0) {
            return &prefs->entries[i];
        }
    }
    return NULL;
}

static saar_prefs_entry_t* ensure_entry(saar_prefs_t* prefs, const char* key) {
    saar_prefs_entry_t* e = find_entry(prefs, key);
    if (e) return e;
    if (prefs->count >= SAAR_PREFS_MAX_KEYS) return NULL;
    e = &prefs->entries[prefs->count++];
    strncpy(e->key, key, SAAR_PREFS_MAX_KEY - 1);
    return e;
}

FW_API const char* saar_prefs_get_string(saar_prefs_t* prefs, const char* key,
                                          const char* default_val) {
    saar_prefs_entry_t* e = find_entry(prefs, key);
    return (e && e->type == 0) ? e->value : default_val;
}

FW_API int saar_prefs_get_int(saar_prefs_t* prefs, const char* key, int default_val) {
    saar_prefs_entry_t* e = find_entry(prefs, key);
    return (e && e->type == 1) ? atoi(e->value) : default_val;
}

FW_API int64_t saar_prefs_get_long(saar_prefs_t* prefs, const char* key, int64_t default_val) {
    saar_prefs_entry_t* e = find_entry(prefs, key);
    return (e && e->type == 2) ? _atoi64(e->value) : default_val;
}

FW_API int saar_prefs_get_bool(saar_prefs_t* prefs, const char* key, int default_val) {
    saar_prefs_entry_t* e = find_entry(prefs, key);
    return (e && e->type == 4) ? (strcmp(e->value, "true") == 0 ? 1 : 0) : default_val;
}

FW_API void saar_prefs_put_string(saar_prefs_t* prefs, const char* key, const char* value) {
    saar_prefs_entry_t* e = ensure_entry(prefs, key);
    if (!e) return;
    e->type = 0;
    strncpy(e->value, value, SAAR_PREFS_MAX_VALUE - 1);
    prefs->dirty = 1;
}

FW_API void saar_prefs_put_int(saar_prefs_t* prefs, const char* key, int value) {
    saar_prefs_entry_t* e = ensure_entry(prefs, key);
    if (!e) return;
    e->type = 1;
    snprintf(e->value, SAAR_PREFS_MAX_VALUE, "%d", value);
    prefs->dirty = 1;
}

FW_API void saar_prefs_put_long(saar_prefs_t* prefs, const char* key, int64_t value) {
    saar_prefs_entry_t* e = ensure_entry(prefs, key);
    if (!e) return;
    e->type = 2;
    snprintf(e->value, SAAR_PREFS_MAX_VALUE, "%lld", value);
    prefs->dirty = 1;
}

FW_API void saar_prefs_put_bool(saar_prefs_t* prefs, const char* key, int value) {
    saar_prefs_entry_t* e = ensure_entry(prefs, key);
    if (!e) return;
    e->type = 4;
    strncpy(e->value, value ? "true" : "false", SAAR_PREFS_MAX_VALUE - 1);
    prefs->dirty = 1;
}

FW_API int saar_prefs_commit(saar_prefs_t* prefs) {
    if (!prefs) return 0;
    prefs_save(prefs);
    return 1;
}

FW_API void saar_prefs_apply(saar_prefs_t* prefs) {
    /* Apply is asynchronous commit — for now, same as commit */
    saar_prefs_commit(prefs);
}

/* ──────────────────────────────────────────────
 * JNI Registration
 * ────────────────────────────────────────────── */

static saar_jvalue_t native_sp_getString(void* env, saar_object_t* thiz,
                                          saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    saar_jvalue_t r;
    r.l = NULL;
    
    if (argc >= 1 && args[0].l) {
        const char* key = saar_string_to_utf8((saar_string_t*)args[0].l);
        const char* def = (argc >= 2 && args[1].l) ?
            saar_string_to_utf8((saar_string_t*)args[1].l) : "";
        
        /* Use default prefs for now */
        saar_prefs_t* p = saar_prefs_open("default_prefs");
        if (p) {
            const char* val = saar_prefs_get_string(p, key, def);
            r.l = (saar_object_t*)saar_string_alloc(val);
            saar_prefs_close(p);
        }
    }
    return r;
}

static saar_jvalue_t native_sp_getInt(void* env, saar_object_t* thiz,
                                       saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    saar_jvalue_t r;
    r.i = 0;
    
    if (argc >= 1 && args[0].l) {
        const char* key = saar_string_to_utf8((saar_string_t*)args[0].l);
        int def = (argc >= 2) ? args[1].i : 0;
        saar_prefs_t* p = saar_prefs_open("default_prefs");
        if (p) {
            r.i = saar_prefs_get_int(p, key, def);
            saar_prefs_close(p);
        }
    }
    return r;
}

static saar_jvalue_t native_sp_getBoolean(void* env, saar_object_t* thiz,
                                           saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    saar_jvalue_t r;
    r.i = 0;
    
    if (argc >= 1 && args[0].l) {
        const char* key = saar_string_to_utf8((saar_string_t*)args[0].l);
        int def = (argc >= 2) ? args[1].i : 0;
        saar_prefs_t* p = saar_prefs_open("default_prefs");
        if (p) {
            r.i = saar_prefs_get_bool(p, key, def);
            saar_prefs_close(p);
        }
    }
    return r;
}

static saar_jvalue_t native_sp_contains(void* env, saar_object_t* thiz,
                                         saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    saar_jvalue_t r;
    r.i = 0;
    
    if (argc >= 1 && args[0].l) {
        const char* key = saar_string_to_utf8((saar_string_t*)args[0].l);
        saar_prefs_t* p = saar_prefs_open("default_prefs");
        if (p) {
            r.i = (find_entry(p, key) != NULL) ? 1 : 0;
            saar_prefs_close(p);
        }
    }
    return r;
}

FW_API int saar_shim_shared_prefs_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    saar_class_t* klass = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    if (!klass) return -1;
    
    klass->descriptor = "Landroid/content/SharedPreferences;";
    klass->status = CLASS_INITIALIZED;
    klass->access_flags = ACC_PUBLIC | ACC_INTERFACE;
    klass->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    
    klass->methods = (saar_method_t*)calloc(4, sizeof(saar_method_t));
    klass->method_count = 4;
    
    klass->methods[0].name = "getString";
    klass->methods[0].type = METHOD_NATIVE;
    klass->methods[0].native_impl = native_sp_getString;
    klass->methods[0].declaring_class = klass;
    
    klass->methods[1].name = "getInt";
    klass->methods[1].type = METHOD_NATIVE;
    klass->methods[1].native_impl = native_sp_getInt;
    klass->methods[1].declaring_class = klass;
    
    klass->methods[2].name = "getBoolean";
    klass->methods[2].type = METHOD_NATIVE;
    klass->methods[2].native_impl = native_sp_getBoolean;
    klass->methods[2].declaring_class = klass;
    
    klass->methods[3].name = "contains";
    klass->methods[3].type = METHOD_NATIVE;
    klass->methods[3].native_impl = native_sp_contains;
    klass->methods[3].declaring_class = klass;
    
    if (cl->class_count < MAX_LOADED_CLASSES) {
        cl->classes[cl->class_count++] = klass;
    }
    
    printf("[SAAR-FW] SharedPreferences shim registered (file-backed KV store).\n");
    return 0;
}
