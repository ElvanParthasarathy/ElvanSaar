/*
 * SAAR — ART Engine Test Suite
 *
 * Tests DEX parsing, class loading, bytecode interpretation,
 * object allocation, and JNI bridge functionality.
 *
 * Uses a synthetic mini-DEX file to verify the entire pipeline.
 */

#include "saar/art_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ──────────────────────────────────────────────
 * Test Framework
 * ────────────────────────────────────────────── */

static int g_pass = 0, g_fail = 0;

#define TEST(name) printf("  TEST: %-40s ", #name);
#define PASS() do { printf("[PASS]\n"); g_pass++; } while(0)
#define FAIL(msg) do { printf("[FAIL] %s\n", msg); g_fail++; } while(0)
#define ASSERT(cond, msg) if(cond) { PASS(); } else { FAIL(msg); }

/* ──────────────────────────────────────────────
 * Mini DEX Builder
 *
 * Creates a valid DEX file in memory with:
 *   1 class (LTest;) with 1 method (add)
 *   The 'add' method: int add(int a, int b) { return a + b; }
 * ────────────────────────────────────────────── */

/* DEX bytecode for: int add(int a, int b) { return a + b; }
 * Registers: v0 = result, v1 = this, v2 = a, v3 = b
 * 
 * 0: add-int v0, v2, v3      → B0 20 03   (OP_ADD_INT_2ADDR would be simpler but
 *                                            let's use 3-register form)
 * Actually, let's use const + return for simpler testing:
 * 
 * const/4 v0, 42
 * return v0
 */

