#include "card_loader.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <sstream>

using json = nlohmann::json;

std::vector<Card> CardLoader::LoadFromJsonFile(const std::string& filepath, bool isCoreSet) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        return {};
    }
    
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();
    
    return ParseJson(content, isCoreSet);
}

std::vector<Card> CardLoader::ParseJson(const std::string& jsonContent, bool isCoreSet) {
    std::vector<Card> cards;
    
    try {
        json data = json::parse(jsonContent);
        
        if (!data.contains("cards") || !data["cards"].is_array()) {
            return cards;
        }
        
        for (const auto& cardJson : data["cards"]) {
            Card card;
            
            // Parse id
            if (cardJson.contains("id") && cardJson["id"].is_string()) {
                card.id = cardJson["id"].get<std::string>();
            } else {
                continue; // Skip invalid card
            }
            
            // Parse race
            if (cardJson.contains("race") && cardJson["race"].is_string()) {
                std::string raceStr = cardJson["race"].get<std::string>();
                card.race = CardGame::StringToRace(raceStr);
            }
            
            // Parse level
            if (cardJson.contains("level") && cardJson["level"].is_number()) {
                card.level = cardJson["level"].get<int>();
            }
            
            // Parse number
            if (cardJson.contains("number") && cardJson["number"].is_number()) {
                card.number = cardJson["number"].get<int>();
            }
            
            // Parse value
            if (cardJson.contains("value") && cardJson["value"].is_number()) {
                card.value = cardJson["value"].get<int>();
            }
            
            card.isCoreSet = isCoreSet;
            cards.push_back(card);
        }
    } catch (const json::exception& e) {
        // JSON parsing error, return empty vector
        return {};
    }
    
    return cards;
}

std::vector<Card> CardLoader::LoadMultiplePacks(const std::vector<std::string>& filepaths) {
    std::vector<Card> allCards;
    
    for (size_t i = 0; i < filepaths.size(); ++i) {
        bool isCoreSet = (i == 0); // First pack is core
        auto cards = LoadFromJsonFile(filepaths[i], isCoreSet);
        allCards.insert(allCards.end(), cards.begin(), cards.end());
    }
    
    return allCards;
}

