package io.github.madebyjordan.halo3reloaded;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.PixelFormat;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.hardware.input.InputManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;

import java.util.Arrays;

// NativeActivity takes the main window's surface and input queue. An attached
// panel can draw over Vulkan without replacing either or stealing pad focus.
final class TouchControls implements InputManager.InputDeviceListener, SensorEventListener {
    private static native int shaderProgress();
    private static native boolean gameplay();
    private static native boolean controllers(int[] ids);
    private static native void publish(boolean active, int keys, float lx, float ly, float rx, float ry);

    private static final int MENU = 0, PLAY = 1, EXPANDED = 2, SETTINGS = 3, EDIT = 4, PREPARING = 5;
    private static final int LIGHT = 0xffedf5fa, GOLD = 0xffefc477, BLUE = 0xff97daef;
    private final Activity activity;
    private final InputManager input;
    private final SensorManager sensors;
    private final Sensor gyro;
    private final WindowManager windows;
    private final SharedPreferences prefs;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final TouchPad pad = new TouchPad();
    private final FrameLayout panel;
    private final TouchPadView surface;
    private boolean active, listening, playing, useTouch, startupDone;
    private ProgressBar progress;
    private int[] devices = new int[0];
    private int mode = -1;
    private final Runnable checkRole = new Runnable() {
        @Override public void run() {
            if (!active) return;
            if (!startupDone) {
                int percent = shaderProgress();
                if (percent < 100) {
                    if (percent >= 0) {
                        if (mode != PREPARING) show(PREPARING);
                        progress.setProgress(percent);
                    }
                    main.postDelayed(this, 80);
                    return;
                }
                startupDone = true;
                if (mode == PREPARING) hide();
            }
            if (!useTouch) return;
            boolean next = gameplay();
            if (next != playing || mode == -1) {
                playing = next;
                show(playing ? PLAY : MENU);
            }
            main.postDelayed(this, 80);
        }
    };

    TouchControls(Activity activity) {
        this.activity = activity;
        input = activity.getSystemService(InputManager.class);
        sensors = activity.getSystemService(SensorManager.class);
        gyro = sensors.getDefaultSensor(Sensor.TYPE_GYROSCOPE);
        windows = activity.getWindowManager();
        prefs = activity.getSharedPreferences("touch", Context.MODE_PRIVATE);
        panel = new FrameLayout(activity);
        // A panel normally excludes the entire edge containing the camera. Keep
        // its background full screen and center the pad in a symmetric safe area.
        panel.setOnApplyWindowInsetsListener((v, insets) -> {
            android.view.DisplayCutout cutout = insets.getDisplayCutout();
            int side = cutout == null || mode == MENU ? 0 : Math.max(cutout.getSafeInsetLeft(), cutout.getSafeInsetRight());
            int top = cutout == null ? 0 : cutout.getSafeInsetTop();
            int bottom = cutout == null ? 0 : cutout.getSafeInsetBottom();
            v.setPadding(side, top, side, bottom);
            return insets;
        });
        surface = new TouchPadView(activity, pad, this::send);
        loadLayout();
    }

    void setActive(boolean enabled) {
        if (enabled == active) return;
        active = enabled;
        if (active) {
            input.registerInputDeviceListener(this, main);
            refresh(true);
        } else {
            input.unregisterInputDeviceListener(this);
            hide();
        }
    }

    void configurationChanged() {
        if (active) refresh(true);
    }

    @Override public void onInputDeviceAdded(int id) { refresh(false); }
    @Override public void onInputDeviceChanged(int id) { refresh(false); }
    @Override public void onInputDeviceRemoved(int id) { refresh(false); }

    private void refresh(boolean force) {
        if (!active) return;
        int[] ids = input.getInputDeviceIds();
        int count = 0;
        for (int id : ids) {
            InputDevice d = input.getInputDevice(id);
            // Android keyboards and remotes often have a D-pad as well.
            if (d != null && !d.isVirtual() && (d.supportsSource(InputDevice.SOURCE_GAMEPAD)
                    || d.supportsSource(InputDevice.SOURCE_JOYSTICK))) ids[count++] = id;
        }
        int[] next = Arrays.copyOf(ids, count);
        if (!force && Arrays.equals(devices, next)) return;
        hide();
        devices = next;
        useTouch = controllers(next);
        checkRole.run();
    }

    private void hide() {
        main.removeCallbacks(checkRole);
        clear();
        if (panel.getParent() != null) windows.removeViewImmediate(panel);
        mode = -1;
    }