static uint8_t* build_mini_dex(size_t* out_size) {
    /* We'll build a minimal valid DEX with:
     * - 3 strings: "LTest;", "add", "V"
     * - 2 types: LTest;, V
     * - 1 class: LTest;
     * - 1 proto
     * - 1 method: add
     * - bytecode: const/4 v0, #42 ; return v0
     */
    
    /* For simplicity, let's just build a completely minimal DEX
     * that tests the parsing logic. The actual bytecode execution
     * is tested separately with manually constructed frames. */
    
    /* Allocate a buffer */
    size_t buf_size = 512;
    uint8_t* buf = (uint8_t*)calloc(1, buf_size);
    if (!buf) return NULL;
    
    /* String data: at offset 0x100 */
    uint32_t str_data_off = 0x100;
    
    /* String 0: "LTest;" at str_data_off */
    buf[str_data_off + 0] = 6;      /* uleb128 length */
    memcpy(buf + str_data_off + 1, "LTest;", 7);
    
    /* String 1: "add" at str_data_off + 8 */
    buf[str_data_off + 8] = 3;
    memcpy(buf + str_data_off + 9, "add", 4);
    
    /* String 2: "V" at str_data_off + 16 */
    buf[str_data_off + 16] = 1;
    memcpy(buf + str_data_off + 17, "V", 2);
    
    /* String 3: "Ljava/lang/Object;" at str_data_off + 24 */
    buf[str_data_off + 24] = 18;
    memcpy(buf + str_data_off + 25, "Ljava/lang/Object;", 19);
    
    /* String IDs: at offset 0x70 (right after header) */
    uint32_t string_ids_off = 0x70;
    uint32_t* string_ids = (uint32_t*)(buf + string_ids_off);
    string_ids[0] = str_data_off;       /* "LTest;" */
    string_ids[1] = str_data_off + 8;   /* "add" */
    string_ids[2] = str_data_off + 16;  /* "V" */
    string_ids[3] = str_data_off + 24;  /* "Ljava/lang/Object;" */
    
    /* Type IDs: at offset 0x80 */
    uint32_t type_ids_off = 0x80;
    uint32_t* type_ids = (uint32_t*)(buf + type_ids_off);
    type_ids[0] = 0; /* descriptor_idx = string 0 = "LTest;" */
    type_ids[1] = 2; /* descriptor_idx = string 2 = "V" */
    type_ids[2] = 3; /* descriptor_idx = string 3 = "Ljava/lang/Object;" */
    
    /* Proto IDs: at offset 0x8C */
    uint32_t proto_ids_off = 0x8C;
    dex_proto_id_t* proto_ids = (dex_proto_id_t*)(buf + proto_ids_off);
    proto_ids[0].shorty_idx = 2;        /* "V" */
    proto_ids[0].return_type_idx = 1;   /* V */
    proto_ids[0].parameters_off = 0;
    
    /* Method IDs: at offset 0x98 */
    uint32_t method_ids_off = 0x98;
    dex_method_id_t* method_ids = (dex_method_id_t*)(buf + method_ids_off);
    method_ids[0].class_idx = 0;    /* LTest; */
    method_ids[0].proto_idx = 0;
    method_ids[0].name_idx = 1;     /* "add" */
    
    /* Class defs: at offset 0xA0 */
    uint32_t class_defs_off = 0xA0;
    dex_class_def_t* class_defs = (dex_class_def_t*)(buf + class_defs_off);
    class_defs[0].class_idx = 0;        /* LTest; */
    class_defs[0].access_flags = ACC_PUBLIC;
    class_defs[0].superclass_idx = 2;   /* Ljava/lang/Object; */
    class_defs[0].interfaces_off = 0;
    class_defs[0].source_file_idx = DEX_NO_INDEX;
    class_defs[0].annotations_off = 0;
    class_defs[0].class_data_off = 0xD0; /* class_data at 0xD0 */
    class_defs[0].static_values_off = 0;
    
    /* Code item: at offset 0xE0 */
    uint32_t code_off = 0xE0;
    dex_code_item_t* code = (dex_code_item_t*)(buf + code_off);
    code->registers_size = 2;
    code->ins_size = 1;
    code->outs_size = 0;
    code->tries_size = 0;
    code->debug_info_off = 0;
    code->insns_size = 2;   /* 2 instructions */
    
    /* Bytecode: const/4 v0, #42  →  0x12A0  (OP_CONST_4, vA=0, B=0x2A... wait)
     * Actually OP_CONST_4 = 0x12, format is B|A|12 where A is reg and B is value
     * const/4 v0, #5 → nibble B=5, nibble A=0, op=0x12 → 0x5012... no
     * Dalvik encoding: inst = op | (A << 8) | (B << 12)
     * OP_CONST_4 = 0x12
     * v0 = A = 0, literal = B
     * For literal 5: inst = 0x12 | (0 << 8) | (5 << 12) = 0x5012
     */
    uint16_t* insns = (uint16_t*)(buf + code_off + sizeof(dex_code_item_t));
    insns[0] = 0x5012;   /* const/4 v0, #5 */
    insns[1] = 0x000F;   /* return v0   (OP_RETURN = 0x0F, AA = 0) */
    
    /* Class data: at offset 0xD0 (LEB128 encoded) */
    uint8_t* cd = buf + 0xD0;
    cd[0] = 0; /* static_fields_size = 0 */
    cd[1] = 0; /* instance_fields_size = 0 */
    cd[2] = 1; /* direct_methods_size = 1 */
    cd[3] = 0; /* virtual_methods_size = 0 */
    /* encoded_method: method_idx_diff=0, access_flags=ACC_PUBLIC|ACC_STATIC, code_off */
    cd[4] = 0;          /* method_idx_diff = 0 */
    cd[5] = 0x09;       /* access_flags = ACC_PUBLIC | ACC_STATIC = 0x0009 → LEB128: 0x09 */
    /* code_off as LEB128. 0xE0 = 224 = 0x60 | 0x80, 0x01 */
    cd[6] = 0xE0;       /* code_off low byte with continuation */
    cd[7] = 0x01;       /* code_off high byte */
    
    /* Header */
    dex_header_t* hdr = (dex_header_t*)buf;
    memcpy(hdr->magic, "dex\n035\0", 8);
    hdr->checksum = 0; /* Skip for testing */
    hdr->file_size = (uint32_t)buf_size;
    hdr->header_size = 0x70;
    hdr->endian_tag = DEX_ENDIAN_CONSTANT;
    hdr->link_size = 0;
    hdr->link_off = 0;
    hdr->map_off = 0;
    hdr->string_ids_size = 4;
    hdr->string_ids_off = string_ids_off;
    hdr->type_ids_size = 3;
    hdr->type_ids_off = type_ids_off;
    hdr->proto_ids_size = 1;
    hdr->proto_ids_off = proto_ids_off;
    hdr->field_ids_size = 0;
    hdr->field_ids_off = 0;
    hdr->method_ids_size = 1;
    hdr->method_ids_off = method_ids_off;
    hdr->class_defs_size = 1;
    hdr->class_defs_off = class_defs_off;
    hdr->data_size = (uint32_t)(buf_size - hdr->header_size);
    hdr->data_off = hdr->header_size;
    
    *out_size = buf_size;
    return buf;
}

