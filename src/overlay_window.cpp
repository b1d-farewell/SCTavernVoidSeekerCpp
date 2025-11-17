#include "overlay_window.h"
#include "card_loader.h"
#include "logger.h"
#include <algorithm>
#include <chrono>
#include <ctime>

OverlayWindow::OverlayWindow()
    : opacity_(0.95f)
    , selectedRace_("")
    , selectedLevel_(0)
    , selectedCardId_("")
    , gotShadow_(true)
    , packCore_(true)
    , pack1_(false), pack2_(false), pack3_(false), pack4_(false)
    , pack5_(false), pack6_(false), pack7_(false), pack8_(false)
    , autoRecognitionEnabled_(false)
    , autoDetectTavern_(false)
    , statusMessage_(u8"等待检测游戏...")
{
    // Initialize default recognition region (will be configured by user)
    recognitionRegion_ = ScreenRegion(0, 0, 1920, 1080);
    
    // Initialize recognition service
    recognitionClient_.SetServiceUrl("http://localhost:5000");
}

void OverlayWindow::Render(CardGame& game) {
    // Update game detection
    gameDetector_.DetectGameProcess();
    
    // 自动检测场景和状态
    if (autoDetectTavern_) {
        static auto lastDetectTime = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - lastDetectTime).count();
        
        const GameState& currentState = gameDetector_.GetState();
        GameScene currentScene = currentState.scene;
        
        // 每3秒自动检测一次
        if (elapsed >= 3) {
            lastDetectTime = now;
            
            // 捕获游戏窗口
            ImageData screenshot = CaptureGameWindow();
            
            if (screenshot.IsValid()) {
                // 根据当前场景选择检测策略
                if (currentScene == GameScene::GameDetected) {
                    // 未进入特定场景：依次检测 英雄选择 -> 准备阶段 -> 战斗阶段
                    RecognitionResponse heroResponse = recognitionClient_.DetectHeroSelection(screenshot);
                    RecognitionResponse prepareResponse = recognitionClient_.DetectTavernPrepare(screenshot);
                    RecognitionResponse battleResponse = recognitionClient_.DetectTavernBattle(screenshot);
                    
                    if (heroResponse.success && heroResponse.sceneMatched) {
                        // 进入英雄选择阶段
                        gameDetector_.UpdateState(GameScene::HeroSelection, heroResponse.states);
                        statusMessage_ = u8"🎮 [自动] 进入英雄选择阶段! 置信度: " + 
                            std::to_string((int)(heroResponse.confidence * 100)) + "%";
                        if (heroResponse.stateMatched && !heroResponse.states.empty()) {
                            statusMessage_ += u8" [英雄: ";
                            for (size_t i = 0; i < heroResponse.states.size(); ++i) {
                                if (i > 0) statusMessage_ += u8", ";
                                statusMessage_ += heroResponse.states[i];
                            }
                            statusMessage_ += u8"]";
                        }
                    } else if (prepareResponse.success && prepareResponse.sceneMatched) {
                        // 进入准备阶段
                        gameDetector_.UpdateState(GameScene::TavernPrepare, prepareResponse.states);
                        statusMessage_ = u8"📋 [自动] 进入酒馆-准备阶段! 置信度: " + 
                            std::to_string((int)(prepareResponse.confidence * 100)) + "%";
                        
                        // 显示检测到的英雄（无论stateMatched是否为true，只要states不为空就显示）
                        if (!prepareResponse.states.empty()) {
                            statusMessage_ += u8" [英雄: ";
                            for (size_t i = 0; i < prepareResponse.states.size(); ++i) {
                                if (i > 0) statusMessage_ += u8", ";
                                statusMessage_ += prepareResponse.states[i];
                            }
                            statusMessage_ += u8"]";
                        } else {
                            // 如果场景匹配但状态未匹配，显示调试信息
                            statusMessage_ += u8" [未检测到英雄: stateMatched=";
                            statusMessage_ += prepareResponse.stateMatched ? u8"true" : u8"false";
                            statusMessage_ += u8"]";
                        }
                    } else if (battleResponse.success && battleResponse.sceneMatched) {
                        // 进入战斗阶段
                        gameDetector_.UpdateState(GameScene::TavernBattle, battleResponse.states);
                        statusMessage_ = u8"⚔ [自动] 进入酒馆-战斗阶段! 置信度: " + 
                            std::to_string((int)(battleResponse.confidence * 100)) + "%";
                        if (battleResponse.stateMatched && !battleResponse.states.empty()) {
                            statusMessage_ += u8" [英雄: ";
                            for (size_t i = 0; i < battleResponse.states.size(); ++i) {
                                if (i > 0) statusMessage_ += u8", ";
                                statusMessage_ += battleResponse.states[i];
                            }
                            statusMessage_ += u8"]";
                        }
                    }
                } else {
                    // 已在某个场景：检测状态变化和场景切换
                    RecognitionResponse response;
                    
                    // 根据当前场景检测
                    if (currentScene == GameScene::HeroSelection) {
                        response = recognitionClient_.DetectHeroSelection(screenshot);
                    } else if (currentScene == GameScene::TavernPrepare) {
                        response = recognitionClient_.DetectTavernPrepare(screenshot);
                    } else if (currentScene == GameScene::TavernBattle) {
                        response = recognitionClient_.DetectTavernBattle(screenshot);
                    }
                    
                    if (response.success && response.sceneMatched) {
                        // 场景仍然匹配，检查状态变化
                        // 只要states不为空或与当前不同，就更新状态
                        if (!response.states.empty() && response.states != currentState.selectedHeroes) {
                            gameDetector_.SetSelectedHeroes(response.states);
                            statusMessage_ = u8"🔄 [自动] 英雄状态变化: ";
                            for (size_t i = 0; i < response.states.size(); ++i) {
                                if (i > 0) statusMessage_ += u8", ";
                                statusMessage_ += response.states[i];
                            }
                        } else if (response.states.empty() && !currentState.selectedHeroes.empty()) {
                            // 如果检测到states为空，但当前有英雄，可能是检测失败，不清空
                            // 或者根据stateMatched来决定
                            if (!response.stateMatched) {
                                // 明确表示未检测到状态，保持当前状态不变
                            }
                        }
                    } else {
                        // 场景不再匹配，尝试检测其他场景
                        RecognitionResponse heroResponse = recognitionClient_.DetectHeroSelection(screenshot);
                        RecognitionResponse prepareResponse = recognitionClient_.DetectTavernPrepare(screenshot);
                        RecognitionResponse battleResponse = recognitionClient_.DetectTavernBattle(screenshot);
                        
                        if (heroResponse.success && heroResponse.sceneMatched) {
                            gameDetector_.UpdateState(GameScene::HeroSelection, heroResponse.states);
                            statusMessage_ = u8"🎮 [自动] 切换到英雄选择阶段";
                        } else if (prepareResponse.success && prepareResponse.sceneMatched) {
                            gameDetector_.UpdateState(GameScene::TavernPrepare, prepareResponse.states);
                            statusMessage_ = u8"📋 [自动] 切换到准备阶段";
                        } else if (battleResponse.success && battleResponse.sceneMatched) {
                            gameDetector_.UpdateState(GameScene::TavernBattle, battleResponse.states);
                            statusMessage_ = u8"⚔ [自动] 切换到战斗阶段";
                        } else {
                            // 所有场景都不匹配，返回游戏检测状态
                            gameDetector_.ResetState();
                            gameDetector_.SetScene(GameScene::GameDetected);
                            statusMessage_ = u8"✗ [自动] 已离开特定场景";
                        }
                    }
                }
            }
        }
    }
    
    // Use fullscreen ImGui window
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    
    ImGuiWindowFlags window_flags = 
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus;
    
    ImGui::Begin(u8"星际酒馆PVP - 泽拉图的神秘妙妙猜牌工具", nullptr, window_flags);
    
    RenderGameDetectionPanel();
    ImGui::Separator();
    
    RenderPackSelection(game);
    ImGui::Separator();
    
    RenderGuessPanel(game);
        ImGui::Separator();
        
    RenderAutoRecognitionPanel(game);
        ImGui::Separator();
        
    RenderHistoryTable(game);
        ImGui::Separator();
        
    RenderCandidatesPanel(game);
    
    ImGui::End();
}

