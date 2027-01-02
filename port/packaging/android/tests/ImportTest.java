package io.github.madebyjordan.halo3reloaded;

import java.io.*;
import java.nio.*;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.zip.CRC32;

// Small synthetic inputs exercise the installer without a device or game assets.
public final class ImportTest {
    private static void check(boolean ok, String what) {
        if (!ok) throw new AssertionError(what);
    }

    private interface Operation { void run() throws IOException; }

    private static void reject(Operation operation) throws IOException {
        try { operation.run(); }
        catch (IOException expected) { return; }
        throw new AssertionError("Invalid input accepted");
    }

    private static byte[] pack(int version, int abi) {
        int header = version == 2 ? 96 : abi == 6 ? 128 : 104;
        ByteBuffer out = ByteBuffer.allocate(header + 20).order(ByteOrder.LITTLE_ENDIAN);
        out.putInt(0x50533348).putInt(version).putInt(header).putInt(out.capacity());
        if (version == 3) out.putInt(abi);
        out.putInt(1);
        out.position(version == 2 ? 48 : 76);
        out.putInt(4).putInt(header + 16);
        CRC32 crc = new CRC32();
        crc.update(out.array(), header, 16);
        out.putInt(version == 2 ? 60 : 84, (int)crc.getValue());
        return out.array();
    }

    private static void testPacks(Path path) throws IOException {
        File file = path.toFile();
        for (int abi : new int[]{0, 5, 6, 7}) {
            byte[] data = pack(abi == 0 ? 2 : 3, abi);
            Files.write(path, data);
            check(DiscImport.validPack(file, true), "Valid shader table rejected");
            check(DiscImport.packAbi(file, false) == abi && DiscImport.packAbi(file, true) == abi, "Wrong shader ABI");
            data[data.length - 5] ^= 1;
            Files.write(path, data);
            check(!DiscImport.validPack(file, true), "Damaged table accepted");
            check(DiscImport.packAbi(file, true) == -1, "Invalid pack reported an ABI");
        }
        Files.write(path, pack(4, 5));
        check(!DiscImport.validPack(file), "DirectX pack accepted");
        Files.write(path, pack(3, 4));
        check(!DiscImport.validPack(file), "Unknown shader ABI accepted");
        Files.write(path, new byte[8]);
        check(!DiscImport.validPack(file), "Truncated header accepted");
    }

    private static void testDisc(Path path) throws IOException {
        int sector = 2048;
        ByteBuffer image = ByteBuffer.allocate(35 * sector).order(ByteOrder.LITTLE_ENDIAN);
        byte[] magic = "MICROSOFT*XBOX*MEDIA".getBytes(StandardCharsets.US_ASCII);
        image.position(32 * sector);
        image.put(magic).putInt(33).putInt(32);
        image.position(33 * sector - magic.length);
        image.put(magic);
        image.putInt(0).putInt(34).putInt(4).put((byte)0).put((byte)11);
        image.put("Default.XEX".getBytes(StandardCharsets.US_ASCII));
        image.putInt(34 * sector, 42);
        Files.write(path, image.array());
        DiscImport.Progress silent = (name, done, total) -> {};
        try (FileChannel channel = FileChannel.open(path)) {
            DiscImport disc = new DiscImport(false);
            new Xdvdfs(channel).scan(disc, silent);
            ByteArrayOutputStream data = new ByteArrayOutputStream();
            disc.files.get("default.xex").copy.write(data, new byte[4], silent);
            check(data.size() == 4 && data.toByteArray()[0] == 42, "Incorrect sector data");
            reject(() -> disc.install(path.getParent().toFile(), silent));
        }
        image.putInt(33 * sector + 4, 36);
        Files.write(path, image.array());
        try (FileChannel channel = FileChannel.open(path)) {
            reject(() -> new Xdvdfs(channel).scan(new DiscImport(false), silent));
        }
        for (String name : new String[]{"..", ".", "", "../file", "bad\\name"})
            reject(() -> DiscImport.component(name));
    }

    private static void testRecovery(Path root) throws IOException {
        Path stage = root.resolve(".halo3-import");
        Path target = root.resolve("fixture");
        Files.write(target, new byte[]{1});
        for (boolean complete : new boolean[]{false, true}) {
            Files.createDirectory(stage);
            Files.write(stage.resolve("fixture"), new byte[]{2});
            if (complete) Files.createFile(stage.resolve(".publish"));
            DiscImport.recover(root.toFile());
            check(DiscImport.shaderUpdate(root.toFile()).exists() == complete, "Incorrect shader invalidation");
            check(!Files.exists(stage), "Staging folder left behind");
            check(Files.readAllBytes(target)[0] == (complete ? 2 : 1), "Interrupted import recovery");
        }
    }

    private static void testShaderSetup(Path root) throws IOException {
        File marker = DiscImport.shaderUpdate(root.toFile());
        File destination = root.resolve("fixture").toFile();
        File tmp = root.resolve("pending").toFile();
        byte[] previous = pack(3, 6);
        Files.write(destination.toPath(), previous);
        byte[] bad = pack(3, 7);
        bad[104] ^= 1;
        Files.write(tmp.toPath(), bad);
        reject(() -> ShaderBuilder.publish(root.toFile(), tmp, destination));
        check(marker.exists() && java.util.Arrays.equals(previous, Files.readAllBytes(destination.toPath())),
                "Damaged output replaced a working pack or cleared the update flag");
        Files.write(tmp.toPath(), pack(3, 7));
        ShaderBuilder.publish(root.toFile(), tmp, destination);
        check(!marker.exists() && !tmp.exists() && DiscImport.packAbi(destination, true) == 7,
                "Build was not published atomically");
    }

    private static void testDetection() throws IOException {
        DiscImport source = new DiscImport(false);
        source.add("default.xex", 1, null);
        reject(source::detected);
        source.add("maps/docks.map", 1, null);
        source.add("maps/armory.map", 1, null);
        DiscImport dlc = source.detected();
        check(dlc.multiplayer && dlc.files.size() == 2 && !dlc.files.containsKey("default.xex"), "maps only");
        source.add("maps/005_intro.map", 1, null);
        check(source.detected() == source, "original game");
        source.add("maps/h100.map", 1, null);
        reject(source::detected);
    }

    public static void main(String[] args) throws IOException {
        testDetection();
        Path root = Files.createTempDirectory("android-import-");
        try {
            testPacks(root.resolve("fixture"));
            testDisc(root.resolve("fixture"));
            testRecovery(root);
            testShaderSetup(root);
            System.out.println("Android importer checks passed");
        } finally {
            Files.deleteIfExists(root.resolve("pending"));
            Files.deleteIfExists(DiscImport.shaderUpdate(root.toFile()).toPath());
            Files.deleteIfExists(root.resolve("fixture"));
            Files.deleteIfExists(root);
        }
    }
}
