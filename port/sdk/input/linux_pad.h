#ifndef PORT_LINUX_PAD_H
#define PORT_LINUX_PAD_H

#include "port_input.h"

#define PORT_JS_DIGITAL_LT 0x10000u
#define PORT_JS_DIGITAL_RT 0x20000u

// hid-playstation reports face buttons by position. xpad instead uses the
// historical BTN_X / BTN_Y aliases. Steam Input's virtual Xbox pad uses xpad.
static inline int port_linux_playstation(const char *vendor, const char *product, const char *name)
{
    if (*vendor && *product)
        return !__builtin_strcmp(vendor, "054c") &&
            (!__builtin_strcmp(product, "0ce6") || !__builtin_strcmp(product, "0df2") ||
             !__builtin_strcmp(product, "05c4") || !__builtin_strcmp(product, "09cc") ||
             !__builtin_strcmp(product, "0ba0"));
    // A sandbox may hide sysfs. Avoid matching generic "Wireless Controller" names.
    return __builtin_strstr(name, "DualSense") != 0 || __builtin_strstr(name, "DualShock 4") != 0;
}

static inline unsigned port_linux_playstation_button(unsigned bit, int analog_lt, int analog_rt)
{
    if (bit == PORT_XINPUT_X) return PORT_XINPUT_Y; // Triangle (north)
    if (bit == PORT_XINPUT_Y) return PORT_XINPUT_X; // Square (west)
    // The same pull also sends a digital button event. Preserve partial travel.
    if ((bit == PORT_JS_DIGITAL_LT && analog_lt) || (bit == PORT_JS_DIGITAL_RT && analog_rt))
        return 0;
    return bit;
}

// hid-generic passes the USB button usages through in report order. These are
// already the physical controls, so don't apply the hid-playstation X/Y swap.
static inline unsigned port_linux_playstation_hid_button(unsigned usage, int analog_lt, int analog_rt)
{
    switch (usage) {
    case 1: return PORT_XINPUT_X; // Square
    case 2: return PORT_XINPUT_A; // Cross
    case 3: return PORT_XINPUT_B; // Circle
    case 4: return PORT_XINPUT_Y; // Triangle
    case 5: return PORT_XINPUT_LEFT_SHOULDER;
    case 6: return PORT_XINPUT_RIGHT_SHOULDER;
    case 7: return analog_lt ? 0 : PORT_JS_DIGITAL_LT;
    case 8: return analog_rt ? 0 : PORT_JS_DIGITAL_RT;
    case 9: return PORT_XINPUT_BACK;
    case 10: return PORT_XINPUT_START;
    case 11: return PORT_XINPUT_LEFT_THUMB;
    case 12: return PORT_XINPUT_RIGHT_THUMB;
    case 13: return PORT_XINPUT_GUIDE;
    default: return 0; // touchpad, mute and additional buttons
    }
}

// The joystick fallback looks for controllers on the game's own thread. Opening a device can power it up and take
// 100 ms or more, so a node that is not a gamepad is opened once, not every two seconds for each player. A replug or
// a permission change gives the node a new inode or change time, and it is looked at again.
enum { PORT_JS_OPEN_TRIES = 5 };
typedef struct {
    unsigned long long inode;
    long long seconds, nanoseconds;
    int failures;
} port_js_node;

static inline int port_js_should_open(port_js_node *node, unsigned long long inode, long long seconds,
                                      long long nanoseconds)
{
    if (node->inode != inode || node->seconds != seconds || node->nanoseconds != nanoseconds) {
        node->inode = inode;
        node->seconds = seconds;
        node->nanoseconds = nanoseconds;
        node->failures = 0;
    }
    return node->failures < PORT_JS_OPEN_TRIES;
}

// `opened`: it answered and is not a gamepad. Otherwise the open failed, which may pass.
static inline void port_js_rejected(port_js_node *node, int opened)
{
    node->failures = opened ? PORT_JS_OPEN_TRIES : node->failures + 1;
}

#endif