void OverlayWindow::RenderPackSelection(CardGame& game) {
    ImGui::Text(u8"选择牌组:");
    
    bool changed = false;
    ImGui::Checkbox(u8"核心", &packCore_); ImGui::SameLine();
    
    if (ImGui::Checkbox(u8"军备竞赛", &pack1_)) changed = true; ImGui::SameLine();
    if (ImGui::Checkbox(u8"作战计划", &pack2_)) changed = true; ImGui::SameLine();
    if (ImGui::Checkbox(u8"卷土重来", &pack3_)) changed = true; ImGui::SameLine();
    if (ImGui::Checkbox(u8"时不我待", &pack4_)) changed = true; ImGui::SameLine();
    if (ImGui::Checkbox(u8"重装上阵", &pack5_)) changed = true; ImGui::SameLine();
    if (ImGui::Checkbox(u8"穷兵黩武", &pack6_)) changed = true; ImGui::SameLine();
    if (ImGui::Checkbox(u8"一念之差", &pack7_)) changed = true;
    
    if (changed || game.GetAllCards().empty()) {
        std::vector<std::string> paths;
        
        // Data files are in ./data/ directory relative to executable
        std::string baseDir = "data/";
        
        paths.push_back(baseDir + "core.json");
        if (pack1_) paths.push_back(baseDir + "pack1JunBeiJingSai.json");
        if (pack2_) paths.push_back(baseDir + "pack2ZuoZhanJiHua.json");
        if (pack3_) paths.push_back(baseDir + "pack3JuanTuChongLai.json");
        if (pack4_) paths.push_back(baseDir + "pack4ShiBuWoDai.json");
        if (pack5_) paths.push_back(baseDir + "pack5ChongZhuangShangZhen.json");
        if (pack6_) paths.push_back(baseDir + "pack6QiongBingDuWu.json");
        if (pack7_) paths.push_back(baseDir + "pack7YiNianZhiCha.json");
        
        auto cards = CardLoader::LoadMultiplePacks(paths);
        game.LoadCards(cards);
        
        selectedRace_ = "";
        selectedLevel_ = 0;
        selectedCardId_ = "";
    }
    
    ImGui::Text(u8"已载入卡牌数: %d", (int)game.GetAllCards().size());
}

