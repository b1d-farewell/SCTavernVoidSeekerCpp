#pragma once
#include <string>
#include <fstream>
#include <mutex>

class Logger {
public:
    static void Initialize(const std::string& logFile = "debug.log");
    static void Log(const std::string& message);
    static void Log(const char* format, ...);
    static void Close();
    
private:
    static std::ofstream logFile_;
    static std::mutex mutex_;
    static bool initialized_;
};

