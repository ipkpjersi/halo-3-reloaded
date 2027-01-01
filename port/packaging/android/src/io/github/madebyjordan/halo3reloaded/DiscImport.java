package io.github.madebyjordan.halo3reloaded;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;

// Both SAF sources publish through the same staging directory. A completed staging
// tree can finish publishing after process death, including between two renames.
final class DiscImport {
    private static final String STAGE = ".halo3-import", PUBLISH = ".publish";
    private static final List<String> DLC = Arrays.asList("armory", "bunkerworld", "warehouse",
            "ghosttown", "lockout", "sidewinder", "chillout", "descent", "sandbox", "spacecamp",
            "docks", "fortress", "midship");
    interface Progress { void show(String file, long done, long total) throws IOException; }
    interface Copy { void write(OutputStream out, byte[] buffer, Progress progress) throws IOException; }
    static final class Entry {
        final long size;
        final Copy copy;
        Entry(long size, Copy copy) { this.size = size; this.copy = copy; }
    }

    final Map<String, Entry> files = new LinkedHashMap<>();
    final boolean multiplayer;
    DiscImport(boolean multiplayer) { this.multiplayer = multiplayer; }

    static String component(String name) throws IOException {
        if (name == null || name.isEmpty() || name.equals(".") || name.equals("..") ||
                name.length() > 255 || name.matches("(?s).*[\\\\/\\p{Cntrl}].*"))
            throw new IOException("The source contains an invalid file name.");
        return name.toLowerCase(Locale.ROOT);
    }

    boolean directory(String path) {
        String top = path.split("/", 2)[0];
        return top.equals("maps") || (!multiplayer && (top.equals("bink") || top.equals("waves")));
    }

    void add(String path, long size, Copy copy) throws IOException {
        if (multiplayer) {
            boolean wanted = false;
            for (String map : DLC) {
                if (path.equals("maps/" + map + ".map") || path.equals("maps/info/" + map + ".mapinfo")) {
                    wanted = true;
                    break;
                }
            }
            if (!wanted && !path.matches("maps/images/dlc_[a-z0-9_]+\\.blf")) return;
        } else if (!path.equals("default.xex") && !(path.contains("/") && directory(path))) return;
        if (files.size() >= 50000 || files.put(path, new Entry(size, copy)) != null)
            throw new IOException("Too many files or duplicate names in the disc.");
    }

    static void copy(InputStream in, OutputStream out, long size, byte[] buf, Progress progress) throws IOException {
        long n = 0;
        while (size < 0 || n < size) {
            int read = in.read(buf, 0, size < 0 ? buf.length : (int)Math.min(buf.length, size - n));
            if (read == -1 && size < 0) break;
            if (read <= 0) throw new EOFException("The source ended early. Check your disc image or folder.");
            out.write(buf, 0, read);
            n += read;
            progress.show("", n, size);
        }
    }

    private void require(String name) throws IOException {
        Entry entry = files.get(name);
        if (entry == null || entry.size == 0)
            throw new IOException("Missing " + name + ". Choose " + (multiplayer ? "Halo 3: ODST Disc 2." :
                    "the original Halo 3 disc or its extracted top-level folder."));
    }

    // Read the directory once. A second-disc import must never replace the base game.
    DiscImport detected() throws IOException {
        if (multiplayer) return this;
        if (files.containsKey("maps/h100.map"))
            throw new IOException("This is ODST Campaign Disc 1. Choose Halo 3 or ODST Disc 2 for multiplayer maps.");
        if (files.containsKey("maps/005_intro.map")) return this;
        if (!files.containsKey("maps/armory.map") || !files.containsKey("maps/docks.map"))
            throw new IOException("No Halo 3 disc found. Select an ISO or the folder with default.xex and maps.");
        DiscImport extra = new DiscImport(true);
        for (Map.Entry<String, Entry> item : files.entrySet())
            extra.add(item.getKey(), item.getValue().size, item.getValue().copy);
        return extra;
    }

    void install(File root, Progress progress) throws IOException {
        if (multiplayer && !map(new File(root, "maps/005_intro.map")))
            throw new IOException("ODST Disc 2 adds multiplayer maps. Install your Halo 3 game disc first.");
        progress.show(multiplayer ? "Installing ODST Disc 2 maps" : "Installing Halo 3", 0, -1);
        if (multiplayer) {
            for (String map : DLC) {
                require("maps/" + map + ".map");
                require("maps/info/" + map + ".mapinfo");
            }
        } else {
            require("default.xex");
            require("maps/mainmenu.map");
            require("maps/005_intro.map");
        }
        long known = 0;
        boolean completeSizes = true;
        for (Entry e : files.values()) {
            if (e.size < 0) completeSizes = false;
            else known = Math.addExact(known, e.size);
        }
        if (known > root.getUsableSpace()) throw new IOException("Free at least " +
                ((known - root.getUsableSpace()) / 1048576 + 1) + " more MiB to import this disc.");
        final long total = completeSizes ? known : -1;
        File stage = new File(root, STAGE);
        Files.createDirectory(stage.toPath());
        boolean publish = false;
        try {
            long done = 0;
            byte[] buffer = new byte[256 * 1024];
            for (Map.Entry<String, Entry> item : files.entrySet()) {
                String name = item.getKey();
                File target = new File(stage, name);
                Files.createDirectories(target.getParentFile().toPath());
                long start = done;
                progress.show(name, start, total);
                try (OutputStream out = new FileOutputStream(target)) {
                    item.getValue().copy.write(out, buffer,
                            (ignored, n, size) -> progress.show(name, start + n, total));
                }
                if (name.endsWith(".map") && !map(target))
                    throw new IOException(name + " is not a retail Halo 3 map.");
                if (name.equals("default.xex") && !startsWith(target, "XEX2"))
                    throw new IOException("default.xex is not an Xbox 360 executable.");
                done += target.length();
            }
            progress.show("Finishing import", done, total);
            Files.createFile(new File(stage, PUBLISH).toPath());
            publish = true;
            recover(root);
        } finally {
            if (!publish) drain(stage, null);
        }
    }

