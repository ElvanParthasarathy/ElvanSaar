/*
 * SAAR — Class Loader Implementation
 *
 * Loads classes from DEX files, resolves hierarchies,
 * builds vtables, and manages class initialization.
 */

#include "saar/class_loader.h"
#include "saar/interpreter.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Global class loader (used by interpreter) */
saar_class_loader_t* g_class_loader = NULL;

/* ──────────────────────────────────────────────
 * Bootstrap Primitive & Core Classes
 * ────────────────────────────────────────────── */

static saar_class_t* create_primitive_class(const char* descriptor) {
    saar_class_t* cls = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    if (!cls) return NULL;
    cls->descriptor = descriptor;
    cls->name = descriptor;
    cls->status = CLASS_INITIALIZED;
    cls->access_flags = ACC_PUBLIC | ACC_FINAL;
    return cls;
}

static saar_class_t* create_bootstrap_class(const char* descriptor, const char* name,
                                              saar_class_t* super) {
    saar_class_t* cls = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    if (!cls) return NULL;
    cls->descriptor = descriptor;
    cls->name = name;
    cls->super_class = super;
    cls->status = CLASS_INITIALIZED;
    cls->access_flags = ACC_PUBLIC;
    return cls;
}

ART_API int saar_classloader_bootstrap(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    /* Primitives */
    cl->prim_void    = create_primitive_class("V");
    cl->prim_boolean = create_primitive_class("Z");
    cl->prim_byte    = create_primitive_class("B");
    cl->prim_char    = create_primitive_class("C");
    cl->prim_short   = create_primitive_class("S");
    cl->prim_int     = create_primitive_class("I");
    cl->prim_long    = create_primitive_class("J");
    cl->prim_float   = create_primitive_class("F");
    cl->prim_double  = create_primitive_class("D");
    
    /* Core classes */
    cl->java_lang_Object = create_bootstrap_class(
        "Ljava/lang/Object;", "java.lang.Object", NULL);
    cl->java_lang_Class = create_bootstrap_class(
        "Ljava/lang/Class;", "java.lang.Class", cl->java_lang_Object);
    cl->java_lang_String = create_bootstrap_class(
        "Ljava/lang/String;", "java.lang.String", cl->java_lang_Object);
    cl->java_lang_Throwable = create_bootstrap_class(
        "Ljava/lang/Throwable;", "java.lang.Throwable", cl->java_lang_Object);
    cl->java_lang_Exception = create_bootstrap_class(
        "Ljava/lang/Exception;", "java.lang.Exception", cl->java_lang_Throwable);
    cl->java_lang_RuntimeException = create_bootstrap_class(
        "Ljava/lang/RuntimeException;", "java.lang.RuntimeException",
        cl->java_lang_Exception);
    cl->java_lang_NullPointerException = create_bootstrap_class(
        "Ljava/lang/NullPointerException;", "java.lang.NullPointerException",
        cl->java_lang_RuntimeException);
    cl->java_lang_ArrayIndexOutOfBoundsException = create_bootstrap_class(
        "Ljava/lang/ArrayIndexOutOfBoundsException;",
        "java.lang.ArrayIndexOutOfBoundsException",
        cl->java_lang_RuntimeException);
    cl->java_lang_ClassCastException = create_bootstrap_class(
        "Ljava/lang/ClassCastException;", "java.lang.ClassCastException",
        cl->java_lang_RuntimeException);
    cl->java_lang_Integer = create_bootstrap_class(
        "Ljava/lang/Integer;", "java.lang.Integer", cl->java_lang_Object);
    cl->java_lang_Long = create_bootstrap_class(
        "Ljava/lang/Long;", "java.lang.Long", cl->java_lang_Object);
    cl->java_lang_Boolean = create_bootstrap_class(
        "Ljava/lang/Boolean;", "java.lang.Boolean", cl->java_lang_Object);
    
    /* Register all bootstrap classes */
    saar_class_t* bootstrap[] = {
        cl->java_lang_Object, cl->java_lang_Class, cl->java_lang_String,
        cl->java_lang_Throwable, cl->java_lang_Exception,
        cl->java_lang_RuntimeException, cl->java_lang_NullPointerException,
        cl->java_lang_ArrayIndexOutOfBoundsException,
        cl->java_lang_ClassCastException,
        cl->java_lang_Integer, cl->java_lang_Long, cl->java_lang_Boolean,
    };
    
    for (int i = 0; i < (int)(sizeof(bootstrap) / sizeof(bootstrap[0])); i++) {
        if (cl->class_count < MAX_LOADED_CLASSES) {
            cl->classes[cl->class_count++] = bootstrap[i];
        }
    }
    
    printf("[SAAR-ART] Bootstrap: %d core classes loaded.\n", cl->class_count);
    return 0;
}

