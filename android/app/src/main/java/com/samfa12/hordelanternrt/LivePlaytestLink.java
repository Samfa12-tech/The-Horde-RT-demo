package com.samfa12.hordelanternrt;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.os.FileObserver;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.view.PixelCopy;
import android.view.SurfaceView;
import android.view.View;
import android.widget.FrameLayout;

import org.json.JSONObject;
import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;

/** On-demand USB playtest observation. Requests and two response files stay in the app's private cache. */
final class LivePlaytestLink implements AutoCloseable {
    private final File directory;
    private final SurfaceView surface;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final FileObserver requests;
    private boolean closed, busy;

    LivePlaytestLink(SurfaceView view) {
        surface = view;
        directory = new File(view.getContext().getCacheDir(), "live-playtest");
        if (!directory.isDirectory() && !directory.mkdir()) throw new IllegalStateException("Playtest cache unavailable");
        requests = new FileObserver(directory.getAbsolutePath(), FileObserver.CREATE) {
            @Override public void onEvent(int event, String name) {
                if (name != null && name.matches("request-[a-f0-9]{32}")) {
                    new File(directory,name).delete();
                    main.post(() -> capture(name.substring(8)));
                }
            }
        };
        requests.startWatching();
    }

    private void write(String name, byte[] bytes) throws java.io.IOException {
        File tmp = new File(directory,name+".tmp");
        try (FileOutputStream out = new FileOutputStream(tmp)) { out.write(bytes); }
        if (!tmp.renameTo(new File(directory,name))) throw new java.io.IOException("Playtest cache write failed");
    }

    private void status(String id, JSONObject values) {
        try {
            values.put("request",id);
            write("frame.json",values.toString().getBytes(StandardCharsets.UTF_8));
        } catch (Exception unavailable) { android.util.Log.w("HordePlaytest","Could not write observation",unavailable); }
    }

    private void capture(String id) {
        if (closed || busy) return;
        if (!surface.hasWindowFocus() || !surface.isShown() || !surface.getHolder().getSurface().isValid()
                || !(surface.getParent() instanceof FrameLayout)) {
            status(id, error("The game surface is unavailable or another window has focus."));
            return;
        }
        FrameLayout root=(FrameLayout)surface.getParent();
        if (root.getWidth()<=0 || root.getHeight()<=0 || surface.getWidth()<=0 || surface.getHeight()<=0) return;
        float scale=Math.min(1f, 1152f/Math.max(root.getWidth(),root.getHeight()));
        Bitmap pixels=Bitmap.createBitmap(Math.max(1,Math.round(surface.getWidth()*scale)),
                Math.max(1,Math.round(surface.getHeight()*scale)),Bitmap.Config.ARGB_8888);
        Rect location=new Rect(surface.getLeft(),surface.getTop(),surface.getRight(),surface.getBottom());
        final int width=root.getWidth(),height=root.getHeight();
        long started=SystemClock.elapsedRealtime();
        busy=true;
        try {
            PixelCopy.request(surface,pixels,result -> {
                try {
                    if (closed) return;
                    if (result!=PixelCopy.SUCCESS || !surface.hasWindowFocus() || width!=root.getWidth()
                            || height!=root.getHeight() || location.width()!=surface.getWidth()
                            || location.height()!=surface.getHeight()) {
                        status(id,error("Game frame changed size or became unavailable."));
                        return;
                    }
                    Bitmap image=Bitmap.createBitmap(Math.max(1,Math.round(width*scale)),Math.max(1,Math.round(height*scale)),
                            Bitmap.Config.ARGB_8888);
                    byte[] jpeg;
                    try {
                        Canvas canvas=new Canvas(image);
                        canvas.drawColor(0xff050403);
                        canvas.scale(scale,scale);
                        canvas.drawBitmap(pixels,null,location,new Paint(Paint.FILTER_BITMAP_FLAG));
                        for (int i=root.indexOfChild(surface)+1;i<root.getChildCount();i++) {
                            View child=root.getChildAt(i);
                            if (child.getVisibility()!=View.VISIBLE || child.getAlpha()<=0) continue;
                            int saved=canvas.save();
                            canvas.translate(child.getLeft(),child.getTop());
                            canvas.concat(child.getMatrix());
                            if (child.getAlpha()<1) canvas.saveLayerAlpha(0,0,child.getWidth(),child.getHeight(),
                                    Math.round(255*child.getAlpha()));
                            canvas.clipRect(0,0,child.getWidth(),child.getHeight());
                            child.draw(canvas);
                            canvas.restoreToCount(saved);
                        }
                        java.io.ByteArrayOutputStream encoded=new java.io.ByteArrayOutputStream();
                        if (!image.compress(Bitmap.CompressFormat.JPEG,86,encoded)) throw new java.io.IOException("JPEG encode");
                        jpeg=encoded.toByteArray();
                        write("frame.jpg",jpeg);
                    } finally { image.recycle(); }
                    JSONObject report=new JSONObject(ProbeBridge.getJsonReport());
                    JSONObject metadata=new JSONObject();
                    metadata.put("jpeg_digest",android.util.Base64.encodeToString(
                            java.security.MessageDigest.getInstance("SHA-256").digest(jpeg),android.util.Base64.NO_WRAP));
                    metadata.put("gpu",report.optString("gpuName"));
                    metadata.put("backend",report.optString("executionBackend"));
                    JSONObject evidence=report.optJSONObject("rtFrameEvidence");
                    JSONObject frame=evidence==null?null:evidence.optJSONObject("completedFrame");
                    if (frame!=null) {
                        JSONObject latest=new JSONObject();
                        for (String key:new String[]{"identity","submittedDimensions","presentation","gpu"})
                            latest.put(key,frame.opt(key));
                        JSONObject stages=frame.optJSONObject("stages");
                        if (stages!=null) {
                            latest.put("character_skin_cpu_ms",stages.opt("characterSkinCpuMs"));
                            latest.put("frame_cycle_cpu_ms",stages.opt("wholeFrameCycleCpuMs"));
                        }
                        // The capability report is periodic. Its own serial identifies this sample.
                        metadata.put("last_reported_frame",latest);
                    }
                    metadata.put("internal_render_resolution",report.opt("internalRenderResolution"));
                    long[] dialogue=ProbeBridge.getChapterDialogueState();
                    if (dialogue!=null && dialogue.length>0) metadata.put("dialogue_line_id",dialogue[0]);
                    float gpu=ProbeBridge.getRtGpuFrameTimeMilliseconds();
                    metadata.put("latest_gpu_ms",Float.isFinite(gpu)&&gpu>0?gpu:JSONObject.NULL);
                    metadata.put("capture_start_ms",started);
                    metadata.put("capture_end_ms",SystemClock.elapsedRealtime());
                    metadata.put("surface_view_width",location.width());
                    metadata.put("surface_view_height",location.height());
                    status(id,metadata);
                } catch (Exception unavailable) { status(id,error("Could not capture the game view.")); }
                finally { pixels.recycle(); busy=false; }
            },main);
        } catch (RuntimeException unavailable) {
            pixels.recycle(); busy=false;status(id,error("Game surface is not ready."));
        }
    }
    private static JSONObject error(String message) {
        JSONObject value=new JSONObject();
        try { value.put("error",message); } catch (org.json.JSONException ignored) { }
        return value;
    }
    @Override public void close() {
        closed=true;
        requests.stopWatching();
        main.removeCallbacksAndMessages(null);
        new File(directory,"frame.jpg").delete();
        new File(directory,"frame.json").delete();
    }
}