/* ──────────────────────────────────────────────
 * Test: DEX Parser
 * ────────────────────────────────────────────── */

static void test_dex_parser(void) {
    printf("\n=== DEX Parser Tests ===\n");
    
    size_t dex_size;
    uint8_t* dex_data = build_mini_dex(&dex_size);
    
    TEST(dex_open);
    dex_file_t* dex = dex_open(dex_data, dex_size);
    ASSERT(dex != NULL, "dex_open returned NULL");
    
    if (!dex) { free(dex_data); return; }
    
    TEST(dex_header_magic);
    ASSERT(memcmp(dex->header->magic, "dex\n035\0", 8) == 0, "wrong magic");
    
    TEST(dex_string_count);
    ASSERT(dex->header->string_ids_size == 4, "expected 4 strings");
    
    TEST(dex_get_string_0);
    const char* s0 = dex_get_string(dex, 0);
    ASSERT(s0 && strcmp(s0, "LTest;") == 0, "string 0 mismatch");
    
    TEST(dex_get_string_1);
    const char* s1 = dex_get_string(dex, 1);
    ASSERT(s1 && strcmp(s1, "add") == 0, "string 1 mismatch");
    
    TEST(dex_type_descriptor);
    const char* td = dex_get_type_descriptor(dex, 0);
    ASSERT(td && strcmp(td, "LTest;") == 0, "type 0 desc mismatch");
    
    TEST(dex_method_name);
    const char* mn = dex_get_method_name(dex, 0);
    ASSERT(mn && strcmp(mn, "add") == 0, "method 0 name mismatch");
    
    TEST(dex_method_class);
    const char* mc = dex_get_method_class(dex, 0);
    ASSERT(mc && strcmp(mc, "LTest;") == 0, "method 0 class mismatch");
    
    TEST(dex_find_class);
    const dex_class_def_t* cdef = dex_find_class(dex, "LTest;");
    ASSERT(cdef != NULL, "class LTest; not found");
    
    TEST(dex_class_data);
    if (cdef) {
        dex_class_data_t* cd = dex_decode_class_data(dex, cdef->class_data_off);
        ASSERT(cd && cd->direct_methods_size == 1, "expected 1 direct method");
        if (cd) {
            TEST(dex_method_code);
            ASSERT(cd->direct_methods[0].code_off != 0, "no code offset");
            dex_free_class_data(cd);
        }
    }
    
    dex_close(dex);
    free(dex_data);
}

/* ──────────────────────────────────────────────
 * Test: Object Model
 * ────────────────────────────────────────────── */