    private void clear() {
        main.removeCallbacks(release);
        sensors.unregisterListener(this);
        listening = false;
        surface.cancelTouches();
        publish(false, 0, 0, 0, 0, 0);
    }

    private void send(boolean pressed) {
        if (!pressed) {
            publish(false, 0, 0, 0, 0, 0);
            return;
        }
        if (mode == PLAY || mode == EXPANDED || mode == MENU) {
            pad.sample();
            publish(true, pad.keys, pad.lx, pad.ly, pad.rx, pad.ry);
        }
    }

    @Override public void onSensorChanged(SensorEvent event) {
        if (!listening || panel.getDisplay() == null) return;
        pad.gyro(panel.getDisplay().getRotation(), event.values[0], event.values[1]);
        send(true);
    }

    @Override public void onAccuracyChanged(Sensor sensor, int accuracy) {}

    private int dp(int n) { return Math.round(n * activity.getResources().getDisplayMetrics().density); }

    private void loadLayout() {
        for (TouchPad.Control c : pad.controls) {
            c.customX = prefs.getFloat(c.key.name() + ".x", -1);
            c.customY = prefs.getFloat(c.key.name() + ".y", -1);
        }
        pad.sensitivity = prefs.getInt("look", 100) / 100f;
        pad.gyroGain = prefs.getInt("gain", 100) / 100f;
        surface.opacity = prefs.getInt("opacity", 64);
    }

    private void saveLayout() {
        SharedPreferences.Editor editor = prefs.edit();
        for (TouchPad.Control c : pad.controls)
            editor.putFloat(c.key.name() + ".x", c.customX).putFloat(c.key.name() + ".y", c.customY);
        editor.apply();
    }

    private void show(int next) {
        clear();
        mode = next;
        panel.removeAllViews();
        panel.setBackgroundColor(Color.TRANSPARENT);
        loadLayout();
        boolean compact = next == MENU;
        if (next == PREPARING) {
            panel.setBackgroundColor(0xff0b131c);
            LinearLayout content = new LinearLayout(activity);
            content.setOrientation(LinearLayout.VERTICAL);
            content.setGravity(Gravity.CENTER);
            ImageView mark = new ImageView(activity);
            mark.setImageResource(R.drawable.halo3_mark);
            content.addView(mark, dp(80), dp(80));
            TextView label = new TextView(activity);
            label.setGravity(Gravity.CENTER);
            label.setPadding(0, dp(12), 0, dp(4));
            label.setText("Preparing shaders");
            label.setTextSize(20);
            label.setTextColor(LIGHT);
            content.addView(label);
            progress = new ProgressBar(activity, null, android.R.attr.progressBarStyleHorizontal);
            progress.setProgressTintList(android.content.res.ColorStateList.valueOf(GOLD));
            progress.setProgressBackgroundTintList(android.content.res.ColorStateList.valueOf(0xff33495b));
            content.addView(progress, dp(240), dp(24));
            panel.addView(content, -1, -1);
        } else if (next == SETTINGS) {
            settings();
        } else if (compact) {
            LinearLayout bar = toolbar();
            button(bar, "B", () -> tap(TouchPad.Key.B));
            button(bar, "A", () -> tap(TouchPad.Key.A));
            button(bar, "Pad", () -> show(EXPANDED));
            button(bar, "Touch", () -> show(SETTINGS));
        } else {
            surface.editing = next == EDIT;
            panel.addView(surface, -1, -1);
            if (next == EXPANDED) {
                button(toolbar(), "Hide pad", () -> show(MENU));
            } else if (next == EDIT) {
                panel.setBackgroundColor(0xcc09131e);
                LinearLayout bar = toolbar();
                button(bar, "Cancel", () -> show(SETTINGS));
                button(bar, "Reset", () -> {
                    for (TouchPad.Control c : pad.controls) c.customX = c.customY = -1;
                    surface.arrange();
                });
                button(bar, "Save layout", () -> { saveLayout(); show(SETTINGS); });
            }
        }
        WindowManager.LayoutParams lp = new WindowManager.LayoutParams(
                compact ? -2 : -1, compact ? -2 : -1, WindowManager.LayoutParams.TYPE_APPLICATION_PANEL,
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL
                        | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN,
                PixelFormat.TRANSLUCENT);
        lp.token = activity.getWindow().getDecorView().getWindowToken();
        lp.gravity = Gravity.TOP | Gravity.END;
        lp.setTitle("Reloaded touch controls");
        if (Build.VERSION.SDK_INT >= 30) {
            lp.setFitInsetsTypes(0);
            if (!compact) lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        }
        panel.setPadding(0, 0, 0, 0);
        if (panel.getParent() == null) windows.addView(panel, lp);
        else windows.updateViewLayout(panel, lp);
        panel.requestApplyInsets();
        if (next == PLAY || next == MENU || next == EXPANDED) send(true);
        if (next == PLAY && gyro != null && prefs.getBoolean("gyro", false))
            listening = sensors.registerListener(this, gyro, SensorManager.SENSOR_DELAY_GAME);
    }

