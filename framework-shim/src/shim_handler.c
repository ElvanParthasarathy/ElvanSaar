/*
 * SAAR — Handler / Looper / MessageQueue Shim
 *
 * Android's message loop system. WhatsApp uses Handler.post()
 * extensively for scheduling work on the main thread.
 *
 * Our implementation uses a simple queue + Windows event loop.
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Simple message queue */
#define MAX_MESSAGES 256

typedef struct {
    saar_object_t*  callback;   /* Runnable */
    int64_t         when;       /* Scheduled time (ms) */
    int             what;       /* Message ID */
    int             used;
} saar_message_t;

static struct {
    saar_message_t  queue[MAX_MESSAGES];
    int             head;
    int             tail;
    int             count;
    HANDLE          wake_event;
    int             running;
} g_looper = {0};

static void looper_init(void) {
    if (!g_looper.wake_event) {
        g_looper.wake_event = CreateEvent(NULL, FALSE, FALSE, NULL);
        g_looper.running = 1;
    }
}

/* Post a message/runnable */
static int looper_post(saar_object_t* callback, int what, int64_t delay_ms) {
    looper_init();
    
    if (g_looper.count >= MAX_MESSAGES) return -1;
    
    LARGE_INTEGER freq, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    int64_t now_ms = (now.QuadPart * 1000) / freq.QuadPart;
    
    saar_message_t* msg = &g_looper.queue[g_looper.tail];
    msg->callback = callback;
    msg->what = what;
    msg->when = now_ms + delay_ms;
    msg->used = 1;
    
    g_looper.tail = (g_looper.tail + 1) % MAX_MESSAGES;
    g_looper.count++;
    
    SetEvent(g_looper.wake_event);
    return 0;
}

/* ── JNI Methods ── */

static saar_jvalue_t native_handler_post(void* env, saar_object_t* thiz,
                                          saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    if (argc >= 1) {
        looper_post(args[0].l, 0, 0);
    }
    saar_jvalue_t r;
    r.i = 1;
    return r;
}

static saar_jvalue_t native_handler_postDelayed(void* env, saar_object_t* thiz,
                                                 saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    if (argc >= 2) {
        looper_post(args[0].l, 0, args[1].j);
    }
    saar_jvalue_t r;
    r.i = 1;
    return r;
}

static saar_jvalue_t native_handler_sendEmptyMessage(void* env, saar_object_t* thiz,
                                                      saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    if (argc >= 1) looper_post(NULL, args[0].i, 0);
    saar_jvalue_t r;
    r.i = 1;
    return r;
}

static saar_jvalue_t native_handler_removeCallbacks(void* env, saar_object_t* thiz,
                                                     saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    saar_jvalue_t r = {0};
    return r;
}

static saar_jvalue_t native_looper_getMainLooper(void* env, saar_object_t* thiz,
                                                   saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    looper_init();
    saar_jvalue_t r;
    r.l = NULL; /* Singleton looper stub */
    return r;
}

static saar_jvalue_t native_looper_myLooper(void* env, saar_object_t* thiz,
                                             saar_jvalue_t* args, int argc) {
    return native_looper_getMainLooper(env, thiz, args, argc);
}

FW_API int saar_shim_handler_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    /* Handler */
    saar_class_t* handler = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    handler->descriptor = "Landroid/os/Handler;";
    handler->status = CLASS_INITIALIZED;
    handler->access_flags = ACC_PUBLIC;
    handler->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    handler->methods = (saar_method_t*)calloc(4, sizeof(saar_method_t));
    handler->method_count = 4;
    handler->methods[0] = (saar_method_t){.name="post", .type=METHOD_NATIVE, .native_impl=native_handler_post, .declaring_class=handler};
    handler->methods[1] = (saar_method_t){.name="postDelayed", .type=METHOD_NATIVE, .native_impl=native_handler_postDelayed, .declaring_class=handler};
    handler->methods[2] = (saar_method_t){.name="sendEmptyMessage", .type=METHOD_NATIVE, .native_impl=native_handler_sendEmptyMessage, .declaring_class=handler};
    handler->methods[3] = (saar_method_t){.name="removeCallbacks", .type=METHOD_NATIVE, .native_impl=native_handler_removeCallbacks, .declaring_class=handler};
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = handler;
    
    /* Looper */
    saar_class_t* looper = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    looper->descriptor = "Landroid/os/Looper;";
    looper->status = CLASS_INITIALIZED;
    looper->access_flags = ACC_PUBLIC;
    looper->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    looper->methods = (saar_method_t*)calloc(2, sizeof(saar_method_t));
    looper->method_count = 2;
    looper->methods[0] = (saar_method_t){.name="getMainLooper", .type=METHOD_NATIVE, .native_impl=native_looper_getMainLooper, .declaring_class=looper, .access_flags=ACC_PUBLIC|ACC_STATIC};
    looper->methods[1] = (saar_method_t){.name="myLooper", .type=METHOD_NATIVE, .native_impl=native_looper_myLooper, .declaring_class=looper, .access_flags=ACC_PUBLIC|ACC_STATIC};
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = looper;
    
    /* Message */
    saar_class_t* msg = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    msg->descriptor = "Landroid/os/Message;";
    msg->status = CLASS_INITIALIZED;
    msg->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = msg;
    
    printf("[SAAR-FW] Handler/Looper/Message shim registered.\n");
    return 0;
}
