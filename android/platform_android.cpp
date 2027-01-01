// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
#include <jni.h>
#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include "pyxora.hpp"
int pyxora_main();
#ifndef GPX_JNI_CLASS
#define GPX_JNI_CLASS com_virtix_pyxora_PyxoraActivity
#endif
#define GPX_JNI_CAT2(a, b) a##_##b
#define GPX_JNI_CAT(a, b) GPX_JNI_CAT2(a, b)
#define GPX_JNI_FN(name) GPX_JNI_CAT(Java, GPX_JNI_CAT(GPX_JNI_CLASS, name))
static JNIEnv* g_env; static jobject g_obj;
static jmethodID g_setup, g_frame, g_setVol, g_readFile, g_writeFile, g_playSound, g_exportFile, g_openImport;
static jmethodID g_configureDisplay, g_setAudioRoute;
static jmethodID g_gpuBegin, g_gpuEnd, g_gpuEpoch;
static jmethodID g_getDeviceStats;
static std::string g_dataDir;
static jobject g_frameRef;
static void* g_framePtr;
static std::atomic<int> g_quit{0}, g_volInit{-1}, g_importState{0};
static std::mutex g_importMu;
static std::string g_importText;
struct KeyEv { int k; bool down; };
static std::mutex g_keyMu;
static std::vector<KeyEv> g_keyQ;
struct TouchEv { int id, action; float x, y; };
static std::mutex g_touchMu;
static std::vector<TouchEv> g_touchQ;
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
    bool pressNow = false;
    float pressX = 0, pressY = 0;
    {
      std::lock_guard<std::mutex> lk(g_touchMu);
      for (const auto& e : g_touchQ) {
        if (e.action == 0) {
          if (!pressNow) { pressNow = true; pressX = e.x; pressY = e.y; }
          bool found = false;
          for (auto& t : touches_) if (t.id == e.id) { t.x = e.x; t.y = e.y; found = true; break; }
          if (!found) touches_.push_back({e.id, e.x, e.y});
        } else if (e.action == 1) {
          touches_.erase(std::remove_if(touches_.begin(), touches_.end(),
                                        [&](const Active& t) { return t.id == e.id; }), touches_.end());
        } else {
          bool found = false;
          for (auto& t : touches_) if (t.id == e.id) { t.x = e.x; t.y = e.y; found = true; break; }
          if (!found) touches_.push_back({e.id, e.x, e.y});
        }
      }
      g_touchQ.clear();
    }
    in.touchCount = std::min(int(touches_.size()), Input::MaxTouches);
    for (int i = 0; i < in.touchCount; ++i) {
      in.touches[i].id = touches_[size_t(i)].id;
      in.touches[i].x = touches_[size_t(i)].x;
      in.touches[i].y = touches_[size_t(i)].y;
    }
    if (in.touchCount > 0) {
      in.mouse[0] = true;
      in.mx = int(touches_[0].x); in.my = int(touches_[0].y);
    } else if (pressNow) {
      // Appui bref relache avant le poll : on garde un clic pour ce tick.
      in.mouse[0] = true;
      in.mx = int(pressX); in.my = int(pressY);
    } else {
      in.mouse[0] = false;
    }
    if (g_quit.load()) in.quit = true;
    for (int k = 0; k < Input::N; ++k) {
      if (pendingRelease_[k]) { keyState_[k] = false; pendingRelease_[k] = false; }
      activated_[k] = false;
    }
    {
      std::lock_guard<std::mutex> lk(g_keyMu);
      for (const auto& e : g_keyQ) {
        if (e.k < 0 || e.k >= Input::N) continue;
        if (e.down) { keyState_[e.k] = true; activated_[e.k] = true; pendingRelease_[e.k] = false; }
        else if (activated_[e.k]) pendingRelease_[e.k] = true;
        else keyState_[e.k] = false;
      }
      g_keyQ.clear();
    }
    for (int k = 0; k < Input::N; ++k) in.cur[k] = keyState_[k];
  }
  void present(const Canvas& c) override {
    size_t bytes = size_t(c.w()) * size_t(c.h()) * 4u;
    if (g_framePtr && c.data()) std::memcpy(g_framePtr, c.data(), bytes);
    g_env->CallVoidMethod(g_obj, g_frame);
  }
  double time() const override {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
  }
  std::vector<uint8_t> readFile(const std::string& path) override {
    std::vector<uint8_t> out;
    if (!g_env || !g_obj || !g_readFile) return Platform::readFile(path);
    jstring js = g_env->NewStringUTF(path.c_str());
    jbyteArray arr = (jbyteArray)g_env->CallObjectMethod(g_obj, g_readFile, js);
    g_env->DeleteLocalRef(js);
    if (!arr) return Platform::readFile(path);
    jsize n = g_env->GetArrayLength(arr);
    if (n > 0) {
      out.resize(size_t(n));
      g_env->GetByteArrayRegion(arr, 0, n, reinterpret_cast<jbyte*>(out.data()));
    }
    g_env->DeleteLocalRef(arr);
    if (out.empty()) return Platform::readFile(path);
    return out;
  }
  bool writeFile(const std::string& path, const std::vector<uint8_t>& data) override {
    if (!g_env || !g_obj || !g_writeFile) return Platform::writeFile(path, data);
    jstring js = g_env->NewStringUTF(path.c_str());
    jbyteArray arr = g_env->NewByteArray((jsize)data.size());
    if (!arr) { g_env->DeleteLocalRef(js); return false; }
    if (!data.empty())
      g_env->SetByteArrayRegion(arr, 0, (jsize)data.size(), reinterpret_cast<const jbyte*>(data.data()));
    jboolean ok = g_env->CallBooleanMethod(g_obj, g_writeFile, js, arr);
    g_env->DeleteLocalRef(arr);
    g_env->DeleteLocalRef(js);
    return ok != 0;
  }
  bool writeExport(const std::string& name, const std::vector<uint8_t>& data) override {
    if (g_env && g_obj && g_exportFile) {
      jstring js = g_env->NewStringUTF(name.c_str());
      jbyteArray arr = g_env->NewByteArray((jsize)data.size());
      if (!arr) { g_env->DeleteLocalRef(js); return false; }
      if (!data.empty())
        g_env->SetByteArrayRegion(arr, 0, (jsize)data.size(), reinterpret_cast<const jbyte*>(data.data()));
      jboolean ok = g_env->CallBooleanMethod(g_obj, g_exportFile, js, arr);
      g_env->DeleteLocalRef(arr);
      g_env->DeleteLocalRef(js);
      if (ok) return true;
    }
    std::string d = g_dataDir.empty() ? "." : g_dataDir;
    return writeFile(d + "/" + name, data);
  }
  std::string dataDir() const override { return g_dataDir.empty() ? "." : g_dataDir; }
  void configureDisplay(int maxFps, bool vsync) override {
    Platform::configureDisplay(maxFps, vsync);
    if (!g_env || !g_obj || !g_configureDisplay) return;
    g_env->CallVoidMethod(g_obj, g_configureDisplay, (jint)maxFps, (jboolean)vsync);
  }
  void setAudioRoute(int route) override {
    Platform::setAudioRoute(route);
    if (!g_env || !g_obj || !g_setAudioRoute) return;
    g_env->CallVoidMethod(g_obj, g_setAudioRoute, (jint)route);
  }
  int gpuBegin() override {
    if (!g_env || !g_obj || !g_gpuBegin) return 0;
    return int(g_env->CallIntMethod(g_obj, g_gpuBegin));
  }
  void gpuEnd() override {
    if (g_env && g_obj && g_gpuEnd) g_env->CallVoidMethod(g_obj, g_gpuEnd);
  }
  unsigned gpuEpoch() const override {
    if (!g_env || !g_obj || !g_gpuEpoch) return 0u;
    return unsigned(g_env->CallIntMethod(g_obj, g_gpuEpoch));
  }
  void playAudio(const Sound& s, float volume) override {
    if (!g_env || !g_obj || !g_playSound || s.pcm.empty()) return;
    jsize n = jsize(s.pcm.size() * 2);
    jbyteArray arr = g_env->NewByteArray(n);
    g_env->SetByteArrayRegion(arr, 0, n, reinterpret_cast<const jbyte*>(s.pcm.data()));
    g_env->CallVoidMethod(g_obj, g_playSound, arr, (jint)s.rate, (jint)s.channels, (jfloat)volume);
    g_env->DeleteLocalRef(arr);
  }
  DeviceStats deviceStats() const override {
    DeviceStats s = readSysfsTelemetry();
    if (!g_env || !g_obj || !g_getDeviceStats) return s;
    jobject arr = g_env->CallObjectMethod(g_obj, g_getDeviceStats);
    if (g_env->ExceptionCheck()) { g_env->ExceptionClear(); return s; }
    if (!arr) return s;
    jfloat* v = g_env->GetFloatArrayElements(static_cast<jfloatArray>(arr), nullptr);
    if (v) {
      DeviceStats d;
      if (v[0] > -40.f && v[0] < 120.f) d.batteryTempC = v[0];
      if (v[2] >= 0.f && v[2] <= 100.f) d.batteryPct = v[2];
      d.currentMa = v[3];
      if (v[4] > 0.5f && v[4] < 30.f) d.voltageV = v[4];
      if (v[5] > 0.f && v[5] < 200.f) d.powerW = v[5];
      if (v[6] > 128.f && v[6] < 262144.f) d.totalRamMb = v[6];
      d.batteryOk = d.batteryPct >= 0.f || d.batteryTempC > -40.f || d.currentMa != 0.f;
      d.thermalOk = s.thermalOk;
      if (d.cpuTempC < -40.f) d.cpuTempC = s.cpuTempC;
      if (d.batteryTempC < -40.f) d.batteryTempC = s.batteryTempC;
      d.batteryOk = d.batteryOk || s.batteryOk;
      if (d.batteryPct < 0.f) d.batteryPct = s.batteryPct;
      if (d.currentMa == 0.f) d.currentMa = s.currentMa;
      if (d.voltageV < 0.f) d.voltageV = s.voltageV;
      if (d.powerW < 0.f) d.powerW = s.powerW;
      if (d.totalRamMb < 0.f) d.totalRamMb = s.totalRamMb;
      g_env->ReleaseFloatArrayElements(static_cast<jfloatArray>(arr), v, JNI_ABORT);
      s = d;
    }
    g_env->DeleteLocalRef(arr);
    return s;
  }
  bool requestImport() override {
    if (!g_env || !g_obj || !g_openImport) return false;
    g_importState = 0;
    { std::lock_guard<std::mutex> lk(g_importMu); g_importText.clear(); }
    g_env->CallVoidMethod(g_obj, g_openImport);
    return true;
  }
  int pollImport(std::string& text) override {
    int st = g_importState.exchange(0);
    if (st == 1) {
      std::lock_guard<std::mutex> lk(g_importMu);
      text = g_importText;
      g_importText.clear();
    }
    return st;
  }

 private:
  struct Active { int id; float x, y; };
  std::vector<Active> touches_;
  bool first_ = true, lastVol_ = true;
  bool keyState_[Input::N] = {}, pendingRelease_[Input::N] = {}, activated_[Input::N] = {};
};
std::unique_ptr<Platform> Platform::create(const char*, int w, int h) {
  jobject a = g_env->CallObjectMethod(g_obj, g_setup, w, h);
  g_frameRef = g_env->NewGlobalRef(a);
  g_framePtr = g_env->GetDirectBufferAddress(g_frameRef);
  return std::unique_ptr<Platform>(new AndroidPlatform());
}
}
extern "C" {
JNIEXPORT void JNICALL GPX_JNI_FN(nativeRun)(JNIEnv* e, jobject o) {
  g_env = e; g_obj = o; jclass k = e->GetObjectClass(o);
  g_setup = e->GetMethodID(k, "setup", "(II)Ljava/nio/ByteBuffer;"); g_frame = e->GetMethodID(k, "frame", "()V");
  g_setVol = e->GetMethodID(k, "setVolCursor", "(Z)V");
  g_readFile = e->GetMethodID(k, "readFile", "(Ljava/lang/String;)[B");
  g_writeFile = e->GetMethodID(k, "writeFile", "(Ljava/lang/String;[B)Z");
  g_exportFile = e->GetMethodID(k, "exportFile", "(Ljava/lang/String;[B)Z");
  g_playSound = e->GetMethodID(k, "playSound", "([BIIF)V");
  g_configureDisplay = e->GetMethodID(k, "configureDisplay", "(IZ)V");
  g_setAudioRoute = e->GetMethodID(k, "setAudioRoute", "(I)V");
  g_openImport = e->GetMethodID(k, "openImport", "()V");
  // Methodes GPU optionnelles : les autres activites n'en ont pas besoin.
  auto optMethod = [&](const char* name, const char* sig) -> jmethodID {
    jmethodID m = e->GetMethodID(k, name, sig);
    if (!m) e->ExceptionClear();
    return m;
  };
  g_gpuBegin = optMethod("gpuBegin", "()I");
  g_gpuEnd = optMethod("gpuEnd", "()V");
  g_gpuEpoch = optMethod("gpuEpoch", "()I");
  g_getDeviceStats = optMethod("getDeviceStats", "()[F");
  jmethodID getVol = e->GetMethodID(k, "getVolCursor", "()Z");
  if (getVol) g_volInit = e->CallBooleanMethod(o, getVol) ? 1 : 0;
  jmethodID getDir = e->GetMethodID(k, "getFilesDirPath", "()Ljava/lang/String;");
  if (getDir) {
    jstring d = (jstring)e->CallObjectMethod(o, getDir);
    if (d) {
      const char* c = e->GetStringUTFChars(d, nullptr);
      if (c) { g_dataDir = c; e->ReleaseStringUTFChars(d, c); }
      e->DeleteLocalRef(d);
    }
  }
  g_quit = 0;
  g_importState = 0;
  { std::lock_guard<std::mutex> lk(g_importMu); g_importText.clear(); }
  { std::lock_guard<std::mutex> lk(g_keyMu); g_keyQ.clear(); }
  { std::lock_guard<std::mutex> lk(g_touchMu); g_touchQ.clear(); }
  pyxora_main();
}
JNIEXPORT void JNICALL GPX_JNI_FN(nativeTouch)(JNIEnv*, jclass, jint a, jfloat x, jfloat y) {
  int act = a == 0 ? 0 : (a == 2 ? 2 : 1);
  std::lock_guard<std::mutex> lk(g_touchMu);
  g_touchQ.push_back({0, act, x, y});
}
JNIEXPORT void JNICALL GPX_JNI_FN(nativeTouchId)(JNIEnv*, jclass, jint id, jint action, jfloat x, jfloat y) {
  std::lock_guard<std::mutex> lk(g_touchMu);
  g_touchQ.push_back({(int)id, (int)action, x, y});
}
JNIEXPORT void JNICALL GPX_JNI_FN(nativeKey)(JNIEnv*, jclass, jint k, jboolean down) {
  std::lock_guard<std::mutex> lk(g_keyMu);
  g_keyQ.push_back({(int)k, down != 0});
}
JNIEXPORT void JNICALL GPX_JNI_FN(nativeQuit)(JNIEnv*, jclass) { g_quit = 1; }
JNIEXPORT void JNICALL GPX_JNI_FN(nativeImportData)(JNIEnv* e, jclass, jint status, jbyteArray data) {
  std::lock_guard<std::mutex> lk(g_importMu);
  g_importText.clear();
  if (status == 1 && data) {
    jsize n = e->GetArrayLength(data);
    if (n > 0) {
      g_importText.resize(size_t(n));
      e->GetByteArrayRegion(data, 0, n, reinterpret_cast<jbyte*>(&g_importText[0]));
    }
  }
  g_importState = status == 1 ? 1 : -1;
}
JNIEXPORT void JNICALL GPX_JNI_FN(nativeImportResult)(JNIEnv* e, jclass, jint status, jstring text) {
  std::lock_guard<std::mutex> lk(g_importMu);
  g_importText.clear();
  if (status == 1 && text) {
    const char* c = e->GetStringUTFChars(text, nullptr);
    if (c) { g_importText = c; e->ReleaseStringUTFChars(text, c); }
  }
  g_importState = status == 1 ? 1 : -1;
}
}
