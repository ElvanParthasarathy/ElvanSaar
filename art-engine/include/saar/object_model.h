/*
 * SAAR — Object Model
 *
 * Defines the runtime representation of Java objects,
 * classes, arrays, and strings in our mini-ART.
 *
 * Every Java object is a saar_object_t with a class pointer.
 * Classes are saar_class_t which contain vtables, field layouts,
 * and method descriptors.
 */

#ifndef SAAR_OBJECT_MODEL_H
#define SAAR_OBJECT_MODEL_H

#include "dex_parser.h"
#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
    #ifdef SAAR_ART_ENGINE
        #define ART_API
    #else
        #define ART_API
    #endif
#else
    #define ART_API
#endif

/* Forward declarations */
typedef struct saar_class   saar_class_t;
typedef struct saar_object  saar_object_t;
typedef struct saar_method  saar_method_t;
typedef struct saar_field   saar_field_t;
typedef struct saar_string  saar_string_t;
typedef struct saar_array   saar_array_t;

/* ──────────────────────────────────────────────
 * Java Value (register-sized union)
 * ────────────────────────────────────────────── */

typedef union saar_jvalue {
    int32_t         i;      /* int, boolean, byte, char, short */
    int64_t         j;      /* long */
    float           f;      /* float */
    double          d;      /* double */
    saar_object_t*  l;      /* object reference */
    void*           p;      /* raw pointer */
} saar_jvalue_t;

/* ──────────────────────────────────────────────
 * Method Descriptor
 * ────────────────────────────────────────────── */

/* Method implementation type */
typedef enum {
    METHOD_BYTECODE = 0,        /* Interpreted DEX bytecode */
    METHOD_NATIVE,              /* JNI native method */
    METHOD_INTERNAL,            /* Internal runtime method */
} saar_method_type_t;

/* Native method function pointer */
typedef saar_jvalue_t (*saar_native_fn)(
    void* env,                  /* JNI env */
    saar_object_t* this_obj,    /* 'this' or class for static */
    saar_jvalue_t* args,        /* Arguments */
    int arg_count
);

struct saar_method {
    const char*         name;
    const char*         class_descriptor;
    const char*         shorty;         /* Short type descriptor */
    uint32_t            access_flags;
    uint32_t            method_idx;     /* Index in DEX */
    saar_method_type_t  type;
    
    saar_class_t*       declaring_class;
    
    /* For bytecode methods */
    const dex_code_item_t*  code;       /* Points into DEX */
    const dex_file_t*       dex;        /* Source DEX file */
    
    /* For native methods */
    saar_native_fn      native_impl;
    
    /* Prototype info */
    uint16_t            num_args;       /* Including 'this' for virtual methods */
    uint16_t            num_registers;
    uint16_t            vtable_index;   /* Index in class vtable */
};

/* ──────────────────────────────────────────────
 * Field Descriptor
 * ────────────────────────────────────────────── */

struct saar_field {
    const char*     name;
    const char*     type_descriptor;
    uint32_t        access_flags;
    uint32_t        field_idx;
    saar_class_t*   declaring_class;
    uint32_t        offset;     /* Byte offset in object data */
    uint32_t        size;       /* Size in bytes */
};

/* ──────────────────────────────────────────────
 * Class
 * ────────────────────────────────────────────── */

typedef enum {
    CLASS_UNINITIALIZED = 0,
    CLASS_LOADING,
    CLASS_LOADED,
    CLASS_RESOLVED,
    CLASS_INITIALIZING,
    CLASS_INITIALIZED,
    CLASS_ERROR,
} saar_class_status_t;

#define MAX_INTERFACES  16
#define MAX_METHODS     512
#define MAX_FIELDS      256
#define MAX_VTABLE      512

struct saar_class {
    /* Identity */
    const char*         descriptor;     /* e.g., "Ljava/lang/String;" */
    const char*         name;           /* e.g., "java.lang.String" */
    uint32_t            access_flags;
    saar_class_status_t status;
    
    /* Hierarchy */
    saar_class_t*       super_class;
    saar_class_t*       interfaces[MAX_INTERFACES];
    int                 interface_count;
    
    /* Source DEX */
    const dex_file_t*       dex;
    const dex_class_def_t*  class_def;
    
