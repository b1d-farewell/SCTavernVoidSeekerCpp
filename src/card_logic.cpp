#include "card_logic.h"
#include <algorithm>
#include <cmath>

CardGame::CardGame() : sortBy_(SortBy::Race) {}

void CardGame::LoadCards(const std::vector<Card>& cards) {
    allCards_ = cards;
}

void CardGame::ClearCards() {
    allCards_.clear();
    guesses_.clear();
}

const Card* CardGame::FindCard(const std::string& id) const {
    for (const auto& card : allCards_) {
        if (card.id == id) {
            return &card;
        }
    }
    return nullptr;
}

void CardGame::AddGuess(const std::string& cardId, bool gotShadow) {
    guesses_.emplace_back(cardId, gotShadow);
}

void CardGame::RemoveGuess(int index) {
    if (index >= 0 && index < static_cast<int>(guesses_.size())) {
        guesses_.erase(guesses_.begin() + index);
    }
}

void CardGame::ClearGuesses() {
    guesses_.clear();
}

std::vector<Card> CardGame::GetFilteredCards(const std::string& race, int level) const {
    std::vector<Card> result;
    for (const auto& card : allCards_) {
        if (!race.empty() && RaceToString(card.race) != race) continue;
        if (level > 0 && card.level != level) continue;
        result.push_back(card);
    }
    return result;
}

std::set<std::string> CardGame::GetAvailableRaces() const {
    std::set<std::string> races;
    for (const auto& card : allCards_) {
        races.insert(RaceToString(card.race));
    }
    return races;
}

std::set<int> CardGame::GetAvailableLevels(const std::string& race) const {
    std::set<int> levels;
    for (const auto& card : allCards_) {
        if (!race.empty() && RaceToString(card.race) != race) continue;
        levels.insert(card.level);
    }
    return levels;
}

std::vector<Card> CardGame::GetCandidates() const {
    std::vector<Card> candidates;
    for (const auto& card : allCards_) {
        if (card.isCoreSet && IsCandidateConsistent(card)) {
            candidates.push_back(card);
        }
    }
    return SortCards(candidates);
}

bool CardGame::IsCandidateConsistent(const Card& candidate) const {
    for (const auto& guess : guesses_) {
        const Card* picked = FindCard(guess.cardId);
        if (!picked) return false;
        
        bool isClose = IsClose(*picked, candidate);
        if (guess.gotShadow && !isClose) return false;
        if (!guess.gotShadow && isClose) return false;
    }
    return true;
}

std::vector<Card> CardGame::SortCards(const std::vector<Card>& cards) const {
    std::vector<Card> sorted = cards;
    
    std::sort(sorted.begin(), sorted.end(), [this](const Card& a, const Card& b) {
        if (sortBy_ == SortBy::Race) {
            if (a.race != b.race) return static_cast<int>(a.race) < static_cast<int>(b.race);
            if (a.number != b.number) return a.number < b.number;
            return a.value < b.value;
        } else if (sortBy_ == SortBy::Number) {
            if (a.number != b.number) return a.number < b.number;
            if (a.race != b.race) return static_cast<int>(a.race) < static_cast<int>(b.race);
            return a.value < b.value;
        } else {  // SortBy::Value
            if (a.value != b.value) return a.value < b.value;
            if (a.race != b.race) return static_cast<int>(a.race) < static_cast<int>(b.race);
            return a.number < b.number;
        }
    });
    
    return sorted;
}

bool CardGame::IsClose(const Card& a, const Card& b) {
    return a.race == b.race || 
           a.number == b.number || 
           std::abs(a.value - b.value) <= CLOSE_THRESHOLD;
}

std::string CardGame::RaceToString(Race race) {
    switch (race) {
        case Race::Protess: return "Protess";
        case Race::Zerg: return "Zerg";
        case Race::Terran: return "Terran";
        case Race::Neutral: return "Neutral";
        default: return "Unknown";
    }
}

Race CardGame::StringToRace(const std::string& str) {
    std::string lower = str;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    
    if (lower == "protess" || lower == "protoss") return Race::Protess;
    if (lower == "zerg") return Race::Zerg;
    if (lower == "terran") return Race::Terran;
    if (lower == "neutral") return Race::Neutral;
    return Race::Protess;
}