    // Match the little-endian headers in port/shaders/shader_pack.h. The renderer checks each
    // module as it is inflated. Check the table CRC before replacing an installed pack.
    static boolean validPack(File file) { return validPack(file, false); }

    static boolean validPack(File file, boolean verifyTables) {
        return packAbi(file, verifyTables) >= 0;
    }

    // Version 2 predates the Xenos ABI field. Keep it distinct from a malformed pack.
    static int packAbi(File file, boolean verifyTables) {
        int abi = 0;
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            if (in.readInt() != 0x48335350) return -1;
            int version = Integer.reverseBytes(in.readInt());
            int header = Integer.reverseBytes(in.readInt());
            long size = Integer.toUnsignedLong(Integer.reverseBytes(in.readInt()));
            if (size != in.length() || header >= size) return -1;
            if (version == 2) {
                if (header != 96) return -1;
            } else if (version == 3) {
                abi = Integer.reverseBytes(in.readInt());
                if (!(((abi == 5 || abi == 7) && header == 104) || (abi == 6 && header == 128)))
                    return -1;
            } else return -1;
            if (in.readInt() == 0) return -1;
            in.seek(version == 2 ? 48 : 76);
            long blobSize = Integer.toUnsignedLong(Integer.reverseBytes(in.readInt()));
            long blobOffset = Integer.toUnsignedLong(Integer.reverseBytes(in.readInt()));
            if (blobSize == 0 || blobOffset < header || blobOffset + blobSize > size) return -1;
            if (!verifyTables) return abi;
            if (version == 2) in.skipBytes(4);
            long expected = Integer.toUnsignedLong(Integer.reverseBytes(in.readInt()));
            java.util.zip.CRC32 crc = new java.util.zip.CRC32();
            in.seek(header);
            byte[] block = new byte[65536];
            for (long remaining = blobOffset - header; remaining > 0; ) {
                int n = (int)Math.min(remaining, block.length);
                in.readFully(block, 0, n);
                crc.update(block, 0, n);
                remaining -= n;
            }
            return crc.getValue() == expected ? abi : -1;
        } catch (IOException e) { return -1; }
    }

    static boolean startsWith(File file, String prefix) throws IOException {
        try (InputStream in = new FileInputStream(file)) {
            for (byte b : prefix.getBytes(StandardCharsets.ISO_8859_1)) if (in.read() != (b & 255)) return false;
            return true;
        }
    }

    static boolean map(File f) throws IOException {
        try (RandomAccessFile in = new RandomAccessFile(f, "r")) {
            if (in.length() < 0x13c || in.readInt() != 0x68656164 || in.readInt() != 11) return false;
            long declared = Integer.toUnsignedLong(in.readInt());
            if (declared < 0x13c || declared > in.length()) return false;
            in.seek(0x11c);
            byte[] build = new byte[32];
            in.readFully(build);
            return new String(build, StandardCharsets.ISO_8859_1).contains("halo3_ship");
        }
    }

    static File shaderUpdate(File root) { return new File(root, ".shader-update"); }

    static boolean pending(File root) { return new File(root, STAGE).exists(); }

    static void recover(File root) throws IOException {
        File stage = new File(root, STAGE);
        if (!stage.exists()) return;
        File marker = new File(stage, PUBLISH);
        // Invalidate the previous pack before publishing any changed maps, even
        // when recovering an interrupted disc or ODST import after a restart.
        boolean publish = marker.isFile();
        if (publish) shaderUpdate(root).createNewFile();
        drain(stage, publish ? root : null);
    }

    private static void drain(File dir, File destination) throws IOException {
        if (destination != null) Files.createDirectories(destination.toPath());
        File[] children = dir.listFiles();
        if (children == null) throw new IOException("Cannot access import staging storage.");
        for (File child : children) {
            if (child.getName().equals(PUBLISH)) continue;
            File target = destination == null ? null : new File(destination, child.getName());
            if (child.isDirectory()) drain(child, target);
            else if (target != null) Files.move(child.toPath(), target.toPath(), StandardCopyOption.ATOMIC_MOVE);
            else Files.delete(child.toPath());
        }
        Files.deleteIfExists(new File(dir, PUBLISH).toPath());
        Files.delete(dir.toPath());
    }
}
