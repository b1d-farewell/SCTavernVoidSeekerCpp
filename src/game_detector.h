#pragma once
#include <Windows.h>
#include <string>
#include <vector>

enum class GameScene {
    NotDetected,        // Game not running
    GameDetected,       // SC2 detected but not in specific scene
    HeroSelection,      // Hero selection phase
    TavernPrepare,      // In tavern - prepare phase
    TavernBattle        // In tavern - battle phase
};

// 游戏状态：包含场景和额外状态信息
struct GameState {
    GameScene scene;
    std::vector<std::string> selectedHeroes;  // 选定的英雄列表 (如 ["zeratul", "artanis"])
    
    GameState() : scene(GameScene::NotDetected) {}
    
    bool IsInTavern() const {
        return scene == GameScene::TavernPrepare || scene == GameScene::TavernBattle;
    }
    
    // 获取泽拉图的数量
    int GetZeratulCount() const {
        int count = 0;
        for (const auto& hero : selectedHeroes) {
            if (hero == "zeratul") {
                count++;
            }
        }
        return count;
    }
    
    // 是否恰好有一个泽拉图
    bool HasExactlyOneZeratul() const {
        return GetZeratulCount() == 1;
    }
    
    // 是否可以使用猜牌工具
    bool CanUsePredictionTool() const {
        // 只有在准备阶段且恰好有一个泽拉图时才能使用猜牌工具
        return scene == GameScene::TavernPrepare && HasExactlyOneZeratul();
    }
    
    // 获取英雄列表的显示字符串
    std::string GetHeroesDisplayString() const {
        if (selectedHeroes.empty()) {
            return "";
        }
        std::string result;
        for (size_t i = 0; i < selectedHeroes.size(); ++i) {
            if (i > 0) result += ", ";
            result += selectedHeroes[i];
        }
        return result;
    }
};

struct ProcessInfo {
    DWORD processId;
    HWND windowHandle;
    std::string windowTitle;
    bool isValid;
    
    ProcessInfo() : processId(0), windowHandle(nullptr), isValid(false) {}
};

class GameDetector {
public:
    GameDetector();
    
    // Process detection
    bool DetectGameProcess();
    bool IsGameRunning() const { return gameProcess_.isValid; }
    const ProcessInfo& GetGameProcess() const { return gameProcess_; }
    
    // Window detection
    HWND FindGameWindow();
    static bool IsWindowStarcraft(HWND hwnd);
    
    // State management
    const GameState& GetState() const { return state_; }
    GameScene GetScene() const { return state_.scene; }
    void SetState(const GameState& state) { state_ = state; }
    
    // Manual state control
    void SetScene(GameScene scene) { state_.scene = scene; }
    void SetSelectedHeroes(const std::vector<std::string>& heroes) { 
        state_.selectedHeroes = heroes; 
    }
    void UpdateState(GameScene scene, const std::vector<std::string>& heroes = {}) {
        state_.scene = scene;
        state_.selectedHeroes = heroes;
    }
    void ResetState() { 
        state_.scene = GameScene::NotDetected; 
        state_.selectedHeroes.clear();
    }
    bool IsInTavern() const { return state_.IsInTavern(); }
    
    // Process utilities
    static std::vector<DWORD> FindProcessByName(const std::string& processName);
    static HWND FindMainWindow(DWORD processId);
    static std::string GetWindowTitle(HWND hwnd);
    
private:
    ProcessInfo gameProcess_;
    GameState state_;
    
    void UpdateProcessInfo();
};

