#include "game_detector.h"
#include "logger.h"
#include <TlHelp32.h>
#include <algorithm>

GameDetector::GameDetector() {
    state_.scene = GameScene::NotDetected;
}

bool GameDetector::DetectGameProcess() {
    auto pids = FindProcessByName("SC2_x64.exe");
    
    if (pids.empty()) {
        state_.scene = GameScene::NotDetected;
        state_.selectedHeroes.clear();
        gameProcess_.isValid = false;
        return false;
    }
    
    // Use first found process
    gameProcess_.processId = pids[0];
    gameProcess_.windowHandle = FindMainWindow(gameProcess_.processId);
    
    if (gameProcess_.windowHandle) {
        gameProcess_.windowTitle = GetWindowTitle(gameProcess_.windowHandle);
        
        // Debug: show found window info
        RECT windowRect;
        if (GetWindowRect(gameProcess_.windowHandle, &windowRect)) {
            int windowWidth = windowRect.right - windowRect.left;
            int windowHeight = windowRect.bottom - windowRect.top;
            Logger::Log("[DEBUG] DetectGameProcess: 找到窗口 '%s', 尺寸: %dx%d", 
                   gameProcess_.windowTitle.c_str(), windowWidth, windowHeight);
        }
        
        // Check if title contains "星际争霸" (StarCraft in Chinese)
        bool isGameWindow = (gameProcess_.windowTitle.find(u8"星际争霸") != std::string::npos ||
                            gameProcess_.windowTitle.find("StarCraft") != std::string::npos);
        
        if (isGameWindow) {
            gameProcess_.isValid = true;
            if (state_.scene == GameScene::NotDetected) {
                state_.scene = GameScene::GameDetected;
            }
            Logger::Log("[DEBUG] 确认为游戏窗口");
            return true;
        } else {
            // Window found but title doesn't match - might be wrong window
            Logger::Log("[WARNING] 找到的窗口标题不匹配游戏: '%s'", gameProcess_.windowTitle.c_str());
            gameProcess_.windowHandle = nullptr;
            gameProcess_.windowTitle = "";
            gameProcess_.isValid = false;
        }
    } else {
        Logger::Log("[DEBUG] DetectGameProcess: 未找到窗口 (进程ID: %lu)", gameProcess_.processId);
    }
    
    return false;
}

HWND GameDetector::FindGameWindow() {
    if (!gameProcess_.isValid) {
        return nullptr;
    }
    return gameProcess_.windowHandle;
}

bool GameDetector::IsWindowStarcraft(HWND hwnd) {
    if (!hwnd) return false;
    
    std::string title = GetWindowTitle(hwnd);
    return (title.find(u8"星际争霸") != std::string::npos ||
            title.find("StarCraft") != std::string::npos);
}

std::vector<DWORD> GameDetector::FindProcessByName(const std::string& processName) {
    std::vector<DWORD> pids;
    
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return pids;
    }
    
    PROCESSENTRY32 pe32;
    pe32.dwSize = sizeof(PROCESSENTRY32);
    
    if (Process32First(snapshot, &pe32)) {
        do {
            std::string exeFile = pe32.szExeFile;
            if (exeFile == processName) {
                pids.push_back(pe32.th32ProcessID);
            }
        } while (Process32Next(snapshot, &pe32));
    }
    
    CloseHandle(snapshot);
    return pids;
}

struct EnumWindowsData {
    DWORD processId;
    HWND foundWindow;
};

static BOOL CALLBACK EnumWindowsCallback(HWND hwnd, LPARAM lParam) {
    EnumWindowsData* data = reinterpret_cast<EnumWindowsData*>(lParam);
    
    DWORD windowPid;
    GetWindowThreadProcessId(hwnd, &windowPid);
    
    if (windowPid == data->processId) {
        // Check if window is visible and has title
        if (IsWindowVisible(hwnd)) {
            // Get window title (use Unicode version)
            wchar_t titleW[256];
            int len = GetWindowTextW(hwnd, titleW, sizeof(titleW) / sizeof(wchar_t));
            
            if (len > 0) {
                // Convert to UTF-8 for checking
                int utf8Len = WideCharToMultiByte(CP_UTF8, 0, titleW, len, nullptr, 0, nullptr, nullptr);
                if (utf8Len > 0) {
                    std::string title(utf8Len, '\0');
                    WideCharToMultiByte(CP_UTF8, 0, titleW, len, &title[0], utf8Len, nullptr, nullptr);
                    
                    // Prefer windows with "StarCraft" or "星际争霸" in title
                    // Also prefer larger windows (main game window is usually the largest)
                    bool isGameWindow = (title.find("StarCraft") != std::string::npos ||
                                       title.find(u8"星际争霸") != std::string::npos);
                    
                    // Get window size
                    RECT rect;
                    GetWindowRect(hwnd, &rect);
                    int width = rect.right - rect.left;
                    int height = rect.bottom - rect.top;
                    int area = width * height;
                    
                    // Get current best window info
                    int bestArea = 0;
                    if (data->foundWindow) {
                        RECT bestRect;
                        GetWindowRect(data->foundWindow, &bestRect);
                        bestArea = (bestRect.right - bestRect.left) * (bestRect.bottom - bestRect.top);
                    }
                    
                    // Choose this window if:
                    // 1. It's a game window and we haven't found one yet, OR
                    // 2. It's a game window and larger than current, OR
                    // 3. We haven't found any window yet and this one is large enough (>= 800x600)
                    if (isGameWindow && (!data->foundWindow || area > bestArea)) {
                        data->foundWindow = hwnd;
                    } else if (!data->foundWindow && area >= 800 * 600) {
                        // Fallback: use largest window if no game window found
                        if (area > bestArea) {
                            data->foundWindow = hwnd;
                        }
                    }
                }
            }
        }
    }
    
    return TRUE; // Continue enumeration to find the best window
}

HWND GameDetector::FindMainWindow(DWORD processId) {
    EnumWindowsData data;
    data.processId = processId;
    data.foundWindow = nullptr;
    
    EnumWindows(EnumWindowsCallback, reinterpret_cast<LPARAM>(&data));
    
    return data.foundWindow;
}

std::string GameDetector::GetWindowTitle(HWND hwnd) {
    if (!hwnd) return "";
    
    wchar_t title[256];
    int len = GetWindowTextW(hwnd, title, sizeof(title) / sizeof(wchar_t));
    
    if (len > 0) {
        // Convert from wide string to UTF-8
        int utf8Len = WideCharToMultiByte(CP_UTF8, 0, title, len, nullptr, 0, nullptr, nullptr);
        if (utf8Len > 0) {
            std::string result(utf8Len, '\0');
            WideCharToMultiByte(CP_UTF8, 0, title, len, &result[0], utf8Len, nullptr, nullptr);
            return result;
        }
    }
    
    return "";
}

