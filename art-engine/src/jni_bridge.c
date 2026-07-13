/*
 * SAAR — JNI Bridge Implementation
 *
 * Implements the JNI function table that native Android
 * libraries (.so files) use to interact with Java classes.
 */

#include "saar/jni_bridge.h"
#include "saar/interpreter.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern saar_class_loader_t* g_class_loader;

/* ──────────────────────────────────────────────
 * JNI Internal State
 * ────────────────────────────────────────────── */

typedef struct saar_jni_state {
    JNINativeInterface      functions;
    const JNINativeInterface* func_ptr;
    saar_class_loader_t*    cl;
    saar_thread_t*          thread;
} saar_jni_state_t;

/* ──────────────────────────────────────────────
 * JNI Function Implementations
 * ────────────────────────────────────────────── */

static jint jni_GetVersion(void* env) {
    (void)env;
    return 0x00010006; /* JNI 1.6 */
}

static jclass jni_FindClass(void* env, const char* name) {
    (void)env;
    if (!g_class_loader || !name) return NULL;
    
    /* Convert JNI name (com/whatsapp/Main) to descriptor (Lcom/whatsapp/Main;) */
    char desc[512];
    snprintf(desc, sizeof(desc), "L%s;", name);
    return (jclass)saar_classloader_find(g_class_loader, desc);
}

static jclass jni_GetSuperclass(void* env, jclass sub) {
    (void)env;
    if (!sub) return NULL;
    return (jclass)((saar_class_t*)sub)->super_class;
}

static jboolean jni_IsAssignableFrom(void* env, jclass sub, jclass sup) {
    (void)env;
    saar_class_t* s = (saar_class_t*)sub;
    while (s) {
        if (s == (saar_class_t*)sup) return JNI_TRUE;
        s = s->super_class;
    }
    return JNI_FALSE;
}

static jint jni_Throw(void* env, jobject obj) {
    (void)env; (void)obj;
    return JNI_OK;
}

static jint jni_ThrowNew(void* env, jclass clazz, const char* msg) {
    (void)env; (void)clazz;
    fprintf(stderr, "[SAAR-JNI] ThrowNew: %s\n", msg ? msg : "(null)");
    return JNI_OK;
}

static jobject jni_ExceptionOccurred(void* env) { (void)env; return NULL; }
static void jni_ExceptionDescribe(void* env) { (void)env; }
static void jni_ExceptionClear(void* env) { (void)env; }
static jboolean jni_ExceptionCheck(void* env) { (void)env; return JNI_FALSE; }

static jobject jni_NewGlobalRef(void* env, jobject obj) { (void)env; return obj; }
static void jni_DeleteGlobalRef(void* env, jobject obj) { (void)env; (void)obj; }
static jobject jni_NewLocalRef(void* env, jobject obj) { (void)env; return obj; }
static void jni_DeleteLocalRef(void* env, jobject obj) { (void)env; (void)obj; }

static jclass jni_GetObjectClass(void* env, jobject obj) {
    (void)env;
    if (!obj) return NULL;
    return (jclass)obj->klass;
}

static jboolean jni_IsInstanceOf(void* env, jobject obj, jclass clazz) {
    (void)env;
    return saar_instanceof(obj, (saar_class_t*)clazz) ? JNI_TRUE : JNI_FALSE;
}

static jboolean jni_IsSameObject(void* env, jobject obj1, jobject obj2) {
    (void)env;
    return obj1 == obj2 ? JNI_TRUE : JNI_FALSE;
}

static jmethodID jni_GetMethodID(void* env, jclass clazz, const char* name, const char* sig) {
    (void)env; (void)sig;
    if (!clazz || !name) return NULL;
    saar_class_t* cls = (saar_class_t*)clazz;
    for (int i = 0; i < cls->method_count; i++) {
        if (cls->methods[i].name && strcmp(cls->methods[i].name, name) == 0) {
            return (jmethodID)&cls->methods[i];
        }
    }
    return NULL;
}

static jmethodID jni_GetStaticMethodID(void* env, jclass clazz, const char* name, const char* sig) {
    return jni_GetMethodID(env, clazz, name, sig);
}

/* ── String operations ── */

static jstring jni_NewStringUTF(void* env, const char* utf) {
    (void)env;
    return (jstring)saar_string_alloc(utf);
}

static const char* jni_GetStringUTFChars(void* env, jstring str, jboolean* isCopy) {
    (void)env;
    if (isCopy) *isCopy = JNI_TRUE;
    return saar_string_to_utf8((const saar_string_t*)str);
}

static void jni_ReleaseStringUTFChars(void* env, jstring str, const char* chars) {
    (void)env; (void)str; (void)chars;
    /* Static buffer, no free needed */
}

