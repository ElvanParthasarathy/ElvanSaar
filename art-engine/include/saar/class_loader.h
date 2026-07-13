/*
 * SAAR — Class Loader
 *
 * Loads classes from parsed DEX files, resolves inheritance,
 * builds vtables, and handles class initialization (<clinit>).
 */

#ifndef SAAR_CLASS_LOADER_H
#define SAAR_CLASS_LOADER_H

#include "object_model.h"

#ifdef _WIN32
    #ifdef SAAR_ART_ENGINE
        #define ART_API
    #else
        #define ART_API
    #endif
#else
    #define ART_API
#endif

/* ──────────────────────────────────────────────
 * Class Table
 * ────────────────────────────────────────────── */

#define MAX_LOADED_CLASSES 4096
#define MAX_LOADED_DEX     32

typedef struct saar_class_loader {
    /* Loaded DEX files */
    dex_file_t*     dex_files[MAX_LOADED_DEX];
    int             dex_count;
    
    /* Class table (descriptor → class) */
    saar_class_t*   classes[MAX_LOADED_CLASSES];
    int             class_count;
    
    /* Bootstrap classes (always available) */
    saar_class_t*   java_lang_Object;
    saar_class_t*   java_lang_Class;
    saar_class_t*   java_lang_String;
    saar_class_t*   java_lang_Throwable;
    saar_class_t*   java_lang_Exception;
    saar_class_t*   java_lang_RuntimeException;
    saar_class_t*   java_lang_NullPointerException;
    saar_class_t*   java_lang_ArrayIndexOutOfBoundsException;
    saar_class_t*   java_lang_ClassCastException;
    saar_class_t*   java_lang_Integer;
    saar_class_t*   java_lang_Long;
    saar_class_t*   java_lang_Boolean;
    
    /* Primitive types */
    saar_class_t*   prim_void;
    saar_class_t*   prim_boolean;
    saar_class_t*   prim_byte;
    saar_class_t*   prim_char;
    saar_class_t*   prim_short;
    saar_class_t*   prim_int;
    saar_class_t*   prim_long;
    saar_class_t*   prim_float;
    saar_class_t*   prim_double;
} saar_class_loader_t;

/* ──────────────────────────────────────────────
 * Class Loader API
 * ────────────────────────────────────────────── */

/* Create and initialize the class loader */
ART_API saar_class_loader_t* saar_classloader_create(void);
ART_API void saar_classloader_destroy(saar_class_loader_t* cl);

/* Add a DEX file to the loader */
ART_API int saar_classloader_add_dex(saar_class_loader_t* cl, dex_file_t* dex);

/* Find or load a class by descriptor (e.g., "Ljava/lang/String;") */
ART_API saar_class_t* saar_classloader_find(saar_class_loader_t* cl,
                                              const char* descriptor);

/* Ensure a class is initialized (runs <clinit> if needed) */
ART_API int saar_classloader_init_class(saar_class_loader_t* cl,
                                         saar_class_t* klass);

/* Resolve a method reference from a DEX file */
ART_API saar_method_t* saar_resolve_method(saar_class_loader_t* cl,
                                             const dex_file_t* dex,
                                             uint32_t method_idx);

/* Resolve a field reference from a DEX file */
ART_API saar_field_t* saar_resolve_field(saar_class_loader_t* cl,
                                           const dex_file_t* dex,
                                           uint32_t field_idx);

/* Bootstrap: create the fundamental Java classes */
ART_API int saar_classloader_bootstrap(saar_class_loader_t* cl);

#endif /* SAAR_CLASS_LOADER_H */
