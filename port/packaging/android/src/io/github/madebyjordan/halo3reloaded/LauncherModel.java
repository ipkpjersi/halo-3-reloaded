package io.github.madebyjordan.halo3reloaded;

import android.content.Context;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import java.io.*;
import java.nio.file.Files;
import java.util.List;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;

// The application owns one import job across rotations and document-picker round trips.
final class LauncherModel {
    static final int ISO = 1, TREE = 2, ODST = 3, PACK = 4, BUILD = 5, MOVE = 6;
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
    GameStorage games, saves;
    private GameStorage destination;

    boolean moving() { return destination != null; }
    void move(GameStorage target) {
        if (busy) return;
        destination = target;
        run(MOVE, null);
    }

    private void resolveStorage() throws IOException {
        root = null;
        games = saves = null;
        List<GameStorage.Volume> options = GameStorage.volumes(app);
        games = GameStorage.load(app, false, options);
        saves = GameStorage.load(app, true, options);
        root = games == null ? null : games.root;
    }

    boolean busy, importing, discReady, packReady;
    int shaderAbi = -1;
    private volatile boolean cancelled;
    private ShaderBuilder builder;
    private boolean checkedShaders;

    boolean building() { return builder != null; }
    void cancel() {
        cancelled = true;
        if (builder != null) builder.cancel();
    }
    int fraction = -1;
    String message = "Checking files...";
    private long lastTick;
    private int pendingKind;
    private Uri pendingDocument;

    private LauncherModel(Context context) { app = context; }
    File pack() { return new File(root, "shaders/halo3_shaders.pack"); }
    boolean ready() { return !busy && root != null && saves != null && discReady && packReady; }
    private void changed() { if (listener != null) listener.changed(); }
    void inspect() { if (!busy) run(0, null); }

    private void progress(String file, long done, long total) throws IOException {
        if (cancelled) throw new InterruptedIOException(moving() ? "Move cancelled. Original files kept." : "Import cancelled.");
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
        busy = true;
        importing = kind != 0;
        cancelled = false;
        fraction = -1;
        builder = kind == BUILD ? new ShaderBuilder() : null;
        message = moving() ? "Checking storage..." : building() ? "Preparing Vulkan shaders..." :
                importing ? "Preparing import..." : "Checking files...";
        changed();
        worker.execute(() -> {
            String error = null;
            boolean disc = false;
            int abi = -1;
            try {
                resolveStorage();
                if (kind == MOVE) {
                    if (!destination.moveFrom(app, destination.player ? saves : games, this::progress))
                        error = "Location changed. Some old copies could not be removed.";
                    resolveStorage();
                }
                if (root == null || saves == null)
                    throw new IOException("Reconnect the selected drive and tap Refresh in Data locations.");
                DiscImport.recover(root);
                if (kind == BUILD)
                    builder.build(new File(app.getApplicationInfo().nativeLibraryDir), root, pack(), this::progress);
                else if (kind == PACK) importPack(uri);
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
                    if (!DiscImport.shaderUpdate(root).exists()) abi = DiscImport.packAbi(pack(), true);
                    disc = DiscImport.startsWith(new File(root, "default.xex"), "XEX2") &&
                            DiscImport.map(new File(root, "maps/mainmenu.map")) &&
                            DiscImport.map(new File(root, "maps/005_intro.map"));
                }
            } catch (IOException ignored) { /* Setup is incomplete. */ }
            finish(kind, disc, abi, error);
        });
    }

    private void finish(int kind, boolean disc, int abi, String error) {
        main.post(() -> {
            busy = importing = false;
            builder = null;
            destination = null;
            if (pendingDocument != null) {
                Uri uri = pendingDocument;
                pendingDocument = null;
                run(pendingKind, uri);
                return;
            }
            discReady = disc;
            shaderAbi = abi;
            packReady = abi >= 0;
            // Build once after each disc import, or on first opening an existing
            // installation with missing shaders. Leave failures for an explicit retry.
            boolean auto = kind == ISO || kind == TREE || kind == ODST || (kind == 0 && !checkedShaders);
            checkedShaders = true;
            if (error == null && auto && disc && !packReady) {
                run(BUILD, null);
                return;
            }
            if (error != null) message = error;
            else if (kind == MOVE) message = ready() ? "Location updated. Ready to play" : "Location updated.";
            else message = ready() ? "Ready to play" : !disc ? "Import your game files to get started." :
                    "Build shaders to play.";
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
            ShaderBuilder.publish(root, tmp, destination);
        } finally {
            Files.deleteIfExists(tmp.toPath());
        }
    }
}