void OverlayWindow::RenderGuessPanel(CardGame& game) {
    const GameState& currentState = gameDetector_.GetState();
    bool toolEnabled = currentState.CanUsePredictionTool();
    
    // 如果工具未启用，显示禁用状态
    if (!toolEnabled) {
        ImGui::BeginDisabled();
    }
    
    ImGui::Text(u8"进场一张卡牌");
    
    if (!toolEnabled) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.0f, 1.0f), u8"[需要准备阶段+恰好1个泽拉图]");
    }
    
    RenderRaceButtons(game);
    RenderLevelButtons(game);
    
    if (!selectedRace_.empty() && selectedLevel_ > 0) {
        RenderCardButtons(game);
    }
    
    ImGui::Text(u8"反馈:");
    ImGui::RadioButton(u8"获得隐刀", (int*)&gotShadow_, 1); ImGui::SameLine();
    ImGui::RadioButton(u8"没有隐刀", (int*)&gotShadow_, 0);
    
    if (ImGui::Button(u8"进场！", ImVec2(120, 0))) {
        if (!selectedCardId_.empty()) {
            game.AddGuess(selectedCardId_, gotShadow_);
            selectedCardId_ = "";
        }
    }
    
    if (!toolEnabled) {
        ImGui::EndDisabled();
    }
    
    ImGui::TextWrapped(u8"提示: 已经猜中至少一张预言牌后，可以通过新进场卡牌中精英隐刀数量的奇偶来判断是否从未知预言牌获得隐刀");
}

void OverlayWindow::RenderRaceButtons(CardGame& game) {
    ImGui::Text(u8"种族:");
    
    auto races = game.GetAvailableRaces();
    
    if (ImGui::Button(selectedRace_.empty() ? u8"[任意种族]" : u8"任意种族", ImVec2(100, 0))) {
        selectedRace_ = "";
        selectedLevel_ = 0;
        selectedCardId_ = "";
    }
    ImGui::SameLine();
    
    for (const auto& race : races) {
        bool isSelected = (selectedRace_ == race);
        ImVec4 color = GetRaceColor(CardGame::StringToRace(race));
        
        if (isSelected) {
        ImGui::PushStyleColor(ImGuiCol_Button, color);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 0, 0, 1));
        }
        
        if (ImGui::Button(race.c_str(), ImVec2(100, 0))) {
            selectedRace_ = race;
            selectedCardId_ = "";
        }
        
        if (isSelected) {
            ImGui::PopStyleColor(2);
        }
        
        ImGui::SameLine();
    }
    ImGui::NewLine();
}

void OverlayWindow::RenderLevelButtons(CardGame& game) {
    ImGui::Text(u8"等级:");
    
    auto levels = game.GetAvailableLevels(selectedRace_);
    
    if (ImGui::Button(selectedLevel_ == 0 ? u8"[任意等级]" : u8"任意等级", ImVec2(80, 0))) {
        selectedLevel_ = 0;
        selectedCardId_ = "";
    }
    ImGui::SameLine();
    
    for (int level : levels) {
        bool isSelected = (selectedLevel_ == level);
        
        if (isSelected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.7f, 0.9f, 1.0f));
        }
        
        char buf[16];
        sprintf_s(buf, "%d", level);
        if (ImGui::Button(buf, ImVec2(50, 0))) {
            selectedLevel_ = level;
            selectedCardId_ = "";
        }
        
        if (isSelected) {
            ImGui::PopStyleColor();
        }
        
        ImGui::SameLine();
    }
    ImGui::NewLine();
}

void OverlayWindow::RenderCardButtons(CardGame& game) {
    ImGui::Text(u8"卡牌:");
    
    auto cards = game.GetFilteredCards(selectedRace_, selectedLevel_);
    
    for (size_t i = 0; i < cards.size(); ++i) {
        const auto& card = cards[i];
        bool isSelected = (selectedCardId_ == card.id);
        
        if (isSelected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.7f, 0.9f, 1.0f));
        }
        
        if (ImGui::Button(card.id.c_str(), ImVec2(120, 0))) {
            selectedCardId_ = card.id;
        }
        
        if (isSelected) {
        ImGui::PopStyleColor();
        }
        
        if ((i + 1) % 6 != 0) {
            ImGui::SameLine();
        }
    }
    ImGui::NewLine();
}

