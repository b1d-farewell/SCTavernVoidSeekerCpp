#include "logger.h"
#include <cstdarg>
#include <ctime>
#include <iomanip>
#include <sstream>

std::ofstream Logger::logFile_;
std::mutex Logger::mutex_;
bool Logger::initialized_ = false;

void Logger::Initialize(const std::string& logFile) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!initialized_) {
        // 使用trunc模式清空文件（每次启动都清空日志）
        logFile_.open(logFile, std::ios::out | std::ios::trunc);
        if (logFile_.is_open()) {
            initialized_ = true;
            // 直接写入，避免递归调用Log
            std::time_t now = std::time(nullptr);
            std::tm timeInfo;
            localtime_s(&timeInfo, &now);
            char timeStr[64];
            strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &timeInfo);
            logFile_ << "[" << timeStr << "] === Logger initialized ===" << std::endl;
            logFile_.flush();
        }
    }
}

void Logger::Log(const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!initialized_) {
        Initialize();
    }
    
    if (logFile_.is_open()) {
        // Get current time
        std::time_t now = std::time(nullptr);
        std::tm timeInfo;
        localtime_s(&timeInfo, &now);
        
        // Format: [YYYY-MM-DD HH:MM:SS] message
        char timeStr[64];
        strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &timeInfo);
        logFile_ << "[" << timeStr << "] " << message << std::endl;
        logFile_.flush(); // Ensure immediate write
    }
    
    // Also output to console if available
    printf("%s\n", message.c_str());
}

void Logger::Log(const char* format, ...) {
    char buffer[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    
    Log(std::string(buffer));
}

void Logger::Close() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (logFile_.is_open()) {
        // 直接写入，避免在关闭时调用Log
        std::time_t now = std::time(nullptr);
        std::tm timeInfo;
        localtime_s(&timeInfo, &now);
        char timeStr[64];
        strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &timeInfo);
        logFile_ << "[" << timeStr << "] === Logger closed ===" << std::endl;
        logFile_.flush();
        logFile_.close();
        initialized_ = false;
    }
}