    private final Runnable release = () -> {
        pad.up(0);
        send(true);
    };

    private void tap(TouchPad.Key key) {
        main.removeCallbacks(release);
        pad.clear();
        pad.get(key).pointer = 0;
        send(true);
        main.postDelayed(release, 70);
    }

    private LinearLayout toolbar() {
        LinearLayout bar = new LinearLayout(activity);
        bar.setGravity(Gravity.CENTER);
        GradientDrawable fill = new GradientDrawable();
        fill.setColor(0xbb0b1724);
        fill.setCornerRadius(dp(14));
        bar.setBackground(fill);
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.END);
        lp.setMargins(dp(6), dp(4), dp(6), dp(4));
        panel.addView(bar, lp);
        return bar;
    }

    private void button(LinearLayout row, String text, Runnable click) {
        Button b = new Button(activity, null, android.R.attr.borderlessButtonStyle);
        b.setText(text);
        b.setTextSize(14);
        b.setAllCaps(false);
        b.setTextColor(text.equals("Touch") || text.equals("Save layout") ? GOLD : LIGHT);
        b.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        b.setMinimumWidth(dp(46));
        b.setMinWidth(dp(46));
        b.setPadding(dp(11), 0, dp(11), 0);
        b.setOnClickListener(v -> click.run());
        row.addView(b, -2, dp(44));
    }

    private void text(LinearLayout column, String value, int size, int color) {
        TextView label = new TextView(activity);
        label.setText(value);
        label.setTextColor(color);
        label.setTextSize(size);
        label.setPadding(0, dp(5), 0, dp(5));
        column.addView(label);
    }

    private void slider(LinearLayout column, String name, String key, int low, int high, int initial) {
        int value = prefs.getInt(key, initial);
        TextView label = new TextView(activity);
        label.setTextColor(LIGHT);
        label.setTextSize(15);
        label.setText(name + "  " + value + "%");
        column.addView(label);
        SeekBar slider = new SeekBar(activity);
        slider.setMax(high - low);
        slider.setProgress(value - low);
        slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onStartTrackingTouch(SeekBar s) {}
            @Override public void onStopTrackingTouch(SeekBar s) {}
            @Override public void onProgressChanged(SeekBar s, int position, boolean user) {
                if (!user) return;
                int n = position + low;
                label.setText(name + "  " + n + "%");
                prefs.edit().putInt(key, n).apply();
            }
        });
        column.addView(slider, -1, dp(42));
    }

    private void settings() {
        panel.setBackgroundColor(0xf30c1722);
        ScrollView scroll = new ScrollView(activity);
        LinearLayout column = new LinearLayout(activity);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setPadding(dp(28), dp(14), dp(28), dp(20));
        scroll.addView(column);
        panel.addView(scroll, -1, -1);
        text(column, "Touch controls", 21, LIGHT);
        text(column, "Connect a controller to hide the pad. Disconnect it to bring touch back.", 14, BLUE);
        text(column, "Drag the left stick to move and the right stick to aim. Hold RT to fire and drag it to aim. "
                + "Buttons follow your controller layout and use the game's controller aim assist.", 14, LIGHT);
        slider(column, "Button opacity", "opacity", 20, 100, 64);
        slider(column, "Look sensitivity", "look", 40, 200, 100);
        CheckBox motion = new CheckBox(activity);
        motion.setText(gyro == null ? "Gyroscope unavailable on this device" : "Gyroscope aiming");
        motion.setTextColor(gyro == null ? 0xff9cadbc : LIGHT);
        motion.setEnabled(gyro != null);
        motion.setChecked(gyro != null && prefs.getBoolean("gyro", false));
        motion.setOnCheckedChangeListener((b, checked) -> prefs.edit().putBoolean("gyro", checked).apply());
        column.addView(motion, -1, dp(44));
        if (gyro != null) slider(column, "Gyroscope sensitivity", "gain", 25, 200, 100);
        LinearLayout bar = toolbar();
        button(bar, "Edit layout", () -> show(EDIT));
        button(bar, "Done", () -> show(MENU));
    }
}
