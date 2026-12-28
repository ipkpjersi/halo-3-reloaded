package io.github.madebyjordan.halo3reloaded;

import android.app.*;
import android.content.*;
import android.content.res.*;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.graphics.drawable.*;
import android.net.Uri;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.io.*;

public final class Halo3LauncherActivity extends Activity implements LauncherModel.Listener {
    private static final int GOLD = 0xffefc477, CYAN = 0xff9ddcef, INK = 0xff101923,
            TEXT = 0xffedf4f8, MUTED = 0xffb2c2cf, LINE = 0xff405462;
    private LauncherModel model;
    private boolean compact;
    private TextView status, disc, pack;
    private Button play, cancel;
    private final java.util.List<Button> imports = new java.util.ArrayList<>();
    private ProgressBar progress;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        model = LauncherModel.get(this);
        layout();
    }

    @Override protected void onStart() {
        super.onStart();
        model.listener = this;
        model.inspect();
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
    // A cropped orbital ring echoes the home-screen emblem on the primary card.
    private final class LibraryCard extends LinearLayout {
        private final Paint ring = new Paint(Paint.ANTI_ALIAS_FLAG);
        LibraryCard() {
            super(Halo3LauncherActivity.this);
            setWillNotDraw(false);
            setClipToOutline(true);
            ring.setStyle(Paint.Style.STROKE);
        }
        @Override protected void onSizeChanged(int w, int h, int oldW, int oldH) {
            super.onSizeChanged(w, h, oldW, oldH);
            ring.setShader(new LinearGradient(w - dp(142), 0, w, dp(72), 0x0073b3d0, 0x6082b8c5, Shader.TileMode.CLAMP));
        }
        @Override protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            canvas.save();
            canvas.rotate(-28, getWidth(), 0);
            ring.setStrokeWidth(dp(8));
            canvas.drawOval(getWidth() - dp(148), -dp(50), getWidth() + dp(66), dp(48), ring);
            ring.setStrokeWidth(dp(1));
            canvas.drawOval(getWidth() - dp(139), -dp(43), getWidth() + dp(57), dp(41), ring);
            canvas.restore();
        }
    }

    private LinearLayout card(LinearLayout parent, boolean hero) {
        LinearLayout box = hero ? new LibraryCard() : column();
        box.setOrientation(LinearLayout.VERTICAL);
        pad(box, compact ? 12 : 20, compact ? 10 : 18);
        box.setBackground(shape(hero ? 0xff243a49 : 0xff1a2834, hero ? 0xff152330 : 0xff16212a, 16,
                hero ? 0xff4d6878 : 0xff344651));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.bottomMargin = dp(compact ? 8 : 12);
        parent.addView(box, lp);
        return box;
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
        int normal = accented ? GOLD : 0xff273946;
        StateListDrawable states = new StateListDrawable();
        states.addState(new int[]{android.R.attr.state_focused}, shape(normal, normal, 9, CYAN));
        states.addState(new int[0], shape(normal, normal, 9, accented ? 0 : LINE));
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
        imports.clear();
        ScrollView scroll = new ScrollView(this);
        LinearLayout content = column();
        pad(content, compact ? 12 : 20, 20);
        scroll.addView(content);
        LinearLayout hero = card(content, true);
        label(hero, "HALO 3   /   RELOADED", 22, TEXT);
        status = label(hero, "", 15, CYAN);
        progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(1000);
        hero.addView(progress);
        play = action(hero, "Play", true, () -> {
            if (model.ready()) startActivity(new Intent(this, Halo3GameActivity.class)
                    .putExtra("shaderPack", model.pack().getAbsolutePath())
                    .putExtra("userData", model.root.getAbsolutePath()));
        });
        cancel = action(hero, "Cancel import", false, () -> model.cancelled = true);

        LinearLayout library = card(content, false);
        disc = label(library, "", 18, TEXT);
        label(library, "Choose your Halo 3 Xbox 360 disc image or the folder containing maps and default.xex.", 14, MUTED);
        LinearLayout row = new LinearLayout(this);
        library.addView(row);
        imports.add(action(row, "Disc image", false, () -> pick(LauncherModel.ISO)));
        imports.add(action(row, "Disc folder", false, () -> pick(LauncherModel.TREE)));
        imports.add(action(library, "Add ODST Disc 2 maps", false, () -> pick(LauncherModel.ODST)));

        LinearLayout shaders = card(content, false);
        pack = label(shaders, "", 18, TEXT);
        label(shaders, "Select halo3_shaders.pack from the shaders folder of your Reloaded installation.", 14, MUTED);
        imports.add(action(shaders, "Import Vulkan shaders", false, () -> pick(LauncherModel.PACK)));
        label(content, "Connect a gamepad before playing. Keep this screen open during imports.", 14, MUTED);
        setContentView(scroll);
        changed();
    }

    @Override public void changed() {
        disc.setText(model.discReady ? "Game files installed" : "Game files");
        pack.setText(model.packReady ? "Vulkan shaders installed" : "Vulkan shaders");
        status.setText(model.message);
        play.setEnabled(model.ready());
        play.setAlpha(model.ready() ? 1f : .5f);
        progress.setVisibility(model.busy ? View.VISIBLE : View.GONE);
        progress.setIndeterminate(model.fraction < 0);
        if (model.fraction >= 0) progress.setProgress(model.fraction);
        cancel.setVisibility(model.importing ? View.VISIBLE : View.GONE);
        for (Button button : imports) button.setEnabled(!model.busy && model.root != null);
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
        if (result == RESULT_OK && intent != null && intent.getData() != null)
            model.run(kind, intent.getData());
    }
}
