#include <jni.h>
#include <atomic>
#include "pyxora.hpp"
int pyxora_main();
static JNIEnv* g_env; static jobject g_obj; static jmethodID g_setup, g_frame; static jintArray g_buf;
static std::atomic<int> g_down{0}, g_x{0}, g_y{0}, g_quit{0};
namespace pyx {
class AndroidPlatform : public Platform {
 public:
  void poll(Input& in) override {
    in.mouse[0] = g_down; in.mx = g_x; in.my = g_y; if (g_quit) in.quit = true;
  }
  void present(const Canvas& c) override {
    g_env->SetIntArrayRegion(g_buf, 0, c.w() * c.h(), (const jint*)c.data());
    g_env->CallVoidMethod(g_obj, g_frame);
  }
  double time() const override {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
  }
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
  pyxora_main();
}
JNIEXPORT void JNICALL Java_com_virtix_pyxora_PyxoraActivity_nativeTouch(JNIEnv*, jclass, jint a, jfloat x, jfloat y) {
  g_x = (int)x; g_y = (int)y; g_down = (a == 0 || a == 2) ? 1 : 0;
}
JNIEXPORT void JNICALL Java_com_virtix_pyxora_PyxoraActivity_nativeQuit(JNIEnv*, jclass) { g_quit = 1; }
}