/* ──────────────────────────────────────────────
 * Class Loader Lifecycle
 * ────────────────────────────────────────────── */

ART_API saar_class_loader_t* saar_classloader_create(void) {
    saar_class_loader_t* cl = (saar_class_loader_t*)calloc(1, sizeof(saar_class_loader_t));
    if (!cl) return NULL;
    
    saar_classloader_bootstrap(cl);
    g_class_loader = cl;
    return cl;
}

ART_API void saar_classloader_destroy(saar_class_loader_t* cl) {
    if (!cl) return;
    
    for (int i = 0; i < cl->class_count; i++) {
        saar_class_t* cls = cl->classes[i];
        if (cls) {
            free(cls->methods);
            free(cls->static_fields);
            free(cls->instance_fields);
            free(cls->static_values);
            free(cls);
        }
    }
    
    for (int i = 0; i < cl->dex_count; i++) {
        dex_close(cl->dex_files[i]);
    }
    
    if (g_class_loader == cl) g_class_loader = NULL;
    free(cl);
}

ART_API int saar_classloader_add_dex(saar_class_loader_t* cl, dex_file_t* dex) {
    if (!cl || !dex) return -1;
    if (cl->dex_count >= MAX_LOADED_DEX) return -1;
    cl->dex_files[cl->dex_count++] = dex;
    return 0;
}

/* ──────────────────────────────────────────────
 * Class Loading from DEX
 * ────────────────────────────────────────────── */

