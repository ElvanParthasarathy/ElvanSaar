/*
 * SAAR — DEX File Format Definitions
 *
 * Defines the on-disk format of Android DEX files.
 * Reference: https://source.android.com/docs/core/runtime/dex-format
 *
 * A DEX file contains:
 *   - Header with magic, checksum, file size
 *   - String table (all string constants)
 *   - Type table (all type descriptors)
 *   - Proto table (method prototypes)
 *   - Field table
 *   - Method table
 *   - Class definitions
 *   - Code items (bytecode for each method)
 */

#ifndef SAAR_DEX_FORMAT_H
#define SAAR_DEX_FORMAT_H

#include <stdint.h>
#include <stddef.h>

#pragma pack(push, 1)

/* ──────────────────────────────────────────────
 * DEX Magic and Version
 * ────────────────────────────────────────────── */

#define DEX_MAGIC       "dex\n"
#define DEX_MAGIC_SIZE  4
#define DEX_VERSION_LEN 4

/* Standard version strings */
#define DEX_VERSION_035 "035\0"
#define DEX_VERSION_037 "037\0"
#define DEX_VERSION_038 "038\0"
#define DEX_VERSION_039 "039\0"
#define DEX_VERSION_041 "041\0"

/* Endian tag */
#define DEX_ENDIAN_CONSTANT     0x12345678
#define DEX_REVERSE_ENDIAN      0x78563412

/* No index sentinel */
#define DEX_NO_INDEX            0xFFFFFFFF
#define DEX_NO_INDEX_U16        0xFFFF

/* ──────────────────────────────────────────────
 * DEX Header (112 bytes)
 * ────────────────────────────────────────────── */

typedef struct dex_header {
    uint8_t  magic[8];          /* "dex\n035\0" or similar */
    uint32_t checksum;          /* Adler32 of everything after this field */
    uint8_t  signature[20];     /* SHA-1 hash */
    uint32_t file_size;
    uint32_t header_size;       /* Always 0x70 (112) */
    uint32_t endian_tag;        /* 0x12345678 for little-endian */
    uint32_t link_size;
    uint32_t link_off;
    uint32_t map_off;
    uint32_t string_ids_size;
    uint32_t string_ids_off;
    uint32_t type_ids_size;
    uint32_t type_ids_off;
    uint32_t proto_ids_size;
    uint32_t proto_ids_off;
    uint32_t field_ids_size;
    uint32_t field_ids_off;
    uint32_t method_ids_size;
    uint32_t method_ids_off;
    uint32_t class_defs_size;
    uint32_t class_defs_off;
    uint32_t data_size;
    uint32_t data_off;
} dex_header_t;

/* ──────────────────────────────────────────────
 * Index Tables
 * ────────────────────────────────────────────── */

/* string_id_item: offset to string_data_item */
typedef struct dex_string_id {
    uint32_t string_data_off;
} dex_string_id_t;

/* type_id_item: index into string_ids */
typedef struct dex_type_id {
    uint32_t descriptor_idx;    /* Index into string_ids */
} dex_type_id_t;

/* proto_id_item: method prototype */
typedef struct dex_proto_id {
    uint32_t shorty_idx;        /* Index into string_ids */
    uint32_t return_type_idx;   /* Index into type_ids */
    uint32_t parameters_off;    /* File offset to type_list, or 0 */
} dex_proto_id_t;

/* field_id_item */
typedef struct dex_field_id {
    uint16_t class_idx;         /* Index into type_ids */
    uint16_t type_idx;          /* Index into type_ids */
    uint32_t name_idx;          /* Index into string_ids */
} dex_field_id_t;

/* method_id_item */
typedef struct dex_method_id {
    uint16_t class_idx;         /* Index into type_ids */
    uint16_t proto_idx;         /* Index into proto_ids */
    uint32_t name_idx;          /* Index into string_ids */
} dex_method_id_t;

/* ──────────────────────────────────────────────
 * Class Definitions
 * ────────────────────────────────────────────── */

