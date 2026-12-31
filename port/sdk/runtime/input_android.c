#include "platform_android.h"
#include "port_window.h"
#include "../input/port_input.h"

#include <android/keycodes.h>
#include <jni.h>
#include <pthread.h>
#include <time.h>

static pthread_mutex_t g_pad_lock = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
    int connected;
    int32_t device;
    unsigned short keys, hat, taps;
    int left_trigger_key, right_trigger_key;
    unsigned char left_trigger, right_trigger;
    unsigned long long last_poll;
    port_input_gamepad state;
} port_android_pad;

static port_android_pad g_pads[PORT_INPUT_USER_COUNT];
// Touch shares player one. It never consumes a hardware slot or creates a second player.
static port_android_pad g_touch;
static unsigned g_trigger_taps;

static port_android_pad *lookup_pad(int32_t device)
{
    port_android_pad *free_pad = 0;
    for (unsigned i = 0; i < PORT_INPUT_USER_COUNT; i++) {
        port_android_pad *pad = &g_pads[i];
        if (pad->connected && pad->device == device)
            return pad;
        if (!pad->connected && !free_pad)
            free_pad = pad;
    }
    if (free_pad) {
        free_pad->connected = 1;
        free_pad->device = device;
    }
    return free_pad;
}

static unsigned short button_bit(int32_t key)
{
    switch (key) {
    case AKEYCODE_BUTTON_A: return PORT_XINPUT_A;
    case AKEYCODE_BUTTON_B: return PORT_XINPUT_B;
    case AKEYCODE_BUTTON_X: return PORT_XINPUT_X;
    case AKEYCODE_BUTTON_Y: return PORT_XINPUT_Y;
    case AKEYCODE_BUTTON_L1: return PORT_XINPUT_LEFT_SHOULDER;
    case AKEYCODE_BUTTON_R1: return PORT_XINPUT_RIGHT_SHOULDER;
    case AKEYCODE_BUTTON_THUMBL: return PORT_XINPUT_LEFT_THUMB;
    case AKEYCODE_BUTTON_THUMBR: return PORT_XINPUT_RIGHT_THUMB;
    case AKEYCODE_BUTTON_START: return PORT_XINPUT_START;
    case AKEYCODE_BUTTON_SELECT: return PORT_XINPUT_BACK;
    case AKEYCODE_BUTTON_MODE: return PORT_XINPUT_GUIDE;
    case AKEYCODE_DPAD_UP: return PORT_XINPUT_DPAD_UP;
    case AKEYCODE_DPAD_DOWN: return PORT_XINPUT_DPAD_DOWN;
    case AKEYCODE_DPAD_LEFT: return PORT_XINPUT_DPAD_LEFT;
    case AKEYCODE_DPAD_RIGHT: return PORT_XINPUT_DPAD_RIGHT;
    default: return 0;
    }
}

static short stick(float v)
{
    if (v != v) return 0;
    if (v >= 1.0f) return 32767;
    if (v <= -1.0f) return -32768;
    return (short)(v * 32767.0f);
}

static unsigned char trigger(float v)
{
    if (v >= 1.0f) return 255;
    if (!(v > 0.0f)) return 0;
    return (unsigned char)(v * 255.0f);
}

// Java owns the non-focusable touch panel. Keep the game's native input queue for
// hardware events and direct taps outside the compact menu panel.
#define TOUCH_JNI(name) Java_io_github_madebyjordan_halo3reloaded_TouchControls_##name

// The panel starts before the renderer has checked its driver cache.
static int g_shader_progress = -1;

void port_android_shader_progress(int percent)
{
    __atomic_store_n(&g_shader_progress, percent, __ATOMIC_RELAXED);
}

JNIEXPORT jint JNICALL TOUCH_JNI(shaderProgress)(JNIEnv *env, jclass cls)
{
    (void)env;
    (void)cls;
    return __atomic_load_n(&g_shader_progress, __ATOMIC_RELAXED);
}

