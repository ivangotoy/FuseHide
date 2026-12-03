// Host-test stand-in for <android/log.h>.
#pragma once
enum {
    ANDROID_LOG_UNKNOWN,
    ANDROID_LOG_DEFAULT,
    ANDROID_LOG_VERBOSE,
    ANDROID_LOG_DEBUG,
    ANDROID_LOG_INFO,
    ANDROID_LOG_WARN,
    ANDROID_LOG_ERROR,
    ANDROID_LOG_FATAL,
    ANDROID_LOG_SILENT
};
extern "C" int __android_log_write(int prio, const char* tag, const char* text);
extern "C" int __android_log_print(int prio, const char* tag, const char* fmt, ...);