void OverlayWindow::RenderHistoryTable(CardGame& game) {
    const GameState& currentState = gameDetector_.GetState();
    bool toolEnabled = currentState.CanUsePredictionTool();
    
    if (!toolEnabled) {
        ImGui::BeginDisabled();
    }
    
    ImGui::Text(u8"进场卡牌记录");
    
    if (!toolEnabled) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), u8"[工具未激活]");
    }
    
    if (ImGui::Button(u8"清除全部记录", ImVec2(150, 0))) {
        game.ClearGuesses();
    }
    
    if (!toolEnabled) {
        ImGui::EndDisabled();
        return;  // 不显示表格内容
    }
    
    float historyHeight = ImGui::GetContentRegionAvail().y * 0.3f;
    ImGui::BeginChild("HistoryTable", ImVec2(0, historyHeight), true);
    
    if (ImGui::BeginTable("history", 8, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("#");
        ImGui::TableSetupColumn(u8"卡牌");
        ImGui::TableSetupColumn(u8"种族");
        ImGui::TableSetupColumn(u8"等级");
        ImGui::TableSetupColumn(u8"单位数");
        ImGui::TableSetupColumn(u8"价值");
        ImGui::TableSetupColumn(u8"是否获得隐刀");
        ImGui::TableSetupColumn(u8"操作");
        ImGui::TableHeadersRow();
        
        const auto& guesses = game.GetGuesses();
        for (int i = 0; i < (int)guesses.size(); ++i) {
            const auto& guess = guesses[i];
            const Card* card = game.FindCard(guess.cardId);
            if (!card) continue;
            
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("%d", i + 1);
            
            ImGui::TableNextColumn();
            ImGui::Text("%s", card->id.c_str());
            
            ImGui::TableNextColumn();
            ImGui::Text("%s", CardGame::RaceToString(card->race).c_str());
            
            ImGui::TableNextColumn();
            ImGui::Text("%d", card->level);
            
            ImGui::TableNextColumn();
            ImGui::Text("%d", card->number);
            
            ImGui::TableNextColumn();
            ImGui::Text("%d", card->value);
            
            ImGui::TableNextColumn();
            ImGui::Text("%s", guess.gotShadow ? u8"获得" : u8"没有");
            
            ImGui::TableNextColumn();
            ImGui::PushID(i);
            if (ImGui::SmallButton(u8"移除")) {
                game.RemoveGuess(i);
            }
            ImGui::PopID();
        }
        
        ImGui::EndTable();
    }
    
    ImGui::EndChild();
}

void OverlayWindow::RenderCandidatesPanel(CardGame& game) {
    const GameState& currentState = gameDetector_.GetState();
    bool toolEnabled = currentState.CanUsePredictionTool();
    
    if (!toolEnabled) {
        ImGui::BeginDisabled();
    }
    
    ImGui::Text(u8"可能的预言牌");
    
    if (!toolEnabled) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), u8"[工具未激活]");
    }
    
    ImGui::Text(u8"排序:");
    ImGui::SameLine();
    if (ImGui::RadioButton(u8"种族", game.GetSortBy() == CardGame::SortBy::Race)) {
        game.SetSortBy(CardGame::SortBy::Race);
    }
    ImGui::SameLine();
    if (ImGui::RadioButton(u8"单位数", game.GetSortBy() == CardGame::SortBy::Number)) {
        game.SetSortBy(CardGame::SortBy::Number);
    }
    ImGui::SameLine();
    if (ImGui::RadioButton(u8"价值", game.GetSortBy() == CardGame::SortBy::Value)) {
        game.SetSortBy(CardGame::SortBy::Value);
    }
    
    auto candidates = game.GetCandidates();
    ImGui::Text(u8"候选数: %d / %d", (int)candidates.size(), (int)game.GetAllCards().size());
    
    if (!toolEnabled) {
        ImGui::EndDisabled();
        return;  // 不显示表格内容
    }
    
    float candidatesHeight = ImGui::GetContentRegionAvail().y - 20;
    ImGui::BeginChild("CandidatesTable", ImVec2(0, candidatesHeight), true);
    
    if (ImGui::BeginTable("candidates", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn(u8"卡牌");
        ImGui::TableSetupColumn(u8"种族");
        ImGui::TableSetupColumn(u8"等级");
        ImGui::TableSetupColumn(u8"单位数");
        ImGui::TableSetupColumn(u8"价值");
        ImGui::TableHeadersRow();
        
        for (const auto& card : candidates) {
            ImGui::TableNextRow();
            
            ImGui::TableNextColumn();
            ImGui::Text("%s", card.id.c_str());
            
            ImGui::TableNextColumn();
            ImVec4 color = GetRaceColor(card.race);
            ImGui::TextColored(color, "%s", CardGame::RaceToString(card.race).c_str());
            
            ImGui::TableNextColumn();
            ImGui::Text("%d", card.level);
            
            ImGui::TableNextColumn();
            ImGui::Text("%d", card.number);
            
            ImGui::TableNextColumn();
            ImGui::Text("%d", card.value);
        }
        
        ImGui::EndTable();
    }
    
    ImGui::EndChild();
}

