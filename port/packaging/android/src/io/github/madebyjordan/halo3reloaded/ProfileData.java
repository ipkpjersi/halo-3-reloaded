package io.github.madebyjordan.halo3reloaded;

import java.io.*;
import java.nio.*;
import java.nio.file.*;
import java.security.*;
import java.util.*;
import java.util.zip.*;

// Matches the desktop SettingsItem. Only the campaign flags combine across edits.
// The other settings come from the newer copy. Checkpoints never leave the device.
final class ProfileData {
    static final String SERVICE = "https://34-68-131-83.sslip.io";
    static final String PREFIX = "haloreloaded://link/";
    private static final String SETTINGS = "profile/profile_settings.bin", SCORE = "gamerscore.json";
    private static final int LIMIT = 65536;
    byte[] settings, score;

    static boolean validName(String tag) {
        return tag != null && tag.matches("[A-Za-z0-9][A-Za-z0-9 ]{0,14}") && !tag.endsWith(" ");
    }

    static String code(String uri) {
        if (uri == null || !uri.startsWith(PREFIX)) return null;
        String code = uri.substring(PREFIX.length()).toUpperCase(Locale.ROOT);
        return code.matches("[23456789ABCDEFGHJKLMNPQRSTUVWXYZ]{6}") ? code : null;
    }

    private static String hash(String text, boolean local) {
        long hash = 0xcbf29ce484222325L;
        for (int i = 0; i < text.length(); i++) hash = (hash ^ text.charAt(i)) * 0x100000001b3L;
        return String.format(Locale.ROOT, "%016X", local ? 0xe000000000000002L | (hash & 0xffffffffffffL) : hash);
    }

    static String localId(String tag) {
        return tag.equalsIgnoreCase("Player 1") ? "E000000000000001" : hash(tag, true);
    }

    static String accountFile(String name) {
        String tag = name.toLowerCase(Locale.ROOT);
        return "live_account." + tag.replaceAll("[^a-z0-9]", "-") + "." + hash(tag + "/" + SERVICE, false) + ".json";
    }

    static String digest(byte[] data) {
        if (data == null) return "";
        try {
            StringBuilder hex = new StringBuilder();
            for (byte b : MessageDigest.getInstance("SHA-256").digest(data))
                hex.append(Character.forDigit((b & 255) >>> 4, 16)).append(Character.forDigit(b & 15, 16));
            return hex.toString();
        } catch (NoSuchAlgorithmException e) { throw new AssertionError(e); }
    }

    static byte[] read(InputStream in, int limit) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[4096];
        for (int n; (n = in.read(buffer)) != -1;) {
            if (n > limit - out.size()) throw invalid();
            out.write(buffer, 0, n);
        }
        return out.toByteArray();
    }

    static byte[] load(File file) throws IOException {
        try (InputStream in = Files.newInputStream(file.toPath(), LinkOption.NOFOLLOW_LINKS)) {
            return read(in, LIMIT);
        } catch (NoSuchFileException e) { return null; }
    }

    static void save(File file, byte[] data) throws IOException {
        Path folder = Files.createDirectories(file.toPath().getParent());
        Path tmp = Files.createTempFile(folder, ".link-", ".tmp");
        try {
            Files.write(tmp, data);
            Files.move(tmp, file.toPath(), StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE);
        } finally { Files.deleteIfExists(tmp); }
    }

    static ProfileData unpack(byte[] data) throws IOException {
        ProfileData result = new ProfileData();
        try (ZipInputStream zip = new ZipInputStream(new ByteArrayInputStream(data))) {
            for (ZipEntry e; (e = zip.getNextEntry()) != null;) {
                if (SETTINGS.equals(e.getName()) && result.settings == null) {
                    result.settings = read(zip, LIMIT);
                    block(result.settings);
                } else if (SCORE.equals(e.getName()) && result.score == null) result.score = read(zip, 4096);
                else throw invalid();
            }
        }
        if (result.settings == null && result.score == null) throw invalid();
        return result;
    }

    byte[] pack() throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        try (ZipOutputStream zip = new ZipOutputStream(out)) {
            if (settings != null) {
                block(settings);
                zip.putNextEntry(new ZipEntry(SETTINGS));
                zip.write(settings);
            }
            if (score != null) {
                zip.putNextEntry(new ZipEntry(SCORE));
                zip.write(score);
            }
        }
        return out.toByteArray();
    }

    private static IOException invalid() {
        return new IOException("Unrecognised profile data. Your local progress was left in place.");
    }

    private static int checksum(byte[] file) {
        int hash = 0x811c9dc5;
        for (int i = 24; i < file.length; i++) hash = (hash ^ (file[i] & 255)) * 0x1000193;
        return hash;
    }

    private static int block(byte[] file) throws IOException {
        ByteBuffer b = ByteBuffer.wrap(file).order(ByteOrder.LITTLE_ENDIAN);
        if (file.length < 24 || file.length > LIMIT || b.getInt(0) != 0x53503348 || b.getInt(4) != 1 ||
                b.getInt(12) != file.length - 24 || b.getInt(16) != checksum(file)) throw invalid();
        int count = b.getInt(8), pos = 24, campaign = -1;
        if (count < 1 || count > 64) throw invalid();
        Set<Integer> ids = new HashSet<>();
        for (int i = 0; i < count; i++) {
            if (pos + 12 > file.length) throw invalid();
            int id = b.getInt(pos), type = b.getInt(pos + 4), size = b.getInt(pos + 8), capacity = (id >>> 16) & 4095;
            pos += 12;
            if (!ids.add(id) || type != (id >>> 28) || size < 0 || size > 1000 || pos + size > file.length) throw invalid();
            switch (type) {
                case 1: case 5: if (size != 4) throw invalid(); break;
                case 2: case 3: case 7: if (size != 8) throw invalid(); break;
                case 4: case 6: if (size > capacity || capacity > 1000 || (type == 4 && size % 2 != 0)) throw invalid(); break;
                default: throw invalid();
            }
            if (id == 0x63e83fff && size == 0x130 && b.getInt(pos) == 15) campaign = pos;
            pos += (size + 3) & ~3;
        }
        if (pos != file.length || campaign < 0) throw invalid();
        return campaign;
    }

    static byte[] merge(byte[] later, byte[] earlier) throws IOException {
        int to = later == null ? -1 : block(later);
        int from = earlier == null ? -1 : block(earlier);
        if (to < 0 || from < 0) return later == null ? earlier : later;
        byte[] both = later.clone();
        for (int i = 40; i < 164; i++)
            if (i < 104 || i >= 120) both[to + i] |= earlier[from + i];
        ByteBuffer.wrap(both).order(ByteOrder.LITTLE_ENDIAN).putInt(16, checksum(both));
        return both;
    }
}
