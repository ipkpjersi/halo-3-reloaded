package io.github.madebyjordan.halo3reloaded;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;

import java.util.function.Consumer;

import io.github.madebyjordan.halo3reloaded.TouchPad.Control;
import io.github.madebyjordan.halo3reloaded.TouchPad.Key;

final class TouchPadView extends View {
    private final TouchPad pad;
    private final Consumer<Boolean> send;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final float density;
    boolean editing;
    int opacity;
    private Control drag;
    private int finger;
    private float offsetX, offsetY, fromX, fromY;

    TouchPadView(Context context, TouchPad pad, Consumer<Boolean> send) {
        super(context);
        this.pad = pad;
        this.send = send;
        density = getResources().getDisplayMetrics().density;
        paint.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        paint.setTextAlign(Paint.Align.CENTER);
        setContentDescription("Touch gamepad");
    }

    void cancelTouches() {
        drag = null;
        pad.clear();
        invalidate();
    }

    @Override protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        if (getWidth() > 0) arrange();
    }

    @Override protected void onSizeChanged(int w, int h, int oldW, int oldH) {
        super.onSizeChanged(w, h, oldW, oldH);
        arrange();
    }

    void arrange() {
        cancelTouches();
        send.accept(true);
        // A scaled preview keeps the editor toolbar out of the playable area.
        float toolbar = editing ? 54 * density : 0;
        float inset = getHeight() == 0 ? 0 : toolbar * getWidth() / getHeight() * .5f;
        pad.layout(inset, toolbar, getWidth() - 2 * inset, getHeight() - toolbar);
        invalidate();
    }

    private boolean overlap() {
        for (Control c : pad.controls) {
            if (c == drag) continue;
            float dx = c.x - drag.x, dy = c.y - drag.y, min = c.radius + drag.radius;
            if (dx * dx + dy * dy < min * min) return true;
        }
        return false;
    }

    private void edit(MotionEvent event) {
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            drag = pad.hit(event.getX(), event.getY());
            if (drag == null) return;
            finger = event.getPointerId(0);
            fromX = drag.customX;
            fromY = drag.customY;
            offsetX = drag.x - event.getX();
            offsetY = drag.y - event.getY();
        }
        if (drag == null) return;
        int i = event.findPointerIndex(finger);
        if (action == MotionEvent.ACTION_MOVE && i >= 0)
            pad.place(drag, event.getX(i) + offsetX, event.getY(i) + offsetY);
        if (action == MotionEvent.ACTION_CANCEL || ((action == MotionEvent.ACTION_UP ||
                action == MotionEvent.ACTION_POINTER_UP) && i == event.getActionIndex())) {
            if (action == MotionEvent.ACTION_CANCEL || overlap()) {
                drag.customX = fromX;
                drag.customY = fromY;
                arrange();
            }
            drag = null;
        }
    }

    @Override public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        int index = event.getActionIndex();
        if (editing) {
            edit(event);
        } else if (action == MotionEvent.ACTION_CANCEL) {
            cancelTouches();
            send.accept(false);
        } else {
            if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN)
                pad.down(event.getPointerId(index), event.getX(index), event.getY(index));
            else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP)
                pad.up(event.getPointerId(index));
            else if (action == MotionEvent.ACTION_MOVE)
                for (int i = 0; i < event.getPointerCount(); ++i)
                    pad.move(event.getPointerId(i), event.getX(i), event.getY(i));
            send.accept(true);
        }
        invalidate();
        return true;
    }

    private void color(int rgb, int alpha) {
        paint.setColor(rgb);
        paint.setAlpha(alpha * (editing ? 100 : opacity) / 100);
    }

    private void disk(Canvas canvas, float x, float y, float r, int color, int alpha) {
        paint.setStyle(Paint.Style.FILL);
        color(color, alpha);
        canvas.drawCircle(x, y, r, paint);
    }

    private void label(Canvas canvas, String text, float x, float y, float size, int tint) {
        paint.setStyle(Paint.Style.FILL);
        paint.setTextSize(size);
        color(tint, 255);
        canvas.drawText(text, x, y - (paint.ascent() + paint.descent()) * .5f, paint);
    }

    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        if (editing) {
            label(canvas, "Drag controls to move", getWidth() * .22f, 26 * density, 14 * density, 0xffc6eafb);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(density);
            color(0xff9ddcef, 125);
            canvas.drawRect(pad.left, pad.top, pad.left + pad.width, pad.top + pad.height, paint);
        }
        for (Control c : pad.controls) {
            float x = c.x, y = c.y, r = c.radius;
            boolean hot = c.held() || drag == c;
            int edge = hot ? 0xff8ee9ff : 0xffd5e9f4;
            if (drag == c && overlap()) edge = 0xffff7c69;
            disk(canvas, x, y, r, hot ? 0xff176486 : 0xff0b1b29, hot ? 225 : 155);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(density * (hot ? 2.5f : 1.4f));
            color(edge, hot ? 255 : 195);
            canvas.drawCircle(x, y, r, paint);
            if (c.key == Key.MOVE || c.key == Key.LOOK) {
                float cx = x + c.dx * r * .63f, cy = y - c.dy * r * .63f;
                disk(canvas, cx, cy, r * .39f, edge, hot ? 230 : 135);
                if (!hot) label(canvas, c.key == Key.MOVE ? "L" : "R", x, y, r * .37f, 0xffffffff);
            } else if (c.key == Key.DPAD) {
                paint.setStyle(Paint.Style.FILL);
                for (int i = 0; i < 4; ++i) {
                    canvas.save();
                    canvas.rotate(90 * i, x, y);
                    color(edge, 235);
                    canvas.drawRoundRect(x - .18f*r, y - .82f*r, x + .18f*r, y - .19f*r, r*.06f, r*.06f, paint);
                    canvas.restore();
                }
            } else {
                int tint = 0xffffffff;
                String text = c.key.name();
                switch (c.key) {
                    case A: tint = 0xffa8f7a9; break;
                    case B: tint = 0xffffa092; break;
                    case X: tint = 0xff8edaff; break;
                    case Y: tint = 0xffffdf85; break;
                    case BACK: text = "View"; break;
                    case GUIDE: text = "Guide"; break;
                    case START: text = "Menu"; break;
                    default: break;
                }
                label(canvas, text, x, y, r * (text.length() > 2 ? .57f : text.length() > 1 ? .75f : .98f), tint);
            }
        }
    }
}
