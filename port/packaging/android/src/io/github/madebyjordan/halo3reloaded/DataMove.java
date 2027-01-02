package io.github.madebyjordan.halo3reloaded;

import java.io.*;
import java.nio.channels.FileChannel;
import java.nio.channels.FileLock;
import java.nio.channels.OverlappingFileLockException;
import java.nio.file.*;
import java.nio.file.attribute.BasicFileAttributes;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.*;

// A legacy install shares its two roots with other app files. Never copy or
// remove either entire root. In particular, account and console keys stay private.
final class DataMove {
    static final String[] GAME = {"default.xex", "maps", "waves", "bink", "shaders", ".shader-update", "halo3.ini"};
    static final String[] PLAYER = {"profiles", "content", "forge", "cache0", "cache1"};
    interface Commit { void save() throws IOException; }

    static FileLock lock(File privateDir) throws IOException {
        FileChannel channel = FileChannel.open(new File(privateDir, ".storage.lock").toPath(),
                StandardOpenOption.CREATE, StandardOpenOption.WRITE);
        try {
            FileLock lock = channel.tryLock();
            if (lock != null) return lock;
        } catch (OverlappingFileLockException ignored) {
            // Already in use in this process.
        } catch (IOException e) {
            channel.close();
            throw e;
        }
        channel.close();
        throw new IOException("Close the running game before moving data.");
    }

    static boolean validName(String name) {
        return !name.isEmpty() && name.length() <= 48 && !name.endsWith(".") &&
                !name.startsWith(".") && name.equals(name.trim()) &&
                !name.matches("(?s).*[\\\\/:*?\"<>|\\p{Cntrl}].*");
    }

    private final Map<Path, BasicFileAttributes> entries = new LinkedHashMap<>();
    private final byte[] buffer = new byte[512 * 1024];
    private final DiscImport.Progress progress;
    private long bytes, done;

    DataMove(DiscImport.Progress progress) { this.progress = progress; }

    private void scan(Path root, String[] names) throws IOException {
        entries.clear();
        bytes = done = 0;
        if (!Files.isDirectory(root)) throw new IOException("Reconnect the original storage.");
        for (String name : names) {
            Path start = root.resolve(name);
            if (Files.notExists(start, LinkOption.NOFOLLOW_LINKS)) continue;
            Files.walkFileTree(start, new SimpleFileVisitor<Path>() {
                @Override public FileVisitResult preVisitDirectory(Path dir, BasicFileAttributes attr) {
                    entries.put(root.relativize(dir), attr);
                    return FileVisitResult.CONTINUE;
                }
                @Override public FileVisitResult visitFile(Path file, BasicFileAttributes attr) throws IOException {
                    if (!attr.isRegularFile()) throw new IOException("Cannot move links or special files.");
                    entries.put(root.relativize(file), attr);
                    bytes = Math.addExact(bytes, attr.size());
                    return FileVisitResult.CONTINUE;
                }
            });
        }
    }

    private void checkSource(Path root, String[] names) throws IOException {
        if (!Files.isDirectory(root)) throw new IOException("Reconnect the original storage.");
        for (String name : names) {
            Path key = root.getFileSystem().getPath(name);
            if (!entries.containsKey(key) && !Files.notExists(root.resolve(key), LinkOption.NOFOLLOW_LINKS))
                throw new IOException("The original files changed. Try again.");
        }
        for (Map.Entry<Path, BasicFileAttributes> entry : entries.entrySet()) {
            BasicFileAttributes before = entry.getValue();
            BasicFileAttributes after = Files.readAttributes(root.resolve(entry.getKey()),
                    BasicFileAttributes.class, LinkOption.NOFOLLOW_LINKS);
            if (before.isDirectory() != after.isDirectory() || before.isRegularFile() != after.isRegularFile() ||
                    before.size() != after.size() || !before.lastModifiedTime().equals(after.lastModifiedTime()) ||
                    !Objects.equals(before.fileKey(), after.fileKey()))
                throw new IOException("The original files changed. Try again.");
        }
    }

