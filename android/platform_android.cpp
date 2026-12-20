// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
#include <jni.h>
#include <atomic>
#include <mutex>
#include <vector>
#include "pyxora.hpp"
int pyxora_main();
static JNIEnv* g_env; static jobject g_obj; static jmethodID g_setup, g_frame, g_setVol;
static jintArray g_buf;
static std::atomic<int> g_down{0}, g_x{0}, g_y{0}, g_quit{0}, g_volInit{-1};
struct KeyEv { int k; bool down; };
static std::mutex g_keyMu;
static std::vector<KeyEv> g_keyQ;
namespace pyx {
class AndroidPlatform : public Platform {
 public:
  void poll(Input& in) override {
    if (first_) {
      first_ = false;
      int iv = g_volInit.load();
      if (iv >= 0) in.volCursor = iv != 0;
      lastVol_ = in.volCursor;
    }
    if (in.volCursor != lastVol_) {
      lastVol_ = in.volCursor;
      if (g_env && g_obj && g_setVol) g_env->CallVoidMethod(g_obj, g_setVol, (jboolean)in.volCursor);
    }
    in.mouse[0] = g_down.load() != 0; in.mx = g_x.load(); in.my = g_y.load();
    if (g_quit.load()) in.quit = true;
    for (int k = 0; k < 2; ++k) {
      if (pendingRelease_[k]) { keyState_[k] = false; pendingRelease_[k] = false; }
      activated_[k] = false;
    }
    {
      std::lock_guard<std::mutex> lk(g_keyMu);
      for (const auto& e : g_keyQ) {
        if (e.k < 0 || e.k > 1) continue;
        if (e.down) { keyState_[e.k] = true; activated_[e.k] = true; pendingRelease_[e.k] = false; }
        else if (activated_[e.k]) pendingRelease_[e.k] = true;
        else keyState_[e.k] = false;
      }
      g_keyQ.clear();
    }
    in.cur[int(Key::VolUp)] = keyState_[0];
    in.cur[int(Key::VolDown)] = keyState_[1];
  }
  void present(const Canvas& c) override {
    g_env->SetIntArrayRegion(g_buf, 0, c.w() * c.h(), (const jint*)c.data());
    g_env->CallVoidMethod(g_obj, g_frame);
  }
  double time() const override {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
  }

 private:
  bool first_ = true, lastVol_ = true;
  bool keyState_[2] = {false, false}, pendingRelease_[2] = {false, false}, activated_[2] = {false, false};
};
std::unique_ptr<Platform> Platform::create(const char*, int w, int h) {
  jintArray a = (jintArray)g_env->CallObjectMethod(g_obj, g_setup, w, h);
  g_buf = (jintArray)g_env->NewGlobalRef(a);
  return std::unique_ptr<Platform>(new AndroidPlatform());
}
}
extern "C" {
JNIEXPORT void JNICALL Java_com_virtix_pyxora_PyxoraActivity_nativeRun(JNIEnv* e, jobject o) {
  g_env = e; g_obj = o; jclass k = e->GetObjectClass(o);
  g_setup = e->GetMethodID(k, "setup", "(II)[I"); g_frame = e->GetMethodID(k, "frame", "()V");
  g_setVol = e->GetMethodID(k, "setVolCursor", "(Z)V");
  jmethodID getVol = e->GetMethodID(k, "getVolCursor", "()Z");
  if (getVol) g_volInit = e->CallBooleanMethod(o, getVol) ? 1 : 0;
  g_quit = 0; g_down = 0;
  { std::lock_guard<std::mutex> lk(g_keyMu); g_keyQ.clear(); }
  pyxora_main();
}
JNIEXPORT void JNICALL Java_com_virtix_pyxora_PyxoraActivity_nativeTouch(JNIEnv*, jclass, jint a, jfloat x, jfloat y) {
  g_x = (int)x; g_y = (int)y; g_down = (a == 0 || a == 2) ? 1 : 0;
}
JNIEXPORT void JNICALL Java_com_virtix_pyxora_PyxoraActivity_nativeKey(JNIEnv*, jclass, jint k, jboolean down) {
  std::lock_guard<std::mutex> lk(g_keyMu);
  g_keyQ.push_back({(int)k, down != 0});
}
JNIEXPORT void JNICALL Java_com_virtix_pyxora_PyxoraActivity_nativeQuit(JNIEnv*, jclass) { g_quit = 1; }
}