static jsize jni_GetStringLength(void* env, jstring str) {
    (void)env;
    return str ? ((saar_string_t*)str)->length : 0;
}

static jsize jni_GetStringUTFLength(void* env, jstring str) {
    (void)env;
    if (!str) return 0;
    const char* utf8 = saar_string_to_utf8((const saar_string_t*)str);
    return (jsize)strlen(utf8);
}

/* ── Array operations ── */

static jsize jni_GetArrayLength(void* env, jarray array) {
    (void)env;
    return array ? ((saar_array_t*)array)->length : 0;
}

static jbyteArray jni_NewByteArray(void* env, jsize len) {
    (void)env;
    return (jbyteArray)saar_array_alloc(NULL, len, sizeof(jbyte));
}

static jintArray jni_NewIntArray(void* env, jsize len) {
    (void)env;
    return (jintArray)saar_array_alloc(NULL, len, sizeof(jint));
}

static jbyte* jni_GetByteArrayElements(void* env, jbyteArray array, jboolean* isCopy) {
    (void)env;
    if (isCopy) *isCopy = JNI_FALSE;
    return array ? (jbyte*)ARRAY_DATA((saar_array_t*)array) : NULL;
}

static void jni_ReleaseByteArrayElements(void* env, jbyteArray array, jbyte* elems, jint mode) {
    (void)env; (void)array; (void)elems; (void)mode;
}

static void jni_GetByteArrayRegion(void* env, jbyteArray array, jsize start, jsize len, jbyte* buf) {
    (void)env;
    if (!array || !buf) return;
    jbyte* data = (jbyte*)ARRAY_DATA((saar_array_t*)array);
    memcpy(buf, data + start, (size_t)len);
}

static void jni_SetByteArrayRegion(void* env, jbyteArray array, jsize start, jsize len, const jbyte* buf) {
    (void)env;
    if (!array || !buf) return;
    jbyte* data = (jbyte*)ARRAY_DATA((saar_array_t*)array);
    memcpy(data + start, buf, (size_t)len);
}

static jint jni_RegisterNatives(void* env, jclass clazz, const void* methods, jint nMethods) {
    (void)env; (void)clazz; (void)methods; (void)nMethods;
    /* TODO: Actually register native method implementations */
    return JNI_OK;
}

/* ──────────────────────────────────────────────
 * Stub implementations for call methods
 * ────────────────────────────────────────────── */

static jobject jni_NewObject(void* env, jclass clazz, jmethodID method, ...) {
    (void)env; (void)method;
    if (!clazz) return NULL;
    return saar_object_alloc((saar_class_t*)clazz);
}

static void jni_CallVoidMethod(void* env, jobject obj, jmethodID method, ...) {
    (void)env; (void)obj; (void)method;
}

static jint jni_CallIntMethod(void* env, jobject obj, jmethodID method, ...) {
    (void)env; (void)obj; (void)method;
    return 0;
}

static jlong jni_CallLongMethod(void* env, jobject obj, jmethodID method, ...) {
    (void)env; (void)obj; (void)method;
    return 0;
}

static jobject jni_CallObjectMethod(void* env, jobject obj, jmethodID method, ...) {
    (void)env; (void)obj; (void)method;
    return NULL;
}

static jboolean jni_CallBooleanMethod(void* env, jobject obj, jmethodID method, ...) {
    (void)env; (void)obj; (void)method;
    return JNI_FALSE;
}

static jobject jni_CallStaticObjectMethod(void* env, jclass clazz, jmethodID method, ...) {
    (void)env; (void)clazz; (void)method;
    return NULL;
}

static jint jni_CallStaticIntMethod(void* env, jclass clazz, jmethodID method, ...) {
    (void)env; (void)clazz; (void)method;
    return 0;
}

static void jni_CallStaticVoidMethod(void* env, jclass clazz, jmethodID method, ...) {
    (void)env; (void)clazz; (void)method;
}

/* ── Field access stubs ── */

static jfieldID jni_GetFieldID(void* env, jclass clazz, const char* name, const char* sig) {
    (void)env; (void)sig;
    if (!clazz || !name) return NULL;
    saar_class_t* cls = (saar_class_t*)clazz;
    for (int i = 0; i < cls->instance_field_count; i++) {
        if (cls->instance_fields[i].name && strcmp(cls->instance_fields[i].name, name) == 0) {
            return (jfieldID)&cls->instance_fields[i];
        }
    }
    return NULL;
}

static jfieldID jni_GetStaticFieldID(void* env, jclass clazz, const char* name, const char* sig) {
    (void)env; (void)sig;
    if (!clazz || !name) return NULL;
    saar_class_t* cls = (saar_class_t*)clazz;
    for (int i = 0; i < cls->static_field_count; i++) {
        if (cls->static_fields[i].name && strcmp(cls->static_fields[i].name, name) == 0) {
            return (jfieldID)&cls->static_fields[i];
        }
    }
    return NULL;
}

