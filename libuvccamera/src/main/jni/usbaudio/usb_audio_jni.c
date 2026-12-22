#include "usb_audio.h"
#include "libusb.h"
#include <jni.h>
#include <stdint.h>

JNIEXPORT jlongArray JNICALL Java_com_serenegiant_usb_UsbAudioStream_nativeOpen(
        JNIEnv *env, jclass type, jint fd, jint control, jint streaming, jint alternate,
        jint endpoint, jint packet, jint rate, jint channels, jboolean frequency) {
    (void)type;
    pikapo_audio_format format = {control, streaming, alternate, endpoint, packet, rate, channels, frequency};
    int step, error;
    pikapo_usb_audio *stream = pikapo_audio_open(fd, &format, &step, &error);
    jlong values[] = {(jlong)(intptr_t)stream, step, error};
    jlongArray result = (*env)->NewLongArray(env, 3);
    if (result) (*env)->SetLongArrayRegion(env, result, 0, 3, values);
    else if (stream) pikapo_audio_close(stream);
    return result;
}
JNIEXPORT jint JNICALL Java_com_serenegiant_usb_UsbAudioStream_nativeRead(
        JNIEnv *env, jclass type, jlong handle, jbyteArray buffer) {
    (void)type;
    jbyte *bytes = (*env)->GetByteArrayElements(env, buffer, NULL);
    if (!bytes) return LIBUSB_ERROR_NO_MEM;
    int count = pikapo_audio_read((pikapo_usb_audio *)(intptr_t)handle, (unsigned char *)bytes,
        (size_t)(*env)->GetArrayLength(env, buffer));
    (*env)->ReleaseByteArrayElements(env, buffer, bytes, count < 0 ? JNI_ABORT : 0);
    return count;
}
JNIEXPORT jlongArray JNICALL Java_com_serenegiant_usb_UsbAudioStream_nativeStatistics(
        JNIEnv *env, jclass type, jlong handle) {
    (void)type;
    pikapo_audio_statistics stats;
    pikapo_audio_stats((pikapo_usb_audio *)(intptr_t)handle, &stats);
    jlong values[] = {(jlong)stats.bytes, (jlong)stats.bad_packets, (jlong)stats.transfer_errors, stats.terminal, (jlong)stats.dropped};
    jlongArray result = (*env)->NewLongArray(env, 5);
    if (result) (*env)->SetLongArrayRegion(env, result, 0, 5, values);
    return result;
}
JNIEXPORT void JNICALL Java_com_serenegiant_usb_UsbAudioStream_nativeClose(
        JNIEnv *env, jclass type, jlong handle) {
    (void)env; (void)type;
    pikapo_audio_close((pikapo_usb_audio *)(intptr_t)handle);
}
JNIEXPORT jstring JNICALL Java_com_serenegiant_usb_UsbAudioStream_nativeError(
        JNIEnv *env, jclass type, jint error) {
    (void)type;
    return (*env)->NewStringUTF(env, libusb_error_name(error));
}