void OverlayWindow::RenderGameDetectionPanel() {
    ImGui::Text(u8"游戏状态检测");
    
    // Display game detection status
    const GameState& currentState = gameDetector_.GetState();
    GameScene currentScene = currentState.scene;
    
    if (!gameDetector_.IsGameRunning()) {
        ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.8f, 1.0f), u8"未检测到游戏");
        ImGui::SameLine();
        ImGui::TextDisabled(u8"(等待 SC2_x64.exe 进程)");
    } else {
        const ProcessInfo& proc = gameDetector_.GetGameProcess();
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), u8"检测到星际争霸 II");
        ImGui::SameLine();
        ImGui::Text(u8"进程ID: %lu", proc.processId);
        
        if (!proc.windowTitle.empty()) {
            ImGui::Text(u8"  窗口: %s", proc.windowTitle.c_str());
        }
    }
    
    // Tavern mode detection
    ImGui::Spacing();
    ImGui::Text(u8"星际酒馆模式:");
    
    if (currentScene == GameScene::NotDetected || currentScene == GameScene::GameDetected) {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), u8"未进入酒馆");
        
        ImGui::Spacing();
        
        // Manual mark button - prepare phase
        if (ImGui::Button(u8"手动标记 - 准备阶段", ImVec2(150, 0))) {
            if (gameDetector_.IsGameRunning()) {
                gameDetector_.UpdateState(GameScene::TavernPrepare, {});
                statusMessage_ = u8"已手动标记进入酒馆-准备阶段";
            }
    }
    }
    
    ImGui::SameLine();
    
        // Manual mark button - battle phase
        if (ImGui::Button(u8"手动标记 - 战斗阶段", ImVec2(150, 0))) {
            if (gameDetector_.IsGameRunning()) {
                gameDetector_.UpdateState(GameScene::TavernBattle, {});
                statusMessage_ = u8"已手动标记进入酒馆-战斗阶段";
            }
    }
    
    ImGui::SameLine();
    
    // Check service status (独立于自动检测)
    static bool serviceChecked = false;
    static bool serviceAvailable = false;
    
    if (!serviceChecked) {
        serviceAvailable = recognitionClient_.IsServiceAvailable();
        serviceChecked = true;
    }
    
    if (serviceAvailable) {
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), u8"识别服务在线");
        
        // 独立的手动检测按钮（始终可用）
        ImGui::SameLine();
        if (ImGui::Button(u8"🔍 手动检测", ImVec2(120, 0))) {
            serviceChecked = false;  // 重新检查服务状态
            PerformManualDetection();
        }
        
        ImGui::SameLine();
        ImGui::TextDisabled(u8"(保存调试图像)");
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), u8"识别服务离线");
        ImGui::SameLine();
        if (ImGui::SmallButton(u8"重试")) {
            serviceChecked = false;
        }
    }
    
    ImGui::Spacing();
    
    // Auto detection toggle
    ImGui::Checkbox(u8"启用自动检测", &autoDetectTavern_);
    
    if (autoDetectTavern_) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 1.0f, 1.0f), u8"[每3秒自动检测]");
        
        if (serviceAvailable) {
            // 自动检测模式下的快速检测按钮（可选，不保存调试图像）
            ImGui::SameLine();
            if (ImGui::SmallButton(u8"立即检测")) {
                // 使用手动检测方法，但使用不同的文件名
                ImageData screenshot = CaptureGameWindow();
                if (screenshot.IsValid()) {
                    ScreenCapture::SaveToFile(screenshot, "auto_detect.png");
                    
                    // 检测所有场景
                    RecognitionResponse heroResponse = recognitionClient_.DetectHeroSelection(screenshot);
                    RecognitionResponse prepareResponse = recognitionClient_.DetectTavernPrepare(screenshot);
                    RecognitionResponse battleResponse = recognitionClient_.DetectTavernBattle(screenshot);
                    
                    // 根据检测结果更新状态（简化版，不显示详细信息）
                    if (heroResponse.success && heroResponse.sceneMatched) {
                        gameDetector_.UpdateState(GameScene::HeroSelection, heroResponse.states);
                        statusMessage_ = u8"🎮 [自动] 检测到英雄选择阶段";
                    } else if (prepareResponse.success && prepareResponse.sceneMatched) {
                        gameDetector_.UpdateState(GameScene::TavernPrepare, prepareResponse.states);
                        statusMessage_ = u8"📋 [自动] 检测到准备阶段";
                    } else if (battleResponse.success && battleResponse.sceneMatched) {
                        gameDetector_.UpdateState(GameScene::TavernBattle, battleResponse.states);
                        statusMessage_ = u8"⚔ [自动] 检测到战斗阶段";
                    }
                }
            }
        }
        
        ImGui::TextWrapped(u8"提示: 进入游戏后,在星际酒馆对战界面手动标记或启用自动检测");
        
    } else {
        // 显示当前场景和状态
        const GameState& currentState = gameDetector_.GetState();
        const char* sceneText = u8"未知场景";
        ImVec4 sceneColor = ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
        
        switch (currentState.scene) {
            case GameScene::HeroSelection:
                sceneText = u8"🎮 英雄选择阶段";
                sceneColor = ImVec4(0.3f, 1.0f, 0.3f, 1.0f);
                break;
            case GameScene::TavernPrepare:
                sceneText = u8"📋 酒馆 - 准备阶段";
                sceneColor = ImVec4(0.0f, 0.8f, 1.0f, 1.0f);
                break;
            case GameScene::TavernBattle:
                sceneText = u8"⚔ 酒馆 - 战斗阶段";
                sceneColor = ImVec4(1.0f, 0.5f, 0.0f, 1.0f);
                break;
            default:
                sceneText = u8"已进入星际酒馆";
                sceneColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);
                break;
        }
        
        ImGui::TextColored(sceneColor, "%s", sceneText);
        
        // 显示选定英雄状态
        if (!currentState.selectedHeroes.empty()) {
            ImGui::SameLine();
            std::string heroDisplay = u8"[英雄: " + currentState.GetHeroesDisplayString() + u8"]";
            
            // 根据泽拉图数量改变颜色
            ImVec4 heroColor;
            int zeratulCount = currentState.GetZeratulCount();
            if (zeratulCount == 1) {
                heroColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);  // 绿色：恰好一个泽拉图
            } else if (zeratulCount > 1) {
                heroColor = ImVec4(1.0f, 0.6f, 0.0f, 1.0f);  // 橙色：多个泽拉图
            } else {
                heroColor = ImVec4(1.0f, 0.8f, 0.0f, 1.0f);  // 黄色：无泽拉图
            }
            
            ImGui::TextColored(heroColor, "%s", heroDisplay.c_str());
        }
        
        ImGui::SameLine();
        if (ImGui::SmallButton(u8"重置状态")) {
            gameDetector_.ResetState();
            statusMessage_ = u8"已重置检测状态";
        }
        
        // 显示功能可用性提示
        if (currentState.CanUsePredictionTool()) {
            ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), 
                u8"✓ 猜牌工具已启用 (准备阶段 + 恰好1个泽拉图)");
        } else if (currentState.scene == GameScene::TavernPrepare) {
            int zeratulCount = currentState.GetZeratulCount();
            if (zeratulCount == 0) {
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.0f, 1.0f), 
                    u8"⚠ 需要恰好选择1个泽拉图 (当前: 0个)");
            } else if (zeratulCount > 1) {
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.0f, 1.0f), 
                    u8"⚠ 需要恰好选择1个泽拉图 (当前: %d个)", zeratulCount);
            } else {
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.0f, 1.0f), 
                    u8"⚠ 未检测到泽拉图");
            }
    } else {
            ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), 
                u8"○ 猜牌工具未激活 (需要准备阶段 + 恰好1个泽拉图)");
        }
        
        // 显示自动检测提示
        if (autoDetectTavern_) {
            ImGui::TextWrapped(u8"提示: 自动检测会监控场景切换、状态变化和离开场景");
        }
    }
    
    // Status message
    if (!statusMessage_.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.0f, 0.8f, 1.0f, 1.0f), u8"%s", statusMessage_.c_str());
    }
}

