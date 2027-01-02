package io.github.madebyjordan.halo3reloaded;

import android.app.NativeActivity;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.content.res.Configuration;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.system.ErrnoException;
import android.system.Os;
import java.io.IOException;
import java.nio.channels.FileLock;
import java.util.Locale;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;

public final class Halo3GameActivity extends NativeActivity {
    private static volatile Context appContext;
    // The game process can outlive its activity while the title flushes saves.
    private static FileLock storageLock;
    private TouchControls controls;
    private boolean resumed;

    // Called by the native Guide worker for a user-selected file.
    private static boolean openFileUrl(String url) {
        Context app = appContext;
        if (app == null || !url.startsWith("https://blam.network/halo3/file/")) return false;
        try {
            app.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url))
                    .addCategory(Intent.CATEGORY_BROWSABLE).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            return true;
        } catch (ActivityNotFoundException | SecurityException e) {
            return false;
        }
    }

    @Override protected void onCreate(Bundle state) {
        appContext = getApplicationContext();
        // NativeActivity starts its game thread in super.onCreate. Pin the same inputs the
        // launcher just verified, including automatic pack selection and relative INI paths.
        try {
            if (storageLock == null) storageLock = DataMove.lock(getFilesDir());
        } catch (IOException e) {
            // NativeActivity must still receive onCreate. An empty save root
            // makes the native window check finish before starting the title.
            android.widget.Toast.makeText(this, e.getMessage(), android.widget.Toast.LENGTH_LONG).show();
        }
        String pack = getIntent().getStringExtra("shaderPack");
        String disc = getIntent().getStringExtra("discRoot");
        String saves = getIntent().getStringExtra("saveRoot");
        try {
            Os.setenv("HALO3_ANDROID_SAVES", storageLock != null && saves != null ? saves : "", true);
            if (pack != null) Os.setenv("HALO3_SHADER_PACK", pack, true);
            Os.setenv("HALO3_DATA", getFilesDir().getAbsolutePath(), true);
            String player = getIntent().getStringExtra("player");
            if (ProfileData.validName(player)) {
                Os.setenv("HALO3_PROFILE_NAME", player, true);
                Os.setenv("RECOMPLAUNCHER", "1", true);
                Os.setenv("HALO_RELOADED_PLAYER", player, true);
            }
            if (disc != null) Os.setenv("HALO3_DISC", disc, true);
            Locale loc = Locale.getDefault();
            if (loc != null) {
                String lang = loc.getLanguage();
                String region = loc.getCountry();
                if (lang != null && lang.length() == 2)
                    Os.setenv("HALO3_HOST_LANG", lang.toLowerCase(Locale.ROOT), false);
                if (region != null && region.length() == 2)
                    Os.setenv("HALO3_HOST_REGION", region.toUpperCase(Locale.ROOT), false);
            }
        } catch (ErrnoException e) { throw new IllegalStateException(e); }
        // Load through the app class loader as well as NativeActivity so Java can resolve
        // the touch pad's JNI methods against this same library.
        System.loadLibrary("halo3");
        super.onCreate(state);
        controls = new TouchControls(this);
    }

    @Override protected void onResume() {
        super.onResume();
        resumed = true;
        controls.setActive(hasWindowFocus());
        requestHighRefreshRate();
    }

    @Override protected void onPause() {
        resumed = false;
        controls.setActive(false);
        super.onPause();
    }

    @Override public void onConfigurationChanged(Configuration config) {
        super.onConfigurationChanged(config);
        if (controls != null) controls.configurationChanged();
        requestHighRefreshRate();
    }

    @SuppressWarnings("deprecation")
    private void requestHighRefreshRate() {
        android.view.Display display = Build.VERSION.SDK_INT >= 30 ? getDisplay() : getWindowManager().getDefaultDisplay();
        if (display == null) return;
        android.view.Display.Mode current = display.getMode();
        android.view.Display.Mode best = current;
        for (android.view.Display.Mode m : display.getSupportedModes()) {
            if (m.getPhysicalWidth() == current.getPhysicalWidth() &&
                m.getPhysicalHeight() == current.getPhysicalHeight() &&
                m.getRefreshRate() > best.getRefreshRate()) {
                best = m;
            }
        }
        android.view.WindowManager.LayoutParams lp = getWindow().getAttributes();
        lp.preferredDisplayModeId = best.getModeId();
        lp.preferredRefreshRate = best.getRefreshRate();
        getWindow().setAttributes(lp);
    }

    // Queried by native_app_glue when the window or display configuration changes.
    @SuppressWarnings("deprecation")
    long physicalDisplaySize() {
        android.view.Display display = Build.VERSION.SDK_INT >= 30 ? getDisplay() : getWindowManager().getDefaultDisplay();
        if (display == null) return 0;
        android.view.Display.Mode mode = display.getMode();
        return ((long)mode.getPhysicalWidth() << 32) | mode.getPhysicalHeight();
    }

    @Override @SuppressWarnings("deprecation")
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (controls != null) controls.setActive(focused && resumed);
        if (!focused) return;
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController bars = getWindow().getInsetsController();
            if (bars != null) {
                bars.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                bars.hide(WindowInsets.Type.systemBars());
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN |
                    View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }
}
