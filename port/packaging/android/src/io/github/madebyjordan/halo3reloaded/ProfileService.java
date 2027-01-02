package io.github.madebyjordan.halo3reloaded;

import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.*;
import org.json.*;

// The phone makes its own credential. Only its digest goes into the join request.
// The secret stays in app-private storage and is never part of a QR code or game intent.
final class ProfileService {
    interface Status {
        void waiting(String name, String number) throws IOException;
        void check() throws IOException;
    }
    interface Transport {
        Reply request(String path, String token, byte[] body, long base, long age) throws IOException;
    }
    static final class Reply {
        final int status;
        final String version;
        final byte[] bytes;
        Reply(int status, String version, byte[] bytes) {
            this.status = status;
            this.version = version;
            this.bytes = bytes;
        }
        void requireSuccess() throws IOException {
            if (status == 401) throw new IOException("This device is no longer signed in. Link your profile again.");
            if (status == 409) throw new IOException("Your progress changed on another device. Sync again.");
            if (status == 429) throw new IOException("Too many requests. Try again later.");
            if (status != 200) throw new IOException("Halo 3 Online is unavailable. Try again later.");
        }
        JSONObject json() throws JSONException, IOException {
            requireSuccess();
            return parse(bytes);
        }
    }

    static Reply send(String path, String token, byte[] body, long base, long age) throws IOException {
        HttpURLConnection conn = (HttpURLConnection)new URL(ProfileData.SERVICE + path).openConnection();
        try {
            conn.setInstanceFollowRedirects(false);
            conn.setUseCaches(false);
            conn.setConnectTimeout(5000);
            conn.setReadTimeout(7000);
            if (token != null) conn.setRequestProperty("Authorization", "Bearer " + token);
            if (body != null) {
                conn.setDoOutput(true);
                conn.setRequestMethod(base >= 0 ? "PUT" : "POST");
                conn.setRequestProperty("Content-Type", base >= 0 ? "application/zip" : "application/json");
                if (base >= 0) {
                    conn.setRequestProperty("X-Base-Version", Long.toString(base));
                    conn.setRequestProperty("X-Changed-Seconds", Long.toString(age));
                }
                conn.setFixedLengthStreamingMode(body.length);
                try (OutputStream out = conn.getOutputStream()) { out.write(body); }
            }
            int status = conn.getResponseCode();
            if (status != 200) return new Reply(status, null, new byte[0]);
            try (InputStream in = conn.getInputStream()) {
                return new Reply(status, conn.getHeaderField("X-Version"), ProfileData.read(in, 96 * 1024));
            }
        } finally { conn.disconnect(); }
    }

    private final File data;
    private final Transport http;
    ProfileService(File data, Transport http) {
        this.data = data;
        this.http = http;
    }
    private static JSONObject parse(byte[] bytes) throws JSONException {
        return new JSONObject(new String(bytes, StandardCharsets.UTF_8));
    }
    private static byte[] encode(JSONObject json) { return json.toString().getBytes(StandardCharsets.UTF_8); }
    private Reply get(String path, String token) throws IOException { return http.request(path, token, null, -1, 0); }
    private static void checkName(String name) throws IOException {
        if (!ProfileData.validName(name) || name.equalsIgnoreCase("Player 1"))
            throw new IOException("Select a named Halo profile on your PC.");
    }
    private void checkOwner(File file, String name, String id, boolean legacy) throws IOException, JSONException {
        byte[] saved = ProfileData.load(file);
        if (saved == null) return;
        JSONObject old = parse(saved);
        if (legacy && !name.equalsIgnoreCase(old.getString("gamertag"))) return;
        if (!id.equalsIgnoreCase(old.getString("xuid")) || !name.equals(old.getString("gamertag")) ||
                !ProfileData.SERVICE.equals(old.getString("server")))
            throw new IOException("Another account already uses this profile on your device.");
        if (!legacy && get("/account/v1/devices", old.getString("token")).status != 401)
            throw new IOException("This profile is already linked. Select it in Profiles.");
    }

    String join(String code, Status status) throws IOException, JSONException, InterruptedException {
        if (ProfileData.code(ProfileData.PREFIX + code) == null) throw new IOException("Enter the six characters shown on your PC.");
        byte[] random = new byte[36];
        new SecureRandom().nextBytes(random);
        String token = Base64.getUrlEncoder().withoutPadding().encodeToString(random);
        byte[] request = encode(new JSONObject().put("code", code).put("platform", "android")
                .put("tokenHash", ProfileData.digest(token.getBytes(StandardCharsets.US_ASCII))));
        String join = "/account/v1/link/join";
        Reply offer = http.request(join, null, request, -1, 0);
        // Older account servers reject the Android platform before checking the code.
        if (offer.status == 400) throw new IOException("Android linking needs a server update.");
        if (offer.status == 404 || offer.status == 409) throw expired();
        JSONObject link = offer.json();
        String name = link.getString("name"), id = link.getString("xuid"), number = link.getString("number");
        checkName(name);
        if (!id.matches("[a-fA-F0-9]{16}") || !number.matches("[0-9]{6}")) throw expired();
        File account = new File(data, ProfileData.accountFile(name));
        checkOwner(account, name, id, false);
        checkOwner(new File(data, "live_account.json"), name, id, true);
        status.waiting(name, number);
        long started = System.nanoTime();
        for (int attempt = 1; System.nanoTime() - started < 300_000_000_000L; attempt++) {
            status.check();
            Reply poll = get("/account/v1/devices", token);
            if (poll.status == 401 && attempt % 5 == 0) {
                Reply pending = http.request(join, null, request, -1, 0);
                if (pending.status == 404) {
                    poll = get("/account/v1/devices", token);
                    if (poll.status == 401) throw expired();
                } else pending.requireSuccess();
            }
            if (poll.status == 401) { Thread.sleep(2000); continue; }
            JSONObject approved = poll.json();
            if (!name.equals(approved.getString("name")) || !id.equals(approved.getString("xuid"))) throw expired();
            status.check();
            ProfileData.save(account, encode(new JSONObject().put("server", ProfileData.SERVICE)
                    .put("xuid", id).put("gamertag", name).put("token", token)));
            return name;
        }
        throw expired();
    }

