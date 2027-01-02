package io.github.madebyjordan.halo3reloaded;

import android.app.*;
import android.content.*;
import android.content.res.*;
import android.graphics.Typeface;
import android.graphics.drawable.*;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.io.*;

public final class Halo3LauncherActivity extends Activity implements LauncherModel.Listener {
    private static final int CYAN = 0xffa5d8ff, INK = 0xff0d1a27, TEXT = 0xfff0f6ff,
            MUTED = 0xffb2c6dc, LINE = 0xff486881, SCAN = 32;
    private LauncherModel model;
    private boolean compact, gamepad;
    private TextView status, number, sync;
    private Button primary, profile, manage;
    private ProgressBar progress;
    private AlertDialog pairing;
    private String pendingCode;
    private boolean scanned;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        model = LauncherModel.get(this);
        layout();
        if (state == null) incoming(getIntent());
    }

    @Override protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        incoming(intent);
    }

    private void incoming(Intent intent) {
        if (!Intent.ACTION_VIEW.equals(intent.getAction())) return;
        String code = ProfileData.code(intent.getDataString());
        if (code != null && !model.linking) {
            // A link opened by another app always needs confirmation here.
            scanned = false;
            pendingCode = code;
            if (model.listener == this) changed();
        }
    }

    @Override protected void onStart() {
        super.onStart();
        model.listener = this;
        model.inspect();
        changed();
    }

    @Override protected void onStop() {
        if (model.listener == this) model.listener = null;
        super.onStop();
    }

    @Override public void onConfigurationChanged(Configuration config) {
        super.onConfigurationChanged(config);
        layout();
    }
    private int dp(float n) { return Math.round(n * getResources().getDisplayMetrics().density); }
    private LinearLayout column() {
        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL);
        return col;
    }
    private void pad(View view, int x, int y) { view.setPadding(dp(x), dp(y), dp(x), dp(y)); }
    private TextView label(LinearLayout parent, String value, int size, int color) {
        TextView text = new TextView(this);
        text.setText(value);
        text.setTextColor(color);
        text.setTextSize(size);
        text.setGravity(Gravity.CENTER_VERTICAL);
        if (size >= 18) text.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        parent.addView(text);
        return text;
    }
    private GradientDrawable shape(int first, int last, int radius, int stroke) {
        GradientDrawable d = new GradientDrawable(GradientDrawable.Orientation.TL_BR, new int[]{first, last});
        d.setCornerRadius(dp(radius));
        if (stroke != 0) d.setStroke(dp(1), stroke);
        return d;
    }
    private static boolean connected() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (device != null && device.supportsSource(InputDevice.SOURCE_GAMEPAD)) return true;
        }
        return false;
    }

    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        int key = event.getKeyCode();
        Button target = key == KeyEvent.KEYCODE_BUTTON_Y ? profile : key == KeyEvent.KEYCODE_BUTTON_X ? manage :
                key == KeyEvent.KEYCODE_BUTTON_A && !model.linking && !model.importing ? primary :
                key == KeyEvent.KEYCODE_BUTTON_B && (model.linking || model.importing) ? primary : null;
        if (target == null) return super.dispatchKeyEvent(event);
        if (!gamepad) { gamepad = true; changed(); }
        if (event.getAction() == KeyEvent.ACTION_UP && !event.isCanceled() && target.isEnabled()) target.performClick();
        return true;
    }
    private Button action(LinearLayout parent, String title, boolean accented, Runnable click) {
        Button b = new Button(this);
        b.setText(title);
        b.setAllCaps(false);
        b.setTextSize(16);
        b.setTextColor(accented ? INK : TEXT);
        b.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        b.setMinHeight(dp(50));
        b.setGravity(Gravity.CENTER);
        pad(b, 12, 8);
        int normal = accented ? CYAN : 0xe6193046;
        StateListDrawable states = new StateListDrawable();
        states.addState(new int[]{android.R.attr.state_focused}, shape(accented ? TEXT : 0xff315f88, normal, 4, TEXT));
        states.addState(new int[0], shape(normal, normal, 4, accented ? 0 : LINE));
        b.setBackground(new RippleDrawable(ColorStateList.valueOf(0x447bcadd), states, null));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.topMargin = dp(compact ? 4 : 8);
        if (parent.getOrientation() == LinearLayout.HORIZONTAL) {
            lp.width = 0;
            lp.height = LinearLayout.LayoutParams.MATCH_PARENT;
            lp.weight = 1;
            if (parent.getChildCount() != 0) lp.leftMargin = dp(8);
        }
        parent.addView(b, lp);
        b.setOnClickListener(v -> click.run());
        return b;
    }

    private void layout() {
        compact = getResources().getConfiguration().screenHeightDp < 540;
        gamepad = connected();
        ScrollView scroll = new ScrollView(this);
        // Android 15 lays the launcher out behind the status bar and camera cutout.
        if (android.os.Build.VERSION.SDK_INT >= 35) {
            scroll.setOnApplyWindowInsetsListener((view, windowInsets) -> {
                android.graphics.Insets safe = windowInsets.getInsets(
                        WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                view.setPadding(safe.left, safe.top, safe.right, safe.bottom);
                return windowInsets;
            });
        }
        FrameLayout background = new FrameLayout(this);
        ImageView art = new ImageView(this);
        art.setImageResource(R.drawable.library_backdrop);
        art.setScaleType(ImageView.ScaleType.CENTER_CROP);
        art.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        background.addView(art, new FrameLayout.LayoutParams(-1, -1));
        scroll.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{0xc409111c, 0x290b1019, 0xe508101b, 0xff080e16}));
        background.addView(scroll, new FrameLayout.LayoutParams(-1, -1));
        scroll.setFillViewport(true);
        LinearLayout content = column();
        pad(content, compact ? 24 : 22, compact ? 9 : 23);
        scroll.addView(content);
        LinearLayout header = new LinearLayout(this);
        header.setGravity(Gravity.CENTER_VERTICAL);
        ImageView logo = new ImageView(this);
        logo.setImageResource(R.drawable.reloaded_brand);
        logo.setContentDescription("Halo Reloaded");
        logo.setScaleType(ImageView.ScaleType.FIT_START);
        header.addView(logo, new LinearLayout.LayoutParams(0, dp(37), 1));
        profile = action(header, "Profiles", false, this::profiles);
        // Let the button size the header instead of matching the shorter logo.
        LinearLayout.LayoutParams profileLayout = (LinearLayout.LayoutParams) profile.getLayoutParams();
        profileLayout.height = LinearLayout.LayoutParams.WRAP_CONTENT;
        profileLayout.topMargin = 0;
        content.addView(header, new LinearLayout.LayoutParams(-1, -2));
        sync = label(content, "", 14, CYAN);
        sync.setGravity(Gravity.END);
        sync.setPadding(0, dp(6), 0, 0);
        content.addView(new Space(this), new LinearLayout.LayoutParams(-1, dp(compact ? 15 : 84), 1));
        LinearLayout details = column();
        content.addView(details, new LinearLayout.LayoutParams(-1, -2));
        label(details, "HALO 3", compact ? 36 : 46, TEXT).setLetterSpacing(.09f);
        status = label(details, "", 16, MUTED);
        status.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        number = label(details, "", 35, CYAN);
        number.setLetterSpacing(.15f);
        progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(1000);
        details.addView(progress);
        LinearLayout actions = new LinearLayout(this);
        actions.setOrientation(getResources().getConfiguration().screenWidthDp >= 520 ?
                LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        actions.setPadding(0, dp(compact ? 8 : 18), 0, 0);
        details.addView(actions);
        primary = action(actions, "Install", true, this::primaryAction);
        manage = action(actions, "Manage game", false, this::manageGame);
        setContentView(background);
        changed();
    }

    private void primaryAction() {
        if (model.linking || model.importing) { model.cancel(); return; }
        if (model.root == null || model.saves == null) { locations(); return; }
        if (!model.discReady) { install(); return; }
        if (!model.packReady) { model.run(LauncherModel.BUILD, null); return; }
        model.play();
    }

    @Override public void launch() {
        if (model.ready()) startActivity(new Intent(this, Halo3GameActivity.class)
                .putExtra("player", model.player)
                .putExtra("shaderPack", model.pack().getAbsolutePath())
                .putExtra("saveRoot", model.saves.root.getAbsolutePath())
                .putExtra("discRoot", model.root.getAbsolutePath()));
    }

    @Override public void changed() {
        boolean cancel = model.linking || model.importing;
        boolean storage = model.root != null && model.saves != null;
        String title = model.linking ? "Cancel link" : model.importing ? "Cancel" :
                model.busy ? "Please wait" : !storage ? "Data locations" : !model.discReady ? "Install Halo 3" :
                model.packReady ? "Play" : "Build shaders";
        primary.setText((gamepad ? cancel ? "Ⓑ   " : "Ⓐ   " : "") + title);
        primary.setEnabled(!model.busy || cancel);
        primary.setAlpha(primary.isEnabled() ? 1f : .55f);
        manage.setText(gamepad ? "Ⓧ   Manage game" : "Manage game");
        manage.setVisibility(model.busy ? View.GONE : View.VISIBLE);
        String tag = model.player.isEmpty() ? "Link profile" : model.player + (model.score() < 0 ? "" : "   " + model.score() + "G");
        profile.setText((gamepad ? "Ⓨ   " : "") + tag);
        profile.setEnabled(!model.busy && storage);
        profile.setAlpha(profile.isEnabled() ? 1f : .65f);
        sync.setText(model.syncNote);
        sync.setVisibility(model.syncNote.isEmpty() || model.busy ? View.GONE : View.VISIBLE);
        number.setText(model.pairingNumber);
        number.setVisibility(model.pairingNumber == null ? View.GONE : View.VISIBLE);
        status.setText(model.message);
        progress.setVisibility(model.busy && model.pairingNumber == null ? View.VISIBLE : View.GONE);
        progress.setIndeterminate(model.fraction < 0);
        if (model.fraction >= 0) progress.setProgress(model.fraction);
        if (cancel) getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (pendingCode != null && !model.busy && storage && model.listener == this) {
            String code = pendingCode;
            pendingCode = null;
            if (scanned) model.link(code);
            else enter(code);
        }
    }

    private void install() {
        LinearLayout body = column();
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle("Install from disc")
                .setView(dialogBody(body)).setNegativeButton("Cancel", null).create();
        if (!model.images.isEmpty()) label(body, "Detected on this device", 15, CYAN);
        for (DocumentImport.Image image : model.images) {
            String name = (image.multiplayer ? "ODST Disc 2" : "Halo 3") + "   ·   " + image.file.getName();
            action(body, name, false, () -> {
                dialog.dismiss();
                model.run(LauncherModel.ISO, android.net.Uri.fromFile(image.file));
            });
        }
        label(body, "Choose your Xbox 360 ISO or the extracted folder with default.xex and maps. " +
                "Halo 3 and ODST Disc 2 are recognised automatically.", 15, MUTED).setPadding(0, dp(12), 0, dp(6));
        action(body, "Choose ISO", true, () -> { dialog.dismiss(); pick(LauncherModel.ISO); });
        action(body, "Choose folder", false, () -> { dialog.dismiss(); pick(LauncherModel.TREE); });
        dialog.show();
    }

    private void manageGame() {
        LinearLayout body = column();
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle("Manage Halo 3")
                .setView(dialogBody(body)).setNegativeButton("Close", null).create();
        boolean available = model.root != null && model.saves != null;
        if (available) {
            label(body, model.discReady ? "Halo 3 installed" : "Game files needed", 18, TEXT);
            action(body, model.discReady ? "Add Disc 2 maps or replace disc" : "Install from disc", false, () -> {
                dialog.dismiss();
                install();
            });
            label(body, model.packReady ? "Vulkan shaders installed" : "Shaders build automatically after install.", 14, MUTED)
                    .setPadding(0, dp(18), 0, dp(4));
            if (model.discReady) action(body, model.packReady ? "Rebuild shaders" : "Build shaders", false, () -> {
                dialog.dismiss();
                model.run(LauncherModel.BUILD, null);
            });
            action(body, "Import pack", false, () -> { dialog.dismiss(); pick(LauncherModel.PACK); });
        }
        action(body, "Data locations", false, () -> { dialog.dismiss(); locations(); });
        dialog.show();
    }

    private void scan() {
        if (ScanActivity.rearCamera() < 0) {
            enter("");
            return;
        }
        startActivityForResult(new Intent(this, ScanActivity.class), SCAN);
    }

    private void profiles() {
        java.util.List<String> linked = model.linked();
        if (linked.isEmpty()) { scan(); return; }
        LinearLayout body = column();
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle("Profiles")
                .setView(dialogBody(body)).setNegativeButton("Close", null).create();
        for (String name : linked) {
            boolean current = name.equals(model.player);
            action(body, current ? name + "   ·   Sync now" : name, current,
                    () -> { dialog.dismiss(); model.select(name); });
        }
        if (!model.player.isEmpty()) action(body, "Use local Player 1", false,
                () -> { dialog.dismiss(); model.select(""); });
        label(body, "On your PC, select a profile and open Menu › Profiles › QR / code. " +
                "Link each profile separately to sync campaign progress, appearance and controls.", 15, MUTED)
                .setPadding(0, dp(14), 0, dp(6));
        action(body, "Link another profile", true, () -> { dialog.dismiss(); scan(); });
        dialog.show();
    }

    private void enter(String code) {
        if (pairing != null) pairing.dismiss();
        LinearLayout body = column();
        label(body, code.isEmpty()
                ? "On your computer, open Menu › Profiles › QR / code. Enter the six characters beside the QR code."
                : "Connect only if you requested this code on your computer.", 15, MUTED);
        EditText input = new EditText(this);
        input.setHint("Six-character code");
        input.setSingleLine();
        input.setInputType(android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS
                | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        input.setText(code);
        input.setTextSize(24);
        body.addView(input);
        pairing = new AlertDialog.Builder(this).setTitle("Link PC profile").setView(dialogBody(body))
                .setPositiveButton("Connect", null).setNegativeButton("Cancel", null).show();
        pairing.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v -> {
            String value = ProfileData.code(ProfileData.PREFIX + input.getText().toString().trim());
            if (value == null) { input.setError("Enter the six characters shown on your PC."); return; }
            if (model.busy) { input.setError("Wait for the current task to finish."); return; }
            if (model.saves == null) { input.setError("Reconnect your saves location first."); return; }
            pairing.dismiss();
            model.link(value);
        });
    }
    private ScrollView dialogBody(LinearLayout body) {
        pad(body, 20, 12);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(body);
        return scroll;
    }

    private void locations() {
        LinearLayout body = column();
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle("Data locations")
                .setView(dialogBody(body)).setNegativeButton("Close", null)
                .setNeutralButton("Refresh", (d, which) -> model.inspect()).create();
        locationRow(body, dialog, "Game files and shaders", model.games);
        locationRow(body, dialog, "Player saves and profiles", model.saves);
        TextView note = label(body, "Choose an app folder on this device or a mounted SD card. " +
                "Uninstalling the app removes these files.", 14, MUTED);
        note.setPadding(0, dp(16), 0, 0);
        dialog.show();
    }

    private void locationRow(LinearLayout body, AlertDialog dialog, String title, GameStorage current) {
        Button button = action(body, title, false, () -> {
            dialog.dismiss();
            chooseLocation(title, current);
        });
        button.setEnabled(current != null);
        button.setAlpha(button.isEnabled() ? 1f : .5f);
        TextView info = label(body, current == null ? "Reconnect this drive and tap Refresh." : current.label, 15, CYAN);
        info.setPadding(0, dp(4), 0, dp(8));
    }

    private void chooseLocation(String title, GameStorage current) {
        LinearLayout body = column();
        java.util.List<GameStorage.Volume> volumes = GameStorage.volumes(this);
        label(body, "Current folder", 14, CYAN);
        label(body, current.root.getAbsolutePath(), 14, MUTED).setTextIsSelectable(true);
        RadioGroup choices = new RadioGroup(this);
        body.addView(choices);
        for (int i = 0; i < volumes.size(); ++i) {
            GameStorage.Volume volume = volumes.get(i);
            RadioButton choice = new RadioButton(this);
            choice.setId(i + 1);
            choice.setText(volume.description);
            choice.setTextColor(TEXT);
            choice.setMinHeight(dp(48));
            choices.addView(choice);
            if (current.id.equals(volume.id)) choices.check(choice.getId());
        }
        label(body, current.player ? "Folder in Reloaded/Saves" : "Folder in Reloaded/Games", 14, CYAN);
        EditText name = new EditText(this);
        name.setSingleLine(true);
        name.setHint("New folder name");
        name.setText(current.folder.isEmpty() ? "Main" : current.folder);
        name.setSelectAllOnFocus(true);
        body.addView(name);
        label(body, "Existing files will be copied and verified before the originals are removed. " +
                "Keep the launcher open during the move.", 14, MUTED);
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle(title).setView(dialogBody(body))
                .setNegativeButton("Cancel", null).setPositiveButton("Use folder", null).show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v -> {
            String folder = name.getText().toString().trim();
            int index = choices.getCheckedRadioButtonId() - 1;
            if (index < 0) {
                Toast.makeText(this, "Choose a storage location.", Toast.LENGTH_SHORT).show();
                return;
            }
            if (!DataMove.validName(folder)) {
                name.setError("Use a name of 1 to 48 characters without slashes or reserved symbols.");
                return;
            }
            GameStorage target = new GameStorage(current.player, volumes.get(index), folder);
            dialog.dismiss();
            if (!current.root.equals(target.root)) model.move(target);
        });
    }

    private void pick(int kind) {
        Intent intent = kind == LauncherModel.TREE ? new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
                : new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");
        try { startActivityForResult(intent, kind); }
        catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Install a document picker to import files.", Toast.LENGTH_LONG).show();
        }
    }

    @Override protected void onActivityResult(int kind, int result, Intent intent) {
        super.onActivityResult(kind, result, intent);
        if (kind == SCAN) {
            if (result == RESULT_OK && intent != null) {
                // Returning from the camera can overlap a storage check in onStart.
                pendingCode = ProfileData.code(ProfileData.PREFIX + intent.getStringExtra("code"));
                scanned = true;
                changed();
            } else if (result == RESULT_FIRST_USER) enter("");
            return;
        }
        if (result == RESULT_OK && intent != null && intent.getData() != null)
            model.run(kind, intent.getData());
    }
}