void OverlayWindow::RenderAutoRecognitionPanel(CardGame& game) {
    ImGui::Text(u8"自动识别 (实验性功能)");
    
    ImGui::Checkbox(u8"启用自动识别", &autoRecognitionEnabled_);
    
    if (autoRecognitionEnabled_) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), u8"[运行中]");
        
        // Region configuration
        ImGui::Text(u8"识别区域:");
        ImGui::PushItemWidth(100);
        ImGui::InputInt("X##regionX", &recognitionRegion_.x);
        ImGui::SameLine();
        ImGui::InputInt("Y##regionY", &recognitionRegion_.y);
        ImGui::SameLine();
        ImGui::InputInt(u8"宽##regionW", &recognitionRegion_.width);
        ImGui::SameLine();
        ImGui::InputInt(u8"高##regionH", &recognitionRegion_.height);
        ImGui::PopItemWidth();
        
        // Capture and recognize button
        if (ImGui::Button(u8"立即识别 (热键: F9)", ImVec2(200, 0))) {
            // Perform recognition
            ImageData captured = screenCapture_.CaptureRegion(recognitionRegion_);
            
            if (captured.IsValid()) {
                // Save for debugging
                ScreenCapture::SaveToFile(captured, "debug_capture.png");
                
                // Initialize recognizer with card database
                cardRecognizer_.LoadCardDatabase(game.GetAllCards());
                
                // Recognize
                RecognitionResult result = cardRecognizer_.RecognizeCard(captured);
                
                if (result.success && !result.cardName.empty()) {
                    // Find card in database
                    const Card* card = game.FindCard(result.cardName);
                    if (card) {
                        game.AddGuess(result.cardName, result.gotShadow);
                    }
                }
            }
        }
        
        ImGui::SameLine();
        if (ImGui::Button(u8"保存截图", ImVec2(120, 0))) {
            ImageData captured = screenCapture_.CaptureRegion(recognitionRegion_);
            if (captured.IsValid()) {
                ScreenCapture::SaveToFile(captured, "manual_capture.png");
            }
        }
        
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.0f, 1.0f), 
            u8"注意: 需要先配置正确的识别区域。截图保存在程序目录。");
        ImGui::TextWrapped(u8"使用说明: 将识别区域设置为游戏窗口中显示卡牌信息的位置，然后点击'立即识别'或按F9键");
    }
}

