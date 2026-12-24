// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
package com.virtix.pyxora;
import android.app.Activity;
import android.content.ContentValues;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.*;
import android.media.*;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.MediaStore;
import android.view.*;
import java.io.*;
public class PyxoraActivity extends Activity implements SurfaceHolder.Callback {
  static { System.loadLibrary("c++_shared"); System.loadLibrary("pyxora"); }
  native void nativeRun();
  static native void nativeTouch(int a, float x, float y);
  static native void nativeTouchId(int id, int action, float x, float y);
  static native void nativeKey(int k, boolean down);
  static native void nativeQuit();
  static native void nativeImportResult(int status, String text);
  static native void nativeImportData(int status, byte[] data);
  SurfaceView sv; SurfaceHolder holder; Bitmap bmp; int[] buf; int cw, ch; boolean started;
  Rect dst = new Rect();
  SharedPreferences prefs;
  volatile boolean volCursor = true;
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
      FileOutputStream out = new FileOutputStream(f);
      try { out.write(data); } finally { out.close(); }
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
        if (total > 2 * 1024 * 1024) { nativeImportResult(-1, null); return; }
        out.write(tmp, 0, r);
      }
      nativeImportData(1, out.toByteArray());
    } catch (Exception ex) {
      nativeImportResult(-1, null);
    } finally {
      if (in != null) { try { in.close(); } catch (Exception ignored) {} }
    }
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
  int[] setup(int w, int h) { cw = w; ch = h; buf = new int[w * h]; bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888); return buf; }
  void frame() {
    Canvas c = holder.lockCanvas(); if (c == null) return;
    bmp.setPixels(buf, 0, cw, 0, 0, cw, ch);
    int W = c.getWidth(), H = c.getHeight();
    float s = Math.min((float) W / cw, (float) H / ch);
    int dw = (int) (cw * s), dh = (int) (ch * s);
    dst.set((W - dw) / 2, (H - dh) / 2, (W + dw) / 2, (H + dh) / 2);
    c.drawColor(Color.BLACK); c.drawBitmap(bmp, null, dst, null);
    holder.unlockCanvasAndPost(c);
  }
  public void surfaceCreated(SurfaceHolder h) { if (!started) { started = true; new Thread(() -> nativeRun()).start(); } }
  public void surfaceChanged(SurfaceHolder h, int f, int w, int hh) {}
  public void surfaceDestroyed(SurfaceHolder h) {}
  @Override protected void onDestroy() { nativeQuit(); super.onDestroy(); }
}