static jobject jni_GetObjectField(void* env, jobject obj, jfieldID field) {
    (void)env;
    if (!obj || !field) return NULL;
    saar_field_t* f = (saar_field_t*)field;
    return OBJ_GET_OBJ(obj, f->offset);
}

static jint jni_GetIntField(void* env, jobject obj, jfieldID field) {
    (void)env;
    if (!obj || !field) return 0;
    saar_field_t* f = (saar_field_t*)field;
    return OBJ_GET_INT(obj, f->offset);
}

static jlong jni_GetLongField(void* env, jobject obj, jfieldID field) {
    (void)env;
    if (!obj || !field) return 0;
    saar_field_t* f = (saar_field_t*)field;
    return OBJ_GET_LONG(obj, f->offset);
}

static jboolean jni_GetBooleanField(void* env, jobject obj, jfieldID field) {
    return (jboolean)jni_GetIntField(env, obj, field);
}

static void jni_SetObjectField(void* env, jobject obj, jfieldID field, jobject val) {
    (void)env;
    if (!obj || !field) return;
    saar_field_t* f = (saar_field_t*)field;
    OBJ_SET_OBJ(obj, f->offset, val);
}

static void jni_SetIntField(void* env, jobject obj, jfieldID field, jint val) {
    (void)env;
    if (!obj || !field) return;
    saar_field_t* f = (saar_field_t*)field;
    OBJ_SET_INT(obj, f->offset, val);
}

static void jni_SetLongField(void* env, jobject obj, jfieldID field, jlong val) {
    (void)env;
    if (!obj || !field) return;
    saar_field_t* f = (saar_field_t*)field;
    OBJ_SET_LONG(obj, f->offset, val);
}

static void jni_SetBooleanField(void* env, jobject obj, jfieldID field, jboolean val) {
    jni_SetIntField(env, obj, field, (jint)val);
}

static jobject jni_GetStaticObjectField(void* env, jclass clazz, jfieldID field) {
    (void)env;
    if (!clazz || !field) return NULL;
    saar_field_t* f = (saar_field_t*)field;
    saar_class_t* cls = (saar_class_t*)clazz;
    if (cls->static_values) return cls->static_values[f->field_idx].l;
    return NULL;
}

static jint jni_GetStaticIntField(void* env, jclass clazz, jfieldID field) {
    (void)env;
    if (!clazz || !field) return 0;
    saar_field_t* f = (saar_field_t*)field;
    saar_class_t* cls = (saar_class_t*)clazz;
    if (cls->static_values) return cls->static_values[f->field_idx].i;
    return 0;
}

static void jni_SetStaticObjectField(void* env, jclass clazz, jfieldID field, jobject val) {
    (void)env;
    if (!clazz || !field) return;
    saar_field_t* f = (saar_field_t*)field;
    saar_class_t* cls = (saar_class_t*)clazz;
    if (cls->static_values) cls->static_values[f->field_idx].l = val;
}

static void jni_SetStaticIntField(void* env, jclass clazz, jfieldID field, jint val) {
    (void)env;
    if (!clazz || !field) return;
    saar_field_t* f = (saar_field_t*)field;
    saar_class_t* cls = (saar_class_t*)clazz;
    if (cls->static_values) cls->static_values[f->field_idx].i = val;
}

static jobjectArray jni_NewObjectArray(void* env, jsize len, jclass clazz, jobject init) {
    (void)env; (void)clazz; (void)init;
    return (jobjectArray)saar_array_alloc(NULL, len, sizeof(void*));
}

static jobject jni_GetObjectArrayElement(void* env, jobjectArray array, jsize index) {
    (void)env;
    if (!array) return NULL;
    return ARRAY_GET_OBJ((saar_array_t*)array, index);
}

static void jni_SetObjectArrayElement(void* env, jobjectArray array, jsize index, jobject val) {
    (void)env;
    if (!array) return;
    ((saar_object_t**)ARRAY_DATA((saar_array_t*)array))[index] = val;
}

/* ──────────────────────────────────────────────
 * Build JNI Environment
 * ────────────────────────────────────────────── */

