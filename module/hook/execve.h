#pragma once

#include <android/jni.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdint.h>
#include <dlfcn.h>
#include <stdlib.h>

#if defined(__linux__)
#   define SU_BINARY_PATH "/home/voidr/su"
#elif defined(__ANDROID__)
#   define SU_BINARY_PATH "/data/data/com.voidr.root/utl/su"
#endif 

#define LOG_TAG "kExecve"

inline int (*base_execve)(const char*, char* const[], char* const[]) = nullptr;

inline const char* su_bin = SU_BINARY_PATH;

int kexecve(const char* path, char* const argv[], char* const env[]);