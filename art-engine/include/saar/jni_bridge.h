/*
 * SAAR — JNI Bridge
 *
 * Implements a subset of the Java Native Interface (JNI)
 * so that native Android libraries can interact with our
 * interpreted Java classes.
 */

#ifndef SAAR_JNI_BRIDGE_H
#define SAAR_JNI_BRIDGE_H

#include "object_model.h"
#include "class_loader.h"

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
 * JNI Types (matching Android JNI spec)
 * ────────────────────────────────────────────── */

typedef saar_object_t*  jobject;
typedef saar_class_t*   jclass;
typedef saar_string_t*  jstring;
typedef saar_array_t*   jarray;
typedef saar_array_t*   jobjectArray;
typedef saar_array_t*   jbyteArray;
typedef saar_array_t*   jintArray;
typedef saar_array_t*   jlongArray;
typedef saar_method_t*  jmethodID;
typedef saar_field_t*   jfieldID;

typedef int32_t  jint;
typedef int64_t  jlong;
typedef int8_t   jbyte;
typedef uint8_t  jboolean;
typedef uint16_t jchar;
typedef int16_t  jshort;
typedef float    jfloat;
typedef double   jdouble;
typedef int32_t  jsize;

#define JNI_FALSE 0
#define JNI_TRUE  1
#define JNI_OK    0
#define JNI_ERR   (-1)

/* ──────────────────────────────────────────────
 * JNI Environment (function table)
 * ────────────────────────────────────────────── */

typedef struct JNINativeInterface {
    /* Reserved */
    void* reserved0;
    void* reserved1;
    void* reserved2;
    void* reserved3;
    
    /* Version */
    jint  (*GetVersion)(void* env);
    
    /* Class operations */
    jclass (*FindClass)(void* env, const char* name);
    jclass (*GetSuperclass)(void* env, jclass sub);
    jboolean (*IsAssignableFrom)(void* env, jclass sub, jclass sup);
    
    /* Exceptions */
    jint (*Throw)(void* env, jobject obj);
    jint (*ThrowNew)(void* env, jclass clazz, const char* msg);
    jobject (*ExceptionOccurred)(void* env);
    void (*ExceptionDescribe)(void* env);
    void (*ExceptionClear)(void* env);
    jboolean (*ExceptionCheck)(void* env);
    
    /* Global/Local references */
    jobject (*NewGlobalRef)(void* env, jobject obj);
    void (*DeleteGlobalRef)(void* env, jobject obj);
    jobject (*NewLocalRef)(void* env, jobject obj);
    void (*DeleteLocalRef)(void* env, jobject obj);
    
    /* Object operations */
    jobject (*NewObject)(void* env, jclass clazz, jmethodID method, ...);
    jclass (*GetObjectClass)(void* env, jobject obj);
    jboolean (*IsInstanceOf)(void* env, jobject obj, jclass clazz);
    jboolean (*IsSameObject)(void* env, jobject obj1, jobject obj2);
    
    /* Method ID operations */
    jmethodID (*GetMethodID)(void* env, jclass clazz, const char* name, const char* sig);
    jmethodID (*GetStaticMethodID)(void* env, jclass clazz, const char* name, const char* sig);
    
    /* Call methods */
    jobject (*CallObjectMethod)(void* env, jobject obj, jmethodID method, ...);
    jint (*CallIntMethod)(void* env, jobject obj, jmethodID method, ...);
    jlong (*CallLongMethod)(void* env, jobject obj, jmethodID method, ...);
    void (*CallVoidMethod)(void* env, jobject obj, jmethodID method, ...);
    jboolean (*CallBooleanMethod)(void* env, jobject obj, jmethodID method, ...);
    
    /* Static calls */
    jobject (*CallStaticObjectMethod)(void* env, jclass clazz, jmethodID method, ...);
    jint (*CallStaticIntMethod)(void* env, jclass clazz, jmethodID method, ...);
    void (*CallStaticVoidMethod)(void* env, jclass clazz, jmethodID method, ...);
    
    /* Field access */
    jfieldID (*GetFieldID)(void* env, jclass clazz, const char* name, const char* sig);
    jfieldID (*GetStaticFieldID)(void* env, jclass clazz, const char* name, const char* sig);
    jobject (*GetObjectField)(void* env, jobject obj, jfieldID field);
    jint (*GetIntField)(void* env, jobject obj, jfieldID field);
    jlong (*GetLongField)(void* env, jobject obj, jfieldID field);
    jboolean (*GetBooleanField)(void* env, jobject obj, jfieldID field);
    void (*SetObjectField)(void* env, jobject obj, jfieldID field, jobject val);
    void (*SetIntField)(void* env, jobject obj, jfieldID field, jint val);
    void (*SetLongField)(void* env, jobject obj, jfieldID field, jlong val);
    void (*SetBooleanField)(void* env, jobject obj, jfieldID field, jboolean val);
    
    /* Static field access */
    jobject (*GetStaticObjectField)(void* env, jclass clazz, jfieldID field);
    jint (*GetStaticIntField)(void* env, jclass clazz, jfieldID field);
    void (*SetStaticObjectField)(void* env, jclass clazz, jfieldID field, jobject val);
    void (*SetStaticIntField)(void* env, jclass clazz, jfieldID field, jint val);
    
    /* String operations */
    jstring (*NewStringUTF)(void* env, const char* utf);
    const char* (*GetStringUTFChars)(void* env, jstring str, jboolean* isCopy);
    void (*ReleaseStringUTFChars)(void* env, jstring str, const char* chars);
    jsize (*GetStringLength)(void* env, jstring str);
    jsize (*GetStringUTFLength)(void* env, jstring str);
    
    /* Array operations */
    jsize (*GetArrayLength)(void* env, jarray array);
    jbyteArray (*NewByteArray)(void* env, jsize len);
    jintArray (*NewIntArray)(void* env, jsize len);
    jobjectArray (*NewObjectArray)(void* env, jsize len, jclass clazz, jobject init);
    jobject (*GetObjectArrayElement)(void* env, jobjectArray array, jsize index);
    void (*SetObjectArrayElement)(void* env, jobjectArray array, jsize index, jobject val);
    jbyte* (*GetByteArrayElements)(void* env, jbyteArray array, jboolean* isCopy);
    void (*ReleaseByteArrayElements)(void* env, jbyteArray array, jbyte* elems, jint mode);
    void (*GetByteArrayRegion)(void* env, jbyteArray array, jsize start, jsize len, jbyte* buf);
    void (*SetByteArrayRegion)(void* env, jbyteArray array, jsize start, jsize len, const jbyte* buf);
    
    /* Native method registration */
    jint (*RegisterNatives)(void* env, jclass clazz, const void* methods, jint nMethods);
    
} JNINativeInterface;

/* Pointer-to-pointer for JNIEnv (matches Android convention) */
typedef const JNINativeInterface** JNIEnv;

/* ──────────────────────────────────────────────
 * JNI Bridge API
 * ────────────────────────────────────────────── */

/* Create a JNI environment */
ART_API JNIEnv saar_jni_create_env(saar_class_loader_t* cl);

/* Destroy JNI environment */
ART_API void saar_jni_destroy_env(JNIEnv env);

/* Register a native method implementation */
ART_API int saar_jni_register_native(saar_class_loader_t* cl,
                                      const char* class_name,
                                      const char* method_name,
                                      const char* signature,
                                      saar_native_fn impl);

#endif /* SAAR_JNI_BRIDGE_H */
