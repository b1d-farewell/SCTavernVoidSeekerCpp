#pragma once
#include "card_logic.h"
#include <string>
#include <vector>

class CardLoader {
public:
    static std::vector<Card> LoadFromJsonFile(const std::string& filepath, bool isCoreSet = false);
    static std::vector<Card> ParseJson(const std::string& jsonContent, bool isCoreSet = false);
    static std::vector<Card> LoadMultiplePacks(const std::vector<std::string>& filepaths);
};
