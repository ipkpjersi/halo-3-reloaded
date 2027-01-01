package io.github.madebyjordan.halo3reloaded;

import android.content.Context;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import java.io.*;
import java.nio.channels.FileLock;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.Set;
import java.util.List;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;

// The application owns one import job across rotations and document-picker round trips.
final class LauncherModel {
    static final int ISO = 1, TREE = 2, PACK = 4, BUILD = 5, MOVE = 6;
    interface Listener {
        void changed();
        void launch();
    }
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
    List<DocumentImport.Image> images = Collections.emptyList();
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

    private final SharedPreferences profiles;
    String player, pairingNumber, syncNote = "";
    boolean linking;
    private long lastSync;
    private LauncherModel(Context context) {
        app = context;
        profiles = app.getSharedPreferences("launcher_profiles", Context.MODE_PRIVATE);
        player = profiles.getString("selected", "");
        if (!linked().contains(player)) player = "";
    }
    List<String> linked() {
        List<String> names = new ArrayList<>(profiles.getStringSet("linked", Collections.emptySet()));
        Collections.sort(names, String.CASE_INSENSITIVE_ORDER);
        return names;
    }
    int score() { return profiles.getInt("score." + player, -1); }
    void select(String name) {
        if (busy || (!name.isEmpty() && !linked().contains(name))) return;
        player = name;
        lastSync = 0;
        profiles.edit().putString("selected", player).apply();
        syncNote = "";
        inspect();
    }

    void link(String code) {
        if (busy || saves == null) return;
        busy = linking = true;
        cancelled = false;
        message = "Connecting to your PC…";
        fraction = -1;
        changed();
        worker.execute(() -> sync(code, null));
    }

    void play() {
        if (!ready() || listener == null) return;
        if (player.isEmpty() || (lastSync != 0 && SystemClock.elapsedRealtime() - lastSync < 15000)) {
            listener.launch();
            return;
        }
        startSync(listener);
    }

    private void startSync(Listener playWhenDone) {
        busy = true;
        cancelled = false;
        fraction = -1;
        message = "Syncing " + player + "…";
        changed();
        worker.execute(() -> sync(null, playWhenDone));
    }

    // Runs on the same worker as imports and storage moves. The native process
    // holds this lock throughout play, so the launcher never edits live saves.
    private void sync(String code, Listener playWhenDone) {
        String name = player;
        String result;
        ProfileService.Status status = new ProfileService.Status() {
            @Override public void check() throws IOException {
                if (cancelled) throw new IOException("Cancelled");
            }
            @Override public void waiting(String tag, String number) throws IOException {
                check();
                main.post(() -> {
                    pairingNumber = number;
                    message = "Link " + tag + " only if your PC shows this number. Approve on your PC.";
                    changed();
                });
            }
        };
        try {
            FileLock lock = DataMove.lock(app.getFilesDir());
            try {
                ProfileService service = new ProfileService(app.getFilesDir(), ProfileService::send);
                if (code != null) {
                    name = service.join(code, status);
                    Set<String> names = new HashSet<>(linked());
                    names.add(name);
                    profiles.edit().putStringSet("linked", names).putString("selected", name).apply();
                    main.post(() -> {
                        pairingNumber = null;
                        linking = false;
                        message = "Profile linked. Syncing progress…";
                        changed();
                    });
                }
                int points = service.sync(name, saves.root, status);
                profiles.edit().putInt("score." + name, points).apply();
                result = "Progress synced";
            } finally { lock.channel().close(); }
        } catch (java.net.SocketTimeoutException | java.net.UnknownHostException | java.net.ConnectException e) {
            result = "Offline. Sync again when connected.";
        } catch (IOException e) {
            result = cancelled ? "Link cancelled" : e.getMessage();
        } catch (Exception e) {
            result = "Could not sync this profile. Try again later.";
        }
        String selected = name;
        String note = result == null ? "Could not sync. Try again later." : result;
        main.post(() -> {
            player = selected;
            syncNote = note;
            lastSync = SystemClock.elapsedRealtime();
            busy = linking = false;
            pairingNumber = null;
            if (resumePicker()) return;
            message = ready() ? "Ready to play" : !discReady ? "Install your Halo 3 disc to get started." : "Build shaders to play.";
            changed();
            if (playWhenDone != null && playWhenDone == listener && ready()) playWhenDone.launch();
        });
    }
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
                if (kind == 0 || kind == MOVE) images = DocumentImport.discover(root, app.getExternalFilesDirs(null));
                if (kind == BUILD)
                    builder.build(new File(app.getApplicationInfo().nativeLibraryDir), root, pack(), this::progress);
                else if (kind == PACK) importPack(uri);
                else if (kind == ISO)
                    DocumentImport.iso(app.getContentResolver(), uri, new DiscImport(false), root, this::progress);
                else if (kind == TREE) {
                    DiscImport source = new DiscImport(false);
                    new DocumentImport(app.getContentResolver(), uri).scan(source, this::progress);
                    source.detected().install(root, this::progress);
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

    private boolean resumePicker() {
        if (pendingDocument == null) return false;
        Uri uri = pendingDocument;
        pendingDocument = null;
        run(pendingKind, uri);
        return true;
    }

    private void finish(int kind, boolean disc, int abi, String error) {
        main.post(() -> {
            busy = importing = false;
            builder = null;
            destination = null;
            if (resumePicker()) return;
            discReady = disc;
            shaderAbi = abi;
            packReady = abi >= 0;
            // Build once after each disc import, or on first opening an existing
            // installation with missing shaders. Leave failures for an explicit retry.
            boolean auto = kind == ISO || kind == TREE || (kind == 0 && !checkedShaders);
            checkedShaders = true;
            if (error == null && auto && disc && !packReady) {
                run(BUILD, null);
                return;
            }
            if ((kind == 0 || kind == BUILD || kind == MOVE) && error == null && !player.isEmpty()) {
                startSync(null);
                return;
            }
            if (error != null) message = error;
            else if (kind == MOVE) message = ready() ? "Location updated. Ready to play" : "Location updated.";
            else message = ready() ? "Ready to play" : !disc && !images.isEmpty() ? "Disc images found. Select one to install." :
                    !disc ? "Install your Halo 3 disc to get started." :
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