ImVec4 OverlayWindow::GetRaceColor(Race race) const {
    switch (race) {
        case Race::Protess: return ImVec4(1.0f, 0.8f, 0.0f, 1.0f);
        case Race::Zerg:    return ImVec4(0.8f, 0.2f, 0.8f, 1.0f);
        case Race::Terran:  return ImVec4(0.2f, 0.7f, 1.0f, 1.0f);
        case Race::Neutral: return ImVec4(0.6f, 0.6f, 0.6f, 1.0f);
        default:            return ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    }
}

ImageData OverlayWindow::CaptureGameWindow() {
    // 获取系统DPI（Windows 10 1607+）
    typedef UINT (WINAPI *GetDpiForSystemFunc)();
    typedef int (WINAPI *GetSystemMetricsForDpiFunc)(int nIndex, UINT dpi);
    
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    GetDpiForSystemFunc GetDpiForSystem = nullptr;
    GetSystemMetricsForDpiFunc GetSystemMetricsForDpi = nullptr;
    
    if (hUser32) {
        GetDpiForSystem = (GetDpiForSystemFunc)GetProcAddress(hUser32, "GetDpiForSystem");
        GetSystemMetricsForDpi = (GetSystemMetricsForDpiFunc)GetProcAddress(hUser32, "GetSystemMetricsForDpi");
    }
    
    UINT dpi = 144; // 默认DPI（150%缩放，即144/96=1.5）
    bool dpiValid = false;
    bool useDefaultScale = false;
    
    if (GetDpiForSystem) {
        dpi = GetDpiForSystem();
        Logger::Log("[DEBUG] GetDpiForSystem返回: DPI=%d", dpi);
        if (dpi >= 96 && dpi <= 300) { // 合理范围：100%到312.5%
            dpiValid = true;
        }
    }
    
    if (!dpiValid) {
        // 回退到传统方法
        HDC hdc = GetDC(nullptr);
        int dpiFromDC = GetDeviceCaps(hdc, LOGPIXELSX);
        ReleaseDC(nullptr, hdc);
        Logger::Log("[DEBUG] GetDeviceCaps返回: DPI=%d", dpiFromDC);
        
        if (dpiFromDC >= 96 && dpiFromDC <= 300) {
            dpi = dpiFromDC;
            dpiValid = true;
        }
    }
    
    // 如果获取到的DPI是96（100%缩放），但实际系统可能设置了150%缩放
    // 这种情况下，强制使用150%缩放
    if (dpi == 96) {
        Logger::Log("[WARNING] 检测到DPI=96 (100%%缩放)，但可能实际系统设置了150%%缩放，强制使用150%%缩放");
        dpi = 144;
        useDefaultScale = true;
    } else if (!dpiValid) {
        // 如果仍然无效，使用默认150%缩放（DPI=144）
        dpi = 144;
        Logger::Log("[WARNING] 无法获取有效DPI，使用默认150%%缩放 (DPI=144)");
        useDefaultScale = true;
    }
    
    // 计算缩放系数（标准DPI是96）
    float scale = static_cast<float>(dpi) / 96.0f;
    
    // 统一使用逻辑分辨率乘以缩放系数的方法
    // GetSystemMetrics返回的是逻辑分辨率（已应用DPI缩放），我们需要转换为物理像素
    int virtualWidth = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int virtualHeight = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    
    int captureWidth, captureHeight;
    
    if (virtualWidth > 0 && virtualHeight > 0) {
        // 逻辑分辨率乘以缩放系数得到物理像素分辨率
        captureWidth = static_cast<int>(virtualWidth * scale);
        captureHeight = static_cast<int>(virtualHeight * scale);
        
        Logger::Log("[DEBUG] 使用缩放计算: 系统DPI=%d (缩放系数=%.2f), 逻辑分辨率=%dx%d, 物理分辨率=%dx%d", 
               dpi, scale, virtualWidth, virtualHeight, captureWidth, captureHeight);
    } else {
        // 回退到主显示器
        int primaryWidth = GetSystemMetrics(SM_CXSCREEN);
        int primaryHeight = GetSystemMetrics(SM_CYSCREEN);
        captureWidth = static_cast<int>(primaryWidth * scale);
        captureHeight = static_cast<int>(primaryHeight * scale);
        
        Logger::Log("[DEBUG] 使用主显示器缩放计算: 系统DPI=%d (缩放系数=%.2f), 逻辑分辨率=%dx%d, 物理分辨率=%dx%d", 
               dpi, scale, primaryWidth, primaryHeight, captureWidth, captureHeight);
    }
    
    ScreenRegion captureRegion(0, 0, captureWidth, captureHeight);
    ImageData screenshot = screenCapture_.CaptureRegion(captureRegion);
    
    Logger::Log("[DEBUG] 捕获结果: valid=%d, width=%d, height=%d, pixels=%zu",
           screenshot.IsValid(), screenshot.width, screenshot.height, screenshot.pixels.size());
    
    return screenshot;
}

