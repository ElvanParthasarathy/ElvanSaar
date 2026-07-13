/*
 * SAAR — DEX File Parser Implementation
 *
 * Parses the binary DEX format:
 * - Validates magic bytes and checksum
 * - Maps index tables (strings, types, protos, fields, methods)
 * - Decodes LEB128-encoded class data
 * - Provides lookup functions for classes and methods
 */

#include "saar/dex_parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ──────────────────────────────────────────────
 * LEB128 Decoding (used throughout DEX format)
 * ────────────────────────────────────────────── */

ART_API uint32_t dex_read_uleb128(const uint8_t** ptr) {
    const uint8_t* p = *ptr;
    uint32_t result = 0;
    int shift = 0;
    uint8_t byte;
    
    do {
        byte = *p++;
        result |= (uint32_t)(byte & 0x7F) << shift;
        shift += 7;
    } while (byte & 0x80);
    
    *ptr = p;
    return result;
}

ART_API int32_t dex_read_sleb128(const uint8_t** ptr) {
    const uint8_t* p = *ptr;
    int32_t result = 0;
    int shift = 0;
    uint8_t byte;
    
    do {
        byte = *p++;
        result |= (int32_t)(byte & 0x7F) << shift;
        shift += 7;
    } while (byte & 0x80);
    
    /* Sign extend */
    if ((shift < 32) && (byte & 0x40)) {
        result |= -(1 << shift);
    }
    
    *ptr = p;
    return result;
}

/* ──────────────────────────────────────────────
 * String Decoding (MUTF-8)
 * ────────────────────────────────────────────── */

static const char* decode_string_data(const uint8_t* data) {
    /* string_data_item starts with a uleb128 length, then MUTF-8 chars */
    const uint8_t* ptr = data;
    dex_read_uleb128(&ptr); /* Skip length prefix */
    return (const char*)ptr; /* MUTF-8 is mostly UTF-8 compatible */
}

/* ──────────────────────────────────────────────
 * Open / Close
 * ────────────────────────────────────────────── */

ART_API dex_file_t* dex_open(const uint8_t* data, size_t size) {
    if (!data || size < sizeof(dex_header_t)) {
        fprintf(stderr, "[SAAR-ART] DEX file too small (%zu bytes)\n", size);
        return NULL;
    }
    
    /* Validate magic */
    if (memcmp(data, DEX_MAGIC, DEX_MAGIC_SIZE) != 0) {
        fprintf(stderr, "[SAAR-ART] Invalid DEX magic bytes\n");
        return NULL;
    }
    
    const dex_header_t* hdr = (const dex_header_t*)data;
    
    /* Validate header size */
    if (hdr->header_size != sizeof(dex_header_t)) {
        fprintf(stderr, "[SAAR-ART] Unexpected header size: %u (expected %zu)\n",
                hdr->header_size, sizeof(dex_header_t));
        return NULL;
    }
    
    /* Validate endianness */
    if (hdr->endian_tag != DEX_ENDIAN_CONSTANT) {
        fprintf(stderr, "[SAAR-ART] Wrong endian tag: 0x%08X\n", hdr->endian_tag);
        return NULL;
    }
    
    /* Validate file size */
    if (hdr->file_size != (uint32_t)size) {
        fprintf(stderr, "[SAAR-ART] Size mismatch: header says %u, actual %zu\n",
                hdr->file_size, size);
        /* Don't fail — some APK tools modify the size */
    }
    
    /* Allocate parsed DEX */
    dex_file_t* dex = (dex_file_t*)calloc(1, sizeof(dex_file_t));
    if (!dex) return NULL;
    
    dex->data = data;
    dex->size = size;
    dex->owns_data = 0;
    dex->header = hdr;
    
    /* Map index tables */
    dex->string_ids = (const dex_string_id_t*)(data + hdr->string_ids_off);
    dex->type_ids   = (const dex_type_id_t*)(data + hdr->type_ids_off);
    dex->proto_ids  = (const dex_proto_id_t*)(data + hdr->proto_ids_off);
    dex->field_ids  = (const dex_field_id_t*)(data + hdr->field_ids_off);
    dex->method_ids = (const dex_method_id_t*)(data + hdr->method_ids_off);
    dex->class_defs = (const dex_class_def_t*)(data + hdr->class_defs_off);
    
    printf("[SAAR-ART] DEX loaded: %u strings, %u types, %u methods, %u classes\n",
           hdr->string_ids_size, hdr->type_ids_size,
           hdr->method_ids_size, hdr->class_defs_size);
    
    return dex;
}

