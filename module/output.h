#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <chrono>
#include <string>
#include <iomanip>
#include <limits.h>

#if defined(__ANDROID__)
#   include <android/android/log.h>
#   define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#   define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#endif

inline void output(const std::string& caller, size_t error_code, const std::string& message) 
{
    static const auto start_time = std::chrono::steady_clock::now();

    if (error_code == SIZE_MAX) return;
    if (message.empty()) return; 

    auto now = std::chrono::steady_clock::now();
    std::chrono::duration<double> elapsed = now - start_time;

    std::cout << "[ " << std::fixed << std::setprecision(6) << elapsed.count() 
              << " " << caller << " " << error_code << " " << message << "\n";
}