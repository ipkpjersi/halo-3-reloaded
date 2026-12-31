package io.github.madebyjordan.halo3reloaded;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;

// The executable is installed by Android from the signed APK. Never run files
// from the imported disc or writable app storage.
final class ShaderBuilder {
    private volatile Process active;
    private volatile boolean cancelled;

    void cancel() {
        cancelled = true;
        Process process = active;
        if (process != null) process.destroyForcibly();
    }

    private void checkCancelled() throws InterruptedIOException {
        if (cancelled) throw new InterruptedIOException("Shader build cancelled.");
    }

    static void publish(File root, File tmp, File destination) throws IOException {
        if (!DiscImport.validPack(tmp, true)) throw new IOException("The Vulkan shader pack is incomplete or damaged.");
        Files.move(tmp.toPath(), destination.toPath(), StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
        Files.deleteIfExists(DiscImport.shaderUpdate(root).toPath());
    }

    void build(File binaries, File root, File destination, DiscImport.Progress progress) throws IOException {
        File tool = new File(binaries, "libshaderpack.so");
        File game = new File(binaries, "libhalo3.so");
        if (!tool.canExecute() || !game.canRead()) throw new IOException("Reinstall the APK to restore the shader tools.");
        Files.createDirectories(destination.getParentFile().toPath());
        File tmp = new File(destination.getParentFile(), ".shader-build.tmp");
        Files.deleteIfExists(tmp.toPath());
        checkCancelled();
        try {
            Process process = new ProcessBuilder(tool.getPath(), new File(root, "maps").getPath(),
                    game.getPath(), tmp.getPath()).redirectErrorStream(true).start();
            active = process;
            checkCancelled();
            try (BufferedReader lines = new BufferedReader(new InputStreamReader(
                    process.getInputStream(), StandardCharsets.UTF_8))) {
                for (String line; (line = lines.readLine()) != null; ) {
                    checkCancelled();
                    if (!line.startsWith("PROGRESS ")) continue;
                    String[] fields = line.split(" ", 3);
                    if (fields.length != 3 || !fields[1].matches("[0-9]{1,3}")) continue;
                    int percent = Math.min(100, Integer.parseInt(fields[1]));
                    progress.show(fields[2] + "  " + percent + "%", percent, 100);
                }
            }
            int status = process.waitFor();
            checkCancelled();
            if (status == 3) throw new IOException("This GPU lacks the Vulkan features needed for the shader pack.");
            if (status != 0) throw new IOException("Shader build failed (" + status + "). Check your maps and free space, then retry.");
            publish(root, tmp, destination);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            throw new InterruptedIOException("Shader build interrupted.");
        } catch (IOException e) {
            checkCancelled();
            throw e;
        } finally {
            Process process = active;
            active = null;
            if (process != null && process.isAlive()) process.destroyForcibly();
            Files.deleteIfExists(tmp.toPath());
        }
    }
}
