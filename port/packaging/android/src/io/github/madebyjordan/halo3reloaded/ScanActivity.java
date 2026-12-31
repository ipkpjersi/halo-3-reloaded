package io.github.madebyjordan.halo3reloaded;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.hardware.*;
import android.os.Bundle;
import android.os.SystemClock;
import android.view.*;
import android.widget.*;
import com.google.zxing.*;
import com.google.zxing.common.HybridBinarizer;
import com.google.zxing.qrcode.QRCodeReader;
import java.io.IOException;
import java.util.concurrent.*;

// Keep the preview entirely local. Only a validated six-character offer leaves this screen.
@SuppressWarnings("deprecation")
public final class ScanActivity extends Activity implements SurfaceHolder.Callback {
    private final ExecutorService decoder = Executors.newSingleThreadExecutor();
    private SurfaceView preview;
    private Camera camera;
    private boolean resumed, surface;
    private volatile boolean decoding;
    private long last;
    private int width, height;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        LinearLayout body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        body.setGravity(Gravity.CENTER);
        if (android.os.Build.VERSION.SDK_INT >= 35) {
            body.setOnApplyWindowInsetsListener((view, insets) -> {
                android.graphics.Insets safe = insets.getInsets(
                        WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                view.setPadding(safe.left, safe.top, safe.right, safe.bottom);
                return insets;
            });
        }
        TextView guide = new TextView(this);
        guide.setText("Scan the QR code on your computer\nMenu  ›  Profiles  ›  QR / code");
        guide.setGravity(Gravity.CENTER);
        guide.setTextSize(17);
        guide.setPadding(12, 36, 12, 16);
        body.addView(guide);
        FrameLayout frame = new FrameLayout(this);
        body.addView(frame, new LinearLayout.LayoutParams(-1, 0, 1));
        preview = new SurfaceView(this);
        preview.getHolder().addCallback(this);
        frame.addView(preview);
        Button manual = new Button(this);
        manual.setText("Enter code instead");
        manual.setOnClickListener(v -> manual());
        body.addView(manual);
        setContentView(body);
        if (!permitted()) requestPermissions(new String[]{Manifest.permission.CAMERA}, 1);
    }

    // Emulators can advertise camera support with no camera configured.
    static int rearCamera() {
        try {
            Camera.CameraInfo info = new Camera.CameraInfo();
            int count = Camera.getNumberOfCameras();
            for (int id = 0; id < count; id++) {
                Camera.getCameraInfo(id, info);
                if (info.facing == Camera.CameraInfo.CAMERA_FACING_BACK) return id;
            }
        } catch (RuntimeException ignored) { /* Offer manual entry if the camera service is unavailable. */ }
        return -1;
    }

    private boolean permitted() { return checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED; }
    private void manual() {
        setResult(RESULT_FIRST_USER);
        finish();
    }
    @Override public void onRequestPermissionsResult(int request, String[] permissions, int[] grants) {
        super.onRequestPermissionsResult(request, permissions, grants);
        if (!permitted()) manual();
        else start();
    }
    @Override protected void onResume() { super.onResume(); resumed = true; start(); }
    @Override protected void onPause() { resumed = false; stop(); super.onPause(); }
    @Override protected void onDestroy() { decoder.shutdownNow(); super.onDestroy(); }
    @Override public void surfaceCreated(SurfaceHolder holder) { surface = true; start(); }
    @Override public void surfaceChanged(SurfaceHolder holder, int format, int w, int h) { start(); }
    @Override public void surfaceDestroyed(SurfaceHolder holder) { surface = false; stop(); }

    private void start() {
        if (!resumed || !surface || camera != null || !permitted() || isFinishing()) return;
        try {
            int id = rearCamera();
            if (id < 0) { manual(); return; }
            Camera.CameraInfo info = new Camera.CameraInfo();
            Camera.getCameraInfo(id, info);
            camera = Camera.open(id);
            Camera.Parameters params = camera.getParameters();
            Camera.Size best = null;
            for (Camera.Size size : params.getSupportedPreviewSizes())
                if (best == null || Math.abs(size.width - 960) < Math.abs(best.width - 960)) best = size;
            if (best == null) throw new IOException();
            width = best.width;
            height = best.height;
            params.setPreviewSize(width, height);
            if (params.getSupportedFocusModes().contains(Camera.Parameters.FOCUS_MODE_CONTINUOUS_PICTURE))
                params.setFocusMode(Camera.Parameters.FOCUS_MODE_CONTINUOUS_PICTURE);
            camera.setParameters(params);
            int rotation = (info.orientation + 360 - 90 * getWindowManager().getDefaultDisplay().getRotation()) % 360;
            camera.setDisplayOrientation(rotation);
            View parent = (View)preview.getParent();
            int w = rotation % 180 == 0 ? width : height, h = rotation % 180 == 0 ? height : width;
            float scale = Math.min((float)parent.getWidth() / w, (float)parent.getHeight() / h);
            if (scale > 0) preview.setLayoutParams(new FrameLayout.LayoutParams(
                    Math.round(w * scale), Math.round(h * scale), Gravity.CENTER));
            camera.setPreviewDisplay(preview.getHolder());
            camera.setPreviewCallbackWithBuffer(this::frame);
            camera.addCallbackBuffer(new byte[width * height * 3 / 2]);
            camera.startPreview();
        } catch (IOException | RuntimeException e) {
            stop();
            Toast.makeText(this, "Camera unavailable. Enter the code instead.", Toast.LENGTH_SHORT).show();
            manual();
        }
    }

    private void frame(byte[] bytes, Camera source) {
        if (source != camera || bytes == null) return;
        long now = SystemClock.uptimeMillis();
        if (decoding || now - last < 220) { source.addCallbackBuffer(bytes); return; }
        last = now;
        decoding = true;
        int w = width, h = height;
        decoder.execute(() -> {
            String value = null;
            try {
                LuminanceSource image = new PlanarYUVLuminanceSource(bytes, w, h, 0, 0, w, h, false);
                value = ProfileData.code(new QRCodeReader().decode(new BinaryBitmap(new HybridBinarizer(image))).getText());
            } catch (ReaderException | RuntimeException ignored) { /* Wait for a readable frame. */ }
            String code = value;
            runOnUiThread(() -> {
                decoding = false;
                if (source != camera || isFinishing()) return;
                if (code == null) source.addCallbackBuffer(bytes);
                else {
                    setResult(RESULT_OK, new Intent().putExtra("code", code));
                    finish();
                }
            });
        });
    }

    private void stop() {
        if (camera == null) return;
        camera.setPreviewCallbackWithBuffer(null);
        camera.release();
        camera = null;
    }
}