static saar_class_t* load_class_from_dex(saar_class_loader_t* cl,
                                           dex_file_t* dex,
                                           const dex_class_def_t* class_def) {
    saar_class_t* cls = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    if (!cls) return NULL;
    
    cls->descriptor = dex_get_type_descriptor(dex, class_def->class_idx);
    cls->access_flags = class_def->access_flags;
    cls->dex = dex;
    cls->class_def = class_def;
    cls->status = CLASS_LOADING;
    
    /* Build short name */
    const char* desc = cls->descriptor;
    if (desc && desc[0] == 'L') {
        /* Convert "Ljava/lang/String;" to "java.lang.String" */
        size_t len = strlen(desc);
        char* name = (char*)malloc(len);
        if (name) {
            strncpy(name, desc + 1, len - 2);
            name[len - 2] = '\0';
            for (char* p = name; *p; p++) {
                if (*p == '/') *p = '.';
            }
            cls->name = name;
        }
    }
    
    /* Resolve superclass */
    if (class_def->superclass_idx != DEX_NO_INDEX) {
        const char* super_desc = dex_get_type_descriptor(dex, class_def->superclass_idx);
        cls->super_class = saar_classloader_find(cl, super_desc);
    }
    
    /* Decode class data */
    if (class_def->class_data_off != 0) {
        dex_class_data_t* cd = dex_decode_class_data(dex, class_def->class_data_off);
        if (cd) {
            /* Load methods */
            int total_methods = cd->direct_methods_size + cd->virtual_methods_size;
            if (total_methods > 0) {
                cls->methods = (saar_method_t*)calloc(total_methods, sizeof(saar_method_t));
                cls->method_count = total_methods;
                
                int mi = 0;
                /* Direct methods (static, private, init) */
                for (uint32_t i = 0; i < cd->direct_methods_size; i++, mi++) {
                    uint32_t midx = cd->direct_methods[i].method_idx;
                    cls->methods[mi].name = dex_get_method_name(dex, midx);
                    cls->methods[mi].class_descriptor = cls->descriptor;
                    cls->methods[mi].access_flags = cd->direct_methods[i].access_flags;
                    cls->methods[mi].method_idx = midx;
                    cls->methods[mi].declaring_class = cls;
                    cls->methods[mi].dex = dex;
                    
                    if (cd->direct_methods[i].code_off) {
                        cls->methods[mi].type = METHOD_BYTECODE;
                        cls->methods[mi].code = dex_get_code(dex, cd->direct_methods[i].code_off);
                        if (cls->methods[mi].code) {
                            cls->methods[mi].num_registers = cls->methods[mi].code->registers_size;
                            cls->methods[mi].num_args = cls->methods[mi].code->ins_size;
                        }
                    } else if (cd->direct_methods[i].access_flags & ACC_NATIVE) {
                        cls->methods[mi].type = METHOD_NATIVE;
                    }
                    
                    /* Check for <clinit> */
                    if (cls->methods[mi].name && strcmp(cls->methods[mi].name, "<clinit>") == 0) {
                        cls->clinit = &cls->methods[mi];
                    }
                }
                
                /* Virtual methods */
                for (uint32_t i = 0; i < cd->virtual_methods_size; i++, mi++) {
                    uint32_t midx = cd->virtual_methods[i].method_idx;
                    cls->methods[mi].name = dex_get_method_name(dex, midx);
                    cls->methods[mi].class_descriptor = cls->descriptor;
                    cls->methods[mi].access_flags = cd->virtual_methods[i].access_flags;
                    cls->methods[mi].method_idx = midx;
                    cls->methods[mi].declaring_class = cls;
                    cls->methods[mi].dex = dex;
                    cls->methods[mi].vtable_index = (uint16_t)i;
                    
                    if (cd->virtual_methods[i].code_off) {
                        cls->methods[mi].type = METHOD_BYTECODE;
                        cls->methods[mi].code = dex_get_code(dex, cd->virtual_methods[i].code_off);
                        if (cls->methods[mi].code) {
                            cls->methods[mi].num_registers = cls->methods[mi].code->registers_size;
                            cls->methods[mi].num_args = cls->methods[mi].code->ins_size;
                        }
                    } else if (cd->virtual_methods[i].access_flags & ACC_NATIVE) {
                        cls->methods[mi].type = METHOD_NATIVE;
                    }
                    
                    /* Add to vtable */
                    if (cls->vtable_size < MAX_VTABLE) {
                        cls->vtable[cls->vtable_size++] = &cls->methods[mi];
                    }
                }
            }
            
            /* Load instance fields */
            if (cd->instance_fields_size > 0) {
                cls->instance_fields = (saar_field_t*)calloc(cd->instance_fields_size,
                                                               sizeof(saar_field_t));
                cls->instance_field_count = cd->instance_fields_size;
                uint32_t offset = cls->super_class ? cls->super_class->instance_size : 0;
                
                for (uint32_t i = 0; i < cd->instance_fields_size; i++) {
                    uint32_t fidx = cd->instance_fields[i].field_idx;
                    cls->instance_fields[i].name = dex_get_field_name(dex, fidx);
                    cls->instance_fields[i].access_flags = cd->instance_fields[i].access_flags;
                    cls->instance_fields[i].field_idx = fidx;
                    cls->instance_fields[i].declaring_class = cls;
                    cls->instance_fields[i].offset = offset;
                    cls->instance_fields[i].size = 4; /* Default 32-bit */
                    
                    /* Check type for size */
                    if (fidx < dex->header->field_ids_size) {
                        const char* type = dex_get_type_descriptor(dex,
                                            dex->field_ids[fidx].type_idx);
                        if (type && (type[0] == 'J' || type[0] == 'D')) {
                            cls->instance_fields[i].size = 8;
                        }
                        cls->instance_fields[i].type_descriptor = type;
                    }
                    
                    offset += cls->instance_fields[i].size;
                }
                cls->instance_size = offset;
            }
            
            /* Load static fields */
            if (cd->static_fields_size > 0) {
                cls->static_fields = (saar_field_t*)calloc(cd->static_fields_size,
                                                             sizeof(saar_field_t));
                cls->static_field_count = cd->static_fields_size;
                cls->static_values = (saar_jvalue_t*)calloc(cd->static_fields_size,
                                                              sizeof(saar_jvalue_t));
                
                for (uint32_t i = 0; i < cd->static_fields_size; i++) {
                    uint32_t fidx = cd->static_fields[i].field_idx;
                    cls->static_fields[i].name = dex_get_field_name(dex, fidx);
                    cls->static_fields[i].access_flags = cd->static_fields[i].access_flags;
                    cls->static_fields[i].field_idx = i; /* Index into static_values */
                    cls->static_fields[i].declaring_class = cls;
                }
            }
            
            dex_free_class_data(cd);
        }
    }
    
    cls->status = CLASS_LOADED;
    return cls;
}

