package io.github.madebyjordan.halo3reloaded;

import io.github.madebyjordan.halo3reloaded.TouchPad.Control;
import io.github.madebyjordan.halo3reloaded.TouchPad.Key;

public final class TouchPadTest {
    private static void check(boolean condition, String reason) {
        if (!condition) throw new AssertionError(reason);
    }

    public static void main(String[] args) {
        TouchPad p = new TouchPad();
        for (int width : new int[]{704, 720, 960, 1200, 1410}) {
            p.layout(13, 17, width, 540);
            for (Control c : p.controls) {
                check(p.hit(c.x, c.y) == c, "inaccessible button " + c.key);
                check(c.x - c.radius >= p.left && c.y - c.radius >= p.top &&
                        c.x + c.radius <= p.left + width && c.y + c.radius <= p.top + 540, "bounds");
                for (Control other : p.controls)
                    if (other != c) check(Math.hypot(c.x - other.x, c.y - other.y) >= c.radius + other.radius,
                            "overlap " + c.key + " and " + other.key + " at " + width);
            }
        }
        Control move = p.get(Key.MOVE), look = p.get(Key.LOOK), fire = p.get(Key.RT);
        Control jump = p.get(Key.A), dpad = p.get(Key.DPAD);
        p.down(7, move.x, move.y);
        p.down(19, look.x, look.y);
        p.down(5, fire.x, fire.y);
        p.down(28, jump.x, jump.y);
        p.move(19, look.x + 100, look.y);
        p.move(7, move.x, move.y - 100);
        p.sample();
        check(p.ly == 1 && p.rx == 1 && p.keys == 0x21000, "move, aim, shoot and jump");
        p.up(19);
        p.up(28);
        p.move(5, fire.x - 100, fire.y + 100);
        p.sample();
        check(p.ly == 1 && p.rx < -.7 && p.ry < -.7 && p.keys == 0x20000, "drag to fire");
        p.up(5);
        p.sample();
        check(p.ly == 1 && p.rx == 0 && p.ry == 0 && p.keys == 0, "release a single finger");
        p.down(3, dpad.x - dpad.radius / 2, dpad.y - dpad.radius / 2);
        p.sample();
        check(p.keys == 5, "diagonal d-pad");
        p.clear();
        check(p.keys == 0 && p.ly == 0 && p.rx == 0, "cancel resets everything");
        p.down(1, look.x + look.radius * .39f, look.y);
        p.sensitivity = 1.5f;
        p.sample();
        check(Math.abs(p.rx - .75f) < .001f, "look sensitivity");
        p.clear();
        p.gyro(1, .5f, -.5f);
        p.sample();
        check(p.rx > .25f && p.ry < -.25f, "landscape gyro");
        p.gyro(3, .5f, -.5f);
        p.sample();
        check(p.rx < -.25f && p.ry > .25f, "reverse landscape gyro");
        p.gyro(3, .01f, -.02f);
        p.sample();
        check(p.rx == 0 && p.ry == 0, "sensor noise");
        p.place(jump, p.left + p.width * .6f, p.top + p.height * .4f);
        p.layout(0, 0, 960, 540);
        check(Math.abs(jump.x - 576) < .01f && Math.abs(jump.y - 216) < .01f, "position after resize");
        System.out.println("Touch layout, multitouch, sensitivity and gyro checks passed");
    }
}
