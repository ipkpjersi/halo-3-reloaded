package io.github.madebyjordan.halo3reloaded;

// Independent of the Android view so pointer ownership, layout and stick math can be tested on the JDK.
final class TouchPad {
    // Low 16 bits match port_input.h, then k_kbm_lt and k_kbm_rt from kbm_context.h.
    enum Key {
        MOVE(0, .211f, .705f, .143f), LOOK(0, -.568f, .705f, .143f),
        DPAD(0, .485f, .475f, .116f),
        LT(1 << 16, .125f, .315f, .082f), RT(1 << 17, -.125f, .315f, .082f),
        LB(0x100, .308f, .315f, .069f), RB(0x200, -.308f, .315f, .069f),
        LS(0x40, .466f, .756f, .064f), RS(0x80, -.476f, .440f, .064f),
        A(0x1000, -.217f, .732f, .073f), B(0x2000, -.092f, .594f, .069f),
        X(0x4000, -.342f, .594f, .069f), Y(0x8000, -.217f, .456f, .069f),
        BACK(0x20, -.161f, .20f, .062f), GUIDE(0x400, 0, .20f, .062f),
        START(0x10, .161f, .20f, .062f);

        final int mask;
        final float x, y, radius;
        Key(int mask, float x, float y, float radius) {
            this.mask = mask;
            this.x = x;
            this.y = y;
            this.radius = radius;
        }
    }

    static final Key[] KEYS = Key.values();

    static final class Control {
        final Key key;
        float x, y, radius;
        float customX = -1, customY = -1;
        int pointer = -1;
        float startX, startY, dx, dy;
        Control(Key key) { this.key = key; }
        boolean held() { return pointer >= 0; }
        void release() { pointer = -1; dx = dy = 0; }
    }

    final Control[] controls = new Control[KEYS.length];
    float left, top, width, height, unit;
    float sensitivity = 1, gyroGain = 1;
    int keys;
    float lx, ly, rx, ry;
    private float gyroX, gyroY;

    TouchPad() {
        for (Key key : KEYS) controls[key.ordinal()] = new Control(key);
    }

    Control get(Key key) { return controls[key.ordinal()]; }

    // Distances are in short-screen units. Keep the two thumb zones near the
    // edges on wide phones and the menu controls centered on the reticle.
    void layout(float left, float top, float width, float height) {
        this.left = left;
        this.top = top;
        this.width = width;
        this.height = height;
        unit = Math.min(height, width / 1.72f);
        for (Control c : controls) {
            Key k = c.key;
            c.radius = k.radius * unit;
            float anchor = (k == Key.BACK || k == Key.GUIDE || k == Key.START) ?
                    width * .5f : (k.x < 0 ? width : 0);
            c.x = left + clamp(c.customX >= 0 ? c.customX * width : anchor + k.x * unit,
                    c.radius, width - c.radius);
            c.y = top + clamp(c.customY >= 0 ? c.customY * height : k.y * height,
                    c.radius, height - c.radius);
        }
    }

    void place(Control c, float x, float y) {
        c.x = clamp(x, left + c.radius, left + width - c.radius);
        c.y = clamp(y, top + c.radius, top + height - c.radius);
        c.customX = (c.x - left) / width;
        c.customY = (c.y - top) / height;
    }

    Control hit(float x, float y) {
        Control best = null;
        float closest = Float.MAX_VALUE;
        for (Control c : controls) {
            float dx = x - c.x, dy = y - c.y;
            float dist = dx * dx + dy * dy;
            float reach = c.radius + .014f * unit;
            if (dist <= reach * reach && dist < closest) {
                best = c;
                closest = dist;
            }
        }
        return best;
    }

    void down(int id, float x, float y) {
        Control c = hit(x, y);
        if (c == null || c.held()) return;
        c.pointer = id;
        c.startX = x;
        c.startY = y;
        move(id, x, y);
    }

    void move(int id, float x, float y) {
        for (Control c : controls) {
            if (c.pointer != id) continue;
            // Drag from Fire to track a target without lifting the aiming thumb.
            boolean fire = c.key == Key.RT;
            float travel = fire ? get(Key.LOOK).radius : c.radius;
            float dx = x - (fire ? c.startX : c.x);
            float dy = (fire ? c.startY : c.y) - y;
            float length = (float)Math.sqrt(dx * dx + dy * dy);
            float scale = Math.max(length, travel * .78f);
            c.dx = dx / scale;
            c.dy = dy / scale;
            return;
        }
    }

    void up(int id) {
        for (Control c : controls) if (c.pointer == id) c.release();
    }

    void clear() {
        for (Control c : controls) c.release();
        gyroX = gyroY = 0;
        sample();
    }

    // Android sensors use the natural display orientation. Map rotation about
    // the screen's up/right axes to horizontal/vertical stick input.
    void gyro(int rotation, float x, float y) {
        float pitch, yaw;
        switch (rotation) {
            case 1: pitch = y; yaw = -x; break;
            case 2: pitch = -x; yaw = -y; break;
            case 3: pitch = -y; yaw = x; break;
            default: pitch = x; yaw = y;
        }
        gyroX = gyroAxis(-yaw);
        gyroY = gyroAxis(pitch);
    }

    private float gyroAxis(float rate) {
        // Stay neutral at rest. Clear the original stick dead zone when turning.
        if (!Float.isFinite(rate) || Math.abs(rate) < .035f) return 0;
        return Math.copySign(Math.min(1, .25f + (Math.abs(rate) - .035f) * gyroGain * .55f), rate);
    }

    void sample() {
        keys = 0;
        for (Control c : controls) if (c.held()) keys |= c.key.mask;
        Control d = get(Key.DPAD);
        if (d.dy > .4f) keys |= 1;
        if (d.dy < -.4f) keys |= 2;
        if (d.dx < -.4f) keys |= 4;
        if (d.dx > .4f) keys |= 8;
        Control move = get(Key.MOVE), look = get(Key.LOOK), fire = get(Key.RT);
        lx = move.dx;
        ly = move.dy;
        Control aim = look.held() ? look : fire;
        rx = aim.dx * sensitivity + gyroX;
        ry = aim.dy * sensitivity + gyroY;
        float scale = (float)Math.sqrt(rx * rx + ry * ry);
        if (scale > 1) { rx /= scale; ry /= scale; }
    }

    private static float clamp(float v, float min, float max) {
        return Math.max(min, Math.min(max, v));
    }
}