    private static IOException expired() { return new IOException("Code expired, cancelled or already used. Get a new code on your PC."); }

    // A versioned, two-way sync. If the PC changes the server copy mid-transfer the
    // base version check fails, leaving the local copy and sync marker untouched.
    int sync(String name, File saves, Status status) throws IOException, JSONException {
        checkName(name);
        byte[] auth = ProfileData.load(new File(data, ProfileData.accountFile(name)));
        if (auth == null) throw new IOException("Link this profile again to sync.");
        JSONObject credentials = parse(auth);
        String token = credentials.getString("token"), id = credentials.getString("xuid");
        if (!ProfileData.SERVICE.equals(credentials.getString("server")) || !name.equals(credentials.getString("gamertag"))
                || !id.matches("[a-fA-F0-9]{16}") || !token.matches("[A-Za-z0-9_-]{1,128}")) throw expired();
        String local = ProfileData.localId(name);
        File settings = new File(saves.getCanonicalFile(), "profiles/" + local + "/profile_settings.bin");
        if (!settings.getCanonicalFile().equals(settings.getAbsoluteFile())) throw new IOException("Check your saves location.");
        File marker = new File(data, "sync." + id + "." + local + ".json");
        byte[] saved = ProfileData.load(marker);
        JSONObject last = saved == null ? new JSONObject() : parse(saved);
        byte[] mine = ProfileData.load(settings);
        String hash = ProfileData.digest(mine);
        long age = mine == null ? 0 : Math.max(0, (System.currentTimeMillis() - settings.lastModified()) / 1000);
        JSONObject remote = get("/sync/v1", token).json().getJSONObject("items").optJSONObject("settings");
        long version = remote == null ? 0 : remote.getLong("version");
        boolean changed = mine != null && !hash.equals(last.optString("hash", ""));
        boolean moved = version != last.optLong("version", -1);
        if (!changed && !moved && mine != null) return last.optInt("score", -1);
        status.check();
        ProfileData cloud = new ProfileData();
        if (remote != null && !remote.getBoolean("deleted")) {
            Reply download = get("/sync/v1/settings", token);
            download.requireSuccess();
            if (!Long.toString(version).equals(download.version)) throw new IOException("Profile changed. Sync again.");
            cloud = ProfileData.unpack(download.bytes);
        }
        int score = total(cloud.score);
        boolean newer = changed && (cloud.settings == null || saved != null &&
                (!moved || ProfileData.digest(cloud.settings).equals(last.optString("hash")) || age < remote.getLong("age")));
        byte[] merged = newer ? ProfileData.merge(mine, cloud.settings) : ProfileData.merge(cloud.settings, mine);
        status.check();
        if (!Arrays.equals(merged, cloud.settings)) {
            cloud.settings = merged;
            version = http.request("/sync/v1/settings", token, cloud.pack(), version,
                    newer || remote == null ? age : remote.getLong("age")).json().getLong("version");
        }
        if (merged != null && !Arrays.equals(merged, mine)) {
            if (mine != null) {
                File original = new File(data, "before-link." + local + ".bin");
                if (saved == null && !original.exists()) ProfileData.save(original, mine);
                ProfileData.save(new File(data, "before-sync." + local + ".bin"), mine);
            }
            ProfileData.save(settings, merged);
        }
        ProfileData.save(marker, encode(new JSONObject().put("version", version)
                .put("hash", ProfileData.digest(merged)).put("score", score)));
        return score;
    }

    // Gamerscore is display-only. Preserve the desktop's title tables verbatim.
    private static int total(byte[] bytes) throws JSONException, IOException {
        if (bytes == null) return -1;
        JSONObject score = parse(bytes);
        int sum = 0;
        for (String title : new String[]{"Halo3", "Odst"}) {
            if (score.isNull(title)) continue;
            JSONObject points = score.getJSONObject(title);
            if (points.length() > 128) throw new IOException("Invalid gamerscore.");
            for (Iterator<String> keys = points.keys(); keys.hasNext();) {
                String key = keys.next();
                int value = points.getInt(key);
                if (!key.matches("[1-9][0-9]{0,2}") || Integer.parseInt(key) > 255 || value < 0 || value > 1000)
                    throw new IOException("Invalid gamerscore.");
                sum += value;
            }
        }
        return sum;
    }
}