/* ──────────────────────────────────────────────
 * Class Lookup (find or load)
 * ────────────────────────────────────────────── */

ART_API saar_class_t* saar_classloader_find(saar_class_loader_t* cl,
                                              const char* descriptor) {
    if (!cl || !descriptor) return NULL;
    
    /* Check already-loaded classes */
    for (int i = 0; i < cl->class_count; i++) {
        if (cl->classes[i] && cl->classes[i]->descriptor &&
            strcmp(cl->classes[i]->descriptor, descriptor) == 0) {
            return cl->classes[i];
        }
    }
    
    /* Search all DEX files */
    for (int d = 0; d < cl->dex_count; d++) {
        const dex_class_def_t* cdef = dex_find_class(cl->dex_files[d], descriptor);
        if (cdef) {
            saar_class_t* cls = load_class_from_dex(cl, cl->dex_files[d], cdef);
            if (cls && cl->class_count < MAX_LOADED_CLASSES) {
                cl->classes[cl->class_count++] = cls;
                printf("[SAAR-ART] Loaded class: %s (%d methods)\n",
                       descriptor, cls->method_count);
                return cls;
            }
        }
    }
    
    return NULL;
}

/* ──────────────────────────────────────────────
 * Class Initialization
 * ────────────────────────────────────────────── */

ART_API int saar_classloader_init_class(saar_class_loader_t* cl,
                                         saar_class_t* klass) {
    if (!cl || !klass) return -1;
    if (klass->status >= CLASS_INITIALIZED) return 0;
    
    /* Init superclass first */
    if (klass->super_class && klass->super_class->status < CLASS_INITIALIZED) {
        saar_classloader_init_class(cl, klass->super_class);
    }
    
    klass->status = CLASS_INITIALIZING;
    
    /* Run <clinit> if present */
    if (klass->clinit) {
        saar_thread_t* t = saar_thread_create();
        saar_interp_execute(t, klass->clinit, NULL, 0);
        saar_thread_destroy(t);
    }
    
    klass->status = CLASS_INITIALIZED;
    return 0;
}

/* ──────────────────────────────────────────────
 * Method/Field Resolution
 * ────────────────────────────────────────────── */

ART_API saar_method_t* saar_resolve_method(saar_class_loader_t* cl,
                                             const dex_file_t* dex,
                                             uint32_t method_idx) {
    if (!cl || !dex || method_idx >= dex->header->method_ids_size) return NULL;
    
    const char* class_desc = dex_get_method_class(dex, method_idx);
    const char* method_name = dex_get_method_name(dex, method_idx);
    
    saar_class_t* klass = saar_classloader_find(cl, class_desc);
    if (!klass) return NULL;
    
    /* Search methods in the class hierarchy */
    saar_class_t* search = klass;
    while (search) {
        for (int i = 0; i < search->method_count; i++) {
            if (search->methods[i].name &&
                strcmp(search->methods[i].name, method_name) == 0) {
                return &search->methods[i];
            }
        }
        search = search->super_class;
    }
    
    return NULL;
}

ART_API saar_field_t* saar_resolve_field(saar_class_loader_t* cl,
                                           const dex_file_t* dex,
                                           uint32_t field_idx) {
    if (!cl || !dex || field_idx >= dex->header->field_ids_size) return NULL;
    
    const char* class_desc = dex_get_type_descriptor(dex,
                              dex->field_ids[field_idx].class_idx);
    const char* field_name = dex_get_field_name(dex, field_idx);
    
    saar_class_t* klass = saar_classloader_find(cl, class_desc);
    if (!klass) return NULL;
    
    /* Search instance fields */
    for (int i = 0; i < klass->instance_field_count; i++) {
        if (klass->instance_fields[i].name &&
            strcmp(klass->instance_fields[i].name, field_name) == 0) {
            return &klass->instance_fields[i];
        }
    }
    
    /* Search static fields */
    for (int i = 0; i < klass->static_field_count; i++) {
        if (klass->static_fields[i].name &&
            strcmp(klass->static_fields[i].name, field_name) == 0) {
            return &klass->static_fields[i];
        }
    }
    
    /* Search superclass */
    if (klass->super_class) {
        return saar_resolve_field(cl, dex, field_idx);
    }
    
    return NULL;
}
