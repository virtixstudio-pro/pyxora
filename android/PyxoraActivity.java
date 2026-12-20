// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
package com.virtix.pyxora;
import android.app.Activity;
import android.content.SharedPreferences;
import android.graphics.*;
import android.os.Bundle;
import android.view.*;
public class PyxoraActivity extends Activity implements SurfaceHolder.Callback {
  static { System.loadLibrary("c++_shared"); System.loadLibrary("pyxora"); }
  native void nativeRun();
  static native void nativeTouch(int a, float x, float y);
  static native void nativeKey(int k, boolean down);
  static native void nativeQuit();
  SurfaceView sv; SurfaceHolder holder; Bitmap bmp; int[] buf; int cw, ch; boolean started;
  Rect dst = new Rect();
  SharedPreferences prefs;
  volatile boolean volCursor = true;
  @Override protected void onCreate(Bundle b) {
    super.onCreate(b);
    prefs = getSharedPreferences("pyxora", MODE_PRIVATE);
    volCursor = prefs.getBoolean("vol_cursor", true);
    sv = new SurfaceView(this); setContentView(sv);
    holder = sv.getHolder(); holder.addCallback(this);
    sv.setOnTouchListener((v, e) -> {
      if (dst.width() > 0) nativeTouch(e.getActionMasked(),
        (e.getX() - dst.left) * cw / dst.width(), (e.getY() - dst.top) * ch / dst.height());
      return true; });
  }
  boolean getVolCursor() { return volCursor; }
  void setVolCursor(boolean on) {
    volCursor = on;
    prefs.edit().putBoolean("vol_cursor", on).apply();
  }
  @Override public boolean dispatchKeyEvent(KeyEvent e) {
    int kc = e.getKeyCode();
    if (volCursor && (kc == KeyEvent.KEYCODE_VOLUME_UP || kc == KeyEvent.KEYCODE_VOLUME_DOWN)) {
      int k = kc == KeyEvent.KEYCODE_VOLUME_UP ? 0 : 1;
      if (e.getAction() == KeyEvent.ACTION_DOWN) {
        if (e.getRepeatCount() == 0) nativeKey(k, true);
      } else if (e.getAction() == KeyEvent.ACTION_UP) {
        nativeKey(k, false);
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
