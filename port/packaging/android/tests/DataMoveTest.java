package io.github.madebyjordan.halo3reloaded;

import java.io.*;
import java.nio.channels.FileLock;
import java.nio.file.*;
import java.util.Arrays;
import java.util.Comparator;
import java.util.stream.Stream;

// Use synthetic data to exercise legacy shared roots, transfers and rollback.
public final class DataMoveTest {
    private static void check(boolean ok) {
        if (!ok) throw new AssertionError();
    }

    private static final DiscImport.Progress silent = (file, n, total) -> {};
    private static final DataMove.Commit unexpected = () -> { throw new AssertionError("Committed failed move"); };

    private static void reject(DataMove.Commit operation) throws IOException {
        try { operation.save(); }
        catch (IOException expected) { return; }
        throw new AssertionError("Expected move to fail");
    }

    private static void put(Path root, String name, byte[] contents) throws IOException {
        Path path = root.resolve(name);
        Files.createDirectories(path.getParent());
        Files.write(path, contents);
    }

    private static void testMoves(Path dir) throws IOException {
        Path old = Files.createDirectory(dir.resolve("legacy"));
        Path dest = dir.resolve("Saves/Main"), stage = dest.resolveSibling(".moving");
        File src = old.toFile(), target = dest.toFile();
        byte[] data = new byte[550000];
        Arrays.fill(data, (byte)45);
        String save = "cache1/savegame0.bin";
        put(old, save, data);
        put(old, "credentials", data);
        for (String name : DataMove.PLAYER) put(old, name + "/sub/empty", new byte[0]);
        put(old, "maps/mainmenu.map", data);
        put(old, "shaders/test", data);
        put(old, ".shader-update", new byte[0]);
        put(old, "default.xex", data);
        put(old, "halo3.ini", data);

        FileLock lock = DataMove.lock(src);
        try { reject(() -> DataMove.lock(src)); }
        finally { lock.channel().close(); }
        DataMove.lock(src).channel().close();

        put(dest, "already here", data);
        reject(() -> new DataMove(silent).move(src, target, DataMove.PLAYER, unexpected));
        check(Arrays.equals(data, Files.readAllBytes(dest.resolve("already here"))));
        Files.delete(dest.resolve("already here"));
        Files.delete(dest);
        put(stage, "unrelated", data);
        reject(() -> new DataMove(silent).move(src, target, DataMove.PLAYER, unexpected));
        check(Files.exists(stage.resolve("unrelated")));
        Files.delete(stage.resolve("unrelated"));
        put(stage, ".reloaded-staging", new byte[0]);
        put(stage, "incomplete", data);
        reject(() -> new DataMove((file, n, total) -> {
            if (file.startsWith("Verifying")) throw new InterruptedIOException();
        }).move(src, target, DataMove.PLAYER, unexpected));
        check(!Files.exists(stage) && !Files.exists(dest));
        reject(() -> new DataMove((file, n, total) -> {
            if (file.equals("Copying savegame0.bin") && n == data.length)
                Files.write(stage.resolve(save), new byte[data.length]);
        }).move(src, target, DataMove.PLAYER, unexpected));
        check(!Files.exists(stage) && !Files.exists(dest));
        reject(() -> new DataMove(silent).move(src, target, DataMove.PLAYER, () -> {
            check(Files.exists(dest.resolve(save)) && Files.exists(old.resolve(save)));
            throw new IOException("Cannot update selection");
        }));
        check(!Files.exists(dest) && !Files.exists(stage));
        check(Arrays.equals(data, Files.readAllBytes(old.resolve(save))));
        reject(() -> new DataMove((file, n, total) -> {
            if (file.equals("Verifying savegame0.bin") && n >= data.length * 2)
                Files.write(old.resolve(save), new byte[]{1});
        }).move(src, target, DataMove.PLAYER, unexpected));
        check(Files.size(old.resolve(save)) == 1 && !Files.exists(dest));
        put(old, save, data);
        Path link = old.resolve("profiles/link");
        try {
            Files.createSymbolicLink(link, old.resolve("credentials"));
            reject(() -> new DataMove(silent).move(src, target, DataMove.PLAYER, unexpected));
            Files.delete(link);
        } catch (UnsupportedOperationException | FileSystemException unavailable) {
            // Symlinks can be disabled on the host.
        }
        check(new DataMove(silent).move(src, target, DataMove.PLAYER, () -> {
            check(Files.exists(old.resolve(save)));
            check(Arrays.equals(data, Files.readAllBytes(dest.resolve(save))));
        }));
        for (String name : DataMove.PLAYER) {
            check(!Files.exists(old.resolve(name)) && Files.exists(dest.resolve(name + "/sub/empty")));
        }
        check(Files.exists(old.resolve("credentials")) && !Files.exists(dest.resolve("credentials")));
        check(Files.exists(old.resolve("default.xex")) && !Files.exists(dest.resolve("maps")));

        Path game = dir.resolve("Games/Main");
        check(new DataMove(silent).move(src, game.toFile(), DataMove.GAME, () -> {}));
        check(Arrays.equals(data, Files.readAllBytes(game.resolve("halo3.ini"))));
        check(Files.exists(game.resolve(".shader-update")) && !Files.exists(old.resolve("shaders")));
        check(Arrays.equals(data, Files.readAllBytes(game.resolve("maps/mainmenu.map"))));
        check(Files.exists(old.resolve("credentials")) && !Files.exists(game.resolve("credentials")));
        check(Files.exists(dest.resolve(save)));
        check(new DataMove(silent).move(src, dir.resolve("Games/New").toFile(), DataMove.GAME, () -> {}));
        check(Files.isDirectory(dir.resolve("Games/New")));
        reject(() -> new DataMove(silent).move(dir.resolve("missing").toFile(), dir.resolve("Games/Other").toFile(), DataMove.GAME, unexpected));
    }

    public static void main(String[] args) throws IOException {
        for (String name : new String[]{"", " ", ".", "..", ".moving", "a.", "a/b", "a\\b", "a:b", "a\nb",
                "0123456789012345678901234567890123456789012345678"}) check(!DataMove.validName(name));
        check(DataMove.validName("My saves 1"));
        Path dir = Files.createTempDirectory("reloaded-move-test");
        try { testMoves(dir); }
        finally {
            try (Stream<Path> files = Files.walk(dir)) {
                for (Path path : files.sorted(Comparator.reverseOrder()).toArray(Path[]::new)) Files.delete(path);
            }
        }
        System.out.println("Android storage move and rollback checks passed");
    }
}
