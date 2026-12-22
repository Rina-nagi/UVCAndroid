LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := pikapo-usb-audio
LOCAL_SRC_FILES := usb_audio.c usb_audio_jni.c
LOCAL_C_INCLUDES := $(LOCAL_PATH)/../libusb/libusb
LOCAL_CFLAGS := -std=gnu11 -Wall -Wextra -Werror
LOCAL_SHARED_LIBRARIES := usb1.0
LOCAL_LDLIBS := -llog
LOCAL_LDFLAGS := -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384
include $(BUILD_SHARED_LIBRARY)