    /* Methods */
    saar_method_t*      methods;
    int                 method_count;
    saar_method_t*      vtable[MAX_VTABLE];
    int                 vtable_size;
    
    /* Fields */
    saar_field_t*       static_fields;
    int                 static_field_count;
    saar_field_t*       instance_fields;
    int                 instance_field_count;
    
    /* Static field values (stored in class, not objects) */
    saar_jvalue_t*      static_values;
    
    /* Object layout */
    uint32_t            instance_size;  /* Size of instance data in bytes */
    
    /* Class initializer */
    saar_method_t*      clinit;         /* <clinit> method */
};

/* ──────────────────────────────────────────────
 * Object Header (every Java object starts with this)
 * ────────────────────────────────────────────── */

#define SAAR_OBJ_MAGIC 0x534F424A  /* "SOBJ" */

struct saar_object {
    uint32_t        magic;          /* SAAR_OBJ_MAGIC for debugging */
    saar_class_t*   klass;          /* Class pointer */
    uint32_t        lock_word;      /* Monitor / hash code / GC bits */
    uint32_t        _pad;
    /* Followed by instance field data (variable size) */
};

/* Get field data pointer from object */
#define OBJ_FIELD_PTR(obj) ((uint8_t*)(obj) + sizeof(saar_object_t))

/* Read/write object fields */
#define OBJ_GET_INT(obj, offset)   (*(int32_t*)(OBJ_FIELD_PTR(obj) + (offset)))
#define OBJ_SET_INT(obj, offset, val) (*(int32_t*)(OBJ_FIELD_PTR(obj) + (offset)) = (val))
#define OBJ_GET_LONG(obj, offset)  (*(int64_t*)(OBJ_FIELD_PTR(obj) + (offset)))
#define OBJ_SET_LONG(obj, offset, val) (*(int64_t*)(OBJ_FIELD_PTR(obj) + (offset)) = (val))
#define OBJ_GET_OBJ(obj, offset)   (*(saar_object_t**)(OBJ_FIELD_PTR(obj) + (offset)))
#define OBJ_SET_OBJ(obj, offset, val) (*(saar_object_t**)(OBJ_FIELD_PTR(obj) + (offset)) = (val))

/* ──────────────────────────────────────────────
 * String Object
 * ────────────────────────────────────────────── */

struct saar_string {
    saar_object_t   header;
    int32_t         length;     /* Character count */
    uint32_t        hash;       /* Cached hashCode */
    /* Followed by UTF-16 char data */
};

#define STRING_CHARS(str) ((uint16_t*)((uint8_t*)(str) + sizeof(saar_string_t)))

/* ──────────────────────────────────────────────
 * Array Object
 * ────────────────────────────────────────────── */

struct saar_array {
    saar_object_t   header;
    int32_t         length;     /* Element count */
    /* Followed by element data */
};

#define ARRAY_DATA(arr) ((uint8_t*)(arr) + sizeof(saar_array_t))
#define ARRAY_GET_INT(arr, i) (((int32_t*)ARRAY_DATA(arr))[i])
#define ARRAY_GET_OBJ(arr, i) (((saar_object_t**)ARRAY_DATA(arr))[i])

/* ──────────────────────────────────────────────
 * Object Operations
 * ────────────────────────────────────────────── */

/* Allocate a new object of the given class */
ART_API saar_object_t* saar_object_alloc(saar_class_t* klass);

/* Allocate a new string from UTF-8 */
ART_API saar_string_t* saar_string_alloc(const char* utf8);

/* Allocate a new string from UTF-16 */
ART_API saar_string_t* saar_string_alloc_utf16(const uint16_t* chars, int32_t len);

/* Get string as UTF-8 (static buffer, not thread-safe for >256 chars) */
ART_API const char* saar_string_to_utf8(const saar_string_t* str);

/* Allocate an array */
ART_API saar_array_t* saar_array_alloc(saar_class_t* element_class,
                                        int32_t length, int element_size);

/* Check if object is instance of class */
ART_API int saar_instanceof(const saar_object_t* obj, const saar_class_t* klass);

#endif /* SAAR_OBJECT_MODEL_H */