JNIEXPORT jboolean JNICALL TOUCH_JNI(gameplay)(JNIEnv *env, jclass cls)
{
    (void)env;
    (void)cls;
    // Keep View held when the scoreboard opens under the finger.
    const enum e_kbm_context role = port_input_keyboard_role();
    return port_kbm_has_camera(role) || role == k_kbm_scoreboard ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL TOUCH_JNI(controllers)(JNIEnv *env, jclass cls, jintArray ids)
{
    (void)cls;
    jsize count = (*env)->GetArrayLength(env, ids);
    if (count > (jsize)PORT_INPUT_USER_COUNT)
        count = PORT_INPUT_USER_COUNT;
    jint devices[PORT_INPUT_USER_COUNT];
    if (count)
        (*env)->GetIntArrayRegion(env, ids, 0, count, devices);

    pthread_mutex_lock(&g_pad_lock);
    // Drop disconnected devices, including held buttons, and reserve slots for
    // attached pads before the first input. A D-pad alone isn't a gamepad.
    for (unsigned i = 0; i < PORT_INPUT_USER_COUNT; ++i) {
        jsize j = 0;
        while (j < count && devices[j] != g_pads[i].device) ++j;
        if (j == count)
            g_pads[i] = (port_android_pad){0};
    }
    for (jsize j = 0; j < count; ++j)
        lookup_pad(devices[j]);
    // A remaining player keeps their slot when player one disconnects.
    const jboolean use_touch = g_pads[0].connected ? JNI_FALSE : JNI_TRUE;
    g_touch = (port_android_pad){.connected = use_touch};
    g_trigger_taps = 0;
    pthread_mutex_unlock(&g_pad_lock);
    return use_touch;
}

JNIEXPORT void JNICALL TOUCH_JNI(publish)(JNIEnv *env, jclass cls, jboolean active, jint keys,
    jfloat lx, jfloat ly, jfloat rx, jfloat ry)
{
    (void)env;
    (void)cls;
    pthread_mutex_lock(&g_pad_lock);
    if (!active) {
        // Cancellation, switching layouts and losing focus must discard even short taps.
        // Keep player one connected across menu transitions. Focus loss
        // and device changes handle attachment separately.
        g_touch = (port_android_pad){.connected = g_touch.connected};
        g_trigger_taps = 0;
    } else {
        port_input_gamepad *state = &g_touch.state;
        const unsigned buttons = (unsigned)keys;
        g_touch.connected = 1;
        g_touch.taps |= (unsigned short)(buttons & ~state->buttons);
        if (!state->left_trigger) g_trigger_taps |= buttons & k_kbm_lt;
        if (!state->right_trigger) g_trigger_taps |= buttons & k_kbm_rt;
        *state = (port_input_gamepad){
            .buttons = (unsigned short)buttons,
            .left_trigger = buttons & k_kbm_lt ? 255 : 0,
            .right_trigger = buttons & k_kbm_rt ? 255 : 0,
            .thumb_lx = stick(lx), .thumb_ly = stick(ly),
            .thumb_rx = stick(rx), .thumb_ry = stick(ry)
        };
    }
    pthread_mutex_unlock(&g_pad_lock);
}

static int gamepad_event(AInputEvent *event, int type)
{
    int32_t key = type == AINPUT_EVENT_TYPE_KEY ? AKeyEvent_getKeyCode(event) : AKEYCODE_UNKNOWN;
    unsigned short bit = button_bit(key);
    if (type == AINPUT_EVENT_TYPE_KEY && !bit && key != AKEYCODE_BUTTON_L2 && key != AKEYCODE_BUTTON_R2)
        return 0;
    pthread_mutex_lock(&g_pad_lock);
    port_android_pad *pad = lookup_pad(AInputEvent_getDeviceId(event));
    if (pad) {
        const unsigned short before = pad->state.buttons;
        if (type == AINPUT_EVENT_TYPE_KEY) {
            const int down = AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN;
            pad->keys = down ? pad->keys | bit : pad->keys & ~bit;
            if (key == AKEYCODE_BUTTON_L2) pad->left_trigger_key = down;
            if (key == AKEYCODE_BUTTON_R2) pad->right_trigger_key = down;
        } else {
            float x = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_HAT_X, 0);
            float y = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_HAT_Y, 0);
            pad->hat = (x < -0.5f ? PORT_XINPUT_DPAD_LEFT : x > 0.5f ? PORT_XINPUT_DPAD_RIGHT : 0) |
                       (y < -0.5f ? PORT_XINPUT_DPAD_UP : y > 0.5f ? PORT_XINPUT_DPAD_DOWN : 0);
            pad->state.thumb_lx = stick(AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_X, 0));
            pad->state.thumb_ly = stick(-AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_Y, 0));
            pad->state.thumb_rx = stick(AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_Z, 0));
            pad->state.thumb_ry = stick(-AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_RZ, 0));
            pad->left_trigger = trigger(AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_LTRIGGER, 0));
            pad->right_trigger = trigger(AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_RTRIGGER, 0));
        }
        pad->state.buttons = pad->keys | pad->hat;
        pad->state.left_trigger = pad->left_trigger_key ? 255 : pad->left_trigger;
        pad->state.right_trigger = pad->right_trigger_key ? 255 : pad->right_trigger;
        pad->taps |= pad->state.buttons & ~before;
    }
    pthread_mutex_unlock(&g_pad_lock);
    return pad != 0;
}

