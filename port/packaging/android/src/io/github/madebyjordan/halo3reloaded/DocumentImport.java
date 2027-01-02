package io.github.madebyjordan.halo3reloaded;

import android.content.ContentResolver;
import android.database.Cursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import java.io.*;
import java.nio.file.*;
import java.util.*;

final class DocumentImport {
    static final class Image {
        final File file;
        final boolean multiplayer;
        Image(File file, boolean multiplayer) { this.file = file; this.multiplayer = multiplayer; }
    }

    // Only inspect app-owned folders on currently mounted volumes. A document
    // outside these locations always requires a grant from the system picker.
    static List<Image> discover(File root, File[] volumes) {
        List<Image> images = new ArrayList<>();
        Set<File> locations = new LinkedHashSet<>();
        locations.add(root);
        for (File volume : volumes) if (volume != null) {
            locations.add(volume);
            locations.add(new File(volume, "Discs"));
        }
        for (File location : locations) {
            if (!Files.isDirectory(location.toPath(), LinkOption.NOFOLLOW_LINKS)) continue;
            try (DirectoryStream<Path> entries = Files.newDirectoryStream(location.toPath())) {
                int checked = 0;
                for (Path entry : entries) {
                    if (!entry.getFileName().toString().toLowerCase(Locale.ROOT).endsWith(".iso") ||
                            !Files.isRegularFile(entry, LinkOption.NOFOLLOW_LINKS)) continue;
                    if (++checked > 12) break;
                    try (FileInputStream stream = new FileInputStream(entry.toFile())) {
                        DiscImport disc = new DiscImport(false);
                        new Xdvdfs(stream.getChannel()).scan(disc, (name, done, total) -> {});
                        images.add(new Image(entry.toFile(), disc.detected().multiplayer));
                    } catch (IOException ignored) { /* Not a supported disc image. */ }
                }
            } catch (IOException | DirectoryIteratorException | SecurityException ignored) { /* Volume disconnected. */ }
        }
        return images;
    }

    static void iso(ContentResolver resolver, Uri uri, DiscImport disc, File root, DiscImport.Progress progress) throws IOException {
        ParcelFileDescriptor descriptor = resolver.openFileDescriptor(uri, "r");
        if (descriptor == null) throw new IOException("The document provider could not open the ISO.");
        try (FileInputStream input = new ParcelFileDescriptor.AutoCloseInputStream(descriptor)) {
            new Xdvdfs(input.getChannel()).scan(disc, progress);
            disc.detected().install(root, progress);
        }
    }

    private static final String[] COLUMNS = { Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME,
            Document.COLUMN_MIME_TYPE, Document.COLUMN_SIZE };
    final ContentResolver resolver;
    final Uri tree;
    private final Set<String> visited = new HashSet<>();

    DocumentImport(ContentResolver resolver, Uri tree) { this.resolver = resolver; this.tree = tree; }

    void scan(DiscImport disc, DiscImport.Progress progress) throws IOException {
        walk(disc, progress, DocumentsContract.getTreeDocumentId(tree), "", 0);
    }

    private void walk(DiscImport disc, DiscImport.Progress progress, String parent, String prefix, int depth) throws IOException {
        if (depth > 16 || visited.size() > 50000 || !visited.add(parent)) throw new IOException("Invalid folder tree.");
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, parent);
        try (Cursor cursor = resolver.query(children, COLUMNS, null, null, null)) {
            if (cursor == null) throw new IOException("Allow the file picker to read the selected folder.");
            while (cursor.moveToNext()) {
                progress.show("Reading folder", 0, -1);
                String id = cursor.getString(0);
                String path = prefix + DiscImport.component(cursor.getString(1));
                if (Document.MIME_TYPE_DIR.equals(cursor.getString(2))) {
                    if (disc.directory(path)) walk(disc, progress, id, path + "/", depth + 1);
                } else {
                    long size = cursor.isNull(3) ? -1 : cursor.getLong(3);
                    Uri file = DocumentsContract.buildDocumentUriUsingTree(tree, id);
                    disc.add(path, size, (out, buffer, tick) -> {
                        try (InputStream in = resolver.openInputStream(file)) {
                            if (in == null) throw new IOException("Cannot open " + path);
                            DiscImport.copy(in, out, size, buffer, tick);
                        }
                    });
                }
            }
        }
    }
}