static void test_object_model(void) {
    printf("\n=== Object Model Tests ===\n");
    
    TEST(string_alloc_ascii);
    saar_string_t* s = saar_string_alloc("Hello");
    ASSERT(s != NULL && s->length == 5, "string alloc failed");
    
    TEST(string_to_utf8);
    const char* utf8 = saar_string_to_utf8(s);
    ASSERT(utf8 && strcmp(utf8, "Hello") == 0, "UTF-8 conversion failed");
    
    TEST(string_hash);
    /* java.lang.String.hashCode() for "Hello" = 69609650 */
    ASSERT(s->hash == 69609650, "hash mismatch");
    
    TEST(string_alloc_unicode);
    saar_string_t* u = saar_string_alloc("\xC3\xA9\xC3\xA0"); /* "éà" */
    ASSERT(u != NULL && u->length == 2, "unicode string alloc failed");
    
    TEST(array_alloc);
    saar_array_t* arr = saar_array_alloc(NULL, 10, sizeof(int32_t));
    ASSERT(arr != NULL && arr->length == 10, "array alloc failed");
    
    TEST(array_access);
    ((int32_t*)ARRAY_DATA(arr))[3] = 42;
    ASSERT(ARRAY_GET_INT(arr, 3) == 42, "array access failed");
    
    free(s);
    free(u);
    free(arr);
}

/* ──────────────────────────────────────────────
 * Test: Class Loader
 * ────────────────────────────────────────────── */

static void test_class_loader(void) {
    printf("\n=== Class Loader Tests ===\n");
    
    saar_class_loader_t* cl = saar_classloader_create();
    
    TEST(bootstrap_classes);
    ASSERT(cl && cl->java_lang_Object != NULL, "Object class not bootstrapped");
    
    TEST(find_object_class);
    saar_class_t* obj_cls = saar_classloader_find(cl, "Ljava/lang/Object;");
    ASSERT(obj_cls != NULL, "Object not found");
    
    TEST(find_string_class);
    saar_class_t* str_cls = saar_classloader_find(cl, "Ljava/lang/String;");
    ASSERT(str_cls != NULL, "String not found");
    
    TEST(class_hierarchy);
    ASSERT(str_cls && str_cls->super_class == obj_cls, "String doesn't extend Object");
    
    /* Load our mini DEX */
    size_t dex_size;
    uint8_t* dex_data = build_mini_dex(&dex_size);
    dex_file_t* dex = dex_open(dex_data, dex_size);
    
    if (dex) {
        saar_classloader_add_dex(cl, dex);
        
        TEST(load_dex_class);
        saar_class_t* test_cls = saar_classloader_find(cl, "LTest;");
        ASSERT(test_cls != NULL, "Test class not loaded from DEX");
        
        TEST(dex_class_methods);
        ASSERT(test_cls && test_cls->method_count == 1, "expected 1 method");
        
        TEST(dex_class_method_name);
        ASSERT(test_cls && test_cls->methods[0].name &&
               strcmp(test_cls->methods[0].name, "add") == 0,
               "method name mismatch");
    } else {
        TEST(load_dex_class); FAIL("DEX open failed");
        TEST(dex_class_methods); FAIL("skipped");
        TEST(dex_class_method_name); FAIL("skipped");
    }
    
    saar_classloader_destroy(cl);
    free(dex_data);
}

/* ──────────────────────────────────────────────
 * Test: Interpreter (manual frame)
 * ────────────────────────────────────────────── */

