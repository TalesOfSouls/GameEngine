/**
 * Android platform state
 *
 * Android has no executable + working directory like windows/linux. The application is a shared library
 * (lib<name>.so) that is loaded by the NativeActivity of the Android framework (android_native_app_glue).
 * The entry point android_main() of the application fills this state before anything else runs:
 *      files_dir       internal storage of the app (/data/user/0/<package>/files/), the assets are extracted to it
 *                      self_directory_path() returns this directory -> all "./" paths are relative to it
 *      native_lib_dir  directory of the libraries of the apk (read only), the libraries are loaded by their name
 *
 * Most of the linux platform layer is used as is (bionic = posix), only the window/display/input/audio/library
 * parts are android specific.
 *
 * WARNING: Every library (.so) has its own copy of this state. Only the application library fills it,
 *          the other libraries get everything they need through the Window/WindowPlatform of the application.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_ANDROID_H
#define COMS_PLATFORM_ANDROID_H

#include "../../stdlib/Stdlib.h"
#include "../../utils/SimpleString.h"

#include <jni.h>
#include <android/log.h>
#include <android/native_activity.h>

// android_native_app_glue (declaration is enough, the glue header is only needed to access the members)
struct android_app;

struct AndroidPlatform {
    android_app* app;

    ANativeActivity* activity;

    // Both incl. the trailing '/'
    char files_dir[PATH_MAX_LENGTH];
    int32 files_dir_length;

    char native_lib_dir[PATH_MAX_LENGTH];
    int32 native_lib_dir_length;

    // Name of the virtual executable in files_dir that self_file_path() returns, set by the application
    // The process is the java vm (app_process) -> there is no executable of the application
    SimpleString<char> self_name;

    // Build.VERSION.SDK_INT
    int32 sdk;

    // Screen density (AConfiguration_getDensity, 160 = mdpi)
    int32 density;
};

static AndroidPlatform _android = {};

/**
 * Copies a path into a buffer and makes sure it ends with '/'
 *
 * @return int32 Length of the path
 */
static inline
int32 android_path_set(char* const __restrict dst, int32 dst_size, const char* const __restrict src) NO_EXCEPT
{
    int32 length = 0;
    while (src && src[length] && length < dst_size - 2) {
        dst[length] = src[length];
        ++length;
    }

    if (length && dst[length - 1] != '/') {
        dst[length++] = '/';
    }

    dst[length] = '\0';

    return length;
}

/**
 * Attaches the calling thread to the java vm (once per thread, the thread must be detached before it ends)
 *
 * @return JNIEnv* NULL on failure
 */
static inline
JNIEnv* android_jni_env(const ANativeActivity* const activity) NO_EXCEPT
{
    if (!activity) {
        return NULL;
    }

    JavaVM* const vm = activity->vm;

    JNIEnv* env = NULL;
    if (vm->GetEnv((void **) &env, JNI_VERSION_1_6) == JNI_OK) {
        return env;
    }

    if (vm->AttachCurrentThread(&env, NULL) != JNI_OK) {
        return NULL;
    }

    return env;
}

static inline
void android_jni_detach(const ANativeActivity* const activity) NO_EXCEPT
{
    if (activity) {
        activity->vm->DetachCurrentThread();
    }
}

/**
 * Directory of the native libraries of the apk (ApplicationInfo.nativeLibraryDir)
 *
 * @param ANativeActivity* native_activity Activity
 * @param char*     path    Output
 * @param int32     size    Size of the output
 *
 * @return int32 Length of the path (0 = unknown)
 */
static inline
int32 android_native_lib_dir(
    const ANativeActivity* const __restrict native_activity,
    char* const __restrict path, int32 size
) NO_EXCEPT
{
    JNIEnv* const env = android_jni_env(native_activity);
    if (!env) {
        return 0;
    }

    jobject const activity = native_activity->clazz;
    jclass const activity_class = env->GetObjectClass(activity);

    jmethodID const get_info = env->GetMethodID(
        activity_class, "getApplicationInfo", "()Landroid/content/pm/ApplicationInfo;"
    );
    jobject const info = env->CallObjectMethod(activity, get_info);

    jclass const info_class = env->GetObjectClass(info);
    jfieldID const field = env->GetFieldID(info_class, "nativeLibraryDir", "Ljava/lang/String;");
    jstring const dir = (jstring) env->GetObjectField(info, field);

    const char* const utf = env->GetStringUTFChars(dir, NULL);
    const int32 length = android_path_set(path, size, utf);
    env->ReleaseStringUTFChars(dir, utf);

    env->DeleteLocalRef(dir);
    env->DeleteLocalRef(info_class);
    env->DeleteLocalRef(info);
    env->DeleteLocalRef(activity_class);

    return length;
}

