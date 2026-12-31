#include "platform_android.h"
#include "config_host.h"
#include "../online/live_android.h"
#include "../kernel/storage_host.h"
#include "port_config.h"
#include "port_runtime.h"
#include "port_window.h"

#include "diagnostics.h"
#include "../input/port_input.h"
#include <android/log.h>
#include <android/window.h>
#include <android_native_app_glue.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/system_properties.h>
#include <unistd.h>

int PORT_MS_ABI main(void);

static const char *g_files_directory;
static const char *g_content_directory;
static const char *g_save_directory;
static int g_started;

const char *port_android_files_directory(void) { return g_files_directory; }
const char *port_android_content_directory(void) { return g_content_directory; }

void PORT_MS_ABI port_write_error(const char *text)
{
    __android_log_write(ANDROID_LOG_INFO, "Halo3", text);
}

void PORT_MS_ABI port_exit(int code)
{
    port_diag_finish(code, 0);
    port_input_hardware_shutdown();
    if (code == 0) port_android_window_end();
    _exit(code);
}

static void import_debug_property(const char *property, const char *variable)
{
    char value[PROP_VALUE_MAX];
    if (__system_property_get(property, value) > 0)
        setenv(variable, value, 0);
}

static void *run_game(void *unused)
{
    (void)unused;
    // The alternate signal stack and watchdog belong to this thread.
    port_install_crash_handler();
    port_protect_poisoned_data();
    import_debug_property("debug.halo3.vulkan_max", "HALO3_VULKAN_MAX");
    import_debug_property("debug.halo3.frame_stats", "HALO3_FRAME_STATS");
    import_debug_property("debug.halo3.frame_trace", "HALO3_FRAME_TRACE");
    import_debug_property("debug.halo3.gpu_pass_trace", "HALO3_GPU_PASS_TRACE");
    import_debug_property("debug.halo3.live_log", "HALO3_LIVE_LOG");
    port_config_init();
    port_diag_boot();
    PD_EVENT(PD_MAIN, 0, 0, 0, 0);
    port_write_error("port: entering Android game main\n");
    const int result = main();
    port_android_window_end();
    port_diag_finish(result, 1);
    port_exit_flush();
    port_input_hardware_shutdown();
    // Run the game's callbacks, not process-wide destructors. Android's
    // HWUI threads can still be rendering the activity exit transition.
    port_run_atexit();
    _exit(result);
}

static int start_game_thread(pthread_t *thread)
{
    pthread_attr_t attr;
    if (pthread_attr_init(&attr) != 0)
        return 0;
    // The title uses large stack frames. Give the game thread an explicit 8 MiB stack.
    int result = pthread_attr_setstacksize(&attr, 8 * 1024 * 1024);
    if (result == 0)
        result = pthread_create(thread, &attr, run_game, NULL);
    pthread_attr_destroy(&attr);
    return result == 0;
}

static int32_t input_event(struct android_app *app, AInputEvent *event)
{
    (void)app;
    return port_android_input(event);
}

static void read_display_mode(ANativeActivity *activity);

static void app_command(struct android_app *app, int32_t command)
{
    switch (command) {
    case APP_CMD_INIT_WINDOW:
        // Storage may be unmounted between the launcher's readiness check and the first window.
        if (!g_content_directory || access(g_content_directory, R_OK) != 0 ||
            !g_save_directory || access(g_save_directory, R_OK | W_OK) != 0) {
            port_write_error("port: Android game storage is unavailable\n");
            ANativeActivity_finish(app->activity);
            break;
        }
        read_display_mode(app->activity);
        port_android_window_set(app->window);
        if (!g_started) {
            pthread_t thread;
            if (!start_game_thread(&thread)) {
                port_write_error("port: cannot start Android game thread\n");
                port_window_close();
                ANativeActivity_finish(app->activity);
                break;
            }
            pthread_detach(thread);
            g_started = 1;
        }
        break;
    case APP_CMD_CONFIG_CHANGED:
        read_display_mode(app->activity);
        port_android_window_resize();
        break;
    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_CONTENT_RECT_CHANGED:
        port_android_window_resize();
        break;
    case APP_CMD_GAINED_FOCUS:
        port_android_window_focus(1);
        break;
    case APP_CMD_RESUME:
        port_android_window_resumed(1);
        break;
    case APP_CMD_PAUSE:
        port_android_window_resumed(0);
        break;
    case APP_CMD_LOST_FOCUS:
        port_android_window_focus(0);
        break;
    case APP_CMD_TERM_WINDOW:
        port_android_window_terminate();
        break;
    case APP_CMD_DESTROY:
        port_android_window_end();
        break;
    default:
        break;
    }
}

static uint64_t g_physical_mode;

static void read_display_mode(ANativeActivity *activity)
{
    JNIEnv *env = NULL;
    jint status = (*activity->vm)->GetEnv(activity->vm, (void **)&env, JNI_VERSION_1_6);
    if (status == JNI_EDETACHED) {
        if ((*activity->vm)->AttachCurrentThread(activity->vm, &env, NULL) != JNI_OK) return;
    } else if (status != JNI_OK) return;
    jclass cls = (*env)->GetObjectClass(env, activity->clazz);
    jmethodID method = cls ? (*env)->GetMethodID(env, cls, "physicalDisplaySize", "()J") : NULL;
    jlong size = method ? (*env)->CallLongMethod(env, activity->clazz, method) : 0;
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    else __atomic_store_n(&g_physical_mode, (uint64_t)size, __ATOMIC_RELEASE);
    if (cls) (*env)->DeleteLocalRef(env, cls);
    if (status == JNI_EDETACHED) (*activity->vm)->DetachCurrentThread(activity->vm);
}

void port_config_host_display_mode(port_display_mode *mode)
{
    uint64_t size = __atomic_load_n(&g_physical_mode, __ATOMIC_ACQUIRE);
    mode->width = (unsigned)(size >> 32);
    mode->height = (unsigned)size;
    mode->hz = 0;
    if (!mode->width || !mode->height) port_window_extent(&mode->width, &mode->height, 0);
}

void android_main(struct android_app *app)
{
    ANativeActivity_setWindowFlags(app->activity, AWINDOW_FLAG_KEEP_SCREEN_ON, 0);
    g_files_directory = app->activity->internalDataPath;
    g_save_directory = getenv("HALO3_ANDROID_SAVES");
    g_content_directory = getenv("HALO3_DISC");
    if (!g_content_directory || !*g_content_directory)
        g_content_directory = app->activity->externalDataPath;
    live_android_init(app->activity);
    app->onAppCmd = app_command;
    app->onInputEvent = input_event;
    while (!app->destroyRequested) {
        struct android_poll_source *source = 0;
        int result = ALooper_pollOnce(-1, 0, 0, (void **)&source);
        if (source)
            source->process(app, source);
        if (result == ALOOPER_POLL_ERROR)
            break;
    }
    if (!app->destroyRequested) port_android_window_end();
    if (g_started) {
        // The frame pump flushes game state and shuts the device down on quit.
        // Bound the framework's destroy callback if the title is stalled in I/O.
        sleep(2);
        _exit(0);
    }
}
