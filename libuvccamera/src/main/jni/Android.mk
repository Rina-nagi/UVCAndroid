# Changed by Pikapo for Android (https://github.com/Rina-nagi/pikapo), 2026-12-23:
# builds the independent USB audio reader.
PROJ_PATH := $(call my-dir)
include $(CLEAR_VARS)
include $(PROJ_PATH)/libjpeg-turbo/Android.mk
include $(PROJ_PATH)/libyuv/Android.mk
include $(PROJ_PATH)/libusb/android/jni/Android.mk
include $(PROJ_PATH)/libuvc/android/jni/Android.mk
include $(PROJ_PATH)/UVCCamera/Android.mk
include $(PROJ_PATH)/usbaudio/Android.mk
