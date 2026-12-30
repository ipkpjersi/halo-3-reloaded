package io.github.madebyjordan.halo3reloaded;

import android.content.Context;
import android.os.Environment;
import android.os.storage.StorageManager;
import android.os.storage.StorageVolume;
import android.text.format.Formatter;
import java.io.*;
import java.nio.channels.FileLock;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;

// The game and shader tool need seekable files, directory enumeration and
// atomic renames. Offer mounted app directories, without all-files permission.
final class GameStorage {
    static final class Volume {
        final File base;
        final String id, label, description;

        Volume(Context app, File base, String id, String label) {
            this.base = base;
            this.id = id;
            this.label = label;
            description = label + "  ·  " + Formatter.formatFileSize(app, base.getUsableSpace()) + " free";
        }
    }

    static List<Volume> volumes(Context app) {
        List<Volume> options = new ArrayList<>();
        options.add(new Volume(app, app.getFilesDir(), "internal", "App-private storage"));
        StorageManager storage = app.getSystemService(StorageManager.class);
        File[] dirs = app.getExternalFilesDirs(null);
        for (int i = 0; i < dirs.length; i++) {
            File dir = dirs[i];
            if (dir == null || !Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState(dir))) continue;
            StorageVolume volume = storage.getStorageVolume(dir);
            if (i == 0)
                options.add(new Volume(app, dir, "primary", "Device storage"));
            else if (volume != null && volume.getUuid() != null)
                options.add(new Volume(app, dir, volume.getUuid(), volume.getDescription(app)));
        }
        return options;
    }

    final boolean player;
    final String id, folder;
    final File root;
    final String label;

    GameStorage(boolean player, Volume volume, String folder) {
        this.player = player;
        this.id = volume.id;
        this.folder = folder;
        root = folder.isEmpty() ? volume.base :
                new File(new File(volume.base, player ? "Reloaded/Saves" : "Reloaded/Games"), folder);
        label = volume.label + (folder.isEmpty() ? "" : " / " + folder);
    }

    private static File record(Context app, boolean player) {
        return new File(app.getFilesDir(), player ? ".player-location" : ".game-location");
    }

    static GameStorage load(Context app, boolean player, List<Volume> options) throws IOException {
        File file = record(app, player);
        String id = player ? "internal" : "primary", folder = "";
        if (!Files.notExists(file.toPath())) {
            try (DataInputStream in = new DataInputStream(new FileInputStream(file))) {
                id = in.readUTF();
                folder = in.readUTF();
                if (!DataMove.validName(folder)) throw new IOException("Invalid storage selection.");
            }
        }
        for (Volume volume : options) {
            if (!volume.id.equals(id)) continue;
            GameStorage selected = new GameStorage(player, volume, folder);
            if (selected.root.isDirectory() && selected.root.canWrite()) return selected;
        }
        return null;
    }

    private void commit(Context app, GameStorage old) throws IOException {
        List<Volume> mounted = volumes(app);
        GameStorage source = load(app, player, mounted);
        if (source == null || !source.root.equals(old.root))
            throw new IOException("Original storage unavailable. Reconnect it and try again.");
        boolean found = false;
        for (Volume volume : mounted) {
            if (id.equals(volume.id) && new GameStorage(player, volume, folder).root.equals(root))
                found = true;
        }
        if (!found || !root.isDirectory() || !root.canWrite())
            throw new IOException("Destination storage unavailable. Reconnect it and try again.");

        File destination = record(app, player);
        File tmp = new File(destination.getPath() + ".tmp");
        try (FileOutputStream stream = new FileOutputStream(tmp);
             DataOutputStream out = new DataOutputStream(stream)) {
            out.writeUTF(id);
            out.writeUTF(folder);
            out.flush();
            stream.getFD().sync();
        }
        Files.move(tmp.toPath(), destination.toPath(), StandardCopyOption.ATOMIC_MOVE,
                StandardCopyOption.REPLACE_EXISTING);
    }

    boolean moveFrom(Context app, GameStorage old, DiscImport.Progress progress) throws IOException {
        FileLock lock = DataMove.lock(app.getFilesDir());
        try {
            if (old == null) throw new IOException("Reconnect the original storage to move your files.");
            if (root.equals(old.root)) return true;
            if (old.player != player || !DataMove.validName(folder))
                throw new IOException("Choose a new folder.");
            if (!player) DiscImport.recover(old.root);
            boolean cleaned = new DataMove(progress).move(old.root, root,
                    player ? DataMove.PLAYER : DataMove.GAME, () -> commit(app, old));
            if (cleaned && !old.folder.isEmpty()) old.root.delete(); // empty app-created directory only
            return cleaned;
        } finally {
            lock.channel().close();
        }
    }
}