static void test_interpreter(void) {
    printf("\n=== Interpreter Tests ===\n");
    
    saar_thread_t* thread = saar_thread_create();
    
    /* Build a simple bytecode: const/4 v0, #7 ; return v0 */
    uint16_t code_buf[2];
    code_buf[0] = 0x7012;  /* const/4 v0, #7 */
    code_buf[1] = 0x000F;  /* return v0 */
    
    /* Create a fake code_item */
    uint8_t fake_code[sizeof(dex_code_item_t) + 4];
    dex_code_item_t* ci = (dex_code_item_t*)fake_code;
    ci->registers_size = 1;
    ci->ins_size = 0;
    ci->outs_size = 0;
    ci->tries_size = 0;
    ci->debug_info_off = 0;
    ci->insns_size = 2;
    memcpy(fake_code + sizeof(dex_code_item_t), code_buf, 4);
    
    /* Create a fake method */
    saar_method_t method;
    memset(&method, 0, sizeof(method));
    method.name = "test_const";
    method.class_descriptor = "LTest;";
    method.type = METHOD_BYTECODE;
    method.code = ci;
    method.num_registers = 1;
    method.dex = NULL;
    
    TEST(interp_const_return);
    saar_jvalue_t result = saar_interp_execute(thread, &method, NULL, 0);
    ASSERT(result.i == 7, "expected 7");
    
    /* Test add: const/4 v0, #3; const/4 v1, #4; add-int/2addr v0, v1; return v0 */
    uint16_t add_code[4];
    add_code[0] = 0x3012;  /* const/4 v0, #3 */
    add_code[1] = 0x4112;  /* const/4 v1, #4 */
    add_code[2] = 0x10B0;  /* add-int/2addr v0, v1 */
    add_code[3] = 0x000F;  /* return v0 */
    
    uint8_t add_fake[sizeof(dex_code_item_t) + 8];
    dex_code_item_t* aci = (dex_code_item_t*)add_fake;
    aci->registers_size = 2;
    aci->ins_size = 0;
    aci->outs_size = 0;
    aci->tries_size = 0;
    aci->debug_info_off = 0;
    aci->insns_size = 4;
    memcpy(add_fake + sizeof(dex_code_item_t), add_code, 8);
    
    saar_method_t add_method;
    memset(&add_method, 0, sizeof(add_method));
    add_method.name = "test_add";
    add_method.class_descriptor = "LTest;";
    add_method.type = METHOD_BYTECODE;
    add_method.code = aci;
    add_method.num_registers = 2;
    
    TEST(interp_add_ints);
    result = saar_interp_execute(thread, &add_method, NULL, 0);
    ASSERT(result.i == 7, "expected 3+4=7");
    
    /* Test branch: const/4 v0, #0; if-eqz v0, +2; const/4 v0, #9; return v0 */
    uint16_t branch_code[5];
    branch_code[0] = 0x1012;  /* const/4 v0, #1 (nonzero) */
    branch_code[1] = 0x0038;  /* if-eqz v0, +offset */
    branch_code[2] = 0x0003;  /* offset = +3 (skip to return) */
    branch_code[3] = 0x5012;  /* const/4 v0, #5 (should execute) */
    branch_code[4] = 0x000F;  /* return v0 */
    
    uint8_t br_fake[sizeof(dex_code_item_t) + 10];
    dex_code_item_t* bci = (dex_code_item_t*)br_fake;
    bci->registers_size = 1;
    bci->ins_size = 0;
    bci->outs_size = 0;
    bci->tries_size = 0;
    bci->debug_info_off = 0;
    bci->insns_size = 5;
    memcpy(br_fake + sizeof(dex_code_item_t), branch_code, 10);
    
    saar_method_t br_method;
    memset(&br_method, 0, sizeof(br_method));
    br_method.name = "test_branch";
    br_method.class_descriptor = "LTest;";
    br_method.type = METHOD_BYTECODE;
    br_method.code = bci;
    br_method.num_registers = 1;
    
    TEST(interp_branch);
    result = saar_interp_execute(thread, &br_method, NULL, 0);
    /* v0 = 1 (nonzero), if-eqz fails, const/4 v0, #5 runs, return 5 */
    ASSERT(result.i == 5, "expected 5 (branch not taken)");
    
    /* Test native method */
    saar_method_t native_method;
    memset(&native_method, 0, sizeof(native_method));
    native_method.name = "native_test";
    native_method.type = METHOD_NATIVE;
    native_method.native_impl = NULL;
    
    TEST(interp_native_null);
    result = saar_interp_execute(thread, &native_method, NULL, 0);
    ASSERT(result.i == 0, "null native should return 0");
    
    saar_thread_destroy(thread);
}

