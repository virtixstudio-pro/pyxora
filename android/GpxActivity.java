// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
package com.virtix.gpxgame;
import android.app.Activity;
import android.app.ActivityManager;
import android.content.ContentValues;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.*;
import android.media.*;
import android.net.Uri;
import android.opengl.EGL14;
import android.opengl.EGLConfig;
import android.opengl.EGLContext;
import android.opengl.EGLDisplay;
import android.opengl.EGLSurface;
import static android.opengl.GLES20.*;
import android.os.Build;
import android.os.BatteryManager;
import android.os.Bundle;
import android.os.Environment;
import android.provider.MediaStore;
import android.view.*;
import java.io.*;
public class GpxActivity extends Activity implements SurfaceHolder.Callback {
  static { System.loadLibrary("c++_shared"); System.loadLibrary("pyxora"); }
  native void nativeRun();
  static native void nativeTouch(int a, float x, float y);
  static native void nativeTouchId(int id, int action, float x, float y);
  static native void nativeKey(int k, boolean down);
  static native void nativeQuit();
  static native void nativeImportResult(int status, String text);
  static native void nativeImportData(int status, byte[] data);
  SurfaceView sv; SurfaceHolder holder; Bitmap bmp; int[] buf; int cw, ch; boolean started;
  java.nio.ByteBuffer fb;
  Rect dst = new Rect();
  final Paint filterPaint = new Paint(Paint.FILTER_BITMAP_FLAG);
  SharedPreferences prefs;
  volatile boolean volCursor = true;
  volatile int maxFps = 60, audioRoute = 0;
  volatile boolean vsync = true;
  @Override protected void onCreate(Bundle b) {
    super.onCreate(b);
    prefs = getSharedPreferences("pyxora", MODE_PRIVATE);
    volCursor = prefs.getBoolean("vol_cursor", true);
    if (Build.VERSION.SDK_INT < 29 &&
        checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED)
      requestPermissions(new String[]{android.Manifest.permission.WRITE_EXTERNAL_STORAGE}, 1);
    sv = new SurfaceView(this); setContentView(sv);
    hideBars();
    holder = sv.getHolder(); holder.addCallback(this);
    sv.setOnTouchListener((v, e) -> {
      if (dst.width() > 0) {
        float scx = (float) cw / dst.width(), scy = (float) ch / dst.height();
        int masked = e.getActionMasked();
        if (masked == MotionEvent.ACTION_MOVE) {
          for (int i = 0; i < e.getPointerCount(); ++i)
            nativeTouchId(e.getPointerId(i), 2, (e.getX(i) - dst.left) * scx, (e.getY(i) - dst.top) * scy);
        } else if (masked == MotionEvent.ACTION_DOWN || masked == MotionEvent.ACTION_POINTER_DOWN) {
          int i = e.getActionIndex();
          nativeTouchId(e.getPointerId(i), 0, (e.getX(i) - dst.left) * scx, (e.getY(i) - dst.top) * scy);
        } else if (masked == MotionEvent.ACTION_UP || masked == MotionEvent.ACTION_POINTER_UP) {
          int i = e.getActionIndex();
          nativeTouchId(e.getPointerId(i), 1, (e.getX(i) - dst.left) * scx, (e.getY(i) - dst.top) * scy);
        } else if (masked == MotionEvent.ACTION_CANCEL) {
          for (int i = 0; i < e.getPointerCount(); ++i)
            nativeTouchId(e.getPointerId(i), 1, (e.getX(i) - dst.left) * scx, (e.getY(i) - dst.top) * scy);
        }
      }
      return true; });
  }
  // Mesures reelles : temperature batterie (C), niveau (%), courant (mA),
  // tension (V), puissance (W). -1 si la valeur n'est pas fournie.
  float[] getDeviceStats() {
    float[] r = new float[]{-1f, -1f, -1f, 0f, -1f, -1f, -1f};
    try {
      Intent it = registerReceiver(null, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
      if (it != null) {
        int temp = it.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, -1);
        if (temp > -100 && temp < 1200) r[0] = temp / 10f;
        int level = it.getIntExtra(BatteryManager.EXTRA_LEVEL, -1);
        int scale = it.getIntExtra(BatteryManager.EXTRA_SCALE, -1);
        if (level >= 0 && scale > 0) r[2] = 100f * level / scale;
        int volt = it.getIntExtra(BatteryManager.EXTRA_VOLTAGE, -1);
        if (volt > 0) r[4] = volt / 1000f;
      }
      if (Build.VERSION.SDK_INT >= 21) {
        BatteryManager bm = (BatteryManager) getSystemService(BATTERY_SERVICE);
        if (bm != null) {
          int cur = bm.getIntProperty(BatteryManager.BATTERY_PROPERTY_CURRENT_NOW);
          if (cur != Integer.MIN_VALUE && cur != 0) r[3] = cur / 1000f;
        }
      }
    } catch (Exception ignored) {}
    if (r[3] != 0f && r[4] > 0f) r[5] = Math.abs(r[3]) * r[4] / 1000f;
    try {
      ActivityManager am = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
      if (am != null) {
        ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo();
        am.getMemoryInfo(mi);
        if (mi.totalMem > 0) r[6] = mi.totalMem / (1024f * 1024f);
      }
    } catch (Exception ignored) {}
    return r;
  }
  boolean getVolCursor() { return volCursor; }
  void setVolCursor(boolean on) {
    volCursor = on;
    prefs.edit().putBoolean("vol_cursor", on).apply();
  }
  String getFilesDirPath() { return getFilesDir().getAbsolutePath(); }
  byte[] readFile(String name) {
    InputStream in = null;
    try {
      try { in = getAssets().open(name); } catch (IOException ex) {
        String n = name.startsWith("assets/") ? name.substring(7) : name;
        try { in = getAssets().open(n); } catch (IOException ex2) {
          File f = new File(name);
          if (!f.isAbsolute()) f = new File(getFilesDir(), n);
          if (f.exists()) in = new FileInputStream(f);
        }
      }
      if (in == null) return null;
      ByteArrayOutputStream out = new ByteArrayOutputStream();
      byte[] tmp = new byte[8192];
      int r;
      while ((r = in.read(tmp)) > 0) out.write(tmp, 0, r);
      return out.toByteArray();
    } catch (Exception ex) {
      return null;
    } finally {
      if (in != null) { try { in.close(); } catch (Exception ignored) {} }
    }
  }
  boolean writeFile(String name, byte[] data) {
    try {
      File f = new File(name);
      if (!f.isAbsolute()) f = new File(getFilesDir(), name);
      File parent = f.getParentFile();
      if (parent != null) parent.mkdirs();
      File tmp = new File(f.getAbsolutePath() + ".tmp");
      FileOutputStream out = new FileOutputStream(tmp);
      try {
        out.write(data);
        out.flush();
        try { out.getFD().sync(); } catch (Exception ignored) {}
      } finally {
        out.close();
      }
      if (!tmp.renameTo(f)) {
        tmp.delete();
        return false;
      }
      return true;
    } catch (Exception ex) {
      return false;
    }
  }
  String mimeType(String name) {
    String l = name.toLowerCase();
    if (l.endsWith(".apk")) return "application/vnd.android.package-archive";
    if (l.endsWith(".txt")) return "text/plain";
    return "application/octet-stream";
  }
  static class DownloadSaver {
    static boolean save(Activity a, String name, String mime, byte[] data) throws Exception {
      ContentValues v = new ContentValues();
      v.put(MediaStore.MediaColumns.DISPLAY_NAME, name);
      v.put(MediaStore.MediaColumns.MIME_TYPE, mime);
      v.put(MediaStore.MediaColumns.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS);
      Uri uri = a.getContentResolver().insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, v);
      if (uri == null) return false;
      OutputStream out = a.getContentResolver().openOutputStream(uri);
      if (out == null) return false;
      try { out.write(data); } finally { out.close(); }
      return true;
    }
  }
  boolean exportFile(String name, byte[] data) {
    try {
      if (Build.VERSION.SDK_INT >= 29) return DownloadSaver.save(this, name, mimeType(name), data);
      File dir;
      if (checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED)
        dir = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS);
      else
        dir = getExternalFilesDir(Environment.DIRECTORY_DOWNLOADS);
      if (dir == null) return false;
      dir.mkdirs();
      File f = new File(dir, name);
      FileOutputStream out = new FileOutputStream(f);
      try { out.write(data); } finally { out.close(); }
      return true;
    } catch (Exception ex) {
      return false;
    }
  }
  void openImport() {
    try {
      Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
      i.addCategory(Intent.CATEGORY_OPENABLE);
      i.setType("*/*");
      startActivityForResult(i, 42);
    } catch (Exception ex) {
      nativeImportResult(-1, null);
    }
  }
  @Override protected void onActivityResult(int req, int res, Intent data) {
    super.onActivityResult(req, res, data);
    if (req != 42) return;
    if (res != RESULT_OK || data == null || data.getData() == null) {
      nativeImportResult(-1, null);
      return;
    }
    InputStream in = null;
    try {
      in = getContentResolver().openInputStream(data.getData());
      if (in == null) { nativeImportResult(-1, null); return; }
      ByteArrayOutputStream out = new ByteArrayOutputStream();
      byte[] tmp = new byte[8192];
      int r, total = 0;
      while ((r = in.read(tmp)) > 0) {
        total += r;
        if (total > 128 * 1024 * 1024) { nativeImportResult(-1, null); return; }
        out.write(tmp, 0, r);
      }
      nativeImportData(1, out.toByteArray());
    } catch (Exception ex) {
      nativeImportResult(-1, null);
    } finally {
      if (in != null) { try { in.close(); } catch (Exception ignored) {} }
    }
  }
  void configureDisplay(int fps, boolean vs) {
    boolean changed = fps != maxFps || vs != vsync;
    maxFps = fps;
    vsync = vs;
    if (changed && glInit) {
      try { EGL14.eglSwapInterval(eD, vsync ? 1 : 0); } catch (Throwable ignored) {}
    }
  }
  void setAudioRoute(int route) { audioRoute = route; }
  AudioDeviceInfo preferredAudioDevice() {
    int route = audioRoute;
    if (route == 0 || Build.VERSION.SDK_INT < 23) return null;
    try {
      AudioManager am = (AudioManager) getSystemService(AUDIO_SERVICE);
      AudioDeviceInfo fallback = null;
      for (AudioDeviceInfo d : am.getDevices(AudioManager.GET_DEVICES_OUTPUTS)) {
        int t = d.getType();
        if (route == 1 && t == AudioDeviceInfo.TYPE_BUILTIN_SPEAKER) return d;
        if (route == 2 && (t == AudioDeviceInfo.TYPE_WIRED_HEADSET || t == AudioDeviceInfo.TYPE_WIRED_HEADPHONES))
          return d;
        if (t == AudioDeviceInfo.TYPE_BUILTIN_SPEAKER) fallback = d;
      }
      return route == 1 ? fallback : null;
    } catch (Exception ex) { return null; }
  }
  void playSound(final byte[] pcm, final int rate, final int channels, final float volume) {
    if (pcm == null || pcm.length == 0) return;
    new Thread(() -> {
      AudioTrack track = null;
      try {
        int mask = channels == 2 ? AudioFormat.CHANNEL_OUT_STEREO : AudioFormat.CHANNEL_OUT_MONO;
        int min = AudioTrack.getMinBufferSize(rate, mask, AudioFormat.ENCODING_PCM_16BIT);
        int size = Math.max(Math.max(min, pcm.length), 1024);
        track = new AudioTrack(AudioManager.STREAM_MUSIC, rate, mask, AudioFormat.ENCODING_PCM_16BIT, size, AudioTrack.MODE_STATIC);
        AudioDeviceInfo dev = preferredAudioDevice();
        if (dev != null && Build.VERSION.SDK_INT >= 23) track.setPreferredDevice(dev);
        track.write(pcm, 0, pcm.length);
        track.setVolume(Math.max(0f, Math.min(1f, volume)));
        track.play();
        int ms = (int) Math.ceil(pcm.length * 1000.0 / (2.0 * channels * rate)) + 80;
        Thread.sleep(ms);
      } catch (Exception ignored) {
      } finally {
        if (track != null) {
          try { track.stop(); } catch (Exception ignored) {}
          track.release();
        }
      }
    }).start();
  }
  void hideBars() {
    Window w = getWindow();
    w.setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN, WindowManager.LayoutParams.FLAG_FULLSCREEN);
    w.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
        | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
  }
  @Override public void onWindowFocusChanged(boolean has) { super.onWindowFocusChanged(has); if (has) hideBars(); }
  // Indices alignes sur enum class Key de pyxora.hpp.
  static int keyIndex(int kc) {
    switch (kc) {
      case KeyEvent.KEYCODE_DPAD_LEFT: return 0;
      case KeyEvent.KEYCODE_DPAD_RIGHT: return 1;
      case KeyEvent.KEYCODE_DPAD_UP: return 2;
      case KeyEvent.KEYCODE_DPAD_DOWN: return 3;
      case KeyEvent.KEYCODE_SPACE: return 4;
      case KeyEvent.KEYCODE_ESCAPE: return 5;
      case KeyEvent.KEYCODE_W: return 6;
      case KeyEvent.KEYCODE_A: return 7;
      case KeyEvent.KEYCODE_S: return 8;
      case KeyEvent.KEYCODE_D: return 9;
      case KeyEvent.KEYCODE_Z: case KeyEvent.KEYCODE_BUTTON_A: return 12;
      case KeyEvent.KEYCODE_X: case KeyEvent.KEYCODE_BUTTON_B: return 13;
      case KeyEvent.KEYCODE_ENTER: case KeyEvent.KEYCODE_DPAD_CENTER:
      case KeyEvent.KEYCODE_BUTTON_START: return 14;
      case KeyEvent.KEYCODE_E: return 15;
      case KeyEvent.KEYCODE_P: return 16;
      case KeyEvent.KEYCODE_R: return 17;
      default: return -1;
    }
  }
  @Override public boolean dispatchKeyEvent(KeyEvent e) {
    int kc = e.getKeyCode();
    if (volCursor && (kc == KeyEvent.KEYCODE_VOLUME_UP || kc == KeyEvent.KEYCODE_VOLUME_DOWN)) {
      int k = kc == KeyEvent.KEYCODE_VOLUME_UP ? 10 : 11;
      if (e.getAction() == KeyEvent.ACTION_DOWN) {
        if (e.getRepeatCount() == 0) nativeKey(k, true);
      } else if (e.getAction() == KeyEvent.ACTION_UP) {
        nativeKey(k, false);
      }
      return true;
    }
    int idx = keyIndex(kc);
    if (idx >= 0) {
      if (e.getAction() == KeyEvent.ACTION_DOWN) {
        if (e.getRepeatCount() == 0) nativeKey(idx, true);
      } else if (e.getAction() == KeyEvent.ACTION_UP) {
        nativeKey(idx, false);
      }
      return true;
    }
    return super.dispatchKeyEvent(e);
  }
  java.nio.ByteBuffer setup(int w, int h) {
    cw = w; ch = h;
    fb = java.nio.ByteBuffer.allocateDirect(w * h * 4).order(java.nio.ByteOrder.nativeOrder());
    return fb;
  }
  void frameSoft() {
    if (buf == null) {
      buf = new int[cw * ch];
      bmp = Bitmap.createBitmap(cw, ch, Bitmap.Config.ARGB_8888);
    }
    Canvas c = holder.lockCanvas(); if (c == null) return;
    fb.position(0);
    fb.asIntBuffer().get(buf);
    bmp.setPixels(buf, 0, cw, 0, 0, cw, ch);
    int W = c.getWidth(), H = c.getHeight();
    float s = Math.min((float) W / cw, (float) H / ch);
    int dw = (int) (cw * s), dh = (int) (ch * s);
    dst.set((W - dw) / 2, (H - dh) / 2, (W + dw) / 2, (H + dh) / 2);
    c.drawColor(Color.BLACK); c.drawBitmap(bmp, null, dst, filterPaint);
    holder.unlockCanvasAndPost(c);
  }
  public void surfaceCreated(SurfaceHolder h) { if (!started) { started = true; new Thread(() -> nativeRun()).start(); } }
  public void surfaceChanged(SurfaceHolder h, int f, int w, int hh) {}
  public void surfaceDestroyed(SurfaceHolder h) {}
  @Override protected void onDestroy() { nativeQuit(); super.onDestroy(); }
  boolean glInit, glFail, glEver; EGLDisplay eD; EGLSurface eS; EGLContext eC; int glTex; java.nio.FloatBuffer qv;
  int glPr, glBackend = 2, glEpoch = 0;
  int sh(int t, String s) { int h = glCreateShader(t); glShaderSource(h, s); glCompileShader(h); return h; }
  void killGL() {
    try { EGL14.eglMakeCurrent(eD, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT);
      if (eS != null) EGL14.eglDestroySurface(eD, eS); if (eC != null) EGL14.eglDestroyContext(eD, eC); } catch (Throwable t) {}
    eS = null; eC = null;
  }
  boolean tryGL(int version) {
    int rend = version >= 3 ? 0x40 : EGL14.EGL_OPENGL_ES2_BIT;
    int depth = version >= 3 ? 24 : 16;
    int[] ca = {EGL14.EGL_RENDERABLE_TYPE, rend, EGL14.EGL_RED_SIZE, 8, EGL14.EGL_GREEN_SIZE, 8, EGL14.EGL_BLUE_SIZE, 8, EGL14.EGL_DEPTH_SIZE, depth, EGL14.EGL_NONE};
    EGLConfig[] cf = new EGLConfig[1]; int[] n = new int[1];
    if (!EGL14.eglChooseConfig(eD, ca, 0, cf, 0, 1, n, 0) || n[0] < 1) return false;
    EGLContext c = EGL14.eglCreateContext(eD, cf[0], EGL14.EGL_NO_CONTEXT, new int[]{EGL14.EGL_CONTEXT_CLIENT_VERSION, version, EGL14.EGL_NONE}, 0);
    if (c == null || c == EGL14.EGL_NO_CONTEXT) return false;
    EGLSurface s = EGL14.eglCreateWindowSurface(eD, cf[0], holder.getSurface(), new int[]{EGL14.EGL_NONE}, 0);
    if (s == null || s == EGL14.EGL_NO_SURFACE) { EGL14.eglDestroyContext(eD, c); return false; }
    if (!EGL14.eglMakeCurrent(eD, s, s, c)) { EGL14.eglDestroyContext(eD, c); EGL14.eglDestroySurface(eD, s); return false; }
    eC = c; eS = s; return true;
  }
  void initGL() {
    eD = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY);
    int[] v = new int[2]; EGL14.eglInitialize(eD, v, 0, v, 1);
    int backend = 0;
    try { if (tryGL(3)) backend = 3; } catch (Throwable ignored) {}
    if (backend == 0) {
      try {
        killGL();
        eD = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY);
        EGL14.eglInitialize(eD, v, 0, v, 1);
        if (!tryGL(2)) throw new RuntimeException("egl");
        backend = 2;
      } catch (Throwable t) { throw new RuntimeException("egl"); }
    }
    glBackend = backend;
    ++glEpoch;
    try { EGL14.eglSwapInterval(eD, vsync ? 1 : 0); } catch (Throwable ignored) {}
    int vs = sh(GL_VERTEX_SHADER, "attribute vec2 p;varying vec2 t;void main(){t=vec2(p.x*.5+.5,.5-p.y*.5);gl_Position=vec4(p,0.,1.);}");
    int fs = sh(GL_FRAGMENT_SHADER, "precision mediump float;varying vec2 t;uniform sampler2D s;void main(){gl_FragColor=vec4(texture2D(s,t).bgr,1.);}");
    int pr = glCreateProgram(); glAttachShader(pr, vs); glAttachShader(pr, fs); glBindAttribLocation(pr, 0, "p"); glLinkProgram(pr); glUseProgram(pr);
    glPr = pr;
    int[] tx = new int[1]; glGenTextures(1, tx, 0); glTex = tx[0]; glBindTexture(GL_TEXTURE_2D, glTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, cw, ch, 0, GL_RGBA, GL_UNSIGNED_BYTE, null);
    qv = java.nio.ByteBuffer.allocateDirect(32).order(java.nio.ByteOrder.nativeOrder()).asFloatBuffer();
    qv.put(new float[]{-1, -1, 1, -1, -1, 1, 1, 1}); qv.position(0);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, false, 0, qv);
  }
  // Prepare une frame 3D GPU : contexte EGL courant sur le thread natif,
  // viewport letterbox et nettoyage memoire. Retourne 2/3, ou 0 si echec.
  int gpuBegin() {
    if (glFail) return 0;
    if (!glInit) {
      try { initGL(); glInit = true; glEver = true; }
      catch (Throwable t) { killGL(); glInit = false; if (!glEver) glFail = true; return 0; }
    }
    int W = sv.getWidth(), H = sv.getHeight(); if (W <= 0 || H <= 0) return 0;
    float s = Math.min((float) W / cw, (float) H / ch);
    int dw = (int) (cw * s), dh = (int) (ch * s);
    dst.set((W - dw) / 2, (H - dh) / 2, (W + dw) / 2, (H + dh) / 2);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, W, H); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    glViewport(dst.left, H - dst.bottom, dw, dh);
    return glBackend;
  }
  void gpuEnd() {
    if (!glInit) return;
    if (!EGL14.eglSwapBuffers(eD, eS)) { killGL(); glInit = false; }
  }
  int gpuEpoch() { return glEpoch; }
  void frame() {
    if (glFail) { frameSoft(); return; }
    if (!glInit) {
      try { initGL(); glInit = true; glEver = true; }
      catch (Throwable t) { killGL(); if (!glEver) { glFail = true; frameSoft(); } return; }
    }
    int W = sv.getWidth(), H = sv.getHeight(); if (W <= 0 || H <= 0) return;
    float s = Math.min((float) W / cw, (float) H / ch);
    int dw = (int) (cw * s), dh = (int) (ch * s);
    dst.set((W - dw) / 2, (H - dh) / 2, (W + dw) / 2, (H + dh) / 2);
    // Remet l'etat GL utilise par le present 2D (le moteur 3D GPU partage
    // le meme contexte EGL et laisse des liaisons actives).
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_SCISSOR_TEST);
    glColorMask(true, true, true, true); glDepthMask(false);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glUseProgram(glPr);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, glTex);
    glEnableVertexAttribArray(0);
    glDisableVertexAttribArray(1); glDisableVertexAttribArray(2); glDisableVertexAttribArray(3);
    glVertexAttribPointer(0, 2, GL_FLOAT, false, 0, qv);
    glViewport(0, 0, W, H); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    glViewport(dst.left, H - dst.bottom, dw, dh);
    fb.position(0);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, cw, ch, GL_RGBA, GL_UNSIGNED_BYTE, fb);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    if (!EGL14.eglSwapBuffers(eD, eS)) { killGL(); glInit = false; }
  }
}
