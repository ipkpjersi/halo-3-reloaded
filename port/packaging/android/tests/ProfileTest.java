package io.github.madebyjordan.halo3reloaded;

import java.awt.image.BufferedImage;
import java.io.*;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;
import javax.imageio.ImageIO;
import org.json.JSONObject;
import com.google.zxing.*;
import com.google.zxing.common.HybridBinarizer;
import com.google.zxing.qrcode.QRCodeReader;

// Host-only fixture. No requests leave the machine and every account is synthetic.
public final class ProfileTest {
    private static final String PLAYER = "Night Owl", ID = "0009000000001234";
    private static final ProfileService.Status STATUS = new ProfileService.Status() {
        @Override public void check() { }
        @Override public void waiting(String name, String number) {
            checkThat(PLAYER.equals(name) && "000012".equals(number), "approval number with leading zeroes");
        }
    };
    private static void checkThat(boolean valid, String what) {
        if (!valid) throw new AssertionError(what);
    }

    private static byte[] settings(int look, int missions) {
        ByteBuffer b = ByteBuffer.allocate(36 + 0x130).order(ByteOrder.LITTLE_ENDIAN);
        b.putInt(0x53503348).putInt(1).putInt(1).putInt(b.capacity() - 24);
        b.position(24);
        b.putInt(0x63e83fff).putInt(6).putInt(0x130).putInt(15);
        b.put(36 + 32, (byte)look).put(36 + 40, (byte)missions);
        int checksum = 0x811c9dc5;
        for (int i = 24; i < b.capacity(); i++) checksum = (checksum ^ (b.get(i) & 255)) * 0x1000193;
        b.putInt(16, checksum);
        return b.array();
    }

    private static final class Server implements ProfileService.Transport {
        int version = 1;
        String digest;
        boolean wrongAccount, conflict;
        final ProfileData pc = new ProfileData();

        private ProfileService.Reply reply(JSONObject object) {
            return new ProfileService.Reply(200, null, object.toString().getBytes(StandardCharsets.UTF_8));
        }

        @Override public ProfileService.Reply request(String path, String token, byte[] body, long base, long age)
                throws IOException {
            if (path.equals("/account/v1/link/join")) {
                JSONObject join = new JSONObject(new String(body, StandardCharsets.UTF_8));
                digest = join.getString("tokenHash");
                checkThat(token == null && join.length() == 3 && join.getString("platform").equals("android") &&
                        join.getString("code").equals("234567"), "only code, platform and token digest are sent");
                return reply(new JSONObject().put("name", PLAYER).put("xuid", ID).put("number", "000012"));
            }
            checkThat(ProfileData.digest(token.getBytes(StandardCharsets.US_ASCII)).equals(digest), "matching credential");
            if (path.equals("/account/v1/devices"))
                return reply(new JSONObject().put("name", PLAYER).put("xuid", wrongAccount ? "0009000000009999" : ID));
            if (path.equals("/sync/v1")) return reply(new JSONObject().put("items", new JSONObject().put("settings",
                    new JSONObject().put("version", version).put("age", 300).put("deleted", false))));
            checkThat(path.equals("/sync/v1/settings"), "only settings sync");
            if (body == null) return new ProfileService.Reply(200, Integer.toString(version), pc.pack());
            checkThat(base == version, "optimistic version");
            if (conflict) return new ProfileService.Reply(409, null, new byte[0]);
            ProfileData sent = ProfileData.unpack(body);
            checkThat(Arrays.equals(pc.score, sent.score), "desktop gamerscore preserved");
            pc.settings = sent.settings;
            return reply(new JSONObject().put("version", ++version));
        }
    }

    private static void scan(File screen) throws Exception {
        BufferedImage img = ImageIO.read(screen);
        int w = img.getWidth(), h = img.getHeight();
        int[] pixels = img.getRGB(0, 0, w, h, null, 0, w);
        BinaryBitmap bitmap = new BinaryBitmap(new HybridBinarizer(new RGBLuminanceSource(w, h, pixels)));
        String code = ProfileData.code(new QRCodeReader().decode(bitmap).getText());
        checkThat("234567".equals(code), "desktop link QR decodes");
    }

    public static void main(String[] args) throws Exception {
        if (args.length > 0) scan(new File(args[0]));
        checkThat(ProfileData.code("https://example.org/234567") == null &&
                ProfileData.code(ProfileData.PREFIX + "234567/?oops") == null &&
                ProfileData.code(ProfileData.PREFIX + "ABC01O") == null, "reject unrelated or malformed links");
        File root = Files.createTempDirectory("halo-profile-check").toFile();
        try {
            ProfileService unsupported = new ProfileService(root, (path, token, body, base, age) ->
                    new ProfileService.Reply(400, null, new byte[0]));
            try { unsupported.join("234567", STATUS); throw new AssertionError("unsupported Android link"); }
            catch (IOException expected) {
                checkThat(expected.getMessage().contains("Android") && root.list().length == 0,
                        "explain an unsupported Android link without creating a profile");
            }
            Server server = new Server();
            ProfileService service = new ProfileService(root, server);
            server.wrongAccount = true;
            try { service.join("234567", STATUS); throw new AssertionError("account mismatch"); }
            catch (IOException expected) { checkThat(root.list().length == 0, "no unapproved profile"); }
            server.wrongAccount = false;
            String name = service.join("234567", STATUS);
            checkThat(name.equals(PLAYER), "approved tag");
            File settings = new File(root, "profiles/" + ProfileData.localId(name) + "/profile_settings.bin");
            ProfileData.save(settings, settings(2, 1));
            server.pc.settings = settings(7, 2);
            server.pc.score = "{\"Halo3\":{\"1\":20},\"Odst\":{\"2\":10}}".getBytes(StandardCharsets.UTF_8);
            checkThat(service.sync(name, root, STATUS) == 30, "combined dashboard score");
            checkThat(Arrays.equals(ProfileData.load(settings), settings(7, 3)) &&
                    Arrays.equals(server.pc.settings, settings(7, 3)), "first sync takes PC appearance, keeps both records");
            ProfileData.save(settings, settings(4, 7));
            server.pc.settings = settings(7, 11);
            server.version++;
            server.conflict = true;
            try { service.sync(name, root, STATUS); throw new AssertionError("conflicting version"); }
            catch (IOException expected) { checkThat(Arrays.equals(ProfileData.load(settings), settings(4, 7)), "conflict safe"); }
            server.conflict = false;
            service.sync(name, root, STATUS);
            checkThat(Arrays.equals(server.pc.settings, settings(4, 15)), "send newer Android settings and both completions");
            server.pc.settings = settings(9, 31);
            server.version++;
            service.sync(name, root, STATUS);
            checkThat(Arrays.equals(ProfileData.load(settings), settings(9, 31)), "PC changes return to phone");
            byte[] broken = settings(8, 31);
            broken[36] ^= 1;
            try { ProfileData.merge(broken, null); throw new AssertionError("corrupt profile"); }
            catch (IOException expected) { /* invalid checksum */ }
            System.out.println("Android account and cross-progression checks passed");
        } finally {
            try (java.util.stream.Stream<Path> paths = Files.walk(root.toPath())) {
                for (Path path : paths.sorted(Comparator.reverseOrder()).toArray(Path[]::new)) Files.delete(path);
            }
        }
    }
}