ART_API JNIEnv saar_jni_create_env(saar_class_loader_t* cl) {
    saar_jni_state_t* state = (saar_jni_state_t*)calloc(1, sizeof(saar_jni_state_t));
    if (!state) return NULL;
    
    state->cl = cl;
    state->thread = saar_thread_create();
    
    /* Fill function table */
    JNINativeInterface* f = &state->functions;
    f->GetVersion = jni_GetVersion;
    f->FindClass = jni_FindClass;
    f->GetSuperclass = jni_GetSuperclass;
    f->IsAssignableFrom = jni_IsAssignableFrom;
    f->Throw = jni_Throw;
    f->ThrowNew = jni_ThrowNew;
    f->ExceptionOccurred = jni_ExceptionOccurred;
    f->ExceptionDescribe = jni_ExceptionDescribe;
    f->ExceptionClear = jni_ExceptionClear;
    f->ExceptionCheck = jni_ExceptionCheck;
    f->NewGlobalRef = jni_NewGlobalRef;
    f->DeleteGlobalRef = jni_DeleteGlobalRef;
    f->NewLocalRef = jni_NewLocalRef;
    f->DeleteLocalRef = jni_DeleteLocalRef;
    f->NewObject = jni_NewObject;
    f->GetObjectClass = jni_GetObjectClass;
    f->IsInstanceOf = jni_IsInstanceOf;
    f->IsSameObject = jni_IsSameObject;
    f->GetMethodID = jni_GetMethodID;
    f->GetStaticMethodID = jni_GetStaticMethodID;
    f->CallObjectMethod = jni_CallObjectMethod;
    f->CallIntMethod = jni_CallIntMethod;
    f->CallLongMethod = jni_CallLongMethod;
    f->CallVoidMethod = jni_CallVoidMethod;
    f->CallBooleanMethod = jni_CallBooleanMethod;
    f->CallStaticObjectMethod = jni_CallStaticObjectMethod;
    f->CallStaticIntMethod = jni_CallStaticIntMethod;
    f->CallStaticVoidMethod = jni_CallStaticVoidMethod;
    f->GetFieldID = jni_GetFieldID;
    f->GetStaticFieldID = jni_GetStaticFieldID;
    f->GetObjectField = jni_GetObjectField;
    f->GetIntField = jni_GetIntField;
    f->GetLongField = jni_GetLongField;
    f->GetBooleanField = jni_GetBooleanField;
    f->SetObjectField = jni_SetObjectField;
    f->SetIntField = jni_SetIntField;
    f->SetLongField = jni_SetLongField;
    f->SetBooleanField = jni_SetBooleanField;
    f->GetStaticObjectField = jni_GetStaticObjectField;
    f->GetStaticIntField = jni_GetStaticIntField;
    f->SetStaticObjectField = jni_SetStaticObjectField;
    f->SetStaticIntField = jni_SetStaticIntField;
    f->NewStringUTF = jni_NewStringUTF;
    f->GetStringUTFChars = jni_GetStringUTFChars;
    f->ReleaseStringUTFChars = jni_ReleaseStringUTFChars;
    f->GetStringLength = jni_GetStringLength;
    f->GetStringUTFLength = jni_GetStringUTFLength;
    f->GetArrayLength = jni_GetArrayLength;
    f->NewByteArray = jni_NewByteArray;
    f->NewIntArray = jni_NewIntArray;
    f->NewObjectArray = jni_NewObjectArray;
    f->GetObjectArrayElement = jni_GetObjectArrayElement;
    f->SetObjectArrayElement = jni_SetObjectArrayElement;
    f->GetByteArrayElements = jni_GetByteArrayElements;
    f->ReleaseByteArrayElements = jni_ReleaseByteArrayElements;
    f->GetByteArrayRegion = jni_GetByteArrayRegion;
    f->SetByteArrayRegion = jni_SetByteArrayRegion;
    f->RegisterNatives = jni_RegisterNatives;
    
    state->func_ptr = f;
    
    printf("[SAAR-JNI] JNI environment created (v1.6).\n");
    return (JNIEnv)&state->func_ptr;
}

ART_API void saar_jni_destroy_env(JNIEnv env) {
    if (!env) return;
    /* Walk back from func_ptr to state */
    saar_jni_state_t* state = (saar_jni_state_t*)((char*)env - offsetof(saar_jni_state_t, func_ptr));
    saar_thread_destroy(state->thread);
    free(state);
}

ART_API int saar_jni_register_native(saar_class_loader_t* cl,
                                      const char* class_name,
                                      const char* method_name,
                                      const char* signature,
                                      saar_native_fn impl) {
    (void)signature;
    if (!cl || !class_name || !method_name || !impl) return -1;
    
    saar_class_t* klass = saar_classloader_find(cl, class_name);
    if (!klass) return -1;
    
    for (int i = 0; i < klass->method_count; i++) {
        if (klass->methods[i].name &&
            strcmp(klass->methods[i].name, method_name) == 0 &&
            klass->methods[i].type == METHOD_NATIVE) {
            klass->methods[i].native_impl = impl;
            return 0;
        }
    }
    return -1;
}
