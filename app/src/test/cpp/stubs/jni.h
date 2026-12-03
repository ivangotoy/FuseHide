// Host-test stand-in for <jni.h>: only the names the policy headers mention.
#pragma once
#include <stdint.h>
typedef int32_t jint;
typedef int64_t jlong;
typedef uint8_t jboolean;
typedef int8_t jbyte;
typedef uint16_t jchar;
typedef struct _jobject* jobject;
typedef jobject jclass;
typedef jobject jstring;
typedef jobject jobjectArray;
typedef struct _JNIEnv JNIEnv;
typedef struct _JavaVM JavaVM;