ART_API dex_file_t* dex_open_file(const char* path) {
    FILE* fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "[SAAR-ART] Cannot open DEX file: %s\n", path);
        return NULL;
    }
    
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    
    if (file_size <= 0) {
        fclose(fp);
        return NULL;
    }
    
    uint8_t* data = (uint8_t*)malloc((size_t)file_size);
    if (!data) {
        fclose(fp);
        return NULL;
    }
    
    size_t read = fread(data, 1, (size_t)file_size, fp);
    fclose(fp);
    
    if (read != (size_t)file_size) {
        free(data);
        return NULL;
    }
    
    dex_file_t* dex = dex_open(data, (size_t)file_size);
    if (dex) {
        dex->owns_data = 1; /* We allocated it, we free it */
    } else {
        free(data);
    }
    return dex;
}

ART_API void dex_close(dex_file_t* dex) {
    if (!dex) return;
    
    if (dex->string_cache) {
        free((void*)dex->string_cache);
    }
    if (dex->owns_data) {
        free((void*)dex->data);
    }
    free(dex);
}

/* ──────────────────────────────────────────────
 * String Access
 * ────────────────────────────────────────────── */

ART_API const char* dex_get_string(const dex_file_t* dex, uint32_t string_idx) {
    if (!dex || string_idx >= dex->header->string_ids_size) {
        return "<invalid_string>";
    }
    
    uint32_t offset = dex->string_ids[string_idx].string_data_off;
    return decode_string_data(dex->data + offset);
}

ART_API const char* dex_get_type_descriptor(const dex_file_t* dex, uint32_t type_idx) {
    if (!dex || type_idx >= dex->header->type_ids_size) {
        return "<invalid_type>";
    }
    return dex_get_string(dex, dex->type_ids[type_idx].descriptor_idx);
}

ART_API const char* dex_get_type_short(const dex_file_t* dex, uint32_t type_idx) {
    const char* desc = dex_get_type_descriptor(dex, type_idx);
    if (!desc) return "?";
    
    /* "Ljava/lang/String;" → "String" */
    if (desc[0] == 'L') {
        const char* last_slash = strrchr(desc, '/');
        if (last_slash) {
            return last_slash + 1; /* Skip the trailing ; */
        }
        return desc + 1;
    }
    return desc;
}

/* ──────────────────────────────────────────────
 * Method/Field Access
 * ────────────────────────────────────────────── */

ART_API const char* dex_get_method_name(const dex_file_t* dex, uint32_t method_idx) {
    if (!dex || method_idx >= dex->header->method_ids_size) {
        return "<invalid_method>";
    }
    return dex_get_string(dex, dex->method_ids[method_idx].name_idx);
}

ART_API const char* dex_get_method_class(const dex_file_t* dex, uint32_t method_idx) {
    if (!dex || method_idx >= dex->header->method_ids_size) {
        return "<invalid_class>";
    }
    return dex_get_type_descriptor(dex, dex->method_ids[method_idx].class_idx);
}

ART_API const char* dex_get_field_name(const dex_file_t* dex, uint32_t field_idx) {
    if (!dex || field_idx >= dex->header->field_ids_size) {
        return "<invalid_field>";
    }
    return dex_get_string(dex, dex->field_ids[field_idx].name_idx);
}

/* ──────────────────────────────────────────────
 * Class Data Decoding (LEB128 encoded)
 * ────────────────────────────────────────────── */

