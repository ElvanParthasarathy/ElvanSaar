/*
 * SAAR — NotificationManager → Windows Toast Notifications
 *
 * Bridges Android notifications to Windows 10+ Toast Notifications
 * using PowerShell as the notification backend.
 */

#include "saar/framework_shim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ── Windows Toast via PowerShell ── */

FW_API int saar_notify_show(const saar_notification_t* notif) {
    if (!notif) return -1;
    
    char cmd[2048];
    snprintf(cmd, sizeof(cmd),
        "powershell -NoProfile -Command \""
        "[Windows.UI.Notifications.ToastNotificationManager, Windows.UI.Notifications, "
        "ContentType = WindowsRuntime] > $null; "
        "$template = [Windows.UI.Notifications.ToastNotificationManager]::"
        "GetTemplateContent([Windows.UI.Notifications.ToastTemplateType]::ToastText02); "
        "$textNodes = $template.GetElementsByTagName('text'); "
        "$textNodes.Item(0).AppendChild($template.CreateTextNode('%s')) > $null; "
        "$textNodes.Item(1).AppendChild($template.CreateTextNode('%s')) > $null; "
        "$toast = [Windows.UI.Notifications.ToastNotification]::new($template); "
        "[Windows.UI.Notifications.ToastNotificationManager]::"
        "CreateToastNotifier('SAAR.WhatsApp').Show($toast)\"",
        notif->title, notif->text);
    
    printf("[SAAR-FW] Showing notification: %s - %s\n", notif->title, notif->text);
    
    /* Fire and forget */
    STARTUPINFOA si = {sizeof(si)};
    PROCESS_INFORMATION pi;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE,
                        CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return 0;
    }
    return -1;
}

FW_API int saar_notify_cancel(int id) {
    (void)id;
    printf("[SAAR-FW] Notification %d cancelled\n", id);
    return 0;
}

/* ── JNI Methods ── */

static saar_jvalue_t native_notify(void* env, saar_object_t* thiz,
                                    saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    if (argc >= 2) {
        saar_notification_t notif = {0};
        notif.id = args[0].i;
        strncpy(notif.title, "WhatsApp", sizeof(notif.title) - 1);
        strncpy(notif.text, "New message", sizeof(notif.text) - 1);
        saar_notify_show(&notif);
    }
    saar_jvalue_t r = {0};
    return r;
}

static saar_jvalue_t native_cancel(void* env, saar_object_t* thiz,
                                    saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz;
    if (argc >= 1) saar_notify_cancel(args[0].i);
    saar_jvalue_t r = {0};
    return r;
}

static saar_jvalue_t native_createChannel(void* env, saar_object_t* thiz,
                                           saar_jvalue_t* args, int argc) {
    (void)env; (void)thiz; (void)args; (void)argc;
    printf("[SAAR-FW] NotificationChannel created (no-op on Windows)\n");
    saar_jvalue_t r = {0};
    return r;
}

FW_API int saar_shim_notification_register(saar_class_loader_t* cl) {
    if (!cl) return -1;
    
    saar_class_t* klass = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    klass->descriptor = "Landroid/app/NotificationManager;";
    klass->status = CLASS_INITIALIZED;
    klass->access_flags = ACC_PUBLIC;
    klass->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    klass->methods = (saar_method_t*)calloc(3, sizeof(saar_method_t));
    klass->method_count = 3;
    klass->methods[0] = (saar_method_t){.name="notify", .type=METHOD_NATIVE, .native_impl=native_notify, .declaring_class=klass};
    klass->methods[1] = (saar_method_t){.name="cancel", .type=METHOD_NATIVE, .native_impl=native_cancel, .declaring_class=klass};
    klass->methods[2] = (saar_method_t){.name="createNotificationChannel", .type=METHOD_NATIVE, .native_impl=native_createChannel, .declaring_class=klass};
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = klass;
    
    /* NotificationChannel stub */
    saar_class_t* chan = (saar_class_t*)calloc(1, sizeof(saar_class_t));
    chan->descriptor = "Landroid/app/NotificationChannel;";
    chan->status = CLASS_INITIALIZED;
    chan->super_class = saar_classloader_find(cl, "Ljava/lang/Object;");
    if (cl->class_count < MAX_LOADED_CLASSES) cl->classes[cl->class_count++] = chan;
    
    printf("[SAAR-FW] NotificationManager → Windows Toast registered.\n");
    return 0;
}
