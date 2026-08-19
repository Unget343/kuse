#pragma once
#include <cmath>
#include <iostream>
#include <chrono>
#include <string>
#include <iomanip>
#include <limits.h>

inline void output(const std::string& caller, int error_code, const std::string& message) 
{
    static const auto start_time = std::chrono::steady_clock::now();

    if (error_code == INT_MAX) return;
    if (message.empty()) return; 

    auto now = std::chrono::steady_clock::now();
    std::chrono::duration<double> elapsed = now - start_time;

    std::cout << "[ " << std::fixed << std::setprecision(6) << elapsed.count() 
              << " " << caller << " " << error_code << " " << message << "\n";
}