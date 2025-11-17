#include "overlay_window.h"
#include "card_loader.h"
#include <algorithm>

OverlayWindow::OverlayWindow()
    : opacity_(0.95f)
    , selectedRace_("")
    , selectedLevel_(0)
    , selectedCardId_("")
    , gotShadow_(true)
    , packCore_(true)
    , pack1_(false), pack2_(false), pack3_(false), pack4_(false)
    , pack5_(false), pack6_(false), pack7_(false), pack8_(false)
{
}

void OverlayWindow::Render(CardGame& game) {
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
    
    RenderPackSelection(game);
    ImGui::Separator();
    
    RenderGuessPanel(game);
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
    ImGui::Text(u8"进场一张卡牌");
    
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
    ImGui::Text(u8"进场卡牌记录");
    
    if (ImGui::Button(u8"清除全部记录", ImVec2(150, 0))) {
        game.ClearGuesses();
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
    ImGui::Text(u8"可能的预言牌");
    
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

ImVec4 OverlayWindow::GetRaceColor(Race race) const {
    switch (race) {
        case Race::Protess: return ImVec4(1.0f, 0.8f, 0.0f, 1.0f);
        case Race::Zerg:    return ImVec4(0.8f, 0.2f, 0.8f, 1.0f);
        case Race::Terran:  return ImVec4(0.2f, 0.7f, 1.0f, 1.0f);
        case Race::Neutral: return ImVec4(0.6f, 0.6f, 0.6f, 1.0f);
        default:            return ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    }
}