int32_t port_android_input(AInputEvent *event)
{
    const int type = AInputEvent_getType(event);
    const int32_t source = AInputEvent_getSource(event);
    if ((type == AINPUT_EVENT_TYPE_KEY && ((source & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD ||
                                         (source & AINPUT_SOURCE_DPAD) == AINPUT_SOURCE_DPAD)) ||
        (type == AINPUT_EVENT_TYPE_MOTION && (source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK))
        return gamepad_event(event, type);
    if (type != AINPUT_EVENT_TYPE_MOTION || (source & AINPUT_SOURCE_TOUCHSCREEN) != AINPUT_SOURCE_TOUCHSCREEN)
        return 0;
    const int action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    if (action == AMOTION_EVENT_ACTION_CANCEL || action == AMOTION_EVENT_ACTION_UP) {
        port_window_input_lock();
        port_input_mouse_button(k_port_mouse_left, 0);
        port_window_input_unlock();
        return 1;
    }
    if (port_input_mouse_capture() || (action != AMOTION_EVENT_ACTION_MOVE && action != AMOTION_EVENT_ACTION_DOWN))
        return 0;
    unsigned int width, height;
    port_window_extent(&width, &height, 0);
    if (!width || !height)
        return 0;
    port_window_input_lock();
    port_input_mouse_position((int)AMotionEvent_getX(event, 0), (int)AMotionEvent_getY(event, 0), (int)width, (int)height);
    if (action == AMOTION_EVENT_ACTION_DOWN)
        port_input_mouse_button(k_port_mouse_left, 1);
    port_window_input_unlock();
    return 1;
}

static port_input_gamepad sample_pad(port_android_pad *pad, int poll)
{
    port_input_gamepad state = pad->state;
    if (poll && pad->connected) {
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        unsigned long long ms = (unsigned long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
        if (ms - pad->last_poll <= PORT_INPUT_TAP_WINDOW_MS) {
            state.buttons |= pad->taps;
            if (pad == &g_touch) {
                if (g_trigger_taps & k_kbm_lt) state.left_trigger = 255;
                if (g_trigger_taps & k_kbm_rt) state.right_trigger = 255;
            }
        }
        pad->last_poll = ms;
        pad->taps = 0;
        if (pad == &g_touch) g_trigger_taps = 0;
    }
    return state;
}

int port_input_hardware_state(unsigned long user, port_input_gamepad *out, int poll)
{
    if (user >= PORT_INPUT_USER_COUNT)
        return 0;
    pthread_mutex_lock(&g_pad_lock);
    port_android_pad *pad = &g_pads[user];
    *out = sample_pad(pad, poll);
    int connected = pad->connected;
    if (!user && g_touch.connected) {
        const port_input_gamepad touch = sample_pad(&g_touch, poll);
        out->buttons |= touch.buttons;
        if (touch.left_trigger) out->left_trigger = 255;
        if (touch.right_trigger) out->right_trigger = 255;
        if (touch.thumb_lx || touch.thumb_ly) {
            out->thumb_lx = touch.thumb_lx;
            out->thumb_ly = touch.thumb_ly;
        }
        if (touch.thumb_rx || touch.thumb_ry) {
            out->thumb_rx = touch.thumb_rx;
            out->thumb_ry = touch.thumb_ry;
        }
        connected = 1;
    }
    pthread_mutex_unlock(&g_pad_lock);
    return connected;
}

int port_input_hardware_vibration(unsigned long user, unsigned short left, unsigned short right)
{
    (void)left;
    (void)right;
    port_input_gamepad state;
    return port_input_hardware_state(user, &state, 0);
}

void port_input_hardware_shutdown(void)
{
    pthread_mutex_lock(&g_pad_lock);
    for (unsigned i = 0; i < PORT_INPUT_USER_COUNT; i++)
        g_pads[i] = (port_android_pad){0};
    g_touch = (port_android_pad){0};
    g_trigger_taps = 0;
    pthread_mutex_unlock(&g_pad_lock);
}
