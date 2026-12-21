#include <jni.h>
#include "libuvc/stream_statistics.h"

// Instance JNI calls keep Sample alive; its reference and a retired stream's reference are independent.
extern "C" JNIEXPORT jlongArray JNICALL
Java_com_serenegiant_usb_UVCStreamStatistics_00024Sample_read(JNIEnv *env, jobject sample, jlong pointer) {
    auto *stats = reinterpret_cast<uvc_stream_statistics_t *>(pointer);
    jlong values[UVC_STAT_COUNT];
    for (int i = 0; i < UVC_STAT_COUNT; i++) values[i] = uvc_stats_get(stats, static_cast<uvc_stat_field>(i));
    jlongArray result = env->NewLongArray(UVC_STAT_COUNT);
    if (result) env->SetLongArrayRegion(result, 0, UVC_STAT_COUNT, values);
    return result;
}

extern "C" JNIEXPORT void JNICALL
Java_com_serenegiant_usb_UVCStreamStatistics_00024Sample_release(JNIEnv *env, jobject sample, jlong pointer) {
    uvc_stats_release(reinterpret_cast<uvc_stream_statistics_t *>(pointer));
}
