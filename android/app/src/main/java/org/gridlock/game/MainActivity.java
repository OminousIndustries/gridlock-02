package org.gridlock.game;

import android.app.Activity;
import android.graphics.SurfaceTexture;
import android.os.Bundle;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.TextureView;
import android.view.View;
import android.view.WindowManager;
import android.widget.Toast;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.util.concurrent.LinkedBlockingQueue;

public final class MainActivity extends Activity implements TextureView.SurfaceTextureListener {
    static { System.loadLibrary("gridlock"); }
    private static native int attach(Surface window, boolean vulkan, boolean benchmark);
    private boolean vulkan, benchmark;
    private volatile boolean quitRequested;
    private static int activeBackend;
    private static native void detach();
    private static native void init(String folder, byte[] font);
    private static native int frame();
    private static native void suspendGame(boolean paused);
    private static native void touch(int action, int id, float x, float y);
    private static native void key(int source, boolean down);

    private TextureView view;
    private final LinkedBlockingQueue<Runnable> events = new LinkedBlockingQueue<>();
    private boolean running, connected, stopping;
    private volatile boolean acceptingInput;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        String test = getIntent().getStringExtra("gridlock_benchmark");
        if (activeBackend != 0) {
            startGame(activeBackend == 2);
        } else if (("gles".equals(test) || "vulkan".equals(test)) &&
                   (getApplicationInfo().flags & android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE) != 0) {
            benchmark = true;
            startGame("vulkan".equals(test));
        } else {
            chooseRenderer();
        }
    }

    private void chooseRenderer() {
        if (BuildConfig.BUILD_TYPE.equals("portable")) {
            startGame(false);
            return;
        }
        boolean supported = android.system.Os.sysconf(android.system.OsConstants._SC_PAGESIZE) == 4096 &&
            getPackageManager().hasSystemFeature("android.hardware.vulkan.version", 0x00401000);
        android.app.AlertDialog.Builder dialog = new android.app.AlertDialog.Builder(this)
            .setTitle("GRIDLOCK ’02   /   Graphics")
            .setMessage(supported
                ? "OpenGL ES is recommended. Vulkan uses ANGLE. To switch, quit from the game menu and reopen the app."
                : "This device will use OpenGL ES. The bundled Vulkan driver needs Vulkan 1.1 and 4 KB memory pages.")
            .setPositiveButton("Play · OpenGL ES", (d, i) -> startGame(false))
            .setOnCancelListener(d -> finish());
        if (supported) dialog.setNegativeButton("Vulkan · ANGLE", (d, i) -> startGame(true));
        dialog.show();
    }

    private void startGame(boolean useVulkan) {
        vulkan = useVulkan;
        view = new TextureView(this);
        view.setSurfaceTextureListener(this);
        view.setOnTouchListener(this::sendTouch);
        setContentView(view);
        onWindowFocusChanged(true);
        new Thread(null, this::render, "GridLock", 16L << 20).start();
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused && view != null) view.setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN |
            View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
            View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    }

    private void render() {
        try {
            while (!stopping) {
                if (!running || !connected) {
                    events.take().run();
                    continue;
                }
                Runnable event;
                while ((event = events.poll()) != null) event.run();
                if (stopping || !running || !connected) continue;
                int status = frame();
                if (status != 0) {
                    running = false;
                    if (status < 0) throw new IllegalStateException("Graphics surface lost");
                    quitRequested = true;
                    runOnUiThread(this::finish);
                }
            }
        } catch (Exception e) {
            android.util.Log.e("GridLock", "Render thread stopped", e);
            runOnUiThread(() -> {
                Toast.makeText(this, e.toString(), Toast.LENGTH_LONG).show();
                finish();
            });
        } finally {
            acceptingInput = false;
            suspendGame(true);
            detach();
            // The renderer owns global GPU resources for the entire game session.
            // Release the process only after an explicit Quit and the final save.
            if (quitRequested) android.os.Process.killProcess(android.os.Process.myPid());
        }
    }

    private byte[] font() {
        try (InputStream file = getAssets().open("game.ttf")) {
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            byte[] block = new byte[16384];
            int n;
            while ((n = file.read(block)) > 0) bytes.write(block, 0, n);
            return bytes.toByteArray();
        } catch (Exception e) { throw new IllegalStateException(e); }
    }

    private void bind(SurfaceTexture texture, int width, int height) {
        // Android may restore the TextureView at its full size after Home.
        // Keep the swapchain at that same size. Scale only the 3D scene.
        texture.setDefaultBufferSize(width, height);
        Surface output = new Surface(texture);
        events.add(() -> {
            try {
                int driver = attach(output, vulkan, benchmark);
                if (driver == 0) throw new IllegalStateException("Graphics surface unavailable");
                if (vulkan && driver != 2) {
                    if (benchmark) throw new IllegalStateException("Vulkan benchmark unavailable");
                    runOnUiThread(() -> Toast.makeText(this, "Vulkan unavailable. Using OpenGL ES.", Toast.LENGTH_LONG).show());
                    vulkan = false;
                }
                if (activeBackend == 0) init(getFilesDir().getAbsolutePath(), font());
                activeBackend = driver;
                connected = true;
                acceptingInput = !benchmark;
                suspendGame(!running);
            } finally { output.release(); }
        });
    }
    @Override public void onSurfaceTextureAvailable(SurfaceTexture t, int w, int h) { bind(t,w,h); }
    @Override public void onSurfaceTextureSizeChanged(SurfaceTexture t, int w, int h) { bind(t,w,h); }
    @Override public void onSurfaceTextureUpdated(SurfaceTexture t) {}
    @Override public boolean onSurfaceTextureDestroyed(SurfaceTexture t) {
        acceptingInput = false;
        events.add(() -> {
            connected = false;
            detach();
            t.release();
        });
        return false;
    }
    @Override protected void onResume() {
        super.onResume();
        events.add(() -> running = true);
        // Some phones keep the SurfaceTexture alive without a size callback.
        if (view != null && view.isAvailable())
            bind(view.getSurfaceTexture(), view.getWidth(), view.getHeight());
    }
    @Override protected void onPause() {
        acceptingInput = false;
        events.add(() -> {
            running = false;
            suspendGame(true);
            connected = false;
            detach();
        });
        super.onPause();
    }
    @Override protected void onDestroy() {
        events.add(() -> stopping = true);
        super.onDestroy();
    }

    private boolean sendTouch(View v, MotionEvent event) {
        if (!acceptingInput) return true;
        int action = event.getActionMasked();
        for (int i = 0; i < event.getPointerCount(); i++) {
            if (action != MotionEvent.ACTION_MOVE && i != event.getActionIndex()) continue;
            int id = event.getPointerId(i);
            float x = event.getX(i) / v.getWidth(), y = event.getY(i) / v.getHeight();
            int type = action == MotionEvent.ACTION_POINTER_DOWN ? 0 :
                       action == MotionEvent.ACTION_POINTER_UP ? 1 : action;
            events.add(() -> touch(type,id,x,y));
        }
        return true;
    }
    @Override public void onBackPressed() {
        events.add(() -> { key(53,true); key(53,false); });
    }
    private static final int[] LETTERS = {0,11,8,2,14,3,5,4,34,38,40,37,46,45,31,35,12,15,1,17,32,9,13,7,16,6};
    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        int code = e.getKeyCode();
        int source;
        if (code >= KeyEvent.KEYCODE_A && code <= KeyEvent.KEYCODE_Z)
            source = LETTERS[code-KeyEvent.KEYCODE_A];
        else switch(code) {
            case KeyEvent.KEYCODE_DPAD_UP: source=126; break;
            case KeyEvent.KEYCODE_DPAD_DOWN: source=125; break;
            case KeyEvent.KEYCODE_DPAD_LEFT: source=123; break;
            case KeyEvent.KEYCODE_DPAD_RIGHT: source=124; break;
            case KeyEvent.KEYCODE_SPACE: case KeyEvent.KEYCODE_BUTTON_A: source=49; break;
            case KeyEvent.KEYCODE_ESCAPE: case KeyEvent.KEYCODE_BUTTON_START: source=53; break;
            case KeyEvent.KEYCODE_ENTER: case KeyEvent.KEYCODE_DPAD_CENTER: source=36; break;
            case KeyEvent.KEYCODE_SHIFT_LEFT: source=128; break;
            case KeyEvent.KEYCODE_CTRL_LEFT: source=129; break;
            case KeyEvent.KEYCODE_TAB: source=48; break;
            default: return super.dispatchKeyEvent(e);
        }
        boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
        if (e.getRepeatCount()==0 && acceptingInput) events.add(() -> key(source,down));
        return true;
    }
}