/* Access flags — shared between classes, fields, methods */
#define ACC_PUBLIC       0x0001
#define ACC_PRIVATE      0x0002
#define ACC_PROTECTED    0x0004
#define ACC_STATIC       0x0008
#define ACC_FINAL        0x0010
#define ACC_SYNCHRONIZED 0x0020
#define ACC_VOLATILE     0x0040  /* field */
#define ACC_BRIDGE       0x0040  /* method */
#define ACC_TRANSIENT    0x0080  /* field */
#define ACC_VARARGS      0x0080  /* method */
#define ACC_NATIVE       0x0100
#define ACC_INTERFACE    0x0200
#define ACC_ABSTRACT     0x0400
#define ACC_STRICT       0x0800
#define ACC_SYNTHETIC    0x1000
#define ACC_ANNOTATION   0x2000
#define ACC_ENUM         0x4000
#define ACC_CONSTRUCTOR  0x10000
#define ACC_DECLARED_SYNCHRONIZED 0x20000

/* class_def_item */
typedef struct dex_class_def {
    uint32_t class_idx;         /* Index into type_ids */
    uint32_t access_flags;
    uint32_t superclass_idx;    /* Index into type_ids, or NO_INDEX */
    uint32_t interfaces_off;    /* File offset to type_list, or 0 */
    uint32_t source_file_idx;   /* Index into string_ids, or NO_INDEX */
    uint32_t annotations_off;   /* File offset, or 0 */
    uint32_t class_data_off;    /* File offset to class_data_item, or 0 */
    uint32_t static_values_off; /* File offset, or 0 */
} dex_class_def_t;

/* ──────────────────────────────────────────────
 * Code Items (bytecode)
 * ────────────────────────────────────────────── */

typedef struct dex_code_item {
    uint16_t registers_size;    /* Number of registers used */
    uint16_t ins_size;          /* Number of incoming arguments */
    uint16_t outs_size;         /* Number of outgoing args for method calls */
    uint16_t tries_size;        /* Number of try_item entries */
    uint32_t debug_info_off;    /* Debug info offset, or 0 */
    uint32_t insns_size;        /* Size of instructions in 16-bit units */
    /* Followed by uint16_t insns[insns_size] */
    /* Followed by optional padding + try_items + handlers */
} dex_code_item_t;

/* try_item */
typedef struct dex_try_item {
    uint32_t start_addr;        /* Start address (in 16-bit code units) */
    uint16_t insn_count;        /* Number of instructions covered */
    uint16_t handler_off;       /* Offset into handlers list */
} dex_try_item_t;

/* ──────────────────────────────────────────────
 * Type list (used by proto params, class interfaces)
 * ────────────────────────────────────────────── */

typedef struct dex_type_item {
    uint16_t type_idx;
} dex_type_item_t;

typedef struct dex_type_list {
    uint32_t size;
    /* Followed by dex_type_item_t list[size] */
} dex_type_list_t;

/* ──────────────────────────────────────────────
 * Map list (describes all sections in the file)
 * ────────────────────────────────────────────── */

#define DEX_TYPE_HEADER_ITEM         0x0000
#define DEX_TYPE_STRING_ID_ITEM      0x0001
#define DEX_TYPE_TYPE_ID_ITEM        0x0002
#define DEX_TYPE_PROTO_ID_ITEM       0x0003
#define DEX_TYPE_FIELD_ID_ITEM       0x0004
#define DEX_TYPE_METHOD_ID_ITEM      0x0005
#define DEX_TYPE_CLASS_DEF_ITEM      0x0006
#define DEX_TYPE_MAP_LIST            0x1000
#define DEX_TYPE_TYPE_LIST           0x1001
#define DEX_TYPE_CODE_ITEM           0x2001
#define DEX_TYPE_STRING_DATA_ITEM    0x2002
#define DEX_TYPE_CLASS_DATA_ITEM     0x2000

typedef struct dex_map_item {
    uint16_t type;
    uint16_t unused;
    uint32_t size;
    uint32_t offset;
} dex_map_item_t;

typedef struct dex_map_list {
    uint32_t size;
    /* Followed by dex_map_item_t list[size] */
} dex_map_list_t;

#pragma pack(pop)

#endif /* SAAR_DEX_FORMAT_H */