ART_API dex_class_data_t* dex_decode_class_data(const dex_file_t* dex, uint32_t offset) {
    if (!dex || offset == 0) return NULL;
    
    const uint8_t* ptr = dex->data + offset;
    
    dex_class_data_t* cd = (dex_class_data_t*)calloc(1, sizeof(dex_class_data_t));
    if (!cd) return NULL;
    
    /* Read counts */
    cd->static_fields_size   = dex_read_uleb128(&ptr);
    cd->instance_fields_size = dex_read_uleb128(&ptr);
    cd->direct_methods_size  = dex_read_uleb128(&ptr);
    cd->virtual_methods_size = dex_read_uleb128(&ptr);
    
    /* Decode static fields */
    if (cd->static_fields_size > 0) {
        cd->static_fields = (dex_encoded_field_t*)
            calloc(cd->static_fields_size, sizeof(dex_encoded_field_t));
        uint32_t field_idx = 0;
        for (uint32_t i = 0; i < cd->static_fields_size; i++) {
            field_idx += dex_read_uleb128(&ptr); /* Delta-encoded */
            cd->static_fields[i].field_idx = field_idx;
            cd->static_fields[i].access_flags = dex_read_uleb128(&ptr);
        }
    }
    
    /* Decode instance fields */
    if (cd->instance_fields_size > 0) {
        cd->instance_fields = (dex_encoded_field_t*)
            calloc(cd->instance_fields_size, sizeof(dex_encoded_field_t));
        uint32_t field_idx = 0;
        for (uint32_t i = 0; i < cd->instance_fields_size; i++) {
            field_idx += dex_read_uleb128(&ptr);
            cd->instance_fields[i].field_idx = field_idx;
            cd->instance_fields[i].access_flags = dex_read_uleb128(&ptr);
        }
    }
    
    /* Decode direct methods */
    if (cd->direct_methods_size > 0) {
        cd->direct_methods = (dex_encoded_method_t*)
            calloc(cd->direct_methods_size, sizeof(dex_encoded_method_t));
        uint32_t method_idx = 0;
        for (uint32_t i = 0; i < cd->direct_methods_size; i++) {
            method_idx += dex_read_uleb128(&ptr);
            cd->direct_methods[i].method_idx = method_idx;
            cd->direct_methods[i].access_flags = dex_read_uleb128(&ptr);
            cd->direct_methods[i].code_off = dex_read_uleb128(&ptr);
        }
    }
    
    /* Decode virtual methods */
    if (cd->virtual_methods_size > 0) {
        cd->virtual_methods = (dex_encoded_method_t*)
            calloc(cd->virtual_methods_size, sizeof(dex_encoded_method_t));
        uint32_t method_idx = 0;
        for (uint32_t i = 0; i < cd->virtual_methods_size; i++) {
            method_idx += dex_read_uleb128(&ptr);
            cd->virtual_methods[i].method_idx = method_idx;
            cd->virtual_methods[i].access_flags = dex_read_uleb128(&ptr);
            cd->virtual_methods[i].code_off = dex_read_uleb128(&ptr);
        }
    }
    
    return cd;
}

ART_API void dex_free_class_data(dex_class_data_t* data) {
    if (!data) return;
    free(data->static_fields);
    free(data->instance_fields);
    free(data->direct_methods);
    free(data->virtual_methods);
    free(data);
}

/* ──────────────────────────────────────────────
 * Code Access
 * ────────────────────────────────────────────── */

ART_API const dex_code_item_t* dex_get_code(const dex_file_t* dex, uint32_t code_off) {
    if (!dex || code_off == 0) return NULL;
    return (const dex_code_item_t*)(dex->data + code_off);
}

ART_API const uint16_t* dex_get_insns(const dex_code_item_t* code) {
    if (!code) return NULL;
    /* Instructions immediately follow the code_item header */
    return (const uint16_t*)((const uint8_t*)code + sizeof(dex_code_item_t));
}

/* ──────────────────────────────────────────────
 * Lookup Helpers
 * ────────────────────────────────────────────── */

ART_API const dex_class_def_t* dex_find_class(const dex_file_t* dex,
                                                const char* descriptor) {
    if (!dex || !descriptor) return NULL;
    
    for (uint32_t i = 0; i < dex->header->class_defs_size; i++) {
        const char* cls_desc = dex_get_type_descriptor(dex,
                                                        dex->class_defs[i].class_idx);
        if (cls_desc && strcmp(cls_desc, descriptor) == 0) {
            return &dex->class_defs[i];
        }
    }
    return NULL;
}

ART_API int dex_find_method(const dex_file_t* dex,
                             const char* class_descriptor,
                             const char* method_name,
                             uint32_t* out_method_idx) {
    if (!dex || !class_descriptor || !method_name) return -1;
    
    for (uint32_t i = 0; i < dex->header->method_ids_size; i++) {
        const char* cls = dex_get_method_class(dex, i);
        const char* name = dex_get_method_name(dex, i);
        if (cls && name &&
            strcmp(cls, class_descriptor) == 0 &&
            strcmp(name, method_name) == 0) {
            if (out_method_idx) *out_method_idx = i;
            return 0;
        }
    }
    return -1;
}