/**
 * Unicode character of a key event (KeyEvent.getUnicodeChar(metaState))
 *
 * The NDK has no key character map -> java
 *
 * @param ANativeActivity* activity Activity
 * @param int32 key_code    AKEYCODE_*
 * @param int32 meta_state  AMETA_* of the key event
 *
 * @return uint32 Unicode code point, 0 = no character
 */
static inline
uint32 android_key_unicode(const ANativeActivity* const activity, int32 key_code, int32 meta_state) NO_EXCEPT
{
    JNIEnv* const env = android_jni_env(activity);
    if (!env) {
        return 0;
    }

    static jclass key_event_class = NULL;
    static jmethodID constructor = NULL;
    static jmethodID get_unicode = NULL;

    if (!key_event_class) {
        jclass const local = env->FindClass("android/view/KeyEvent");
        key_event_class = (jclass) env->NewGlobalRef(local);
        env->DeleteLocalRef(local);

        constructor = env->GetMethodID(key_event_class, "<init>", "(II)V");
        get_unicode = env->GetMethodID(key_event_class, "getUnicodeChar", "(I)I");
    }

    // ACTION_DOWN = 0
    jobject const event = env->NewObject(key_event_class, constructor, 0, key_code);
    const jint code = env->CallIntMethod(event, get_unicode, meta_state);
    env->DeleteLocalRef(event);

    // Dead keys (accents) have the COMBINING_ACCENT bit set (0x80000000) -> no character
    return code > 0 ? (uint32) code : 0;
}

/**
 * Shows/hides the soft keyboard (InputMethodManager)
 *
 * ANativeActivity_showSoftInput() doesn't work reliably for a NativeActivity -> java
 *
 * @param ANativeActivity* native_activity Activity
 * @param bool show Show or hide
 *
 * @return void
 */
static inline
void android_soft_keyboard(const ANativeActivity* const native_activity, bool show) NO_EXCEPT
{
    JNIEnv* const env = android_jni_env(native_activity);
    if (!env) {
        return;
    }

    jobject const activity = native_activity->clazz;
    jclass const activity_class = env->GetObjectClass(activity);
    jclass const context_class = env->FindClass("android/content/Context");

    jfieldID const service_field = env->GetStaticFieldID(context_class, "INPUT_METHOD_SERVICE", "Ljava/lang/String;");
    jobject const service_name = env->GetStaticObjectField(context_class, service_field);

    jmethodID const get_service = env->GetMethodID(
        activity_class, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;"
    );
    jobject const manager = env->CallObjectMethod(activity, get_service, service_name);

    jmethodID const get_window = env->GetMethodID(activity_class, "getWindow", "()Landroid/view/Window;");
    jobject const window = env->CallObjectMethod(activity, get_window);

    jclass const window_class = env->FindClass("android/view/Window");
    jmethodID const get_decor = env->GetMethodID(window_class, "getDecorView", "()Landroid/view/View;");
    jobject const decor = env->CallObjectMethod(window, get_decor);

    jclass const manager_class = env->FindClass("android/view/inputmethod/InputMethodManager");
    if (show) {
        jmethodID const method = env->GetMethodID(manager_class, "showSoftInput", "(Landroid/view/View;I)Z");
        env->CallBooleanMethod(manager, method, decor, 0);
    } else {
        jclass const view_class = env->FindClass("android/view/View");
        jmethodID const get_token = env->GetMethodID(view_class, "getWindowToken", "()Landroid/os/IBinder;");
        jobject const token = env->CallObjectMethod(decor, get_token);

        jmethodID const method = env->GetMethodID(manager_class, "hideSoftInputFromWindow", "(Landroid/os/IBinder;I)Z");
        env->CallBooleanMethod(manager, method, token, 0);

        env->DeleteLocalRef(token);
        env->DeleteLocalRef(view_class);
    }

    if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }

    env->DeleteLocalRef(manager_class);
    env->DeleteLocalRef(decor);
    env->DeleteLocalRef(window_class);
    env->DeleteLocalRef(window);
    env->DeleteLocalRef(manager);
    env->DeleteLocalRef(service_name);
    env->DeleteLocalRef(context_class);
    env->DeleteLocalRef(activity_class);
}

#endif