    private byte[] transfer(Path input, FileOutputStream output, long size) throws IOException {
        MessageDigest digest;
        try { digest = MessageDigest.getInstance("SHA-256"); }
        catch (NoSuchAlgorithmException impossible) { throw new AssertionError(impossible); }
        String message = (output == null ? "Verifying " : "Copying ") + input.getFileName();
        try (InputStream stream = Files.newInputStream(input, LinkOption.NOFOLLOW_LINKS)) {
            for (int n; (n = stream.read(buffer)) != -1; ) {
                if (output != null) output.write(buffer, 0, n);
                digest.update(buffer, 0, n);
                size -= n;
                done += n;
                progress.show(message, done, bytes * 2);
            }
        }
        if (size != 0) throw new IOException("File size changed during the move. Try again.");
        return digest.digest();
    }

    private static void discard(Path root) throws IOException {
        Files.walkFileTree(root, new SimpleFileVisitor<Path>() {
            @Override public FileVisitResult visitFile(Path file, BasicFileAttributes attr) throws IOException {
                Files.delete(file);
                return FileVisitResult.CONTINUE;
            }
            @Override public FileVisitResult postVisitDirectory(Path dir, IOException failure) throws IOException {
                if (failure != null) throw failure;
                Files.delete(dir);
                return FileVisitResult.CONTINUE;
            }
        });
    }

    // Destination is a new, named child of an app-owned category directory.
    // Commit the selection only after every file has been flushed and read back.
    boolean move(File source, File destination, String[] names, Commit commit) throws IOException {
        Path from = source.toPath(), to = destination.toPath();
        if (from.equals(to)) return true;
        if (!validName(destination.getName())) throw new IOException("Choose a valid folder name.");
        if (Files.exists(to, LinkOption.NOFOLLOW_LINKS))
            throw new IOException("That folder already exists. Choose a new name to keep its files safe.");
        scan(from, names);
        Path parent = to.getParent();
        if (Files.isSymbolicLink(parent) || Files.isSymbolicLink(parent.getParent()))
            throw new IOException("Cannot move data through a link.");
        Files.createDirectories(parent);
        Path stage = parent.resolve(".moving");
        // Recover only a staging directory marked by a previous interrupted move.
        Path marker = stage.resolve(".reloaded-staging");
        if (Files.exists(stage, LinkOption.NOFOLLOW_LINKS)) {
            if (!Files.isDirectory(stage, LinkOption.NOFOLLOW_LINKS) ||
                    !Files.isRegularFile(marker, LinkOption.NOFOLLOW_LINKS))
                throw new IOException("A different folder is using the temporary storage location.");
            discard(stage);
        }
        if (bytes > parent.toFile().getUsableSpace())
            throw new IOException("Not enough free space to move " + ((bytes + 1048575) / 1048576) + " MiB.");
        Files.createDirectory(stage);
        boolean published = false;
        try {
            Files.createFile(marker);
            for (Path relative : entries.keySet()) {
                Path src = from.resolve(relative), dst = stage.resolve(relative);
                if (entries.get(relative).isDirectory()) {
                    Files.createDirectory(dst);
                    continue;
                }
                Files.createFile(dst);
                byte[] expected;
                try (FileOutputStream out = new FileOutputStream(dst.toFile())) {
                    expected = transfer(src, out, entries.get(relative).size());
                    out.getFD().sync();
                }
                if (!Arrays.equals(expected, transfer(dst, null, entries.get(relative).size())))
                    throw new IOException("Verification failed. Original files were kept.");
                // Preserve the order of saves on volumes that allow setting timestamps.
                dst.toFile().setLastModified(entries.get(relative).lastModifiedTime().toMillis());
            }
            checkSource(from, names);
            progress.show("Switching location...", 1, 1);
            if (!Files.notExists(to, LinkOption.NOFOLLOW_LINKS))
                throw new IOException("The destination is in use. Choose a new folder.");
            Files.move(stage, to, StandardCopyOption.ATOMIC_MOVE);
            published = true;
            Files.delete(to.resolve(marker.getFileName()));
            commit.save();
        } catch (IOException | RuntimeException failure) {
            discard(published ? to : stage);
            throw failure;
        }
        // A cleanup failure leaves the verified destination active. Never roll it back.
        try {
            List<Path> originals = new ArrayList<>(entries.keySet());
            Collections.reverse(originals);
            for (Path relative : originals) Files.delete(from.resolve(relative));
            return true;
        } catch (IOException e) { return false; }
    }
}
