package io.github.madebyjordan.halo3reloaded;

import android.content.Context;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import java.io.*;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;

// The application owns one import job across rotations and document-picker round trips.
final class LauncherModel {
    static final int ISO = 1, TREE = 2, ODST = 3, PACK = 4;
    interface Listener { void changed(); }
    private static LauncherModel instance;

    static LauncherModel get(Context context) {
        if (instance == null) instance = new LauncherModel(context.getApplicationContext());
        return instance;
    }

    private final Context app;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    Listener listener;
    File root;
    boolean busy, importing, discReady, packReady;
    volatile boolean cancelled;
    int fraction = -1;
    String message = "Checking files...";
    private long lastTick;
    private int pendingKind;
    private Uri pendingDocument;

    private LauncherModel(Context context) { app = context; }
    File pack() { return new File(root, "shaders/halo3_shaders.pack"); }
    boolean ready() { return !busy && root != null && discReady && packReady; }
    private void changed() { if (listener != null) listener.changed(); }
    void inspect() { if (!busy) run(0, null); }

    private void progress(String file, long done, long total) throws IOException {
        if (cancelled) throw new InterruptedIOException("Import cancelled.");
        long now = SystemClock.uptimeMillis();
        if (now - lastTick < 150) return;
        lastTick = now;
        main.post(() -> {
            message = file.isEmpty() ? "Reading files..." : file;
            fraction = total > 0 ? (int)(1000.0 * done / total) : -1;
            changed();
        });
    }

    void run(int kind, Uri uri) {
        if (busy) {
            // Returning from the system picker may first restart the activity and its storage check.
            if (!importing && uri != null) {
                pendingKind = kind;
                pendingDocument = uri;
            }
            return;
        }
        root = app.getExternalFilesDir(null);
        busy = true;
        importing = kind != 0;
        cancelled = false;
        fraction = -1;
        message = importing ? "Preparing import..." : "Checking files...";
        changed();
        worker.execute(() -> {
            String error = null;
            boolean disc = false, shaders = false;
            try {
                if (root == null) throw new IOException("Game storage is unavailable.");
                DiscImport.recover(root);
                if (kind == PACK) importPack(uri);
                else if (kind == ISO || kind == ODST)
                    DocumentImport.iso(app.getContentResolver(), uri, new DiscImport(kind == ODST), root, this::progress);
                else if (kind == TREE) {
                    DiscImport source = new DiscImport(false);
                    new DocumentImport(app.getContentResolver(), uri).scan(source, this::progress);
                    source.install(root, this::progress);
                }
            } catch (Exception e) {
                error = e.getMessage() == null ? "Cannot read the selected files." : e.getMessage();
            }
            try {
                if (root != null && !DiscImport.pending(root)) {
                    shaders = DiscImport.validPack(pack());
                    disc = DiscImport.startsWith(new File(root, "default.xex"), "XEX2") &&
                            DiscImport.map(new File(root, "maps/mainmenu.map")) &&
                            DiscImport.map(new File(root, "maps/005_intro.map"));
                }
            } catch (IOException ignored) { /* Setup is incomplete. */ }
            finish(disc, shaders, error);
        });
    }

    private void finish(boolean disc, boolean shaders, String error) {
        main.post(() -> {
            busy = importing = false;
            if (pendingDocument != null) {
                Uri uri = pendingDocument;
                pendingDocument = null;
                run(pendingKind, uri);
                return;
            }
            discReady = disc;
            packReady = shaders;
            message = error != null ? error : ready() ? "Ready to play" :
                    !disc ? "Import your game files to get started." : "Import Vulkan shaders to play.";
            changed();
        });
    }

    private void importPack(Uri uri) throws IOException {
        File destination = pack();
        Files.createDirectories(destination.getParentFile().toPath());
        File tmp = new File(destination.getParentFile(), ".shader-import.tmp");
        try {
            try (InputStream in = app.getContentResolver().openInputStream(uri);
                 OutputStream out = new FileOutputStream(tmp)) {
                if (in == null) throw new IOException("Cannot open the shader pack.");
                DiscImport.copy(in, out, -1, new byte[262144],
                        (file, n, length) -> progress("Importing shaders  " + n / 1048576 + " MiB", n, length));
            }
            if (!DiscImport.validPack(tmp, true)) throw new IOException("Choose a complete Reloaded Vulkan shader pack.");
            Files.move(tmp.toPath(), destination.toPath(), StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
        } finally {
            Files.deleteIfExists(tmp.toPath());
        }
    }
}