/* ──────────────────────────────────────────────
 * Test: JNI Bridge
 * ────────────────────────────────────────────── */

static void test_jni_bridge(void) {
    printf("\n=== JNI Bridge Tests ===\n");
    
    saar_class_loader_t* cl = saar_classloader_create();
    JNIEnv env = saar_jni_create_env(cl);
    
    TEST(jni_env_create);
    ASSERT(env != NULL, "JNI env creation failed");
    
    if (!env) { saar_classloader_destroy(cl); return; }
    
    const JNINativeInterface* jni = *env;
    
    TEST(jni_version);
    jint ver = jni->GetVersion((void*)env);
    ASSERT(ver == 0x00010006, "expected JNI 1.6");
    
    TEST(jni_find_class);
    jclass obj_cls = jni->FindClass((void*)env, "java/lang/Object");
    ASSERT(obj_cls != NULL, "Object class not found");
    
    TEST(jni_new_string);
    jstring str = jni->NewStringUTF((void*)env, "test");
    ASSERT(str != NULL, "string creation failed");
    
    TEST(jni_get_string);
    if (str) {
        const char* chars = jni->GetStringUTFChars((void*)env, str, NULL);
        ASSERT(chars && strcmp(chars, "test") == 0, "string mismatch");
    } else {
        FAIL("skipped");
    }
    
    TEST(jni_string_length);
    ASSERT(str && jni->GetStringLength((void*)env, str) == 4, "length mismatch");
    
    TEST(jni_new_byte_array);
    jbyteArray ba = jni->NewByteArray((void*)env, 16);
    ASSERT(ba != NULL && jni->GetArrayLength((void*)env, (jarray)ba) == 16, "byte array failed");
    
    TEST(jni_byte_array_region);
    if (ba) {
        jbyte data[] = {1, 2, 3, 4};
        jni->SetByteArrayRegion((void*)env, ba, 0, 4, data);
        jbyte out[4] = {0};
        jni->GetByteArrayRegion((void*)env, ba, 0, 4, out);
        ASSERT(out[0] == 1 && out[3] == 4, "byte array data mismatch");
    } else {
        FAIL("skipped");
    }
    
    TEST(jni_exception_check);
    ASSERT(jni->ExceptionCheck((void*)env) == JNI_FALSE, "unexpected exception");
    
    saar_jni_destroy_env(env);
    saar_classloader_destroy(cl);
}

/* ──────────────────────────────────────────────
 * Test: Full Runtime
 * ────────────────────────────────────────────── */

static void test_runtime(void) {
    printf("\n=== Runtime Tests ===\n");
    
    TEST(runtime_create);
    saar_runtime_t* rt = saar_runtime_create();
    ASSERT(rt != NULL, "runtime creation failed");
    
    if (rt) {
        TEST(runtime_initialized);
        ASSERT(rt->initialized == 1, "not initialized");
        
        TEST(runtime_class_loader);
        ASSERT(rt->class_loader != NULL, "no class loader");
        
        TEST(runtime_main_thread);
        ASSERT(rt->main_thread != NULL, "no main thread");
        
        TEST(runtime_jni_env);
        ASSERT(rt->main_env != NULL, "no JNI env");
        
        saar_runtime_destroy(rt);
    }
}

/* ──────────────────────────────────────────────
 * Main
 * ────────────────────────────────────────────── */

int main(void) {
    printf("\n");
    printf("+==================================================+\n");
    printf("|  SAAR ART Engine Test Suite                       |\n");
    printf("|  Single-App Adaptive Runtime                      |\n");
    printf("+==================================================+\n");
    
    test_dex_parser();
    test_object_model();
    test_class_loader();
    test_interpreter();
    test_jni_bridge();
    test_runtime();
    
    printf("\n==================================================\n");
    printf("Results: %d passed, %d failed, %d total\n", g_pass, g_fail, g_pass + g_fail);
    printf("==================================================\n\n");
    
    return g_fail > 0 ? 1 : 0;
}