void OverlayWindow::PerformManualDetection() {
    // 捕获游戏窗口
    ImageData screenshot = CaptureGameWindow();
    
    if (!screenshot.IsValid()) {
        statusMessage_ = u8"✗ 无法捕获屏幕";
        return;
    }
    
    // 保存调试图像（带时间戳）
    std::time_t now = std::time(nullptr);
    char timestamp[64];
    std::strftime(timestamp, sizeof(timestamp), "%Y%m%d_%H%M%S", std::localtime(&now));
    std::string debugFilename = std::string("manual_detect_") + timestamp + ".png";
    ScreenCapture::SaveToFile(screenshot, debugFilename);
    statusMessage_ = u8"📸 已保存截图: " + debugFilename;
    
    // 检测所有场景
    RecognitionResponse heroResponse = recognitionClient_.DetectHeroSelection(screenshot);
    RecognitionResponse prepareResponse = recognitionClient_.DetectTavernPrepare(screenshot);
    RecognitionResponse battleResponse = recognitionClient_.DetectTavernBattle(screenshot);
    
    // 根据检测结果更新状态
    if (heroResponse.success && heroResponse.sceneMatched) {
        gameDetector_.UpdateState(GameScene::HeroSelection, heroResponse.states);
        statusMessage_ = u8"🎮 [手动] 检测到英雄选择阶段! 置信度: " + 
            std::to_string((int)(heroResponse.confidence * 100)) + "%";
        if (!heroResponse.states.empty()) {
            statusMessage_ += u8" [英雄: ";
            for (size_t i = 0; i < heroResponse.states.size(); ++i) {
                if (i > 0) statusMessage_ += u8", ";
                statusMessage_ += heroResponse.states[i];
            }
            statusMessage_ += u8"]";
        }
    } else if (prepareResponse.success && prepareResponse.sceneMatched) {
        gameDetector_.UpdateState(GameScene::TavernPrepare, prepareResponse.states);
        statusMessage_ = u8"📋 [手动] 检测到酒馆-准备阶段! 置信度: " + 
            std::to_string((int)(prepareResponse.confidence * 100)) + "%";
        if (!prepareResponse.states.empty()) {
            statusMessage_ += u8" [英雄: ";
            for (size_t i = 0; i < prepareResponse.states.size(); ++i) {
                if (i > 0) statusMessage_ += u8", ";
                statusMessage_ += prepareResponse.states[i];
            }
            statusMessage_ += u8"]";
        } else {
            statusMessage_ += u8" [未检测到英雄]";
        }
    } else if (battleResponse.success && battleResponse.sceneMatched) {
        gameDetector_.UpdateState(GameScene::TavernBattle, battleResponse.states);
        statusMessage_ = u8"⚔ [手动] 检测到酒馆-战斗阶段! 置信度: " + 
            std::to_string((int)(battleResponse.confidence * 100)) + "%";
        if (!battleResponse.states.empty()) {
            statusMessage_ += u8" [英雄: ";
            for (size_t i = 0; i < battleResponse.states.size(); ++i) {
                if (i > 0) statusMessage_ += u8", ";
                statusMessage_ += battleResponse.states[i];
            }
            statusMessage_ += u8"]";
        } else {
            statusMessage_ += u8" [未检测到英雄]";
        }
    } else {
        // 显示所有场景的置信度
        statusMessage_ = u8"✗ [手动] 未检测到特定场景\n";
        statusMessage_ += u8"  英雄选择: " + std::to_string((int)(heroResponse.confidence * 100)) + "%\n";
        statusMessage_ += u8"  准备阶段: " + std::to_string((int)(prepareResponse.confidence * 100)) + "%\n";
        statusMessage_ += u8"  战斗阶段: " + std::to_string((int)(battleResponse.confidence * 100)) + "%";
    }
}
