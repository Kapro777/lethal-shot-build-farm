// Host nativo minimo do bring-up. Reporta o estado real da etapa:
// shell Android pronto, runtime recompilado ainda nao linkado.
#include <jni.h>
#include <android/log.h>

#define LOG_TAG "LETHALSHOT"

extern "C" JNIEXPORT jstring JNICALL
Java_com_kapro_lethalshot_MainActivity_nativeStatus(JNIEnv* env, jobject) {
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "libmain.so carregada (shell bring-up)");
    return env->NewStringUTF(
        "libmain.so arm64 OK | shell bring-up | runtime XboxXBE-Recomp: proxima iteracao");
}
