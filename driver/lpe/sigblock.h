#pragma once
#include <iostream>
#include <cstdlib>
#include <string>


bool SigBlock(const std::string& packageName, bool state) 
{
    std::string command = "pm " + std::string(state ? "suspend" : "unsuspend") + " " + packageName;

    int result = std::system(command.c_str());

    return (result == 0);
}