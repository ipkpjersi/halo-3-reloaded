// Host-independent checks for the Linux controller layout selection and XInput bits.
#include "../../sdk/input/linux_pad.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

int main(void)
{
    CHECK(port_linux_playstation("054c", "0ce6", "Wireless Controller"));
    CHECK(port_linux_playstation("054c", "0df2", ""));
    CHECK(port_linux_playstation("054c", "09cc", ""));
    CHECK(port_linux_playstation("", "", "Sony Interactive Entertainment DualSense Wireless Controller"));
    CHECK(!port_linux_playstation("28de", "11ff", "Microsoft X-Box 360 pad 0"));
    CHECK(!port_linux_playstation("045e", "028e", "DualSense via Steam Input"));
    CHECK(!port_linux_playstation("", "", "Wireless Controller"));
    CHECK(port_linux_playstation_button(PORT_XINPUT_A, 1, 1) == PORT_XINPUT_A);
    CHECK(port_linux_playstation_button(PORT_XINPUT_B, 1, 1) == PORT_XINPUT_B);
    CHECK(port_linux_playstation_button(PORT_XINPUT_X, 1, 1) == PORT_XINPUT_Y);
    CHECK(port_linux_playstation_button(PORT_XINPUT_Y, 1, 1) == PORT_XINPUT_X);
    CHECK(port_linux_playstation_button(PORT_XINPUT_BACK, 1, 1) == PORT_XINPUT_BACK);
    CHECK(port_linux_playstation_button(PORT_XINPUT_START, 1, 1) == PORT_XINPUT_START);
    CHECK(port_linux_playstation_button(PORT_JS_DIGITAL_LT, 1, 0) == 0);
    CHECK(port_linux_playstation_button(PORT_JS_DIGITAL_RT, 0, 1) == 0);
    CHECK(port_linux_playstation_button(PORT_JS_DIGITAL_LT, 0, 1) == PORT_JS_DIGITAL_LT);
    CHECK(port_linux_playstation_button(PORT_JS_DIGITAL_RT, 1, 0) == PORT_JS_DIGITAL_RT);
    CHECK(port_linux_playstation_hid_button(1, 1, 1) == PORT_XINPUT_X);
    CHECK(port_linux_playstation_hid_button(2, 1, 1) == PORT_XINPUT_A);
    CHECK(port_linux_playstation_hid_button(3, 1, 1) == PORT_XINPUT_B);
    CHECK(port_linux_playstation_hid_button(4, 1, 1) == PORT_XINPUT_Y);
    CHECK(port_linux_playstation_hid_button(7, 1, 0) == 0);
    CHECK(port_linux_playstation_hid_button(8, 0, 1) == 0);
    CHECK(port_linux_playstation_hid_button(7, 0, 1) == PORT_JS_DIGITAL_LT);
    CHECK(port_linux_playstation_hid_button(8, 1, 0) == PORT_JS_DIGITAL_RT);
    CHECK(port_linux_playstation_hid_button(14, 1, 1) == 0);
    CHECK(port_linux_playstation_hid_button(15, 1, 1) == 0);

    // Keyboard and mouse play with a joystick that is not a gamepad: four players look for a controller every two
    // seconds. Ten minutes of that must open the device once.
    port_js_node node = {0};
    int opens = 0;
    for (unsigned look = 0; look < 300 * PORT_INPUT_USER_COUNT; ++look)
        if (port_js_should_open(&node, 700, 1000, 5)) {
            ++opens;
            port_js_rejected(&node, 1);
        }
    CHECK(opens == 1);
    // A replug, and a permission granted later (same inode, new change time), are looked at again.
    CHECK(port_js_should_open(&node, 701, 1000, 5));
    port_js_rejected(&node, 1);
    CHECK(!port_js_should_open(&node, 701, 1000, 5));
    CHECK(port_js_should_open(&node, 701, 1000, 6));
    // An open that fails is tried a few more times, then left alone until the node changes.
    for (opens = 0; port_js_should_open(&node, 702, 1, 0) && opens < 100; ++opens)
        port_js_rejected(&node, 0);
    CHECK(opens == PORT_JS_OPEN_TRIES);
    CHECK(port_js_should_open(&node, 702, 2, 0));
    // A gamepad is never rejected, so it can be opened whenever a player needs one.
    CHECK(port_js_should_open(&node, 703, 3, 0) && port_js_should_open(&node, 703, 3, 0));
    return 0;
}
