/*
 * SAAR — DEX File Parser API
 *
 * Loads and parses .dex files from APK archives.
 * Provides indexed access to all DEX structures:
 * strings, types, methods, fields, classes, and bytecode.
 */

#ifndef SAAR_DEX_PARSER_H
#define SAAR_DEX_PARSER_H

#include "dex_format.h"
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

/* ──────────────────────────────────────────────
 * Parsed DEX File (in-memory representation)
 * ────────────────────────────────────────────── */

typedef struct dex_file {
    /* Raw data */
    const uint8_t*  data;           /* Memory-mapped DEX data */
    size_t          size;           /* Total file size */
    int             owns_data;      /* 1 if we allocated data */
    
    /* Header */
    const dex_header_t* header;
    
    /* Index tables (pointers into data) */
    const dex_string_id_t*  string_ids;
    const dex_type_id_t*    type_ids;
    const dex_proto_id_t*   proto_ids;
    const dex_field_id_t*   field_ids;
    const dex_method_id_t*  method_ids;
    const dex_class_def_t*  class_defs;
    
    /* Decoded string cache */
    const char**    string_cache;   /* Lazily decoded string table */
    int             string_cache_built;
} dex_file_t;

/* ──────────────────────────────────────────────
 * Decoded class_data_item (variable-length LEB128)
 * ────────────────────────────────────────────── */

typedef struct dex_encoded_field {
    uint32_t field_idx;         /* Accumulated field_idx */
    uint32_t access_flags;
} dex_encoded_field_t;

typedef struct dex_encoded_method {
    uint32_t method_idx;        /* Accumulated method_idx */
    uint32_t access_flags;
    uint32_t code_off;          /* File offset to dex_code_item, or 0 */
} dex_encoded_method_t;

typedef struct dex_class_data {
    uint32_t static_fields_size;
    uint32_t instance_fields_size;
    uint32_t direct_methods_size;
    uint32_t virtual_methods_size;
    
    dex_encoded_field_t*  static_fields;
    dex_encoded_field_t*  instance_fields;
    dex_encoded_method_t* direct_methods;
    dex_encoded_method_t* virtual_methods;
} dex_class_data_t;

/* ──────────────────────────────────────────────
 * Parser API
 * ────────────────────────────────────────────── */

/* Load a DEX file from memory */
ART_API dex_file_t* dex_open(const uint8_t* data, size_t size);

/* Load a DEX file from disk */
ART_API dex_file_t* dex_open_file(const char* path);

/* Close and free parsed DEX */
ART_API void dex_close(dex_file_t* dex);

/* ──────────────────────────────────────────────
 * String access
 * ────────────────────────────────────────────── */

/* Get a string by its string_id index */
ART_API const char* dex_get_string(const dex_file_t* dex, uint32_t string_idx);

/* Get a type descriptor string (e.g., "Ljava/lang/String;") */
ART_API const char* dex_get_type_descriptor(const dex_file_t* dex, uint32_t type_idx);

/* Get a shortened type descriptor for display */
ART_API const char* dex_get_type_short(const dex_file_t* dex, uint32_t type_idx);

/* ──────────────────────────────────────────────
 * Method/Field access
 * ────────────────────────────────────────────── */

/* Get method name */
ART_API const char* dex_get_method_name(const dex_file_t* dex, uint32_t method_idx);

/* Get method class descriptor */
ART_API const char* dex_get_method_class(const dex_file_t* dex, uint32_t method_idx);

/* Get field name */
ART_API const char* dex_get_field_name(const dex_file_t* dex, uint32_t field_idx);

/* ──────────────────────────────────────────────
 * Class data access
 * ────────────────────────────────────────────── */

/* Decode class_data_item (LEB128 encoded) — caller must free result */
ART_API dex_class_data_t* dex_decode_class_data(const dex_file_t* dex, uint32_t offset);

/* Free decoded class data */
ART_API void dex_free_class_data(dex_class_data_t* data);

/* ──────────────────────────────────────────────
 * Code access
 * ────────────────────────────────────────────── */

/* Get code_item for a method (from its code_off) */
ART_API const dex_code_item_t* dex_get_code(const dex_file_t* dex, uint32_t code_off);

/* Get the bytecode instructions (pointer into mapped DEX data) */
ART_API const uint16_t* dex_get_insns(const dex_code_item_t* code);

/* ──────────────────────────────────────────────
 * Lookup helpers
 * ────────────────────────────────────────────── */

/* Find a class def by descriptor (e.g., "Lcom/whatsapp/Main;") */
ART_API const dex_class_def_t* dex_find_class(const dex_file_t* dex,
                                                const char* descriptor);

/* Find a method in a class by name and prototype */
ART_API int dex_find_method(const dex_file_t* dex,
                             const char* class_descriptor,
                             const char* method_name,
                             uint32_t* out_method_idx);

/* ──────────────────────────────────────────────
 * LEB128 utilities
 * ────────────────────────────────────────────── */

ART_API uint32_t dex_read_uleb128(const uint8_t** ptr);
ART_API int32_t  dex_read_sleb128(const uint8_t** ptr);

#endif /* SAAR_DEX_PARSER_H */
