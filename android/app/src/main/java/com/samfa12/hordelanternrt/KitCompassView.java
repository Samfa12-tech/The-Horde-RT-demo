package com.samfa12.hordelanternrt;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.view.View;

/** Passive presentation of the canonical 8 by 8 compass sheet. */
final class KitCompassView extends View {
    private static final int TILE = 128;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Rect source = new Rect();
    private final Rect destination = new Rect();
    private Bitmap sheet;
    private int frame;
    private boolean frameQueued;
    private final Runnable sampleHeading = new Runnable() {
        @Override public void run() {
            frameQueued = false;
            if (!isShown() || getWindowToken() == null) return;
            try { setFrame((ProbeBridge.getKitCompassState() >>> 2) & 63); }
            catch (RuntimeException | LinkageError unavailable) { return; }
            queueFrame();
        }
    };

    KitCompassView(Context context) {
        super(context);
        setClickable(false);
        setFocusable(false);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }

    void setFrame(int next) {
        if (next < 0 || next > 63 || next == frame) return;
        frame = next;
        invalidate();
    }

    int frame() { return frame; }

    private void queueFrame() {
        if (frameQueued || !isShown() || getWindowToken() == null) return;
        frameQueued = true;
        postOnAnimation(sampleHeading);
    }

    private void stopFrames() {
        removeCallbacks(sampleHeading);
        frameQueued = false;
    }

    @Override protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        queueFrame();
    }

    @Override protected void onDetachedFromWindow() {
        stopFrames();
        super.onDetachedFromWindow();
    }

    @Override protected void onVisibilityChanged(View changedView, int visibility) {
        super.onVisibilityChanged(changedView, visibility);
        if (visibility == VISIBLE) queueFrame(); else stopFrames();
    }

    @Override protected void onWindowVisibilityChanged(int visibility) {
        super.onWindowVisibilityChanged(visibility);
        if (visibility == VISIBLE) queueFrame(); else stopFrames();
    }

    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        if (sheet == null) {
            BitmapFactory.Options options = new BitmapFactory.Options();
            options.inScaled = false;
            sheet = BitmapFactory.decodeResource(getResources(), R.drawable.kit_compass, options);
        }
        if (sheet == null || sheet.getWidth() != TILE * 8 || sheet.getHeight() != TILE * 8) return;
        final int column = frame % 8, row = frame / 8;
        source.set(column * TILE, row * TILE, (column + 1) * TILE, (row + 1) * TILE);
        destination.set(0, 0, getWidth(), getHeight());
        canvas.drawBitmap(sheet, source, destination, paint);
    }
}
